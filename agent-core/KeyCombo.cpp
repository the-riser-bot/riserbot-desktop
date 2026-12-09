// 組合鍵字串的解析（規則見 KeyCombo.h）。
#include "KeyCombo.h"

#include <QSet>

namespace {
const QSet<QString> &modifiers() {
    static const QSet<QString> s{QStringLiteral("ctrl"), QStringLiteral("shift"), QStringLiteral("alt"), QStringLiteral("win")};
    return s;
}

bool validMainKey(const QString &k) {
    static const QSet<QString> named{
        QStringLiteral("enter"),     QStringLiteral("esc"),       QStringLiteral("tab"),
        QStringLiteral("space"),     QStringLiteral("backspace"), QStringLiteral("delete"),
        QStringLiteral("home"),      QStringLiteral("end"),       QStringLiteral("pageup"),
        QStringLiteral("pagedown"),  QStringLiteral("left"),      QStringLiteral("right"),
        QStringLiteral("up"),        QStringLiteral("down"),      QStringLiteral("printscreen"),
        QStringLiteral("volumemute"), QStringLiteral("volumeup"), QStringLiteral("volumedown"),
        QStringLiteral("mediaplaypause"), QStringLiteral("medianext"), QStringLiteral("mediaprev")};
    if (named.contains(k)) return true;
    if (k.size() == 1) return (k[0] >= QLatin1Char('a') && k[0] <= QLatin1Char('z')) || (k[0] >= QLatin1Char('0') && k[0] <= QLatin1Char('9'));
    if (k.startsWith(QLatin1Char('f'))) {
        bool ok = false;
        const int n = k.mid(1).toInt(&ok);
        return ok && n >= 1 && n <= 24 && QString::number(n) == k.mid(1);
    }
    return false;
}
}  // namespace

bool parseKeyCombo(const QString &text, QStringList *out) {
    const QStringList parts = text.split(QLatin1Char('+'));
    if (parts.isEmpty() || parts.size() > 4) return false;
    QSet<QString> seen;
    for (int i = 0; i < parts.size() - 1; ++i) {
        if (!modifiers().contains(parts[i]) || seen.contains(parts[i])) return false;
        seen.insert(parts[i]);
    }
    if (!validMainKey(parts.last())) return false;
    *out = parts;
    return true;
}
