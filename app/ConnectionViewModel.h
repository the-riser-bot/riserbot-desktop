// 連線頁的狀態與動作（QML 名 Connection）：主機、埠、token，連上／中斷 AgentClient，並把連線狀態轉成代碼給 QML。
// 主機、埠、token 存在 QSettings；transient 模式（CLI 覆寫、截圖）只在記憶體中，不寫入。
#ifndef RISERBOT_APP_CONNECTIONVIEWMODEL_H_
#define RISERBOT_APP_CONNECTIONVIEWMODEL_H_

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include "Singleton.h"

class AgentClient;

class ConnectionViewModel : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(Connection)
    QML_SINGLETON
    Q_PROPERTY(QString host READ host NOTIFY hostChanged FINAL)
    Q_PROPERTY(int port READ port NOTIFY portChanged FINAL)
    Q_PROPERTY(QString token READ token NOTIFY tokenChanged FINAL)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged FINAL)

public:
    explicit ConnectionViewModel(QObject *parent);
    RB_SINGLETON(ConnectionViewModel)

    // 綁定 AgentClient：它的狀態變化會轉成本物件的 stateChanged。
    void attach(AgentClient *client);
    // true 時不寫入 QSettings（CLI 覆寫或截圖）。
    void setTransient(bool transient) { m_transient = transient; }
    // 直接設定三個值（不驗證、不連線、不寫入），給 CLI 覆寫用。
    void setTarget(const QString &host, int port, const QString &token);
    // 啟動時呼叫：若目前的值有效就連線。
    void autoConnect();

    QString host() const { return m_host; }
    int port() const { return m_port; }
    QString token() const { return m_token; }
    // "idle"、"connecting"、"online"。
    QString state() const;
    // 最近一次失敗的代碼（協定錯誤碼，或 unreachable / timeout / closed），沒有就是空字串。
    QString error() const;

    // 主機去掉前後空白後非空。CLI 與 connectTo() 共用。
    static bool isValidHost(const QString &host);
    // 8..63 個可列印 ASCII 字元（0x21-0x7E），不可含空白。CLI、connectTo() 與 QML 欄位共用同一規則。
    static bool isValidToken(const QString &token);

    // 驗證通過才連線：主機非空、埠 1..65535、token 符合 isValidToken；不通過就什麼都不做。
    Q_INVOKABLE void connectTo(const QString &host, int port, const QString &token);
    // 中斷並停止重試。
    Q_INVOKABLE void disconnectFromPi();

signals:
    void hostChanged();
    void portChanged();
    void tokenChanged();
    void stateChanged();

private:
    void connectNow();
    void save() const;

    AgentClient *m_client = nullptr;
    QString m_host;
    int m_port = 0;
    QString m_token;
    bool m_transient = false;
};

#endif  // RISERBOT_APP_CONNECTIONVIEWMODEL_H_
