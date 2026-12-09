// 以 Windows API 執行電腦控制（用途與限制見 WinControl.h）。任何呼叫失敗都只是沒有效果，不會拋例外。
//
//   levels()        ──> Core Audio：預設輸出／輸入裝置的主音量與靜音；亮度用快取（見 refreshBrightness）
//   setVolume/Mic   ──> SetMasterVolumeLevelScalar（大於 0 時 SetMute(false)）
//   setBrightness   ──> dxva2 SetMonitorBrightness（把 0–100 對應到螢幕回報的最小–最大值）
//   sendKeys        ──> SendInput：修飾鍵按下、主鍵按下放開、修飾鍵放開
//   power           ──> 取得關機權限 -> ExitWindowsEx（關機、重開、登出）／SetSuspendState（睡眠）／LockWorkStation
#include "WinControl.h"

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <physicalmonitorenumerationapi.h>
#include <highlevelmonitorconfigurationapi.h>
#include <powrprof.h>

#include <algorithm>
#include <vector>

#include <QDebug>
#include <QHash>

// 關機原因碼（winuser.h／reason.h，有些工具鏈不一定帶進來）
#ifndef SHTDN_REASON_MAJOR_OTHER
#define SHTDN_REASON_MAJOR_OTHER 0x00000000
#endif
#ifndef SHTDN_REASON_FLAG_PLANNED
#define SHTDN_REASON_FLAG_PLANNED 0x80000000
#endif

namespace {
const qint64 kBrightnessRefreshMs = 30000;

// 取得預設裝置的音量介面；呼叫端用完要 Release()。失敗回傳 nullptr。
IAudioEndpointVolume *endpoint(EDataFlow flow) {
    IMMDeviceEnumerator *enumerator = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                reinterpret_cast<void **>(&enumerator))))
        return nullptr;
    IMMDevice *device = nullptr;
    IAudioEndpointVolume *volume = nullptr;
    if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(flow, eMultimedia, &device)))
        device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void **>(&volume));
    if (device) device->Release();
    enumerator->Release();
    return volume;
}

void readEndpoint(EDataFlow flow, int *percent, bool *muted) {
    IAudioEndpointVolume *v = endpoint(flow);
    if (!v) return;
    float scalar = 0;
    BOOL m = FALSE;
    if (SUCCEEDED(v->GetMasterVolumeLevelScalar(&scalar))) *percent = std::clamp(static_cast<int>(scalar * 100.0f + 0.5f), 0, 100);
    if (SUCCEEDED(v->GetMute(&m))) *muted = m != FALSE;
    v->Release();
}

void writeEndpointVolume(EDataFlow flow, int percent) {
    IAudioEndpointVolume *v = endpoint(flow);
    if (!v) return;
    v->SetMasterVolumeLevelScalar(static_cast<float>(std::clamp(percent, 0, 100)) / 100.0f, nullptr);
    if (percent > 0) v->SetMute(FALSE, nullptr);   // 協定：大於 0 時一併取消靜音
    v->Release();
}

void writeEndpointMute(EDataFlow flow, bool muted) {
    IAudioEndpointVolume *v = endpoint(flow);
    if (!v) return;
    v->SetMute(muted ? TRUE : FALSE, nullptr);
    v->Release();
}

// 主螢幕的實體螢幕控制代碼（DDC/CI）。呼叫端用完要 DestroyPhysicalMonitors。失敗回傳空。
std::vector<PHYSICAL_MONITOR> primaryMonitors() {
    std::vector<PHYSICAL_MONITOR> list;
    const HMONITOR mon = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    DWORD count = 0;
    if (!mon || !GetNumberOfPhysicalMonitorsFromHMONITOR(mon, &count) || count == 0) return list;
    list.resize(count);
    if (!GetPhysicalMonitorsFromHMONITOR(mon, count, list.data())) list.clear();
    return list;
}

// 修飾鍵與主鍵的鍵名 -> 虛擬鍵碼。
WORD virtualKey(const QString &name) {
    static const QHash<QString, WORD> named{
        {"ctrl", VK_CONTROL},           {"shift", VK_SHIFT},          {"alt", VK_MENU},
        {"win", VK_LWIN},               {"enter", VK_RETURN},         {"esc", VK_ESCAPE},
        {"tab", VK_TAB},                {"space", VK_SPACE},          {"backspace", VK_BACK},
        {"delete", VK_DELETE},          {"home", VK_HOME},            {"end", VK_END},
        {"pageup", VK_PRIOR},           {"pagedown", VK_NEXT},        {"left", VK_LEFT},
        {"right", VK_RIGHT},            {"up", VK_UP},                {"down", VK_DOWN},
        {"printscreen", VK_SNAPSHOT},   {"volumemute", VK_VOLUME_MUTE}, {"volumeup", VK_VOLUME_UP},
        {"volumedown", VK_VOLUME_DOWN}, {"mediaplaypause", VK_MEDIA_PLAY_PAUSE},
        {"medianext", VK_MEDIA_NEXT_TRACK}, {"mediaprev", VK_MEDIA_PREV_TRACK}};
    const auto it = named.constFind(name);
    if (it != named.constEnd()) return it.value();
    if (name.size() == 1) return static_cast<WORD>(name[0].toUpper().unicode());   // 'A'–'Z'、'0'–'9' 的虛擬鍵碼等於字元碼
    if (name.startsWith(QLatin1Char('f'))) return static_cast<WORD>(VK_F1 + name.mid(1).toInt() - 1);
    return 0;
}

