// 電腦控制的平台介面（plan.md §4、F2）：音量、麥克風、螢幕亮度、按鍵、電源。各作業系統在 platform-<os>/ 實作，
// agent-core 只依賴本檔。所有方法都在主執行緒呼叫。
#ifndef RISERBOT_PLATFORM_ICONTROL_H_
#define RISERBOT_PLATFORM_ICONTROL_H_

#include <QStringList>

// 目前的音量與亮度，同 agent.schema.json 的 levels。讀不到的項目填 0。
struct Levels {
    int volume = 0;        // 預設輸出裝置，0–100
    int brightness = 0;    // 螢幕亮度，0–100；讀不到為 0
    bool muted = false;
    int mic = 0;           // 預設輸入裝置，0–100
    bool micMuted = false;
    bool operator==(const Levels &o) const {
        return volume == o.volume && brightness == o.brightness && muted == o.muted && mic == o.mic && micMuted == o.micMuted;
    }
    bool operator!=(const Levels &o) const { return !(*this == o); }
};

enum class PowerAction { Shutdown, Sleep, Reboot, Logout, Lock };

class IControl {
public:
    virtual ~IControl() = default;
    // 讀目前的值。可以快取慢的項目（例如 DDC/CI 亮度），但自己做的修改要立刻反映。
    virtual Levels levels() = 0;
    // 0–100。音量與麥克風大於 0 時同時取消靜音。
    virtual void setVolume(int percent) = 0;
    virtual void setBrightness(int percent) = 0;
    virtual void setMic(int percent) = 0;
    virtual void setMicMuted(bool muted) = 0;
    // 按下組合鍵。names 已由 parseKeyCombo() 驗證：修飾鍵在前（ctrl shift alt win），最後一個是主鍵。
    virtual void sendKeys(const QStringList &names) = 0;
    virtual void power(PowerAction action) = 0;
};

#endif  // RISERBOT_PLATFORM_ICONTROL_H_
