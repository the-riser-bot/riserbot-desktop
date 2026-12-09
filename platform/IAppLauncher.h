// 啟動應用程式的平台介面（plan.md §4、F8）。各作業系統在 platform-<os>/ 實作，agent-core 只依賴本檔。
// 所有方法都在主執行緒呼叫。
//
//   launcher.json 的 path ──> exists() 檢查 ──> open() 啟動
//   path 可以是可執行檔、.lnk 捷徑或 URI（steam://open/main）
#ifndef RISERBOT_PLATFORM_IAPPLAUNCHER_H_
#define RISERBOT_PLATFORM_IAPPLAUNCHER_H_

#include <QString>
#include <QStringList>

class IAppLauncher {
public:
    virtual ~IAppLauncher() = default;
    // 啟動。成功送出為 true；args 只對可執行檔有效，URI 與 .lnk 忽略。
    virtual bool open(const QString &path, const QStringList &args) = 0;
    // 檔案或 PATH 內的程式存在；若 path 是 URI，則該 scheme 已有註冊的處理程式。
    virtual bool exists(const QString &path) = 0;
};

#endif  // RISERBOT_PLATFORM_IAPPLAUNCHER_H_
