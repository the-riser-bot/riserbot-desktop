// 假的 riserbotd 桌面端通道：照 agent.schema.json 驗證 hello、回 hello.ack、記下收到的訊息。
// 給單元測試和手動聯調用，不是 riserbotd 的完整實作（沒有 status 逾時、欄位範圍檢查）。
#ifndef RISERBOT_TOOLS_FAKEAGENTSERVER_H_
#define RISERBOT_TOOLS_FAKEAGENTSERVER_H_

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>

class QWebSocket;
class QWebSocketServer;

class FakeAgentServer : public QObject {
    Q_OBJECT

public:
    explicit FakeAgentServer(const QString &token, QObject *parent = nullptr);

    // 開始監聽 127.0.0.1:port（0 = 任選）。失敗回傳 false。
    bool listen(quint16 port = 0);
    void stop();                     // 停止監聽並斷開目前連線
    void dropClient();               // 只斷開目前連線
    void sendToClient(const QJsonObject &message);   // 推一則訊息給目前連線（模擬 riserbotd 的控制指令）
    quint16 port() const { return m_port; }
    void setMute(bool mute) { m_mute = mute; }   // true = 收到 hello 不回應

    const QList<QJsonObject> &received() const { return m_received; }
    int connections() const { return m_connections; }

signals:
    void messageReceived(const QJsonObject &message);

private:
    void accept();
    // socket 是收到這則訊息的連線；只有它通過 hello 驗證後才會取代 m_client。
    void onText(QWebSocket *socket, const QString &text);

    const QString m_token;
    QWebSocketServer *m_server;
    QPointer<QWebSocket> m_client;
    QList<QJsonObject> m_received;
    quint16 m_port = 0;
    int m_connections = 0;
    bool m_mute = false;
};

#endif  // RISERBOT_TOOLS_FAKEAGENTSERVER_H_
