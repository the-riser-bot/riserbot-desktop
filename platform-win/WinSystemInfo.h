// Windows 電腦狀態採樣（plan.md §4、F5）。實作 ISystemInfo，供 agent-core 每次上報前呼叫 sample()。
// 本檔不含任何 Windows 標頭；PDH 控制代碼以 void* 保存，實際型別在 .cpp 內轉換。
#ifndef RISERBOT_PLATFORMWIN_WINSYSTEMINFO_H_
#define RISERBOT_PLATFORMWIN_WINSYSTEMINFO_H_

#include "ISystemInfo.h"

#include <cstdint>
#include <map>

class WinSystemInfo : public ISystemInfo {
public:
    // 建立採樣器：關閉嚴重錯誤對話框，並嘗試開啟 GPU 計數器（失敗則 GPU 固定為 0）。
    WinSystemInfo();
    // 釋放 PDH 查詢。
    ~WinSystemInfo() override;

    WinSystemInfo(const WinSystemInfo &) = delete;
    WinSystemInfo &operator=(const WinSystemInfo &) = delete;

    // 取一筆樣本。速率類（cpu、gpu、down、up）是距上次呼叫的平均，第一次呼叫回 0；
    // 溫度欄位永遠留空（std::nullopt）。
    SystemSample sample() override;

    // 電腦名稱、CPU、主要顯示卡、作業系統版本；來自登錄檔與 Win32 API。
    PcInfo info() override;

private:
    struct CpuTimes {
        uint64_t idle = 0;
        uint64_t kernel = 0;   // Windows 的 kernel 時間已含 idle
        uint64_t user = 0;
    };

    struct NetBytes {
        uint64_t in = 0;
        uint64_t out = 0;
    };

    // 以 GetSystemTimes 差值計算 CPU 忙碌率，寫入 s->cpu。
    void sampleCpu(SystemSample *s);
    // 以 GetIfTable2 差值計算下載 / 上傳速率（MB/s），寫入 s->down、s->up。
    void sampleNet(SystemSample *s);
    // 讀取 GPU 引擎使用率：跨行程依實體引擎加總，再取各引擎的最大值，失敗回 0。
    double sampleGpu();

    bool m_hasSampled = false;       // 是否已完成過一次 sample()，用來把第一次的 GPU 歸零
    void *m_pdhQuery = nullptr;      // PDH_HQUERY，nullptr 表示未開啟
    void *m_pdhGpuCounter = nullptr; // PDH_HCOUNTER
    bool m_hasPrevCpu = false;
    CpuTimes m_prevCpu;
    bool m_hasPrevNet = false;
    uint64_t m_prevNetMs = 0;        // GetTickCount64 的上次取值
    std::map<uint64_t, NetBytes> m_prevNet;  // 鍵為 InterfaceLuid.Value
};

#endif  // RISERBOT_PLATFORMWIN_WINSYSTEMINFO_H_
