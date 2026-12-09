// LauncherStore 與 LauncherModel 的測試（只用 QtCore，Linux 與 Windows 都能跑）。
//
//   暫存資料夾裡的 launcher.json -> LauncherStore（驗證、存檔、重讀）
//                                -> LauncherModel（新增、編輯、刪除、移動、測試、範本）
//   IAppLauncher 用假的，記錄 open() 呼叫並由測試決定 exists() 的結果
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include "IAppLauncher.h"
#include "LauncherModel.h"
#include "LauncherStore.h"

namespace {
LauncherApp app(const QString &id, const QString &path = QStringLiteral("x")) {
    return LauncherApp{id, id, QStringLiteral("calc"), path, {}};
}
QByteArray readAll(const QString &file) {
    QFile f(file);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

class FakeAppLauncher : public IAppLauncher {
public:
    QStringList existing;
    bool failOpen = false;
    bool open(const QString &, const QStringList &) override { return !failOpen; }
    bool exists(const QString &path) override { return existing.contains(path); }
};
}  // namespace

class TestLauncher : public QObject {
    Q_OBJECT

private slots:
    void isUriRules() {
        QVERIFY(LauncherStore::isUri("steam://open/main"));
        QVERIFY(LauncherStore::isUri("discord://x"));
        QVERIFY(!LauncherStore::isUri("C:\\Games\\a.exe"));
        QVERIFY(!LauncherStore::isUri("calc.exe"));
        QVERIFY(!LauncherStore::isUri("://x"));
        QVERIFY(!LauncherStore::isUri("a://x"));
    }

    void setAppsSavesAndReloads() {
        QTemporaryDir dir;
        const QString file = dir.filePath("sub/launcher.json");
        LauncherStore store(file);
        LauncherApp a = app("one");
        a.args = {"-a", "b c"};
        QVERIFY(store.setApps({a, app("two")}));
        QVERIFY(!QFile::exists(file + ".tmp"));
        LauncherStore other(file);
        other.reload();
        QCOMPARE(other.apps().size(), 2);
        QCOMPARE(other.apps().at(0).args, (QStringList{"-a", "b c"}));
    }

    void setAppsRejectsBadInput() {
        QTemporaryDir dir;
        const QString file = dir.filePath("launcher.json");
        LauncherStore store(file);
        QVERIFY(store.setApps({app("one")}));
        const QByteArray before = readAll(file);
        QVERIFY(!store.setApps({app("one"), app("one")}));            // 重複 id
        QVERIFY(!store.setApps({app("Bad Id")}));                      // 非法 id
        QVERIFY(!store.setApps({app("one", "")}));                     // 空 path
        QVERIFY(!store.setApps({app("one", "a://x")}));                // 非法 scheme
        QList<LauncherApp> many;
        for (int i = 0; i < LauncherStore::kMaxApps + 1; ++i) many << app(QStringLiteral("a%1").arg(i));
        QVERIFY(!store.setApps(many));                                 // 超過上限
        QCOMPARE(readAll(file), before);
        QCOMPARE(store.apps().size(), 1);
    }

    void uriPathSurvivesReload() {
        QTemporaryDir dir;
        const QString file = dir.filePath("launcher.json");
        LauncherStore store(file);
        QVERIFY(store.setApps({app("steam", "steam://open/main")}));
        LauncherStore other(file);
        other.reload();
        QCOMPARE(other.apps().size(), 1);
        QCOMPARE(other.apps().at(0).path, QStringLiteral("steam://open/main"));
    }

