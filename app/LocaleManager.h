// 介面語言（QML 名 Language）：zh_TW 或 en。切換時安裝／移除翻譯檔並讓 QML 重新翻譯。
#ifndef RISERBOT_APP_LOCALEMANAGER_H_
#define RISERBOT_APP_LOCALEMANAGER_H_

#include <QObject>
#include <QString>
#include <QTranslator>
#include <QtQml/qqmlregistration.h>

#include "Singleton.h"

class QQmlEngine;

class LocaleManager : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(Language)
    QML_SINGLETON
    Q_PROPERTY(QString locale READ locale WRITE setLocale NOTIFY localeChanged FINAL)

public:
    explicit LocaleManager(QObject *parent);
    RB_SINGLETON(LocaleManager)

    // 綁定 QML 引擎，切換語言時呼叫 retranslate()。
    void attach(QQmlEngine *engine) { m_engine = engine; }
    // true 時不寫入 QSettings（CLI --lang 或截圖）。
    void setTransient(bool transient) { m_transient = transient; }

    QString locale() const { return m_locale; }
    // 傳入 "en" 為英文，其他值一律視為 zh_TW。
    void setLocale(const QString &locale);

signals:
    void localeChanged();

private:
    void installTranslator(const QString &locale);

    QTranslator m_qtTranslator;  // Qt 內建元件的字串（對話框按鈕等）
    QTranslator m_translator;
    QQmlEngine *m_engine = nullptr;
    QString m_locale;
    bool m_transient = false;
};

#endif  // RISERBOT_APP_LOCALEMANAGER_H_
