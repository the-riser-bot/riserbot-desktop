// 快速啟動清單模型的實作（用途與流程見 LauncherModel.h）。
#include "LauncherModel.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <QVariantMap>

#include "IAppLauncher.h"
#include "LauncherStore.h"

namespace {
struct Template {
    const char *key, *name, *icon, *path;
};
// 圖示名稱必須在 device/frontend/qml/components/IconGlyphs.js 裡。
const Template kTemplates[] = {
    {"calc", QT_TRANSLATE_NOOP("LauncherModel", "Calculator"), "calc", "calc.exe"},
    {"notepad", QT_TRANSLATE_NOOP("LauncherModel", "Notepad"), "note", "notepad.exe"},
    {"steam", "Steam", "gamepad", "steam://open/main"},
    {"discord", "Discord", "chat", "discord://"},
    {"spotify", "Spotify", "music", "spotify://"},
};
}  // namespace

LauncherModel::LauncherModel(LauncherStore *store, IAppLauncher *launcher, QObject *parent)
    : QAbstractListModel(parent), m_store(store), m_launcher(launcher) {}

int LauncherModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_store->apps().size();
}

int LauncherModel::maxApps() const { return LauncherStore::kMaxApps; }

QVariant LauncherModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_store->apps().size()) return {};
    const LauncherApp &a = m_store->apps().at(index.row());
    switch (role) {
    case IdRole: return a.id;
    case NameRole: return a.name;
    case IconRole: return a.icon;
    case PathRole: return a.path;
    case ArgsRole: return a.args;
    }
    return {};
}

QHash<int, QByteArray> LauncherModel::roleNames() const {
    return {{IdRole, "appId"}, {NameRole, "name"}, {IconRole, "icon"}, {PathRole, "path"}, {ArgsRole, "args"}};
}

void LauncherModel::setError(const QString &error) {
    if (m_lastError == error) return;
    m_lastError = error;
    emit lastErrorChanged();
}

int LauncherModel::indexOf(const QString &id) const {
    const QList<LauncherApp> &apps = m_store->apps();
    for (int i = 0; i < apps.size(); ++i)
        if (apps[i].id == id) return i;
    return -1;
}

// 名稱轉成 id：小寫、不合法字元換成 -、合併連續的 -、去頭尾；空的用 app；與現有重複時加 -2、-3…
QString LauncherModel::uniqueId(const QString &name) const {
    static const QRegularExpression bad(QStringLiteral("[^a-z0-9_-]+"));
    static const QRegularExpression edge(QStringLiteral("^[-_]+|[-_]+$"));
    QString base = name.toLower().replace(bad, QStringLiteral("-")).remove(edge);
    if (base.isEmpty()) base = QStringLiteral("app");
    base = base.left(28).remove(edge);
    if (base.isEmpty()) base = QStringLiteral("app");
    QString id = base;
    for (int n = 2; indexOf(id) >= 0; ++n) id = QStringLiteral("%1-%2").arg(base).arg(n);
    return id;
}

bool LauncherModel::commit(const QList<LauncherApp> &apps) {
    if (!m_store->setApps(apps)) {
        setError(QStringLiteral("save_failed"));
        return false;
    }
    beginResetModel();
    endResetModel();
    setError(QString());
    emit countChanged();
    emit changed();
    return true;
}

QString LauncherModel::add(const QString &name, const QString &icon, const QString &path, const QStringList &args) {
    if (m_store->apps().size() >= LauncherStore::kMaxApps) {
        setError(QStringLiteral("limit"));
        return {};
    }
    LauncherApp a{uniqueId(name), name, icon, path, args};
    if (!LauncherStore::validApp(a)) {
        setError(QStringLiteral("invalid"));
        return {};
    }
    QList<LauncherApp> apps = m_store->apps();
    apps << a;
    return commit(apps) ? a.id : QString();
}

bool LauncherModel::update(const QString &id, const QString &name, const QString &icon, const QString &path,
                           const QStringList &args) {
    const int i = indexOf(id);
    if (i < 0) {
        setError(QStringLiteral("not_found"));
        return false;
    }
    const LauncherApp a{id, name, icon, path, args};
    if (!LauncherStore::validApp(a)) {
        setError(QStringLiteral("invalid"));
        return false;
    }
    QList<LauncherApp> apps = m_store->apps();
    apps[i] = a;
    return commit(apps);
}

bool LauncherModel::remove(const QString &id) {
    const int i = indexOf(id);
    if (i < 0) {
        setError(QStringLiteral("not_found"));
        return false;
    }
    QList<LauncherApp> apps = m_store->apps();
    apps.removeAt(i);
    return commit(apps);
}

bool LauncherModel::move(const QString &id, int delta) {
    const int i = indexOf(id);
    if (i < 0) {
        setError(QStringLiteral("not_found"));
        return false;
    }
    const int j = i + (delta < 0 ? -1 : 1);
    if (delta == 0 || j < 0 || j >= m_store->apps().size()) return false;
    QList<LauncherApp> apps = m_store->apps();
    apps.swapItemsAt(i, j);
    return commit(apps);
}

void LauncherModel::test(const QString &id) {
    const LauncherApp *a = m_store->find(id);
    QString error;
    if (!a) error = QStringLiteral("unknown_id");
    else if (!m_launcher->exists(a->path)) error = QStringLiteral("not_found");
    else if (!m_launcher->open(a->path, a->args)) error = QStringLiteral("spawn_failed");
    emit testResult(id, error.isEmpty(), error);
}

QVariantList LauncherModel::templates() const {
    QVariantList out;
    for (const Template &t : kTemplates) {
        const QString path = QString::fromLatin1(t.path);
        bool added = false;
        for (const LauncherApp &a : m_store->apps()) added = added || a.path == path;
        if (added || !m_launcher->exists(path)) continue;
        out << QVariantMap{{QStringLiteral("key"), QString::fromLatin1(t.key)},
                           {QStringLiteral("name"), QCoreApplication::translate("LauncherModel", t.name)},
                           {QStringLiteral("icon"), QString::fromLatin1(t.icon)},
                           {QStringLiteral("path"), path}};
    }
    return out;
}

void LauncherModel::reloadFromStore() {
    beginResetModel();
    endResetModel();
    emit countChanged();
}
