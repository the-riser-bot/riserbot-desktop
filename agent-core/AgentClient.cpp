// 桌面端到 riserbotd 的 WebSocket 客戶端：握手、心跳、斷線後退避重連、送出 PC 狀態。
// 每次嘗試都建立新的 QWebSocket；同一條 socket 的失敗只處理一次，避免重複排程重連。
//
//   open(url, token)
//        |
//        v
//   connectNow(): 新建 QWebSocket，啟動 hello 逾時計時
//        |
//        v  connected
//   送出 hello {proto, client, token, version}
//        |
//        v  textMessageReceived -> onText()
//   +----+-----------------------------------+
//   |                                        |
//   v  hello.ack (proto 1)                   v  error auth_failed / proto_mismatch
//   Online，啟動 ping 與 pong 看門狗   fail(code)：停止重試，state = Idle
//   有 setPcInfo() 就送一次 info
//   |
//   |-- ping 計時到期：ping()
//   |-- pong 看門狗到期（每次 pong 重新計時）：retry("timeout")
//   |-- sendStatus()、sendMessage()：只有 Online 才送出
//   |-- 每則收發的訊息都發出 traffic（token 遮蔽後）
//   |-- 收到其他訊息（控制指令）：發出 messageReceived（AgentController 處理）
//   |
//   斷線或 errorOccurred -> retry("closed")（曾 Online）或 retry("unreachable")
//   hello 計時到期       -> retry("timeout")
//   retry(): dropSocket()，依退避時間排程 connectNow()，state = Connecting
#include "AgentClient.h"

#include <cmath>
#include <iterator>

#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxy>
#include <QWebSocket>

namespace {
// 協定 v1 的固定值（external/contracts/agent.schema.json）。
const int kProto = 1;
const int kMaxMessageBytes = 4096;
const int kMaxNameLength = 64;
const int kMaxModelLength = 120;
// 重連退避（毫秒）：0.5、1、2、5 秒；超過最後一格就一直用最後一格。
const int kRetryDelaysMs[] = {500, 1000, 2000, 5000};
const int kRetryDelayCount = static_cast<int>(std::size(kRetryDelaysMs));

// status 數值：NaN、inf、負數協定不接受，一律當 0。
double sanitize(double v) {
    return (std::isfinite(v) && v > 0) ? v : 0;
}

// 溫度讀不到時送 JSON null（協定規定）。
QJsonValue tempValue(const std::optional<int> &t) {
    return t ? QJsonValue(*t) : QJsonValue(QJsonValue::Null);
}

// info 的字串：控制字元換成空白、合併多餘空白、依協定上限截斷。
QString infoText(const QString &text, int maxLength) {
    QString clean = text;
    for (QChar &c : clean) {
        if (c.category() == QChar::Other_Control) c = QLatin1Char(' ');
    }
    clean = clean.simplified().left(maxLength);
    // 不能把代理對切成一半
    if (!clean.isEmpty() && clean.back().isHighSurrogate()) clean.chop(1);
    return clean;
}

QString toCompactText(const QJsonObject &o) {
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}
}  // namespace

AgentClient::AgentClient(QObject *parent, const AgentTiming &timing) : QObject(parent), m_timing(timing) {
    m_retryTimer.setSingleShot(true);
    m_helloTimer.setSingleShot(true);
    m_pingTimer.setInterval(m_timing.pingIntervalMs);
    m_pongTimer.setSingleShot(true);
    connect(&m_retryTimer, &QTimer::timeout, this, &AgentClient::connectNow);
    connect(&m_helloTimer, &QTimer::timeout, this, [this]() { retry(QStringLiteral("timeout")); });
    connect(&m_pingTimer, &QTimer::timeout, this, [this]() {
        if (m_socket) m_socket->ping();
    });
    // 看門狗：不在每次 ping 時檢查（那樣會讓逾時最多延後一個 ping 週期），而是 pong 逾時單獨計時。
    connect(&m_pongTimer, &QTimer::timeout, this, [this]() { retry(QStringLiteral("timeout")); });
}

AgentClient::~AgentClient() {
    dropSocket();
}

void AgentClient::open(const QUrl &url, const QString &token) {
    // 重試計時器不屬於 socket，dropSocket() 不會停它；不停的話會多開一條連線。
    m_retryTimer.stop();
    dropSocket();
    m_url = url;
    m_token = token;
    m_attempt = 0;
    setState(State::Connecting, QString());
    connectNow();
}

void AgentClient::close() {
    m_retryTimer.stop();
    dropSocket();
    setState(State::Idle, QString());
}

void AgentClient::setPcInfo(const PcInfo &info) {
    m_pcInfo = info;
}

void AgentClient::sendStatus(const SystemSample &s) {
    if (m_state != State::Online || !m_socket) return;
    const QJsonObject status{
        {QStringLiteral("type"), QStringLiteral("status")},
        {QStringLiteral("cpu"), qMin(sanitize(s.cpu), 100.0)},
        {QStringLiteral("gpu"), qMin(sanitize(s.gpu), 100.0)},
        {QStringLiteral("ramUsedGB"), sanitize(s.ramUsedGB)},
        {QStringLiteral("ramTotalGB"), sanitize(s.ramTotalGB)},
        {QStringLiteral("diskUsedGB"), sanitize(s.diskUsedGB)},
        {QStringLiteral("diskTotalGB"), sanitize(s.diskTotalGB)},
        {QStringLiteral("down"), sanitize(s.down)},
        {QStringLiteral("up"), sanitize(s.up)},
        {QStringLiteral("cpuTemp"), tempValue(s.cpuTemp)},
        {QStringLiteral("gpuTemp"), tempValue(s.gpuTemp)},
    };
    send(status);
}

