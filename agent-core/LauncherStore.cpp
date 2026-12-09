// 應用程式清單的讀取與驗證（格式見 LauncherStore.h）。
#include "LauncherStore.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace {
const int kMaxApps = 24;

bool validId(const QString &s) {
    static const QRegularExpression re(QStringLiteral("^[a-z0-9][a-z0-9_-]{0,31}$"));
    return re.match(s).hasMatch();
}
bool validIcon(const QString &s) {
    static const QRegularExpression re(QStringLiteral("^[a-z0-9_-]{1,32}$"));
    return re.match(s).hasMatch();
}
// 名稱 1–24 個字元（以 Unicode 碼點計），不含控制字元。
bool validName(const QString &s) {
    const QList<uint> cps = s.toUcs4();
    if (cps.isEmpty() || cps.size() > 24) return false;
    for (const uint c : cps)
        if (c < 0x20 || c == 0x7f) return false;
    return true;
}
}  // namespace

void LauncherStore::writeSampleIfMissing() const {
    if (QFileInfo::exists(m_file)) return;
    QDir().mkpath(QFileInfo(m_file).absolutePath());
    QFile f(m_file);
    if (!f.open(QIODevice::WriteOnly)) return;
    f.write(R"([
  {"id": "calc", "name": "計算機", "icon": "calc", "path": "calc.exe"},
  {"id": "notepad", "name": "記事本", "icon": "edit", "path": "notepad.exe"}
]
)");
}

bool LauncherStore::reload() {
    QList<LauncherApp> apps;
    const QFileInfo info(m_file);
    m_mtime = info.lastModified();
    m_size = info.exists() ? info.size() : -1;
    QFile f(m_file);
    if (f.open(QIODevice::ReadOnly)) {
        QJsonParseError err;
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
        if (err.error != QJsonParseError::NoError || !doc.isArray()) {
            qWarning().noquote() << "launcher.json is not a JSON array, ignored:" << m_file;
        } else {
            for (const QJsonValue &v : doc.array()) {
                const QJsonObject o = v.toObject();
                LauncherApp a{o.value(QStringLiteral("id")).toString(), o.value(QStringLiteral("name")).toString(),
                              o.value(QStringLiteral("icon")).toString(), o.value(QStringLiteral("path")).toString(), {}};
                for (const QJsonValue &arg : o.value(QStringLiteral("args")).toArray()) a.args << arg.toString();
                bool dup = false;
                for (const LauncherApp &x : apps) dup = dup || x.id == a.id;
                if (!validId(a.id) || !validName(a.name) || !validIcon(a.icon) || a.path.isEmpty() || dup || apps.size() >= kMaxApps) {
                    qWarning().noquote() << "launcher.json: skipped an invalid, duplicate or surplus entry:" << a.id;
                    continue;
                }
                apps << a;
            }
        }
    }
    const auto same = [](const QList<LauncherApp> &x, const QList<LauncherApp> &y) {
        if (x.size() != y.size()) return false;
        for (int i = 0; i < x.size(); ++i)
            if (x[i].id != y[i].id || x[i].name != y[i].name || x[i].icon != y[i].icon || x[i].path != y[i].path || x[i].args != y[i].args)
                return false;
        return true;
    };
    const bool changed = !same(apps, m_apps);
    m_apps = apps;
    return changed;
}

bool LauncherStore::reloadIfChanged() {
    const QFileInfo info(m_file);
    const qint64 size = info.exists() ? info.size() : -1;
    if (info.lastModified() == m_mtime && size == m_size) return false;
    return reload();
}

const LauncherApp *LauncherStore::find(const QString &id) const {
    for (const LauncherApp &a : m_apps)
        if (a.id == id) return &a;
    return nullptr;
}

QJsonArray LauncherStore::catalog() const {
    QJsonArray arr;
    for (const LauncherApp &a : m_apps)
        arr.append(QJsonObject{{QStringLiteral("id"), a.id}, {QStringLiteral("name"), a.name}, {QStringLiteral("icon"), a.icon}});
    return arr;
}
