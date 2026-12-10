// 本機狀態的 ViewModel（QML 名 Status）：每秒向 ISystemInfo 取一次樣本，供 QML 顯示，並以 sampled() 交給 AgentClient 上報。
#ifndef RISERBOT_APP_STATUSVIEWMODEL_H_
#define RISERBOT_APP_STATUSVIEWMODEL_H_

#include <QObject>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include "ISystemInfo.h"
#include "Singleton.h"

Q_DECLARE_METATYPE(SystemSample)

class StatusViewModel : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(Status)
    QML_SINGLETON
    // 電腦資訊在 attach() 時讀一次，之後不變
    Q_PROPERTY(QString pcName READ pcName NOTIFY infoChanged FINAL)
    Q_PROPERTY(QString cpuName READ cpuName NOTIFY infoChanged FINAL)
    Q_PROPERTY(QString gpuName READ gpuName NOTIFY infoChanged FINAL)
    Q_PROPERTY(QString osName READ osName NOTIFY infoChanged FINAL)
    Q_PROPERTY(QString ramSize READ ramSize NOTIFY sampleChanged FINAL)
    Q_PROPERTY(double cpu READ cpu NOTIFY sampleChanged FINAL)
    Q_PROPERTY(double gpu READ gpu NOTIFY sampleChanged FINAL)
    Q_PROPERTY(double ram READ ram NOTIFY sampleChanged FINAL)
    Q_PROPERTY(QString ramText READ ramText NOTIFY sampleChanged FINAL)
    Q_PROPERTY(double disk READ disk NOTIFY sampleChanged FINAL)
    Q_PROPERTY(QString diskText READ diskText NOTIFY sampleChanged FINAL)
    Q_PROPERTY(double down READ down NOTIFY sampleChanged FINAL)
    Q_PROPERTY(double up READ up NOTIFY sampleChanged FINAL)

public:
    explicit StatusViewModel(QObject *parent);
    RB_SINGLETON(StatusViewModel)

    // 綁定採樣器，立刻取一次樣本，之後每秒取一次。
    void attach(ISystemInfo *info);

    QString pcName() const { return m_pcInfo.name; }
    QString cpuName() const { return m_pcInfo.cpu; }
    QString gpuName() const { return m_pcInfo.gpu; }
    QString osName() const { return m_pcInfo.os; }
    QString ramSize() const;                        // 實體記憶體總量，例如 "32 GB"
    double cpu() const { return m_sample.cpu; }     // %
    double gpu() const { return m_sample.gpu; }     // %
    double ram() const;                             // 已用 %
    QString ramText() const;                        // "已用 / 總量 GB"
    double disk() const;                            // 已用 %（所有固定磁碟加總）
    QString diskText() const;
    double down() const { return m_sample.down; }   // MB/s
    double up() const { return m_sample.up; }       // MB/s

signals:
    void infoChanged();
    void sampleChanged();
    // 每次取樣後發出，給 AgentClient::sendStatus（未連上時會被丟棄）。
    void sampled(SystemSample sample);

private:
    void tick();

    ISystemInfo *m_info = nullptr;
    QTimer m_timer;
    SystemSample m_sample;
    PcInfo m_pcInfo;
};

#endif  // RISERBOT_APP_STATUSVIEWMODEL_H_