    void ownWriteIsNotAnExternalChange() {
        QTemporaryDir dir;
        LauncherStore store(dir.filePath("launcher.json"));
        QVERIFY(store.setApps({app("one")}));
        QVERIFY(!store.reloadIfChanged());
    }
    void addGeneratesUniqueIds() {
        QTemporaryDir dir;
        LauncherStore store(dir.filePath("launcher.json"));
        FakeAppLauncher fake;
        LauncherModel model(&store, &fake);
        const QString a = model.add(QStringLiteral("計算機"), "calc", "calc.exe", {});
        const QString b = model.add(QStringLiteral("計算機"), "calc", "calc.exe", {});
        const QString c = model.add("Steam!!", "gamepad", "steam://open/main", {});
        QVERIFY(!a.isEmpty() && !b.isEmpty() && a != b);
        QVERIFY(LauncherStore::validApp(LauncherApp{a, "x", "calc", "x", {}}));
        QVERIFY(LauncherStore::validApp(LauncherApp{b, "x", "calc", "x", {}}));
        QCOMPARE(c, QStringLiteral("steam"));
        QCOMPARE(model.rowCount(), 3);
    }

    void addEmitsChangedAndPersists() {
        QTemporaryDir dir;
        const QString file = dir.filePath("launcher.json");
        LauncherStore store(file);
        FakeAppLauncher fake;
        LauncherModel model(&store, &fake);
        QSignalSpy changed(&model, &LauncherModel::changed);
        QVERIFY(!model.add("One", "calc", "one.exe", {"-a"}).isEmpty());
        QCOMPARE(changed.size(), 1);
        LauncherStore other(file);
        other.reload();
        QCOMPARE(other.apps().size(), 1);
        QCOMPARE(other.apps().at(0).args, QStringList{"-a"});
    }

    void limitReached() {
        QTemporaryDir dir;
        const QString file = dir.filePath("launcher.json");
        LauncherStore store(file);
        FakeAppLauncher fake;
        LauncherModel model(&store, &fake);
        for (int i = 0; i < LauncherStore::kMaxApps; ++i)
            QVERIFY(!model.add(QStringLiteral("App %1").arg(i), "calc", "x.exe", {}).isEmpty());
        const QByteArray before = readAll(file);
        QSignalSpy changed(&model, &LauncherModel::changed);
        QVERIFY(model.add("Extra", "calc", "x.exe", {}).isEmpty());
        QCOMPARE(model.lastError(), QStringLiteral("limit"));
        QCOMPARE(readAll(file), before);
        QCOMPARE(changed.size(), 0);
        QCOMPARE(model.rowCount(), LauncherStore::kMaxApps);
    }

    void invalidInputIsRejected() {
        QTemporaryDir dir;
        LauncherStore store(dir.filePath("launcher.json"));
        FakeAppLauncher fake;
        LauncherModel model(&store, &fake);
        QVERIFY(model.add("", "calc", "x.exe", {}).isEmpty());
        QCOMPARE(model.lastError(), QStringLiteral("invalid"));
        QVERIFY(model.add("Name", "Bad Icon", "x.exe", {}).isEmpty());
        QVERIFY(model.add("Name", "calc", "", {}).isEmpty());
    }

    void moveBoundaries() {
        QTemporaryDir dir;
        const QString file = dir.filePath("launcher.json");
        LauncherStore store(file);
        FakeAppLauncher fake;
        LauncherModel model(&store, &fake);
        const QString a = model.add("A", "calc", "a.exe", {});
        const QString b = model.add("B", "calc", "b.exe", {});
        const QString c = model.add("C", "calc", "c.exe", {});
        const QByteArray before = readAll(file);
        QSignalSpy changed(&model, &LauncherModel::changed);
        QVERIFY(!model.move(a, -1));
        QVERIFY(!model.move(c, +1));
        QCOMPARE(readAll(file), before);
        QCOMPARE(changed.size(), 0);
        QVERIFY(model.move(b, -1));
        QCOMPARE(changed.size(), 1);
        QCOMPARE(model.data(model.index(0), LauncherModel::IdRole).toString(), b);
        LauncherStore other(file);
        other.reload();
        QCOMPARE(other.apps().at(0).id, b);
        QCOMPARE(other.apps().at(1).id, a);
    }