INPUT keyInput(WORD vk, bool up) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    // 這些鍵需要 extended 旗標，否則會被當成數字鍵盤的同碼鍵。
    const bool extended = vk == VK_LWIN || vk == VK_DELETE || vk == VK_HOME || vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT ||
                          vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN || vk == VK_SNAPSHOT;
    in.ki.dwFlags = (extended ? KEYEVENTF_EXTENDEDKEY : 0) | (up ? KEYEVENTF_KEYUP : 0);
    return in;
}

// ExitWindowsEx 與 SetSuspendState 需要關機權限。
bool enableShutdownPrivilege() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) return false;
    TOKEN_PRIVILEGES tp{};
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    bool ok = LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid) &&
              AdjustTokenPrivileges(token, FALSE, &tp, 0, nullptr, nullptr) && GetLastError() == ERROR_SUCCESS;
    CloseHandle(token);
    return ok;
}
}  // namespace

WinControl::WinControl() {
    // Qt 的 GUI 執行緒通常已初始化 COM；重複呼叫沒有害處（回 S_FALSE 或 RPC_E_CHANGED_MODE 都不影響使用）。
    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    m_comInit = SUCCEEDED(hr);
}

WinControl::~WinControl() {
    if (m_comInit) CoUninitialize();
}

void WinControl::refreshBrightness() {
    m_brightnessAge.start();
    m_brightnessKnown = true;
    m_brightness = 0;
    std::vector<PHYSICAL_MONITOR> mons = primaryMonitors();
    for (const PHYSICAL_MONITOR &m : mons) {
        DWORD lo = 0, cur = 0, hi = 0;
        if (GetMonitorBrightness(m.hPhysicalMonitor, &lo, &cur, &hi) && hi > lo) {
            m_brightness = static_cast<int>((cur - lo) * 100 / (hi - lo));
            break;
        }
    }
    if (!mons.empty()) DestroyPhysicalMonitors(static_cast<DWORD>(mons.size()), mons.data());
}

Levels WinControl::levels() {
    Levels lv;
    readEndpoint(eRender, &lv.volume, &lv.muted);
    readEndpoint(eCapture, &lv.mic, &lv.micMuted);
    if (!m_brightnessKnown || m_brightnessAge.hasExpired(kBrightnessRefreshMs)) refreshBrightness();
    lv.brightness = m_brightness;
    return lv;
}

void WinControl::setVolume(int percent) { writeEndpointVolume(eRender, percent); }
void WinControl::setMic(int percent) { writeEndpointVolume(eCapture, percent); }
void WinControl::setMicMuted(bool muted) { writeEndpointMute(eCapture, muted); }

void WinControl::setBrightness(int percent) {
    percent = std::clamp(percent, 0, 100);
    std::vector<PHYSICAL_MONITOR> mons = primaryMonitors();
    for (const PHYSICAL_MONITOR &m : mons) {
        DWORD lo = 0, cur = 0, hi = 0;
        if (GetMonitorBrightness(m.hPhysicalMonitor, &lo, &cur, &hi) && hi > lo)
            SetMonitorBrightness(m.hPhysicalMonitor, lo + static_cast<DWORD>(percent) * (hi - lo) / 100);
    }
    if (!mons.empty()) DestroyPhysicalMonitors(static_cast<DWORD>(mons.size()), mons.data());
    m_brightness = percent;   // 立刻反映，下次定時重讀才會以螢幕實際值為準
    m_brightnessKnown = true;
    m_brightnessAge.start();
}

void WinControl::sendKeys(const QStringList &names) {
    std::vector<WORD> keys;
    for (const QString &n : names) {
        const WORD vk = virtualKey(n);
        if (vk == 0) return;   // parseKeyCombo 已驗證，這裡只是保險
        keys.push_back(vk);
    }
    std::vector<INPUT> inputs;
    for (const WORD vk : keys) inputs.push_back(keyInput(vk, false));          // 依序按下（修飾鍵先）
    for (auto it = keys.rbegin(); it != keys.rend(); ++it) inputs.push_back(keyInput(*it, true));   // 反向放開
    SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
}

void WinControl::power(PowerAction action) {
    switch (action) {
    case PowerAction::Lock:
        LockWorkStation();
        return;
    case PowerAction::Sleep:
        enableShutdownPrivilege();
        SetSuspendState(FALSE, FALSE, FALSE);   // FALSE = 睡眠（不是休眠）
        return;
    case PowerAction::Shutdown:
        enableShutdownPrivilege();
        ExitWindowsEx(EWX_POWEROFF | EWX_FORCEIFHUNG, SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_FLAG_PLANNED);
        return;
    case PowerAction::Reboot:
        enableShutdownPrivilege();
        ExitWindowsEx(EWX_REBOOT | EWX_FORCEIFHUNG, SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_FLAG_PLANNED);
        return;
    case PowerAction::Logout:
        ExitWindowsEx(EWX_LOGOFF | EWX_FORCEIFHUNG, SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_FLAG_PLANNED);
        return;
    }
}
