// Windows 啟動應用程式（plan.md F8）。實作 IAppLauncher：可執行檔、.lnk 捷徑與 URI 都交給 ShellExecuteExW，
// URI 是否有處理程式查 HKEY_CLASSES_ROOT\<scheme>\URL Protocol。本檔不含任何 Windows 標頭。
//
// 尚未在 Windows 編譯或實測（開發環境是 WSL）。
#ifndef RISERBOT_PLATFORMWIN_WINAPPLAUNCHER_H_
#define RISERBOT_PLATFORMWIN_WINAPPLAUNCHER_H_

#include "IAppLauncher.h"

class WinAppLauncher : public IAppLauncher {
public:
    bool open(const QString &path, const QStringList &args) override;
    bool exists(const QString &path) override;
};

#endif  // RISERBOT_PLATFORMWIN_WINAPPLAUNCHER_H_
