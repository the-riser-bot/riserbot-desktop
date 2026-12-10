# riserbot-desktop

[English](README.md) | [繁體中文](README.zh-TW.md)

The desktop agent of [RiserBot](https://github.com/the-riser-bot/riserbot), a monitor-riser desktop assistant built around a Raspberry Pi CM4. RiserBot.Desktop is a C++ / Qt 6 Quick tray app that reports PC status to the Pi and carries out its control commands (volume, brightness, mic, hotkeys, power, quick launch). Windows only for now.

## Get the code
The shared UI assets and the protocol schemas are git submodules:
```bash
git clone --recursive https://github.com/the-riser-bot/riserbot-desktop.git
```
If you cloned without `--recursive`, run `git submodule update --init`.

## Desktop agent (Windows)
Needs Qt 6.5+ with Qt WebSockets (verified with 6.8.3 MinGW). From the repo root, in PowerShell:
```powershell
.\scripts\dev.ps1                 # build and run
.\scripts\dev.ps1 -Test -NoRun    # build and test
.\scripts\deploy.ps1              # package as a zip in dist\
```
The script looks for Qt in `C:\Compiler\Qt`, version `6.8.3`; override with `RISERBOT_QT_ROOT` / `RISERBOT_QT_VER`.

Enter the Pi host, port and token (8-63 printable ASCII characters, same as `agent.token` in the Pi's `config.json`). Closing the window keeps the agent in the system tray; quit from the tray menu. Only one instance runs. The token is stored in plain text in the Windows registry. Without a Pi, run `build\mingw\fake-agent-server.exe` (port 8000, token `dev-token-1234`) and connect to `127.0.0.1`.

## Communication
- Desktop agent → riserbotd: `ws://riserbot.local:8000/ws/agent` (pre-shared token for now, pairing not implemented; set `"agent.token"` in the Pi's `/etc/riserbot/config.json` while riserbotd is stopped, see [backend-agent-channel.md](https://github.com/the-riser-bot/riserbot/blob/master/docs/backend-agent-channel.md))
- Desktop → `GET/POST http://riserbot.local:8000/api/config` with `Authorization: Bearer <token>`
- riserbotd → PC: WoL magic packet (UDP broadcast)

## Directories
| Directory | Contents |
|---|---|
| `agent-core/` | Protocol, connection, control commands, quick-launch list; no platform APIs |
| `app/` | Qt Quick GUI, tray icon, view models, translations |
| `platform/` | Interfaces the platform code implements |
| `platform-win/` | Windows implementation of those interfaces |
| `tests/` | Unit tests |
| `tools/fake-agent-server/` | Fake riserbotd for tests and manual use |
| `external/contracts/` | Submodule: [riserbot-contracts](https://github.com/the-riser-bot/riserbot-contracts), the protocol JSON schemas |
| `external/ui-common/` | Submodule: [riserbot-ui-common](https://github.com/the-riser-bot/riserbot-ui-common), palette, icons, fonts and `Singleton.h` shared with the Pi UI |

## Related repos
- [riserbot](https://github.com/the-riser-bot/riserbot): overview and docs
- [riserbot-frontend](https://github.com/the-riser-bot/riserbot-frontend): Pi UI
- [riserbot-backend](https://github.com/the-riser-bot/riserbot-backend): riserbotd, the Pi service this agent connects to
