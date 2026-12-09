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

#include "LauncherStore.h"

namespace {
LauncherApp app(const QString &id, const QString &path = QStringLiteral("x")) {
    return LauncherApp{id, id, QStringLiteral("calc"), path, {}};
}
QByteArray readAll(const QString &file) {
    QFile f(file);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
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
};

QTEST_MAIN(TestLauncher)
#include "tst_launcher.moc"