    void updateAndRemove() {
        QTemporaryDir dir;
        LauncherStore store(dir.filePath("launcher.json"));
        FakeAppLauncher fake;
        LauncherModel model(&store, &fake);
        const QString a = model.add("A", "calc", "a.exe", {});
        model.add("B", "calc", "b.exe", {});
        QVERIFY(model.update(a, "Renamed", "note", "steam://open/main", {}));
        QCOMPARE(model.data(model.index(0), LauncherModel::NameRole).toString(), QStringLiteral("Renamed"));
        QCOMPARE(model.data(model.index(0), LauncherModel::PathRole).toString(), QStringLiteral("steam://open/main"));
        QCOMPARE(model.data(model.index(0), LauncherModel::IdRole).toString(), a);   // id 不變
        QVERIFY(model.remove(a));
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(!model.remove("nope"));
        QCOMPARE(model.lastError(), QStringLiteral("not_found"));
        QVERIFY(!model.update("nope", "x", "calc", "x", {}));
        QCOMPARE(model.lastError(), QStringLiteral("not_found"));
    }

    void saveFailureKeepsMemory() {
        QTemporaryDir dir;
        // 檔案所在的「資料夾」其實是一個檔案，存檔必定失敗
        QFile blocker(dir.filePath("blocker"));
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        blocker.close();
        LauncherStore store(dir.filePath("blocker/launcher.json"));
        FakeAppLauncher fake;
        LauncherModel model(&store, &fake);
        QSignalSpy changed(&model, &LauncherModel::changed);
        QVERIFY(model.add("A", "calc", "a.exe", {}).isEmpty());
        QCOMPARE(model.lastError(), QStringLiteral("save_failed"));
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(changed.size(), 0);
    }

    void testResults() {
        QTemporaryDir dir;
        LauncherStore store(dir.filePath("launcher.json"));
        FakeAppLauncher fake;
        fake.existing = {"here.exe"};
        LauncherModel model(&store, &fake);
        const QString here = model.add("Here", "calc", "here.exe", {});
        const QString gone = model.add("Gone", "calc", "gone.exe", {});
        QSignalSpy spy(&model, &LauncherModel::testResult);
        model.test("nope");
        QCOMPARE(spy.takeLast().at(2).toString(), QStringLiteral("unknown_id"));
        model.test(gone);
        QCOMPARE(spy.takeLast().at(2).toString(), QStringLiteral("not_found"));
        model.test(here);
        QVERIFY(spy.last().at(1).toBool());
        fake.failOpen = true;
        model.test(here);
        QCOMPARE(spy.takeLast().at(2).toString(), QStringLiteral("spawn_failed"));
    }

    void templatesFilterInstalledAndAdded() {
        QTemporaryDir dir;
        LauncherStore store(dir.filePath("launcher.json"));
        FakeAppLauncher fake;
        fake.existing = {"calc.exe", "steam://open/main"};
        LauncherModel model(&store, &fake);
        QCOMPARE(model.templates().size(), 2);
        model.add("計算機", "calc", "calc.exe", {});
        const QVariantList left = model.templates();
        QCOMPARE(left.size(), 1);
        QCOMPARE(left.at(0).toMap().value("path").toString(), QStringLiteral("steam://open/main"));
        QVERIFY(!left.at(0).toMap().value("name").toString().isEmpty());
        QVERIFY(!left.at(0).toMap().value("icon").toString().isEmpty());
    }

    void reloadFromStorePicksUpExternalEdit() {
        QTemporaryDir dir;
        const QString file = dir.filePath("launcher.json");
        LauncherStore store(file);
        FakeAppLauncher fake;
        LauncherModel model(&store, &fake);
        model.add("A", "calc", "a.exe", {});
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(R"json([{"id":"x","name":"X","icon":"calc","path":"x"},{"id":"y","name":"Y","icon":"calc","path":"y"}])json");
        f.close();
        QVERIFY(store.reloadIfChanged());
        model.reloadFromStore();
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.count(), 2);
    }
};

QTEST_MAIN(TestLauncher)
#include "tst_launcher.moc"
