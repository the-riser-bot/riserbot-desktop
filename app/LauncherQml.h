// 把 agentcore 的 LauncherModel 以 QML 單例 Launcher 提供給設定頁（agentcore 不依賴 QML，所以包裝放在 app）。
// 不要改用 qmlRegisterSingletonInstance("RiserBotDesktop", ...)：在模組載入前手動註冊到同一個 URI，
// 模組自動產生的型別（Connection、Status、Language）就不會被註冊。
//
//   main() 建立 LauncherModel -> s_instance = &launcherModel
//        |
//        v
//   QML 第一次用到 Launcher -> create() 回傳 s_instance（擁有權留在 C++）
#ifndef RISERBOT_APP_LAUNCHERQML_H_
#define RISERBOT_APP_LAUNCHERQML_H_

#include <QJSEngine>
#include <QtQml/qqmlregistration.h>

#include "LauncherModel.h"

class QQmlEngine;

struct LauncherQml {
    Q_GADGET
    QML_FOREIGN(LauncherModel)
    QML_NAMED_ELEMENT(Launcher)
    QML_SINGLETON

public:
    // 載入 QML 前設定；物件必須活得比引擎久。
    static inline LauncherModel *s_instance = nullptr;

    static LauncherModel *create(QQmlEngine *, QJSEngine *) {
        QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
        return s_instance;
    }
};

#endif  // RISERBOT_APP_LAUNCHERQML_H_
