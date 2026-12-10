// 快速開啟的應用程式清單（plan.md F8）。清單與真實路徑只存在這台電腦的 launcher.json，
// 只有 {id, name, icon} 會發布給 Pi；Pi 只能回傳 id。
//
// 檔案格式（JSON 陣列，最多 24 個）：
//   [{"id":"calc","name":"計算機","icon":"calc","path":"calc.exe","args":[]}]
// id 為 ^[a-z0-9][a-z0-9_-]{0,31}$；name 1–24 字元；icon 為 external/ui-common/scripts/icons.json 裡的圖示名稱；
// path 是可執行檔（絕對路徑，或在 PATH 裡的名稱）、.lnk 捷徑，或 URI（steam://open/main）；args 只對可執行檔有效，可省略。
// 不合法的項目會略過並記 log。設定頁透過 setApps() 寫回同一個檔案。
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

    static constexpr int kMaxApps = 24;

    // path 是 scheme://… 的 URI（scheme 2–32 字元，小寫英數與 +.-）；C:\ 之類的單字母不算。
    static bool isUri(const QString &path);
    // 單一項目是否合法（id、name、icon、path）。
    static bool validApp(const LauncherApp &a);

    // 檔案不存在時寫一份範例（計算機、記事本），讓使用者有東西可以改。
    void writeSampleIfMissing() const;
    // 重新讀檔。清單內容有變回傳 true。
    bool reload();
    // 檔案的修改時間或大小和上次讀取時不同就重新讀。清單內容有變回傳 true。
    bool reloadIfChanged();

    const QList<LauncherApp> &apps() const { return m_apps; }
    const LauncherApp *find(const QString &id) const;
    // 整份清單換掉並存檔：任一項不合法、id 重複或超過上限就回 false，記憶體與檔案都不變。
    bool setApps(const QList<LauncherApp> &apps);
    // 給 Pi 的 apps 陣列：只有 id、name、icon。
    QJsonArray catalog() const;
    QString file() const { return m_file; }

private:
    // 用 QSaveFile 原子寫入；成功後記下修改時間，自己的寫入不會被 reloadIfChanged() 當成外部修改。
    bool save() const;

    QString m_file;
    QList<LauncherApp> m_apps;
    mutable QDateTime m_mtime;
    mutable qint64 m_size = -1;
};

#endif  // RISERBOT_AGENT_LAUNCHERSTORE_H_
