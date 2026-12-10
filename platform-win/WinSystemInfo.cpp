// 以 Windows API 讀取電腦狀態，組成 SystemSample（CPU、GPU、RAM、固定磁碟、網路速率）。
// 速率類靠「與上次呼叫的差」計算，所以第一次呼叫回 0；RAM 與磁碟是即時值，每次都重讀。
// GPU 用 PDH 計數器，建構時先採一次當基準。任何讀取失敗只讓該欄位為 0，不會拋例外。
//
// 流程：
//   sample()
//     |
//     +--> sampleCpu()   GetSystemTimes 差值 -> 忙碌 %
//     +--> fillRam()     GlobalMemoryStatusEx -> GB
//     +--> fillDisk()    固定磁碟逐一加總 -> GB
//     +--> sampleNet()   GetIfTable2 差值 -> MB/s
//     +--> sampleGpu()   PDH 計數器 -> 依實體引擎跨行程加總 -> 取各引擎的最大 %
//     |
//     v
//   回傳 SystemSample（溫度留空）
//
//   info()  登錄檔（CPU、作業系統）+ GetComputerNameExW + EnumDisplayDevicesW（主要顯示卡） -> PcInfo
#include "WinSystemInfo.h"

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

// NOMINMAX：不讓 windows.h 定義 min / max 巨集，免得與 std::min、std::max 衝突。
#ifndef NOMINMAX
#define NOMINMAX
#endif

// 順序很重要：winsock2.h 必須在 windows.h 之前，否則會與舊版 winsock.h 衝突。
#include <winsock2.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace {

// 單位換算依 ISystemInfo.h：GB = 2^30 bytes，MB = 2^20 bytes。
constexpr double kBytesPerGB = 1073741824.0;
constexpr double kBytesPerMB = 1048576.0;
constexpr int kDriveLetterCount = 26;
constexpr double kMaxPercent = 100.0;
constexpr int kFirstWindows11Build = 22000;
// PDH 英文計數器路徑；使用 English 版本 API，避免系統語言不同導致找不到計數器。
constexpr wchar_t kGpuCounterPath[] = L"\\GPU Engine(*)\\Utilization Percentage";
// 實例名稱形如 pid_1234_luid_0x..._phys_0_eng_0_engtype_3D；luid 之後才代表同一個實體引擎。
constexpr wchar_t kLuidMarker[] = L"luid_";

uint64_t fileTimeToU64(const FILETIME &ft) {
    return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | static_cast<uint64_t>(ft.dwLowDateTime);
}

double clampPercent(double v) {
    return std::min(std::max(v, 0.0), kMaxPercent);
}

// 讀不到就維持預設 0。
void fillRam(SystemSample *s) {
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (!GlobalMemoryStatusEx(&ms)) {
        return;
    }
    const double total = static_cast<double>(ms.ullTotalPhys) / kBytesPerGB;
    const double avail = static_cast<double>(ms.ullAvailPhys) / kBytesPerGB;
    s->ramTotalGB = total;
    s->ramUsedGB = std::max(total - avail, 0.0);
}

// 只計 DRIVE_FIXED（排除光碟機、隨身碟、網路磁碟）；單顆讀取失敗就略過。
void fillDisk(SystemSample *s) {
    const DWORD mask = GetLogicalDrives();
    if (mask == 0) {
        return;
    }
    double totalBytes = 0.0;
    double usedBytes = 0.0;
    for (int i = 0; i < kDriveLetterCount; ++i) {
        if (((mask >> i) & 1u) == 0) {
            continue;
        }
        const std::wstring root = std::wstring(1, static_cast<wchar_t>(L'A' + i)) + L":\\";
        if (GetDriveTypeW(root.c_str()) != DRIVE_FIXED) {
            continue;
        }
        ULARGE_INTEGER freeToCaller{};
        ULARGE_INTEGER total{};
        ULARGE_INTEGER totalFree{};
        if (!GetDiskFreeSpaceExW(root.c_str(), &freeToCaller, &total, &totalFree)) {
            continue;
        }
        totalBytes += static_cast<double>(total.QuadPart);
        if (total.QuadPart >= totalFree.QuadPart) {
            usedBytes += static_cast<double>(total.QuadPart - totalFree.QuadPart);
        }
    }
    s->diskTotalGB = totalBytes / kBytesPerGB;
    s->diskUsedGB = usedBytes / kBytesPerGB;
}