void AgentClient::sendMessage(const QJsonObject &message) {
    if (m_state != State::Online || !m_socket) return;
    send(message);
}

// 所有送出的訊息都經過這裡，紀錄才不會漏。呼叫前要確定 m_socket 存在。
void AgentClient::send(const QJsonObject &message) {
    m_socket->sendTextMessage(toCompactText(message));
    QJsonObject shown = message;
    if (shown.contains(QStringLiteral("token"))) shown.insert(QStringLiteral("token"), QStringLiteral("***"));
    emit traffic(true, toCompactText(shown));
}

void AgentClient::connectNow() {
    QWebSocket *socket = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    m_socket = socket;
    socket->setProxy(QNetworkProxy::NoProxy);
    socket->setMaxAllowedIncomingMessageSize(kMaxMessageBytes);
    m_helloTimer.start(m_timing.helloTimeoutMs);

    connect(socket, &QWebSocket::connected, this, [this, socket]() {
        if (m_socket != socket) return;
        const QJsonObject hello{
            {QStringLiteral("type"), QStringLiteral("hello")},
            {QStringLiteral("proto"), kProto},
            {QStringLiteral("client"), QStringLiteral("riserbot-desktop")},
            {QStringLiteral("token"), m_token},
            {QStringLiteral("version"), QStringLiteral(RISERBOT_VERSION)},
        };
        send(hello);
    });
    connect(socket, &QWebSocket::textMessageReceived, this, [this, socket](const QString &text) {
        if (m_socket == socket) onText(text);
    });
    connect(socket, &QWebSocket::pong, this, [this, socket](quint64, const QByteArray &) {
        if (m_socket == socket && m_state == State::Online) m_pongTimer.start(m_timing.pongTimeoutMs);
    });

    // Qt 陷阱：連線被拒時可能只發 errorOccurred、不發 disconnected，兩者也可能同時發。
    // 靠 dropSocket() 斷開所有訊號來保證只處理一次；這裡再檢查一次 socket 是否仍是目前這條。
    const auto lost = [this, socket]() {
        if (m_socket != socket) return;
        retry(m_state == State::Online ? QStringLiteral("closed") : QStringLiteral("unreachable"));
    };
    connect(socket, &QWebSocket::disconnected, this, lost);
    connect(socket, &QWebSocket::errorOccurred, this, [lost](QAbstractSocket::SocketError) { lost(); });

    socket->open(m_url);
}

void AgentClient::dropSocket() {
    m_helloTimer.stop();
    m_pingTimer.stop();
    m_pongTimer.stop();
    if (!m_socket) return;
    // 可能正在這條 socket 的訊號處理函式裡呼叫，所以先斷開訊號、再 deleteLater。
    QWebSocket *socket = m_socket;
    m_socket = nullptr;
    socket->disconnect(this);
    socket->abort();
    socket->deleteLater();
}

void AgentClient::retry(const QString &error) {
    dropSocket();
    const int index = qMin(m_attempt, kRetryDelayCount - 1);
    const int delayMs = kRetryDelaysMs[index] * m_timing.backoffScalePercent / 100;
    ++m_attempt;
    m_retryTimer.start(delayMs);
    setState(State::Connecting, error);
}

void AgentClient::fail(const QString &error) {
    m_retryTimer.stop();
    dropSocket();
    setState(State::Idle, error);
}

void AgentClient::onText(const QString &text) {
    // 伺服器不該回傳 token；萬一有，也不讓它出現在紀錄裡。
    QString shown = text;
    if (!m_token.isEmpty()) shown.replace(m_token, QStringLiteral("***"));
    emit traffic(false, shown);

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) return;
    const QJsonObject msg = doc.object();
    const QString type = msg.value(QStringLiteral("type")).toString();

    if (type == QStringLiteral("hello.ack")) {
        if (msg.value(QStringLiteral("proto")).toInt() != kProto) {
            fail(QStringLiteral("proto_mismatch"));
            return;
        }
        if (m_state == State::Online) return;
        m_helloTimer.stop();
        m_attempt = 0;
        m_pongTimer.start(m_timing.pongTimeoutMs);
        m_pingTimer.start();
        setState(State::Online, QString());
        if (m_pcInfo) {
            sendMessage({
                {QStringLiteral("type"), QStringLiteral("info")},
                {QStringLiteral("name"), infoText(m_pcInfo->name, kMaxNameLength)},
                {QStringLiteral("cpu"), infoText(m_pcInfo->cpu, kMaxModelLength)},
                {QStringLiteral("gpu"), infoText(m_pcInfo->gpu, kMaxModelLength)},
                {QStringLiteral("os"), infoText(m_pcInfo->os, kMaxModelLength)},
            });
        }
        return;
    }

    if (type == QStringLiteral("error")) {
        const QString code = msg.value(QStringLiteral("code")).toString();
        // 其他錯誤不斷線：伺服器會自行關閉，後續由 disconnected 觸發重試。
        const bool stopRetrying = code == QStringLiteral("auth_failed") || code == QStringLiteral("proto_mismatch")
                                  || (m_state != State::Online
                                      && (code == QStringLiteral("bad_args") || code == QStringLiteral("too_large")));
        if (stopRetrying) {
            fail(code);
            return;
        }
        qWarning() << "riserbotd error:" << code;
        return;
    }

    if (m_state == State::Online) emit messageReceived(msg);
}

void AgentClient::setState(State state, const QString &error) {
    if (m_state == state && m_error == error) return;
    m_state = state;
    m_error = error;
    emit stateChanged();
}
