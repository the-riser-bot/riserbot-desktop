// Windows 電腦控制（plan.md §4、F2）。實作 IControl：音量與麥克風走 Core Audio（預設輸出／輸入裝置），
// 螢幕亮度走 DDC/CI（dxva2，主螢幕），按鍵用 SendInput，電源用 ExitWindowsEx／SetSuspendState／LockWorkStation。
// 本檔不含任何 Windows 標頭。
//
// 限制：筆電內建螢幕沒有 DDC/CI，亮度會回報 0 且設定無效（要走 WMI，尚未做）。
#ifndef RISERBOT_PLATFORMWIN_WINCONTROL_H_
#define RISERBOT_PLATFORMWIN_WINCONTROL_H_

#include "IControl.h"

#include <QElapsedTimer>

class WinControl : public IControl {
public:
    WinControl();
    ~WinControl() override;

    WinControl(const WinControl &) = delete;
    WinControl &operator=(const WinControl &) = delete;

    Levels levels() override;
    void setVolume(int percent) override;
    void setBrightness(int percent) override;
    void setMic(int percent) override;
    void setMicMuted(bool muted) override;
    void sendKeys(const QStringList &names) override;
    void power(PowerAction action) override;

private:
    // DDC/CI 很慢（每次幾十毫秒以上），所以亮度只在啟動、自己設定之後、以及每 30 秒讀一次。
    void refreshBrightness();

    int m_brightness = 0;
    bool m_brightnessKnown = false;
    QElapsedTimer m_brightnessAge;
    bool m_comInit = false;
};

#endif  // RISERBOT_PLATFORMWIN_WINCONTROL_H_
