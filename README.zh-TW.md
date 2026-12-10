# riserbot-desktop

[English](README.md) | 繁體中文

[RiserBot](https://github.com/the-riser-bot/riserbot)（以 Raspberry Pi CM4 為核心的螢幕增高架桌面助理）的桌面端。RiserBot.Desktop 是 C++ / Qt 6 Quick 的系統匣程式，向 Pi 回報電腦狀態，並執行 Pi 送來的控制指令（音量、亮度、麥克風、快捷鍵、電源、快速啟動）。目前只支援 Windows。

## 取得程式碼
共用 UI 資源與協定 schema 是 git submodule：
```bash
git clone --recursive https://github.com/the-riser-bot/riserbot-desktop.git
```
如果 clone 時沒加 `--recursive`，執行 `git submodule update --init`。

## 桌面端（Windows）
需要 Qt 6.5+ 與 Qt WebSockets（以 6.8.3 MinGW 驗證）。在 repo 根目錄用 PowerShell：
```powershell
.\scripts\dev.ps1                 # 建置並執行
.\scripts\dev.ps1 -Test -NoRun    # 建置並測試
.\scripts\deploy.ps1              # 打包成 dist\ 下的 zip
```
腳本預設在 `C:\Compiler\Qt` 找 Qt `6.8.3`；可用 `RISERBOT_QT_ROOT`／`RISERBOT_QT_VER` 指定。

輸入 Pi 的主機、埠和 token（8–63 個可列印 ASCII 字元，與 Pi `config.json` 的 `agent.token` 相同）。關閉視窗後程式留在系統匣繼續回報，從匣選單結束；同時只會執行一個。token 以明文存在 Windows 登錄檔。沒有 Pi 時，執行 `build\mingw\fake-agent-server.exe`（埠 8000、token `dev-token-1234`），主機填 `127.0.0.1`。

## 通訊
- 桌面端 → riserbotd：`ws://riserbot.local:8000/ws/agent`（目前用預先共用的 token，配對尚未實作；請在 riserbotd 停止時於 Pi 的 `/etc/riserbot/config.json` 設定 `"agent.token"`，見 [backend-agent-channel.md](https://github.com/the-riser-bot/riserbot/blob/master/docs/backend-agent-channel.md)）
- 桌面端 → `GET/POST http://riserbot.local:8000/api/config`，帶 `Authorization: Bearer <token>`
- riserbotd → PC：WoL magic packet（UDP 廣播）

## 目錄
| 目錄 | 內容 |
|---|---|
| `agent-core/` | 協定、連線、控制指令、快速啟動清單；不用平台 API |
| `app/` | Qt Quick 介面、系統匣、ViewModel、翻譯 |
| `platform/` | 平台程式要實作的介面 |
| `platform-win/` | 這些介面的 Windows 實作 |
| `tests/` | 單元測試 |
| `tools/fake-agent-server/` | 假的 riserbotd，供測試與手動使用 |
| `external/contracts/` | submodule：[riserbot-contracts](https://github.com/the-riser-bot/riserbot-contracts)，協定 JSON schema |
| `external/ui-common/` | submodule：[riserbot-ui-common](https://github.com/the-riser-bot/riserbot-ui-common)，與 Pi UI 共用的配色、圖示、字型和 `Singleton.h` |

## 相關 repo
- [riserbot](https://github.com/the-riser-bot/riserbot)：總覽與文件
- [riserbot-frontend](https://github.com/the-riser-bot/riserbot-frontend)：Pi UI
- [riserbot-backend](https://github.com/the-riser-bot/riserbot-backend)：riserbotd，本程式連線的 Pi 服務
