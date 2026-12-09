// 單一實例：同一個使用者只允許一個桌面端執行。第一個實例持有 QLockFile 並監聽 QLocalServer；
// 之後的實例送出 "show" 就結束，由第一個實例顯示視窗。QLocalServer::listen 本身不是互斥的，所以用 QLockFile 判斷誰先來。
#ifndef RISERBOT_APP_SINGLEINSTANCE_H_
#define RISERBOT_APP_SINGLEINSTANCE_H_

#include <QLocalServer>
#include <QLockFile>
#include <QObject>
#include <QString>

class SingleInstance : public QObject {
    Q_OBJECT

public:
    explicit SingleInstance(QObject *parent = nullptr);

    // 嘗試成為第一個實例：成功回 true 並開始監聽；只有鎖被其他實例持有時回 false。其他鎖錯誤只記錄警告並回 true。
    bool becomePrimary();
    // 第二個實例呼叫：通知第一個實例顯示視窗。找不到第一個實例時只記錄警告。
    void notifyPrimary();

signals:
    // 第一個實例收到其他實例的 "show" 時發出。
    void showRequested();

private:
    void acceptClient();

    QString m_name;
    QLockFile m_lock;
    QLocalServer m_server;
};

#endif  // RISERBOT_APP_SINGLEINSTANCE_H_
