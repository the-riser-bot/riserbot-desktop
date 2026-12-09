// 桌面端的控制功能（plan.md F2、F8，M2）：處理 riserbotd 送來的指令（音量、亮度、麥克風、組合鍵、電源、
// 啟動應用程式），並把音量亮度（levels）與應用程式清單（launcher.catalog）回報給 riserbotd。
// 只依賴 IControl 與 LauncherStore，不碰平台 API，可在任何平台測試。協定見 shared/contracts/agent.schema.json。
#ifndef RISERBOT_AGENT_AGENTCONTROLLER_H_
#define RISERBOT_AGENT_AGENTCONTROLLER_H_

#include <QJsonObject>
#include <QObject>
#include <QTimer>

#include "IControl.h"

class AgentClient;
class LauncherStore;

class AgentController : public QObject {
    Q_OBJECT

public:
    // 三個物件都不歸本類別所有，生命週期要比本類別長。pollMs：檢查 levels 與清單檔變化的間隔。
    AgentController(AgentClient *client, IControl *control, LauncherStore *launcher, QObject *parent = nullptr,
                    int pollMs = 1000);

private:
    void onState();
    void onMessage(const QJsonObject &msg);
    void poll();
    void sendLevels();
    void sendCatalog();
    void launch(const QString &id);

    AgentClient *m_client;
    IControl *m_control;
    LauncherStore *m_launcher;
    QTimer m_timer;
    Levels m_lastSent;
    bool m_sentOnce = false;
};

#endif  // RISERBOT_AGENT_AGENTCONTROLLER_H_