// 讀 HKLM 下的字串值；讀不到回空字串。
QString registryText(const wchar_t *key, const wchar_t *value) {
    wchar_t buf[256] = {};
    DWORD bytes = sizeof(buf);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, key, value, RRF_RT_REG_SZ, nullptr, buf, &bytes) != ERROR_SUCCESS) {
        return QString();
    }
    return QString::fromWCharArray(buf).trimmed();
}

QString computerName() {
    wchar_t buf[256] = {};
    DWORD len = 256;
    if (!GetComputerNameExW(ComputerNamePhysicalDnsHostname, buf, &len)) {
        return QString();
    }
    return QString::fromWCharArray(buf, static_cast<int>(len));
}

// 主要螢幕所接的顯示卡。
QString primaryGpuName() {
    DISPLAY_DEVICEW device{};
    device.cb = sizeof(device);
    for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &device, 0); ++i) {
        if (device.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) {
            return QString::fromWCharArray(device.DeviceString).trimmed();
        }
    }
    return QString();
}

// 例如 "Windows 11 Pro 23H2"。Windows 11 的 ProductName 仍寫 "Windows 10"，要依組建編號改正。
QString osName() {
    const wchar_t *key = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    QString name = registryText(key, L"ProductName");
    if (registryText(key, L"CurrentBuildNumber").toInt() >= kFirstWindows11Build) {
        name.replace(QStringLiteral("Windows 10"), QStringLiteral("Windows 11"));
    }
    return QStringLiteral("%1 %2").arg(name, registryText(key, L"DisplayVersion")).trimmed();
}

}  // namespace

