// 桌面端的控制功能（plan.md F2、F8，M2）：處理 riserbotd 送來的指令（音量、亮度、麥克風、組合鍵、電源、
// 啟動應用程式），並把音量亮度（levels）與應用程式清單（launcher.catalog）回報給 riserbotd。
// 只依賴 IControl、IAppLauncher 與 LauncherStore，不碰平台 API，可在任何平台測試。協定見 external/contracts/agent.schema.json。
#ifndef RISERBOT_AGENT_AGENTCONTROLLER_H_
#define RISERBOT_AGENT_AGENTCONTROLLER_H_

#include <QJsonObject>
#include <QObject>
#include <QTimer>

#include "IAppLauncher.h"
#include "IControl.h"

class AgentClient;
class LauncherStore;

class AgentController : public QObject {
    Q_OBJECT

public:
    // 四個物件都不歸本類別所有，生命週期要比本類別長。pollMs：檢查 levels 與清單檔變化的間隔。
    AgentController(AgentClient *client, IControl *control, LauncherStore *launcher, IAppLauncher *appLauncher,
                    QObject *parent = nullptr, int pollMs = 1000);

    // 立刻把目前的清單送給 riserbotd（設定頁改了清單時呼叫）。
    void republishCatalog() { sendCatalog(); }

signals:
    // 輪詢發現 launcher.json 被外部改過、已重新讀入（設定頁要刷新）。
    void catalogReloaded();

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
    IAppLauncher *m_appLauncher;
    QTimer m_timer;
    Levels m_lastSent;
    bool m_sentOnce = false;
};

#endif  // RISERBOT_AGENT_AGENTCONTROLLER_H_
