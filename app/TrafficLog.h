// 與後端的通訊紀錄（QML 名 Traffic）：除錯頁的訊息清單，以及底部狀態列的收發次數、連線時間。
// 紀錄只放在記憶體，最多保留最近 200 則，不寫入檔案。
#ifndef RISERBOT_APP_TRAFFICLOG_H_
#define RISERBOT_APP_TRAFFICLOG_H_

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QList>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include "Singleton.h"

class AgentClient;

class TrafficLog : public QAbstractListModel {
    Q_OBJECT
    QML_NAMED_ELEMENT(Traffic)
    QML_SINGLETON
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged FINAL)
    Q_PROPERTY(bool hideStatus READ hideStatus WRITE setHideStatus NOTIFY hideStatusChanged FINAL)
    Q_PROPERTY(int sentCount READ sentCount NOTIFY countsChanged FINAL)
    Q_PROPERTY(int receivedCount READ receivedCount NOTIFY countsChanged FINAL)
    Q_PROPERTY(QString lastReceived READ lastReceived NOTIFY countsChanged FINAL)
    Q_PROPERTY(QString uptime READ uptime NOTIFY uptimeChanged FINAL)

public:
    explicit TrafficLog(QObject *parent);
    RB_SINGLETON(TrafficLog)

    // 綁定 AgentClient：記錄它的收發訊息，並在 Online 期間計時。
    void attach(AgentClient *client);

    int rowCount(const QModelIndex &parent = {}) const override;
    // 超出範圍時回傳無效的 QVariant。
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool paused() const { return m_paused; }
    // 暫停時新訊息不進清單，收發次數照算。
    void setPaused(bool paused);
    bool hideStatus() const { return m_hideStatus; }
    // 只影響顯示；隱藏的 status 仍保留在紀錄中。
    void setHideStatus(bool hide);
    int sentCount() const { return m_sent; }
    int receivedCount() const { return m_received; }
    // 最後一次收到訊息的時間（HH:mm:ss），還沒收過是空字串。
    QString lastReceived() const { return m_lastReceived; }
    // 這次連線持續多久（hh:mm:ss），沒連上是空字串。
    QString uptime() const;

    // 清掉清單（收發次數不歸零）。
    Q_INVOKABLE void clear();

signals:
    void pausedChanged();
    void hideStatusChanged();
    void countsChanged();
    void uptimeChanged();

private:
    struct Entry {
        QString time;
        bool sent;
        QString type;
        QString body;
    };

    void add(bool sent, const QString &text);
    bool visible(const Entry &e) const;
    void rebuild();

    QList<Entry> m_all;
    QList<Entry> m_shown;   // m_all 經過 hideStatus 過濾
    bool m_paused = false;
    bool m_hideStatus = false;
    int m_sent = 0;
    int m_received = 0;
    QString m_lastReceived;
    QElapsedTimer m_online;   // 有效 = 目前 Online
    QTimer m_tick;
};

#endif  // RISERBOT_APP_TRAFFICLOG_H_
