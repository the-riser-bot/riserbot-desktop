// 桌面端到 riserbotd 的 WebSocket 客戶端（協定：external/contracts/agent.schema.json）。
// 呼叫端用 open() 給網址與 token；連上並通過驗證後 state() 變成 Online，之後可用 sendStatus() 送狀態。
// 斷線會自動以退避重連；token 或協定版本被拒時停下來，等呼叫端再次 open()。
#ifndef RISERBOT_AGENT_AGENTCLIENT_H_
#define RISERBOT_AGENT_AGENTCLIENT_H_

#include <optional>

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>

#include "ISystemInfo.h"

class QWebSocket;

// 逾時與間隔（毫秒）。預設值來自協定；測試時縮短。
struct AgentTiming {
    int helloTimeoutMs = 5000;    // 從開始連線到收到 hello.ack
    int pingIntervalMs = 5000;
    int pongTimeoutMs = 10000;    // 看門狗：Online 後超過這麼久沒有 pong 就重連，每次 pong 重新計時
    int backoffScalePercent = 100;  // 重連退避 0.5 → 1 → 2 → 5 秒的縮放
};

class AgentClient : public QObject {
    Q_OBJECT

public:
    enum class State {
        Idle,        // 停止（尚未 open、已 close、或被拒絕）
        Connecting,  // 連線中或等待下一次重試
        Online,      // 已通過驗證
    };
    Q_ENUM(State)

    explicit AgentClient(QObject *parent = nullptr, const AgentTiming &timing = {});
    ~AgentClient() override;

    // 開始連線（會先中斷目前的連線）。
    void open(const QUrl &url, const QString &token);
    // 中斷並停止重試，同時清除錯誤。
    void close();
    // 設定電腦資訊；之後每次握手成功就送一次 info。要在 open() 之前呼叫。
    void setPcInfo(const PcInfo &info);
    // 送一筆 status；未 Online 時丟棄。
    void sendStatus(const SystemSample &s);
    // 送一則任意訊息（levels、launcher.catalog 等，控制功能用）；未 Online 時丟棄。
    void sendMessage(const QJsonObject &message);

    State state() const { return m_state; }
    // 最近一次失敗的代碼，空字串 = 沒有：協定的 error code，或 unreachable / timeout / closed。
    QString error() const { return m_error; }

signals:
    void stateChanged();
    // Online 之後收到的、握手與錯誤以外的訊息（riserbotd 的控制指令）。
    void messageReceived(const QJsonObject &message);
    // 每一則送出或收到的文字訊息（除錯畫面用）；text 裡的 token 已遮蔽。不含 ping/pong。
    void traffic(bool sent, const QString &text);

private:
    void connectNow();
    void send(const QJsonObject &message);
    void dropSocket();
    void retry(const QString &error);
    void fail(const QString &error);
    void onText(const QString &text);
    void setState(State state, const QString &error);

    const AgentTiming m_timing;
    QWebSocket *m_socket = nullptr;
    QUrl m_url;
    QString m_token;
    std::optional<PcInfo> m_pcInfo;
    State m_state = State::Idle;
    QString m_error;
    int m_attempt = 0;
    QTimer m_retryTimer;
    QTimer m_helloTimer;
    QTimer m_pingTimer;
    QTimer m_pongTimer;   // 單發的看門狗
};

#endif  // RISERBOT_AGENT_AGENTCLIENT_H_