PcInfo WinSystemInfo::info() {
    PcInfo info;
    info.name = computerName();
    info.cpu = registryText(L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString");
    info.gpu = primaryGpuName();
    info.os = osName();
    return info;
}

WinSystemInfo::WinSystemInfo() {
    // 程序級設定：找不到磁碟等情況不跳出錯誤視窗，之後 GetDiskFreeSpaceExW 失敗只回傳錯誤碼。
    SetErrorMode(SEM_FAILCRITICALERRORS);
    // 只開一次查詢：PDH 速率需要兩次 Collect 才有值，這裡先採基準，sample() 再採一次。
    PDH_HQUERY query = nullptr;
    if (PdhOpenQueryW(nullptr, 0, &query) != ERROR_SUCCESS) {
        return;
    }
    PDH_HCOUNTER counter = nullptr;
    if (PdhAddEnglishCounterW(query, kGpuCounterPath, 0, &counter) != ERROR_SUCCESS ||
        PdhCollectQueryData(query) != ERROR_SUCCESS) {
        PdhCloseQuery(query);
        return;
    }
    m_pdhQuery = query;
    m_pdhGpuCounter = counter;
}

WinSystemInfo::~WinSystemInfo() {
    if (m_pdhQuery != nullptr) {
        PdhCloseQuery(m_pdhQuery);
    }
}

SystemSample WinSystemInfo::sample() {
    SystemSample s;
    sampleCpu(&s);
    fillRam(&s);
    fillDisk(&s);
    sampleNet(&s);
    // GPU 一定要採，讓下一次的差值有基準；但第一次呼叫仍依介面規定回 0。
    const double gpu = sampleGpu();
    if (m_hasSampled) {
        s.gpu = gpu;
    }
    m_hasSampled = true;
    return s;
}

void WinSystemInfo::sampleCpu(SystemSample *s) {
    FILETIME idleFt{};
    FILETIME kernelFt{};
    FILETIME userFt{};
    if (!GetSystemTimes(&idleFt, &kernelFt, &userFt)) {
        return;
    }
    CpuTimes now;
    now.idle = fileTimeToU64(idleFt);
    now.kernel = fileTimeToU64(kernelFt);
    now.user = fileTimeToU64(userFt);

    if (m_hasPrevCpu) {
        const uint64_t dIdle = now.idle - m_prevCpu.idle;
        const uint64_t dKernel = now.kernel - m_prevCpu.kernel;
        const uint64_t dUser = now.user - m_prevCpu.user;
        // kernel 已含 idle，所以忙碌時間 = kernel + user - idle。
        const uint64_t dTotal = dKernel + dUser;
        if (dTotal > 0 && dIdle <= dTotal) {
            const double busy = static_cast<double>(dTotal - dIdle) / static_cast<double>(dTotal) * 100.0;
            s->cpu = clampPercent(busy);
        }
    }
    m_prevCpu = now;
    m_hasPrevCpu = true;
}

void WinSystemInfo::sampleNet(SystemSample *s) {
    PMIB_IF_TABLE2 table = nullptr;
    if (GetIfTable2(&table) != NO_ERROR || table == nullptr) {
        return;
    }
    const uint64_t nowMs = GetTickCount64();
    // 只取實體、未被過濾、且已連線的介面，避免虛擬網卡重複計算流量。
    std::map<uint64_t, NetBytes> cur;
    for (ULONG i = 0; i < table->NumEntries; ++i) {
        const MIB_IF_ROW2 &row = table->Table[i];
        if (!row.InterfaceAndOperStatusFlags.HardwareInterface) {
            continue;
        }
        if (row.InterfaceAndOperStatusFlags.FilterInterface) {
            continue;
        }
        if (row.OperStatus != IfOperStatusUp) {
            continue;
        }
        cur[row.InterfaceLuid.Value] = NetBytes{row.InOctets, row.OutOctets};
    }
    FreeMibTable(table);

    if (m_hasPrevNet && nowMs > m_prevNetMs) {
        // 只計「上次也出現過」的介面；計數器倒退（重新插拔）就不計入。
        uint64_t inDelta = 0;
        uint64_t outDelta = 0;
        for (const auto &entry : cur) {
            const auto prev = m_prevNet.find(entry.first);
            if (prev == m_prevNet.end()) {
                continue;
            }
            if (entry.second.in >= prev->second.in) {
                inDelta += entry.second.in - prev->second.in;
            }
            if (entry.second.out >= prev->second.out) {
                outDelta += entry.second.out - prev->second.out;
            }
        }
        const double seconds = static_cast<double>(nowMs - m_prevNetMs) / 1000.0;
        s->down = static_cast<double>(inDelta) / kBytesPerMB / seconds;
        s->up = static_cast<double>(outDelta) / kBytesPerMB / seconds;
    }
    m_prevNet = std::move(cur);
    m_prevNetMs = nowMs;
    m_hasPrevNet = true;
}

double WinSystemInfo::sampleGpu() {
    if (m_pdhQuery == nullptr) {
        return 0.0;
    }
    if (PdhCollectQueryData(m_pdhQuery) != ERROR_SUCCESS) {
        return 0.0;
    }
    // 兩段式取得資料：第一次只問需要的緩衝區大小（回 PDH_MORE_DATA），第二次才真的取值。
    DWORD bufBytes = 0;
    DWORD itemCount = 0;
    const PDH_STATUS sizeStatus =
        PdhGetFormattedCounterArrayW(m_pdhGpuCounter, PDH_FMT_DOUBLE, &bufBytes, &itemCount, nullptr);
    if (static_cast<DWORD>(sizeStatus) != PDH_MORE_DATA || bufBytes == 0) {
        return 0.0;
    }
    const size_t itemSize = sizeof(PDH_FMT_COUNTERVALUE_ITEM_W);
    std::vector<PDH_FMT_COUNTERVALUE_ITEM_W> items((bufBytes + itemSize - 1) / itemSize);
    if (PdhGetFormattedCounterArrayW(m_pdhGpuCounter, PDH_FMT_DOUBLE, &bufBytes, &itemCount, items.data()) !=
        ERROR_SUCCESS) {
        return 0.0;
    }
    // 同一顆實體引擎會被多個行程各自列一筆（實例名稱的 pid 不同），所以依 luid 之後的段跨行程加總，
    // 得到每顆實體引擎的使用率，最後取其中的最大值當整體 GPU 使用率。
    std::map<std::wstring, double> engineSum;
    for (DWORD i = 0; i < itemCount; ++i) {
        const PDH_FMT_COUNTERVALUE_ITEM_W &item = items[i];
        // 新資料與有效資料都可用；只有 PDH 回報的錯誤狀態才略過。
        const PDH_STATUS status = item.FmtValue.CStatus;
        if (item.szName == nullptr || (status != PDH_CSTATUS_VALID_DATA && status != PDH_CSTATUS_NEW_DATA)) {
            continue;
        }
        const std::wstring name(item.szName);
        const size_t pos = name.find(kLuidMarker);
        if (pos == std::wstring::npos) {
            continue;
        }
        engineSum[name.substr(pos)] += item.FmtValue.doubleValue;
    }
    double best = 0.0;
    for (const auto &engine : engineSum) {
        best = std::max(best, engine.second);
    }
    return clampPercent(best);
}
