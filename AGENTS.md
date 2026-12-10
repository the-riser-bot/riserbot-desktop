# AGENTS.md

`riserbot-desktop` is RiserBot.Desktop, the C++ / Qt 6 Quick tray app on the PC that talks to `riserbotd` on the Raspberry Pi over WebSocket + JSON.
These rules apply to every contributor, human or AI.

## Read first

- Overview and build: [README.md](README.md)
- Architecture and specs: [plan.md](https://github.com/the-riser-bot/riserbot/blob/master/docs/plan.md) §2–6
- Coding style: [coding-style.md](https://github.com/the-riser-bot/riserbot/blob/master/docs/coding-style.md)
- Decisions and current status: [history.md](https://github.com/the-riser-bot/riserbot/blob/master/docs/history.md)

## Build and test

Windows, PowerShell (run `git submodule update --init` first if `external/` is empty):

```powershell
.\scripts\dev.ps1                 # build and run
.\scripts\dev.ps1 -Test -NoRun    # build and test
```

Without a Pi, run `build\mingw\fake-agent-server.exe` and connect to `127.0.0.1` (see README).

## Workflow

1. **Understand before implementing.** Read the relevant parts of plan.md; after analysis, give the options for *how* to implement it plus a recommendation.
2. **State the impact.** Check history.md and say which existing parts will change and which features may be affected.
3. **Triage who does it.** The project is also for the contributor to learn, so for every item decide the owner and say so before touching files:
   - **Simple** (about one file and a few lines: reorder a list, swap a constant, change a string; no new behaviour, protocol or hardware): do **not** edit. Give the contributor the file and location, a before/after snippet, how to check it (`dev.ps1`) and which doc line to update. Review it when they ask.
   - **Hard** (several files, new behaviour, platform-specific causes, protocol, hardware): the agent assesses impact, gives options and a recommendation, then implements most of it.
   - **Hand back the remainder.** Of a hard item, leave one small, self-contained piece (a new string and its translation, a doc entry, a small component, a check on real hardware) to the contributor, with the same how-to as a simple item.
   - If the contributor says "just do it" for an item, the agent does it.
4. **Small changes** (layout tweaks, text, buttons): reuse existing components; don't add a parallel implementation.
5. **Large changes** (new features, protocol, hardware interfaces): update plan.md or the schema first, then implement; UI follows MVVM.
6. **Self-review after implementing:** anything redundant? Does it follow the rules below? Can it be simpler?
7. **Stop on problems.** Report what happened and offer two choices: continue (list the ways and let the contributor pick) or stop for now (commit progress and record the problem).

## Where to change things

- Protocol: only edit schemas in [riserbot-contracts](https://github.com/the-riser-bot/riserbot-contracts), then update the `external/contracts` submodule here. UI, backend and desktop implement from them.
- Palette, icons, fonts and `Singleton.h`: edit them in [riserbot-ui-common](https://github.com/the-riser-bot/riserbot-ui-common), then update the `external/ui-common` submodule here.
- State is sent as codes; text is translated in QML with `qsTr()`. Update `app/i18n/riserbot_desktop_zh_TW.ts` (and English) with every new string.
- Never put tokens or other secrets in code or commits.

## Coding style

Follow [coding-style.md](https://github.com/the-riser-bot/riserbot/blob/master/docs/coding-style.md): file layout (`.h`/`.cpp`), naming, formatting, and comments (every source file starts with a flowchart). Update that file, not this one, when a rule changes.

## Ground rules

- Current contracts are plan.md and riserbot-contracts; history.md is a record, not requirements.
- List settings that are "stored but not yet effective" and anything not verified on real hardware; don't call them done.
- A commit title is not proof of verification; record results in history.md (in `riserbot`) with the environment (PC with fake agent server / Pi hardware).
- Check licences before adding libraries, fonts or assets.
- When behaviour changes, update the matching doc in the same change.
- One commit per finished item when a request has several items.
