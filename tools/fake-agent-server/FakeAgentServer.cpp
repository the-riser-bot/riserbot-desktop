// 假的桌面端通道伺服器。
//
//   新連線：只保留，不動目前已連上的客戶端
//        |
//        v
//   收到一行文字 -> 解析 JSON -> 記進 received()
//        |
//        |-- 不是 hello 或 setMute(true)  -> 只記錄
//        |-- hello，proto != 1            -> error{proto_mismatch} 並斷開這條新連線
//        |-- hello，token 不符            -> error{auth_failed} 並斷開這條新連線
//        `-- hello，正確                  -> 取代舊客戶端（舊的斷線）-> hello.ack
#include "FakeAgentServer.h"

#include <QHostAddress>
#include <QJsonDocument>
#include <QWebSocket>
#include <QWebSocketServer>


static QString toText(const QJsonObject &o) {
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

FakeAgentServer::FakeAgentServer(const QString &token, QObject *parent)
    : QObject(parent), m_token(token),
      m_server(new QWebSocketServer(QStringLiteral("fake-riserbotd"), QWebSocketServer::NonSecureMode, this)) {
    connect(m_server, &QWebSocketServer::newConnection, this, &FakeAgentServer::accept);
}

bool FakeAgentServer::listen(quint16 port) {
    if (!m_server->listen(QHostAddress::LocalHost, port)) return false;
    m_port = m_server->serverPort();
    return true;
}

void FakeAgentServer::stop() {
    m_server->close();
    dropClient();
}

void FakeAgentServer::sendToClient(const QJsonObject &message) {
    if (m_client) m_client->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void FakeAgentServer::dropClient() {
    if (m_client) m_client->abort();
}

void FakeAgentServer::accept() {
    QWebSocket *socket = m_server->nextPendingConnection();
    if (!socket) return;
    ++m_connections;
    socket->setParent(this);
    connect(socket, &QWebSocket::textMessageReceived, this,
            [this, socket](const QString &text) { onText(socket, text); });
    connect(socket, &QWebSocket::disconnected, socket, &QObject::deleteLater);
}

void FakeAgentServer::onText(QWebSocket *socket, const QString &text) {
    const QJsonObject msg = QJsonDocument::fromJson(text.toUtf8()).object();
    m_received.append(msg);
    emit messageReceived(msg);
    if (msg.value(QStringLiteral("type")).toString() != QLatin1String("hello") || m_mute) return;

    QString error;
    if (msg.value(QStringLiteral("proto")).toInt() != 1) error = QStringLiteral("proto_mismatch");
    else if (msg.value(QStringLiteral("token")).toString() != m_token) error = QStringLiteral("auth_failed");

    if (!error.isEmpty()) {
        // 被拒絕的新連線只影響它自己，已連上的客戶端不受影響。
        socket->sendTextMessage(toText({{QStringLiteral("type"), QStringLiteral("error")},
                                        {QStringLiteral("code"), error}}));
        socket->close();
        return;
    }
    // 驗證通過才取代舊客戶端；同一條連線重送 hello 時不能自己斷自己。
    if (m_client != socket) {
        dropClient();
        m_client = socket;
    }
    socket->sendTextMessage(toText({{QStringLiteral("type"), QStringLiteral("hello.ack")},
                                    {QStringLiteral("proto"), 1}}));
}
