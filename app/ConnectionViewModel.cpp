// 連線頁的 ViewModel：啟動時從 QSettings 讀主機、埠、token；connectTo() 驗證後儲存並交給 AgentClient 連線。
// 狀態與錯誤直接取自 AgentClient，轉成 QML 用的代碼（idle / connecting / online）。
//
//   ctor: 讀 QSettings（沒有就用預設 riserbot.local:8000）
//        |
//   attach(client): 轉送 stateChanged
//        |
//   setTarget() / autoConnect()（啟動時）
//   connectTo(host, port, token)（按鈕）
//        |
//   驗證 host 非空、port 1..65535、token 為 8..63 個可列印 ASCII ── 不合法 ──> 結束
//        |
//        v
//   save()（transient 時略過）-> connectNow(): 組 ws://host:port/ws/agent -> client->open()
//
//   disconnectFromPi() -> client->close()
#include "ConnectionViewModel.h"

#include <QSettings>
#include <QUrl>

#include "AgentClient.h"

namespace {
const char kDefaultHost[] = "riserbot.local";
const int kDefaultPort = 8000;
const int kMinTokenLen = 8;
const int kMaxTokenLen = 63;
const char kPath[] = "/ws/agent";
const char kKeyHost[] = "connection/host";
const char kKeyPort[] = "connection/port";
const char kKeyToken[] = "connection/token";

bool isValid(const QString &host, int port, const QString &token) {
    return ConnectionViewModel::isValidHost(host) && port >= 1 && port <= 65535
           && ConnectionViewModel::isValidToken(token);
}
}  // namespace

bool ConnectionViewModel::isValidHost(const QString &host) {
    return !host.trimmed().isEmpty();
}

bool ConnectionViewModel::isValidToken(const QString &token) {
    if (token.size() < kMinTokenLen || token.size() > kMaxTokenLen)
        return false;
    // 只允許 0x21..0x7E：不含空白、控制字元與非 ASCII，與協定與 QML 欄位的規則相同。
    for (const QChar c : token) {
        if (c.unicode() < 0x21 || c.unicode() > 0x7E)
            return false;
    }
    return true;
}

ConnectionViewModel::ConnectionViewModel(QObject *parent) : QObject(parent) {
    const QSettings settings;
    m_host = settings.value(QLatin1String(kKeyHost), QLatin1String(kDefaultHost)).toString();
    m_port = settings.value(QLatin1String(kKeyPort), kDefaultPort).toInt();
    m_token = settings.value(QLatin1String(kKeyToken)).toString();
}

void ConnectionViewModel::attach(AgentClient *client) {
    m_client = client;
    connect(client, &AgentClient::stateChanged, this, &ConnectionViewModel::stateChanged);
}

void ConnectionViewModel::setTarget(const QString &host, int port, const QString &token) {
    if (host != m_host) {
        m_host = host;
        emit hostChanged();
    }
    if (port != m_port) {
        m_port = port;
        emit portChanged();
    }
    if (token != m_token) {
        m_token = token;
        emit tokenChanged();
    }
}

void ConnectionViewModel::autoConnect() {
    if (isValid(m_host, m_port, m_token))
        connectNow();
}

QString ConnectionViewModel::state() const {
    if (!m_client)
        return QStringLiteral("idle");
    switch (m_client->state()) {
    case AgentClient::State::Connecting:
        return QStringLiteral("connecting");
    case AgentClient::State::Online:
        return QStringLiteral("online");
    case AgentClient::State::Idle:
        break;
    }
    return QStringLiteral("idle");
}

QString ConnectionViewModel::error() const {
    return m_client ? m_client->error() : QString();
}

void ConnectionViewModel::connectTo(const QString &host, int port, const QString &token) {
    if (!isValid(host, port, token))
        return;
    setTarget(host.trimmed(), port, token);
    if (!m_transient)
        save();
    connectNow();
}

void ConnectionViewModel::disconnectFromPi() {
    if (m_client)
        m_client->close();
}

void ConnectionViewModel::connectNow() {
    if (!m_client)
        return;
    QUrl url;
    url.setScheme(QStringLiteral("ws"));
    url.setHost(m_host);
    url.setPort(m_port);
    url.setPath(QLatin1String(kPath));
    m_client->open(url, m_token);
}

void ConnectionViewModel::save() const {
    QSettings settings;
    settings.setValue(QLatin1String(kKeyHost), m_host);
    settings.setValue(QLatin1String(kKeyPort), m_port);
    settings.setValue(QLatin1String(kKeyToken), m_token);
}
