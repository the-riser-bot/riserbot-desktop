// 快速開啟的應用程式清單（plan.md F8）。清單與真實路徑只存在這台電腦的 launcher.json，
// 只有 {id, name, icon} 會發布給 Pi；Pi 只能回傳 id。
//
// 檔案格式（JSON 陣列，最多 24 個）：
//   [{"id":"calc","name":"計算機","icon":"calc","path":"calc.exe","args":[]}]
// id 為 ^[a-z0-9][a-z0-9_-]{0,31}$；name 1–24 字元；icon 為 device/frontend/icons/ 的檔名（不含 .svg）；
// path 是可執行檔（絕對路徑，或在 PATH 裡的名稱）；args 可省略。不合法的項目會略過並記 log。
#ifndef RISERBOT_AGENT_LAUNCHERSTORE_H_
#define RISERBOT_AGENT_LAUNCHERSTORE_H_

#include <QDateTime>
#include <QJsonArray>
#include <QList>
#include <QString>
#include <QStringList>

struct LauncherApp {
    QString id, name, icon, path;
    QStringList args;
};

class LauncherStore {
public:
    explicit LauncherStore(const QString &file) : m_file(file) {}

    // 檔案不存在時寫一份範例（計算機、記事本），讓使用者有東西可以改。
    void writeSampleIfMissing() const;
    // 重新讀檔。清單內容有變回傳 true。
    bool reload();
    // 檔案的修改時間或大小和上次讀取時不同就重新讀。清單內容有變回傳 true。
    bool reloadIfChanged();

    const QList<LauncherApp> &apps() const { return m_apps; }
    const LauncherApp *find(const QString &id) const;
    // 給 Pi 的 apps 陣列：只有 id、name、icon。
    QJsonArray catalog() const;
    QString file() const { return m_file; }

private:
    QString m_file;
    QList<LauncherApp> m_apps;
    QDateTime m_mtime;
    qint64 m_size = -1;
};

#endif  // RISERBOT_AGENT_LAUNCHERSTORE_H_
