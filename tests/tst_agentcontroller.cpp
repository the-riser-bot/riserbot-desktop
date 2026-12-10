// AgentController、KeyCombo、LauncherStore 的測試（不用任何平台 API，Linux 與 Windows 都能跑）。
//
//   假的 riserbotd（FakeAgentServer）推指令 -> AgentController -> 假的 IControl 記錄呼叫
//   涵蓋：連線後送 levels 與 launcher.catalog、levels 變動才重送、各指令的參數檢查、
//         組合鍵解析、app.launch 的三種錯誤與成功、launcher.json 的驗證與重新讀取
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include "AgentClient.h"
#include "AgentController.h"
#include "FakeAgentServer.h"
#include "IAppLauncher.h"
#include "KeyCombo.h"
#include "LauncherStore.h"

namespace {
const QString kToken = QStringLiteral("dev-token-1234");
const AgentTiming kFast{300, 100, 1000, 10};

class FakeControl : public IControl {
public:
    Levels current;
    QStringList calls;
    Levels levels() override { return current; }
    void setVolume(int p) override { current.volume = p; if (p > 0) current.muted = false; calls << QStringLiteral("volume %1").arg(p); }
    void setBrightness(int p) override { current.brightness = p; calls << QStringLiteral("brightness %1").arg(p); }
    void setMic(int p) override { current.mic = p; if (p > 0) current.micMuted = false; calls << QStringLiteral("mic %1").arg(p); }
    void setMicMuted(bool m) override { current.micMuted = m; calls << QStringLiteral("micMute %1").arg(m); }
    void sendKeys(const QStringList &n) override { calls << QStringLiteral("keys ") + n.join('+'); }
    void power(PowerAction a) override { calls << QStringLiteral("power %1").arg(static_cast<int>(a)); }
};

class FakeAppLauncher : public IAppLauncher {
public:
    QStringList existing;
    QList<QPair<QString, QStringList>> opened;
    bool failOpen = false;
    bool open(const QString &path, const QStringList &args) override {
        if (failOpen) return false;
        opened.append({path, args});
        return true;
    }
    bool exists(const QString &path) override { return existing.contains(path); }
};

QUrl urlFor(quint16 port) { return QUrl(QStringLiteral("ws://127.0.0.1:%1/ws/agent").arg(port)); }

QJsonObject find(const FakeAgentServer &s, const QString &type, int from = 0) {
    for (int i = from; i < s.received().size(); ++i)
        if (s.received().at(i).value("type").toString() == type) return s.received().at(i);
    return {};
}
}  // namespace

class TestAgentController : public QObject {
    Q_OBJECT

private slots:
    void keyComboRules() {
        QStringList out;
        QVERIFY(parseKeyCombo("volumemute", &out) && out == QStringList{"volumemute"});
        QVERIFY(parseKeyCombo("win+shift+s", &out) && out == (QStringList{"win", "shift", "s"}));
        QVERIFY(parseKeyCombo("ctrl+alt+f12", &out));
        QVERIFY(parseKeyCombo("f24", &out));
        QVERIFY(!parseKeyCombo("", &out));
        QVERIFY(!parseKeyCombo("f25", &out));
        QVERIFY(!parseKeyCombo("f01", &out));
        QVERIFY(!parseKeyCombo("ctrl+ctrl+a", &out));      // 修飾鍵重複
        QVERIFY(!parseKeyCombo("a+ctrl", &out));            // 修飾鍵必須在前
        QVERIFY(!parseKeyCombo("ctrl+alt+shift+win+a", &out));   // 超過 4 個
        QVERIFY(!parseKeyCombo("ctrl+Delete", &out));       // 要小寫
        QVERIFY(!parseKeyCombo("poweroff", &out));
    }

