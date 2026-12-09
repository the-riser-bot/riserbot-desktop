// 桌面端控制功能的實作（用途見 AgentController.h）。
//
//   AgentClient 變成 Online ──> 送 levels、launcher.catalog
//   每 pollMs ──> 清單檔有變 -> 重送 catalog；levels 有變 -> 重送 levels
//   收到 riserbotd 的訊息（AgentClient::messageReceived）
//        |  power / volume / brightness / mic / micMute / keys ──> 檢查參數，呼叫 IControl，立刻回報 levels
//        |  app.launch ──> 用 id 查清單（不認得 -> unknown_id）──> 找不到檔案 -> not_found
//        |                 ──> QProcess::startDetached 失敗 -> spawn_failed ──> 回 app.launch.result
//        v  不認得的 type 或參數不合法：忽略（協定規定，只記 log）
#include "AgentController.h"

#include <QDebug>
#include <QFileInfo>
#include <QJsonValue>
#include <QProcess>
#include <QStandardPaths>

#include "AgentClient.h"
#include "KeyCombo.h"
#include "LauncherStore.h"

namespace {
// 0–100 的整數；其他一律不接受。
bool percent(const QJsonValue &v, int *out) {
    if (!v.isDouble()) return false;
    const double d = v.toDouble();
    if (d < 0 || d > 100 || d != static_cast<int>(d)) return false;
    *out = static_cast<int>(d);
    return true;
}

// 絕對路徑或相對路徑要真的存在；單純的名稱（calc.exe）要在 PATH 裡找得到。
bool executableExists(const QString &path) {
    if (path.contains(QLatin1Char('/')) || path.contains(QLatin1Char('\\'))) return QFileInfo::exists(path);
    return !QStandardPaths::findExecutable(path).isEmpty();
}
}  // namespace

AgentController::AgentController(AgentClient *client, IControl *control, LauncherStore *launcher, QObject *parent, int pollMs)
    : QObject(parent), m_client(client), m_control(control), m_launcher(launcher) {
    connect(m_client, &AgentClient::stateChanged, this, &AgentController::onState);
    connect(m_client, &AgentClient::messageReceived, this, &AgentController::onMessage);
    m_timer.setInterval(pollMs);
    connect(&m_timer, &QTimer::timeout, this, &AgentController::poll);
    m_timer.start();
}

void AgentController::onState() {
    if (m_client->state() != AgentClient::State::Online) return;
    m_sentOnce = false;   // 新連線：不管有沒有變都要送一次
    sendLevels();
    sendCatalog();
}

void AgentController::sendLevels() {
    const Levels lv = m_control->levels();
    if (m_sentOnce && lv == m_lastSent) return;
    m_lastSent = lv;
    m_sentOnce = true;
    m_client->sendMessage({{QStringLiteral("type"), QStringLiteral("levels")},
                           {QStringLiteral("volume"), lv.volume},
                           {QStringLiteral("brightness"), lv.brightness},
                           {QStringLiteral("muted"), lv.muted},
                           {QStringLiteral("mic"), lv.mic},
                           {QStringLiteral("micMuted"), lv.micMuted}});
}

void AgentController::sendCatalog() {
    m_client->sendMessage({{QStringLiteral("type"), QStringLiteral("launcher.catalog")},
                           {QStringLiteral("apps"), m_launcher->catalog()}});
}

void AgentController::poll() {
    if (m_client->state() != AgentClient::State::Online) return;
    if (m_launcher->reloadIfChanged()) sendCatalog();
    sendLevels();
}

void AgentController::onMessage(const QJsonObject &msg) {
    const QString type = msg.value(QStringLiteral("type")).toString();
    const QJsonValue value = msg.value(QStringLiteral("value"));
    int v = 0;
    if (type == QLatin1String("volume") && percent(value, &v)) {
        m_control->setVolume(v);
    } else if (type == QLatin1String("brightness") && percent(value, &v)) {
        m_control->setBrightness(v);
    } else if (type == QLatin1String("mic") && percent(value, &v)) {
        m_control->setMic(v);
    } else if (type == QLatin1String("micMute") && msg.value(QStringLiteral("muted")).isBool()) {
        m_control->setMicMuted(msg.value(QStringLiteral("muted")).toBool());
    } else if (type == QLatin1String("keys")) {
        QStringList names;
        if (!parseKeyCombo(msg.value(QStringLiteral("keys")).toString(), &names)) {
            qWarning() << "ignored keys with a bad combination";
            return;
        }
        m_control->sendKeys(names);
    } else if (type == QLatin1String("power")) {
        static const struct { const char *name; PowerAction action; } kActions[] = {
            {"shutdown", PowerAction::Shutdown}, {"sleep", PowerAction::Sleep}, {"reboot", PowerAction::Reboot},
            {"logout", PowerAction::Logout},     {"lock", PowerAction::Lock}};
        const QString name = msg.value(QStringLiteral("action")).toString();
        for (const auto &a : kActions) {
            if (name == QLatin1String(a.name)) {
                qInfo().noquote() << "power action from riserbotd:" << name;
                m_control->power(a.action);
                return;
            }
        }
        qWarning() << "ignored power with an unknown action";
        return;
    } else if (type == QLatin1String("app.launch")) {
        launch(msg.value(QStringLiteral("id")).toString());
        return;
    } else {
        qWarning().noquote() << "ignored message from riserbotd:" << type;
        return;
    }
    sendLevels();   // 讓 Pi 立刻看到結果，不用等下一次輪詢
}

void AgentController::launch(const QString &id) {
    QString error;
    const LauncherApp *app = m_launcher->find(id);
    if (!app) error = QStringLiteral("unknown_id");
    else if (!executableExists(app->path)) error = QStringLiteral("not_found");
    else if (!QProcess::startDetached(app->path, app->args)) error = QStringLiteral("spawn_failed");
    QJsonObject result{{QStringLiteral("type"), QStringLiteral("app.launch.result")},
                       {QStringLiteral("id"), id},
                       {QStringLiteral("ok"), error.isEmpty()}};
    if (!error.isEmpty()) result.insert(QStringLiteral("error"), error);
    m_client->sendMessage(result);
}
