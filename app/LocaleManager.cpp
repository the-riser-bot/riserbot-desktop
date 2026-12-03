// 介面語言管理：啟動時讀 QSettings（預設 zh_TW）並安裝翻譯；setLocale() 換翻譯檔、通知 QML、再寫回設定。
// 原始字串是英文，zh_TW 翻譯來自資源 :/i18n/riserbot_desktop_zh_TW.qm（由 .ts 經 lrelease 產生）。
//
//   ctor: 讀 QSettings "language" -> installTranslator()
//
//   setLocale(l): 正規化（非 en 即 zh_TW）
//        |
//        |-- 同於目前值 ──> 結束
//        v
//   移除舊翻譯 -> 安裝新翻譯 -> emit localeChanged()
//        |
//        v
//   engine->retranslate()；非 transient 時寫入 QSettings
#include "LocaleManager.h"

#include <QCoreApplication>
#include <QQmlEngine>
#include <QSettings>

namespace {
const char kKeyLocale[] = "ui/language";
const char kDefaultLocale[] = "zh_TW";
const char kTranslationFile[] = ":/i18n/riserbot_desktop_zh_TW.qm";

QString normalize(const QString &locale) {
    return locale == QLatin1String("en") ? QStringLiteral("en") : QStringLiteral("zh_TW");
}
}  // namespace

LocaleManager::LocaleManager(QObject *parent) : QObject(parent) {
    const QSettings settings;
    m_locale = normalize(settings.value(QLatin1String(kKeyLocale), QLatin1String(kDefaultLocale)).toString());
    installTranslator(m_locale);
}

void LocaleManager::setLocale(const QString &locale) {
    const QString next = normalize(locale);
    if (next == m_locale)
        return;
    m_locale = next;
    installTranslator(next);
    emit localeChanged();
    if (m_engine)
        m_engine->retranslate();
    if (!m_transient) {
        QSettings settings;
        settings.setValue(QLatin1String(kKeyLocale), m_locale);
    }
}

void LocaleManager::installTranslator(const QString &locale) {
    QCoreApplication::removeTranslator(&m_translator);
    if (locale != QLatin1String("zh_TW"))
        return;
    if (m_translator.load(QLatin1String(kTranslationFile)))
        QCoreApplication::installTranslator(&m_translator);
    else
        qWarning("riserbot_desktop_zh_TW.qm not found; UI stays English");
}