    void launcherStoreValidatesAndReloads() {
        QTemporaryDir dir;
        const QString file = dir.filePath("sub/launcher.json");
        LauncherStore store(file);
        store.writeSampleIfMissing();
        QVERIFY(store.reload());
        QCOMPARE(store.apps().size(), 2);
        QCOMPARE(store.catalog().at(0).toObject().keys().size(), 3);   // 沒有 path
        QVERIFY(store.catalog().at(0).toObject().value("path").isUndefined());
        QVERIFY(store.find("calc"));
        QVERIFY(!store.find("nope"));

        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(R"json([{"id":"ok","name":"Ok","icon":"calc","path":"x","args":["-a"]},
                    {"id":"Bad Id","name":"x","icon":"calc","path":"x"},
                    {"id":"ok","name":"dup","icon":"calc","path":"x"},
                    {"id":"noname","name":"","icon":"calc","path":"x"},
                    {"id":"nopath","name":"x","icon":"calc"},
                    {"id":"long","name":"abcdefghijklmnopqrstuvwxy","icon":"calc","path":"x"}])json");
        f.close();
        QVERIFY(store.reloadIfChanged());
        QCOMPARE(store.apps().size(), 1);
        QCOMPARE(store.apps().at(0).args, QStringList{"-a"});
        QVERIFY(!store.reloadIfChanged());   // 沒有再改
        QFile::remove(file);
        QVERIFY(store.reloadIfChanged() && store.apps().isEmpty());
        QFile bad(file);
        QVERIFY(bad.open(QIODevice::WriteOnly));
        bad.write("{not json");
        bad.close();
        QVERIFY(!store.reloadIfChanged());   // 空清單 -> 空清單，內容沒變
    }

    void reportsAndExecutes() {
        QTemporaryDir dir;
        const QString file = dir.filePath("launcher.json");
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        const QString okPath = "ok-program";
        const QJsonArray apps{
            QJsonObject{{"id", "ok"}, {"name", "Ok"}, {"icon", "calc"}, {"path", okPath}},
            QJsonObject{{"id", "gone"}, {"name", "Gone"}, {"icon", "calc"}, {"path", "/no/such/program"}}};
        f.write(QJsonDocument(apps).toJson());
        f.close();
        LauncherStore store(file);
        store.reload();

        FakeAgentServer server(kToken);
        QVERIFY(server.listen());
        FakeControl control;
        FakeAppLauncher launcher;
        launcher.existing = {okPath};
        control.current = {40, 70, false, 20, true};
        AgentClient client(nullptr, kFast);
        AgentController controller(&client, &control, &store, &launcher, nullptr, 50);
        client.open(urlFor(server.port()), kToken);
        QTRY_VERIFY(!find(server, "levels").isEmpty());
        const QJsonObject lv = find(server, "levels");
        QCOMPARE(lv.value("volume").toInt(), 40);
        QCOMPARE(lv.value("brightness").toInt(), 70);
        QCOMPARE(lv.value("mic").toInt(), 20);
        QVERIFY(lv.value("micMuted").toBool() && !lv.value("muted").toBool());
        QTRY_VERIFY(!find(server, "launcher.catalog").isEmpty());
        QCOMPARE(find(server, "launcher.catalog").value("apps").toArray().size(), 2);

        // levels 沒變就不重送
        const int n = server.received().size();
        QTest::qWait(200);
        QCOMPARE(server.received().size(), n);

        // 指令：執行後立刻回報新的 levels
        server.sendToClient({{"type", "volume"}, {"value", 55}});
        QTRY_COMPARE(control.calls, QStringList{"volume 55"});
        QTRY_VERIFY(find(server, "levels", n).value("volume").toInt() == 55);
        server.sendToClient({{"type", "brightness"}, {"value", 30}});
        server.sendToClient({{"type", "mic"}, {"value", 0}});
        server.sendToClient({{"type", "micMute"}, {"muted", false}});
        server.sendToClient({{"type", "keys"}, {"keys", "win+shift+s"}});
        server.sendToClient({{"type", "power"}, {"action", "lock"}});
        server.sendToClient({{"type", "power"}, {"action", "shutdown"}});
        QTRY_COMPARE(control.calls.size(), 7);
        QCOMPARE(control.calls.mid(1), (QStringList{"brightness 30", "mic 0", "micMute 0", "keys win+shift+s",
                                                    "power 4", "power 0"}));

        // 不合法或不認得的指令一律忽略
        control.calls.clear();
        server.sendToClient({{"type", "volume"}, {"value", 101}});
        server.sendToClient({{"type", "volume"}, {"value", 5.5}});
        server.sendToClient({{"type", "volume"}, {"value", "5"}});
        server.sendToClient({{"type", "brightness"}});
        server.sendToClient({{"type", "micMute"}, {"muted", 1}});
        server.sendToClient({{"type", "keys"}, {"keys", "ctrl+poweroff"}});
        server.sendToClient({{"type", "power"}, {"action", "format"}});
        server.sendToClient({{"type", "mystery"}});
        server.sendToClient({{"type", "volume"}, {"value", 9}});   // 最後這個合法，用來確認前面的都處理完了
        QTRY_COMPARE(control.calls, QStringList{"volume 9"});

        // app.launch
        const int m = server.received().size();
        server.sendToClient({{"type", "app.launch"}, {"id", "nope"}});
        QTRY_VERIFY(!find(server, "app.launch.result", m).isEmpty());
        QCOMPARE(find(server, "app.launch.result", m).value("error").toString(), QStringLiteral("unknown_id"));
        server.sendToClient({{"type", "app.launch"}, {"id", "gone"}});
        QTRY_COMPARE(find(server, "app.launch.result", m + 1).value("error").toString(), QStringLiteral("not_found"));
        server.sendToClient({{"type", "app.launch"}, {"id", "ok"}});
        QTRY_VERIFY(server.received().last().value("type").toString() == "app.launch.result" &&
                    server.received().last().value("id").toString() == "ok");
        QVERIFY(server.received().last().value("ok").toBool());
        QVERIFY(!server.received().last().contains("error"));
        QCOMPARE(launcher.opened.size(), 1);
        QCOMPARE(launcher.opened.at(0).first, okPath);
    }

    void launchesUriAndLnk() {
        QTemporaryDir dir;
        LauncherStore store(dir.filePath("launcher.json"));
        QVERIFY(store.setApps({LauncherApp{"steam", "Steam", "calc", "steam://open/main", {}},
                               LauncherApp{"lnk", "Lnk", "calc", "C:\\x\\a.lnk", {}},
                               LauncherApp{"nohandler", "No", "calc", "nope://x", {}},
                               LauncherApp{"bad", "Bad", "calc", "bad-program", {"-a"}}}));
        FakeAgentServer server(kToken);
        QVERIFY(server.listen());
        FakeControl control;
        FakeAppLauncher launcher;
        launcher.existing = {"steam://open/main", "C:\\x\\a.lnk", "bad-program"};
        AgentClient client(nullptr, kFast);
        AgentController controller(&client, &control, &store, &launcher, nullptr, 50);
        client.open(urlFor(server.port()), kToken);
        QTRY_VERIFY(!find(server, "launcher.catalog").isEmpty());

        server.sendToClient({{"type", "app.launch"}, {"id", "steam"}});
        server.sendToClient({{"type", "app.launch"}, {"id", "lnk"}});
        QTRY_COMPARE(launcher.opened.size(), 2);
        QCOMPARE(launcher.opened.at(0).first, QStringLiteral("steam://open/main"));
        QCOMPARE(launcher.opened.at(1).first, QStringLiteral("C:\\x\\a.lnk"));
        QTRY_VERIFY(server.received().last().value("id").toString() == "lnk");

        int from = server.received().size();
        server.sendToClient({{"type", "app.launch"}, {"id", "nohandler"}});   // scheme 沒有處理程式
        QTRY_VERIFY(!find(server, "app.launch.result", from).isEmpty());
        QCOMPARE(find(server, "app.launch.result", from).value("error").toString(), QStringLiteral("not_found"));
        QCOMPARE(launcher.opened.size(), 2);

        launcher.failOpen = true;
        from = server.received().size();
        server.sendToClient({{"type", "app.launch"}, {"id", "bad"}});
        QTRY_VERIFY(!find(server, "app.launch.result", from).isEmpty());
        QCOMPARE(find(server, "app.launch.result", from).value("error").toString(), QStringLiteral("spawn_failed"));
    }

    void republishSendsCatalogAgain() {
        QTemporaryDir dir;
        LauncherStore store(dir.filePath("launcher.json"));
        QVERIFY(store.setApps({LauncherApp{"a", "A", "calc", "x", {}}}));
        FakeAgentServer server(kToken);
        QVERIFY(server.listen());
        FakeControl control;
        FakeAppLauncher launcher;
        AgentClient client(nullptr, kFast);
        AgentController controller(&client, &control, &store, &launcher, nullptr, 50);
        client.open(urlFor(server.port()), kToken);
        QTRY_VERIFY(!find(server, "launcher.catalog").isEmpty());
        const int n = server.received().size();
        controller.republishCatalog();
        QTRY_VERIFY(!find(server, "launcher.catalog", n).isEmpty());
    }

    void catalogResentWhenFileChanges() {
        QTemporaryDir dir;
        const QString file = dir.filePath("launcher.json");
        LauncherStore store(file);
        store.writeSampleIfMissing();
        store.reload();
        FakeAgentServer server(kToken);
        QVERIFY(server.listen());
        FakeControl control;
        FakeAppLauncher launcher;
        AgentClient client(nullptr, kFast);
        AgentController controller(&client, &control, &store, &launcher, nullptr, 50);
        QSignalSpy reloaded(&controller, &AgentController::catalogReloaded);
        client.open(urlFor(server.port()), kToken);
        QTRY_VERIFY(!find(server, "launcher.catalog").isEmpty());
        const int n = server.received().size();
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(R"json([{"id":"only","name":"Only","icon":"calc","path":"x"}])json");
        f.close();
        QTRY_VERIFY(!find(server, "launcher.catalog", n).isEmpty());
        QCOMPARE(find(server, "launcher.catalog", n).value("apps").toArray().size(), 1);
        QCOMPARE(reloaded.size(), 1);
    }
};

QTEST_MAIN(TestAgentController)
#include "tst_agentcontroller.moc"
