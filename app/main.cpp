// riserbot-desktop 的進入點：讀命令列（--lang、--host、--port、--token、--screenshot），驗證後把 AgentClient、
// WinSystemInfo 接到 ViewModel，載入 QML 介面。CLI 覆寫只作用於本次執行，不寫入 QSettings。
// 同一使用者只允許一個視窗（截圖模式除外）；有系統匣時關閉視窗只是隱藏，程式繼續回報。
//
//   建立 QApplication、設定名稱與版本、圖示、Material 樣式、字型 -> 解析參數（非法就結束，回 2）
//        |
//        v
//   非截圖：SingleInstance；已有第一個實例 -> notifyPrimary()，回 0（不顯示視窗）
//        |
//        v
//   建立 AgentClient、WinSystemInfo、WinControl、LauncherStore、WinAppLauncher、LauncherModel（設定頁）、AgentController（控制指令）、QML 引擎
//   ViewModel: attach、setTarget、autoConnect；StatusViewModel.sampled -> sendStatus
//        |
//        v
//   loadFromModule(RiserBotDesktop, Main)
//        |
//        |-- 第一個實例收到 showRequested -> TrayIcon::reveal(主視窗)
//        |-- 系統匣可用且非截圖：setQuitOnLastWindowClosed(false)，建立 TrayIcon
//        |-- --screenshot: 3 秒後截圖存檔，回 0（成功）或 1（失敗）
//        v
//   app.exec()
#include <QApplication>
#include <QCommandLineParser>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSystemTrayIcon>
#include <QTimer>
#include <memory>

#include <QDir>
#include <QStandardPaths>

#include "AgentClient.h"
#include "AgentController.h"
#include "LauncherModel.h"
#include "LauncherQml.h"
#include "LauncherStore.h"
#include "ConnectionViewModel.h"
#include "Fonts.h"
#include "LocaleManager.h"
#include "SingleInstance.h"
#include "StatusViewModel.h"
#include "TrafficLog.h"
#include "TrayIcon.h"
#include "WinAppLauncher.h"
#include "WinControl.h"
#include "WinSystemInfo.h"

