// 電腦狀態採樣的平台介面（plan.md §4、F5）。各作業系統在 platform-<os>/ 實作，
// agent-core 與 app 只依賴本檔。
#ifndef RISERBOT_PLATFORM_ISYSTEMINFO_H_
#define RISERBOT_PLATFORM_ISYSTEMINFO_H_

#include <optional>

#include <QString>

// 一次採樣。欄位與單位同 external/contracts/agent.schema.json 的 status。
struct SystemSample {
    double cpu = 0;          // %
    double gpu = 0;          // %，讀不到為 0
    double ramUsedGB = 0;    // 1 GB = 1073741824 bytes
    double ramTotalGB = 0;
    double diskUsedGB = 0;   // 所有固定磁碟加總
    double diskTotalGB = 0;
    double down = 0;         // MB/s（1048576 bytes）
    double up = 0;
    std::optional<int> cpuTemp;   // 讀不到就沒有值（協定送 null）
    std::optional<int> gpuTemp;
};

// 不會變的電腦資訊。欄位同 external/contracts/agent.schema.json 的 info；讀不到的是空字串。
struct PcInfo {
    QString name;   // 電腦名稱
    QString cpu;    // CPU 型號
    QString gpu;    // 主要顯示卡型號
    QString os;     // 例如 "Windows 11 Pro 23H2"
};

class ISystemInfo {
public:
    virtual ~ISystemInfo() = default;
    // 取一筆樣本。速率類（cpu、gpu、down、up）是「距上次呼叫」的平均，第一次呼叫回 0。
    virtual SystemSample sample() = 0;
    // 讀電腦資訊。
    virtual PcInfo info() = 0;
};

#endif  // RISERBOT_PLATFORM_ISYSTEMINFO_H_
