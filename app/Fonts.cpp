// 字型載入：西文用 Google Sans Flex，圖示用 Material Symbols Rounded，兩者都以 Qt 資源嵌入（取自 external/ui-common，本 repo 不另存一份）。
// 中文用系統的繁體中文字型，偏好清單與 riserbot-frontend 相同；找不到時改用任何繁體中文字型。
//
//   loadAppFonts(app)
//        |
//        |-- addApplicationFont(GoogleSansFlex.ttf / MaterialSymbolsRounded.ttf) 失敗 -> qWarning
//        v
//   挑出系統上存在的中文字型（偏好清單；沒有就用 TraditionalChinese 族群）-> 記錄
//        |
//        v
//   app.setFont(families = Google Sans Flex + 中文)；Qt >= 6.7 把 slnt 軸固定為 0
//        |
//        v
//   Qt >= 6.8 addApplicationFallbackFontFamily(Han, 各中文字型)
#include "Fonts.h"

#include <QChar>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QStringList>
#include <QtGlobal>

namespace {

// 別名與根目錄 CMakeLists.txt 的 QT_RESOURCE_ALIAS 相同；RESOURCES 放在模組的資源路徑下
const char kLatinFamily[] = "Google Sans Flex";
const char kLatinFontResource[] = ":/qt/qml/RiserBotDesktop/GoogleSansFlex.ttf";
const char kIconFontResource[] = ":/qt/qml/RiserBotDesktop/MaterialSymbolsRounded.ttf";

// 中文字型的偏好順序，與 riserbot-frontend 的 src/main.cpp 相同
const char *const kCjkPreferred[] = {"Noto Sans TC", "Noto Sans CJK TC", "Microsoft JhengHei UI",
                                    "WenQuanYi Zen Hei", "WenQuanYi Micro Hei", "Droid Sans Fallback",
                                    "AR PL UMing TW"};

// 挑出系統上實際存在的中文字型族群；偏好清單都沒有時，用任何繁體中文字型。
QStringList pickCjkFamilies() {
    const QStringList installed = QFontDatabase::families();
    QStringList cjk;
    for (const char *name : kCjkPreferred) {
        const QString family = QString::fromLatin1(name);
        if (installed.contains(family))
            cjk << family;
    }
    if (cjk.isEmpty())
        cjk = QFontDatabase::families(QFontDatabase::TraditionalChinese);
    return cjk;
}

// 載入一個嵌入的字型檔；失敗只記錄警告。
void addResourceFont(const char *resource) {
    const int id = QFontDatabase::addApplicationFont(QString::fromLatin1(resource));
    if (id < 0) {
        qWarning().noquote() << "font not loaded:" << resource;
        return;
    }
    // 可變字型會列出多次同一族群名，記錄前先去除重複
    QStringList families = QFontDatabase::applicationFontFamilies(id);
    families.removeDuplicates();
    qInfo().noquote() << "font loaded:" << families.join(QStringLiteral(", "));
}

}  // namespace

void loadAppFonts(QGuiApplication &app) {
    addResourceFont(kLatinFontResource);
    addResourceFont(kIconFontResource);

    const QStringList cjk = pickCjkFamilies();
    if (cjk.isEmpty())
        qWarning().noquote() << "no Traditional Chinese font found: Chinese text will not render."
                                " Install Noto Sans TC or Microsoft JhengHei UI.";
    else
        qInfo().noquote() << "CJK fonts:" << cjk.join(QStringLiteral(", "));

    QFont font = app.font();
    font.setFamilies(QStringList{QString::fromLatin1(kLatinFamily)} + cjk);
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
    // Qt 只列出這個可變字型的斜體具名實例；把 slnt 軸固定為 0（直立）
    font.setVariableAxis(QFont::Tag("slnt"), 0);
#endif
    app.setFont(font);

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    // 明確指定其他字族的文字也能顯示中文
    for (const QString &family : cjk)
        QFontDatabase::addApplicationFallbackFontFamily(QChar::Script_Han, family);
#endif
}
