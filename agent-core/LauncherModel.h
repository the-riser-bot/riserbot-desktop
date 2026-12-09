// 快速啟動清單的模型（plan.md F8 設定頁）：包住 LauncherStore，提供 QML 用的清單與編輯操作。
// 只依賴 QtCore，所以能在沒有 Qt Quick 的環境測試；QML 端以 qmlRegisterSingletonInstance 註冊成 Launcher。
//
//   QML 呼叫 add/update/remove/move ──> 產生新清單 ──> LauncherStore::setApps（驗證＋存檔）
//        成功 -> 重設模型、發 changed()（main.cpp 接到 AgentController::republishCatalog）
//        失敗 -> 記憶體與檔案都不變，lastError 設為 limit / invalid / save_failed / not_found
//   test(id) ──> IAppLauncher::exists/open ──> testResult(id, ok, error)
#ifndef RISERBOT_AGENT_LAUNCHERMODEL_H_
#define RISERBOT_AGENT_LAUNCHERMODEL_H_

#include <QAbstractListModel>
#include <QStringList>
#include <QVariantList>

class IAppLauncher;
class LauncherStore;
struct LauncherApp;

class LauncherModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)
    Q_PROPERTY(int maxApps READ maxApps CONSTANT FINAL)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged FINAL)

public:
    enum Role { IdRole = Qt::UserRole + 1, NameRole, IconRole, PathRole, ArgsRole };

    // 兩個物件都不歸本類別所有，生命週期要比本類別長。
    LauncherModel(LauncherStore *store, IAppLauncher *launcher, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return rowCount(); }
    int maxApps() const;
    QString lastError() const { return m_lastError; }

    // 新增；成功回新 id，失敗回空字串（原因見 lastError）。
    Q_INVOKABLE QString add(const QString &name, const QString &icon, const QString &path, const QStringList &args);
    Q_INVOKABLE bool update(const QString &id, const QString &name, const QString &icon, const QString &path,
                            const QStringList &args);
    Q_INVOKABLE bool remove(const QString &id);
    // delta 為 -1（上移）或 +1（下移）；已在邊界或 id 不存在回 false，不寫檔。
    Q_INVOKABLE bool move(const QString &id, int delta);
    // 實際啟動一次，結果以 testResult 回報；error 同 app.launch.result 的錯誤碼。
    Q_INVOKABLE void test(const QString &id);
    // 尚未加入（以 path 比對）且偵測到已安裝的範本，每項 {key, name, icon, path}。
    Q_INVOKABLE QVariantList templates() const;
    // 清單檔被外部改過、LauncherStore 已重讀之後呼叫，讓畫面跟上。
    void reloadFromStore();

signals:
    void changed();   // 成功寫檔之後
    void countChanged();
    void lastErrorChanged();
    void testResult(const QString &id, bool ok, const QString &error);

private:
    bool commit(const QList<LauncherApp> &apps);
    int indexOf(const QString &id) const;
    QString uniqueId(const QString &name) const;
    void setError(const QString &error);

    LauncherStore *m_store;
    IAppLauncher *m_launcher;
    QString m_lastError;
};

#endif  // RISERBOT_AGENT_LAUNCHERMODEL_H_