namespace {
const int kScreenshotDelayMs = 3000;
}  // namespace

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("riserbot-desktop"));
    app.setOrganizationName(QStringLiteral("RiserBot"));
    app.setApplicationVersion(QStringLiteral(RISERBOT_VERSION));
    app.setWindowIcon(TrayIcon::appIcon());
    QQuickStyle::setStyle(QStringLiteral("Material"));
    loadAppFonts(app);

    const QCommandLineOption langOpt(QStringLiteral("lang"), QStringLiteral("介面語言：zh_TW 或 en（只作用於本次）。"),
                                     QStringLiteral("locale"));
    const QCommandLineOption hostOpt(QStringLiteral("host"), QStringLiteral("Pi 主機（只作用於本次）。"),
                                     QStringLiteral("host"));
    const QCommandLineOption portOpt(QStringLiteral("port"), QStringLiteral("Pi 埠號（只作用於本次）。"),
                                     QStringLiteral("port"));
    const QCommandLineOption tokenOpt(QStringLiteral("token"), QStringLiteral("連線 token（只作用於本次）。"),
                                      QStringLiteral("token"));
    const QCommandLineOption screenshotOpt(QStringLiteral("screenshot"),
                                           QStringLiteral("3 秒後存成 PNG 並結束。"), QStringLiteral("file"));
    const QCommandLineOption pageOpt(QStringLiteral("page"),
                                     QStringLiteral("起始分頁：0 連線、1 這台電腦、2 一般、3 快速啟動、4 除錯（只作用於本次）。"),
                                     QStringLiteral("n"));
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOptions({langOpt, hostOpt, portOpt, tokenOpt, screenshotOpt, pageOpt});
    parser.process(app);

    const bool langSet = parser.isSet(langOpt);
    const QString lang = parser.value(langOpt);
    if (langSet && lang != QLatin1String("zh_TW") && lang != QLatin1String("en")) {
        qCritical().noquote() << "bad --lang" << lang << "(use zh_TW or en)";
        return 2;
    }
    const bool pageSet = parser.isSet(pageOpt);
    const QString pageValue = parser.value(pageOpt);
    const int startPage = pageSet ? pageValue.toInt() : 0;
    if (pageSet && !QStringList{"0", "1", "2", "3", "4"}.contains(pageValue)) {
        qCritical().noquote() << "bad --page" << pageValue << "(use 0 to 4)";
        return 2;
    }
    const bool portSet = parser.isSet(portOpt);
    bool portOk = true;
    const int port = portSet ? parser.value(portOpt).toInt(&portOk) : 0;
    if (portSet && (!portOk || port < 1 || port > 65535)) {
        qCritical().noquote() << "bad --port" << parser.value(portOpt);
        return 2;
    }
    const bool hostSet = parser.isSet(hostOpt);
    const QString host = hostSet ? parser.value(hostOpt).trimmed() : QString();
    if (hostSet && !ConnectionViewModel::isValidHost(host)) {
        qCritical().noquote() << "bad --host (empty)";
        return 2;
    }
    const bool tokenSet = parser.isSet(tokenOpt);
    const QString token = tokenSet ? parser.value(tokenOpt) : QString();
    if (tokenSet && !ConnectionViewModel::isValidToken(token)) {
        qCritical().noquote() << "bad --token (use 8-63 printable ASCII characters, no spaces)";
        return 2;
    }
    const bool screenshot = parser.isSet(screenshotOpt);
    const bool connOverride = hostSet || portSet || tokenSet;

    // 第二個實例只通知第一個實例顯示視窗，自己不顯示視窗；截圖模式不檢查。
    SingleInstance single;
    if (!screenshot && !single.becomePrimary()) {
        single.notifyPrimary();
        return 0;
    }
    // 有系統匣時關閉視窗只是隱藏；截圖與沒有系統匣時維持「關窗即結束」。
    const bool useTray = !screenshot && QSystemTrayIcon::isSystemTrayAvailable();
    if (useTray)
        app.setQuitOnLastWindowClosed(false);

    // 物件的順序決定銷毀順序（後宣告者先銷毀）：系統匣圖示宣告在最後，所以比引擎、app 先銷毀；
    // 它持有主視窗的指標，必須在引擎還在時結束。採樣器與客戶端在引擎之前。
    AgentClient client;
    WinSystemInfo sysInfo;
    client.setPcInfo(sysInfo.info());
    WinControl control;
    // 應用程式清單：%APPDATA%/RiserBot/riserbot-desktop/launcher.json（第一次執行會寫一份範例）
    LauncherStore launcher(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/launcher.json"));
    if (!screenshot) launcher.writeSampleIfMissing();
    launcher.reload();
    WinAppLauncher appLauncher;
    LauncherModel launcherModel(&launcher, &appLauncher);   // 設定頁（QML 的 Launcher）
    AgentController controller(&client, &control, &launcher, &appLauncher);   // 控制指令與 levels、launcher.catalog
    QObject::connect(&launcherModel, &LauncherModel::changed, &controller, &AgentController::republishCatalog);
    QObject::connect(&controller, &AgentController::catalogReloaded, &launcherModel, &LauncherModel::reloadFromStore);
    LauncherQml::s_instance = &launcherModel;
    QQmlApplicationEngine engine;
    std::unique_ptr<TrayIcon> tray;

    LocaleManager *locale = LocaleManager::instance();
    locale->attach(&engine);
    locale->setTransient(langSet || screenshot);
    if (langSet)
        locale->setLocale(lang);

    // 要在 autoConnect() 之前綁定，第一則 hello 才記得到。
    TrafficLog::instance()->attach(&client);

    ConnectionViewModel *conn = ConnectionViewModel::instance();
    conn->attach(&client);
    conn->setTransient(connOverride || screenshot);
    conn->setTarget(hostSet ? host : conn->host(), portSet ? port : conn->port(),
                    tokenSet ? token : conn->token());
    conn->autoConnect();

    StatusViewModel *status = StatusViewModel::instance();
    QObject::connect(status, &StatusViewModel::sampled, &client, &AgentClient::sendStatus);
    status->attach(&sysInfo);

    engine.setInitialProperties({{QStringLiteral("startPage"), startPage}});
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
    engine.loadFromModule(QStringLiteral("RiserBotDesktop"), QStringLiteral("Main"));

    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
    if (win && !screenshot)
        QObject::connect(&single, &SingleInstance::showRequested, win, [win] { TrayIcon::reveal(win); });
    if (useTray && win)
        tray = std::make_unique<TrayIcon>(win, &app);

    if (screenshot) {
        const QString path = parser.value(screenshotOpt);
        QTimer::singleShot(kScreenshotDelayMs, &app, [&engine, path] {
            auto *shot = qobject_cast<QQuickWindow *>(engine.rootObjects().value(0));
            const bool ok = shot && shot->grabWindow().save(path);
            qInfo().noquote() << (ok ? "screenshot saved:" : "screenshot FAILED:") << path;
            QCoreApplication::exit(ok ? 0 : 1);
        });
    }
    return app.exec();
}
