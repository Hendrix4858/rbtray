# RBTray – AGENTS.md

## Build

- Visual Studio solution: `RBTray.sln` — two projects:
  - **RBTray.exe** (Application) — `RBTray.cpp` + `RBTray.h`
  - **RBHook.dll** (DynamicLibrary) — `RBHook.cpp`
- **Release only** (no Debug configs). Platforms: `x64` / `Win32` (outputs to `build/x64/` and `build/x86/` dirs).
- PlatformToolset `v143` (VS 2022), WindowsTargetPlatformVersion `10.0`.
- Open in VS or build via MSBuild:
  ```
  msbuild RBTray.sln /p:Configuration=Release /p:Platform=x64
  ```

## Run

```
RBTray.exe [--no-hook] [--exit]
```

- `--no-hook`: skip loading RBHook.dll; only the hotkey method works.
- `--exit`: signal the running instance to quit.
- RBHook.dll and `lang/` directory must be in the same directory as RBTray.exe.
- `lang/` is auto-copied to the output directory during build (via `CopyLangFiles` MSBuild target).

## Architecture

- RBTray.exe loads RBHook.dll at startup via `LoadLibrary` and calls `RegisterHook()`.
- RBHook.dll installs two global Windows hooks (`WH_MOUSE`, `WH_CALLWNDPROCRET`) to intercept:
  - Right-clicks on minimize buttons / title-bar Shift+right-click → posts `WM_ADDTRAY`.
  - Window show/destroy events → posts `WM_REFRTRAY`.
- Cross-process IPC: `PostMessage` with custom messages (`WM_ADDTRAY 0x0401`, `WM_REMTRAY 0x0402`, `WM_REFRTRAY 0x0403`, `WM_TRAYCMD 0x0404`) defined in `RBTray.h`.
- Max 64 tray items (`MAXTRAYITEMS 64` in `RBTray.cpp`).
- `WM_TASKBAR_CREATED` listener re-adds icons when Explorer restarts.

## Notable quirks

- **Hotkey (Ctrl+Alt+Down) is commented out** — `RegisterHotKey`/`UnregisterHotKey` calls in `WinMain` are disabled as of commit `fd1c35e`. `--no-hook` mode has no effect currently.
- No tests, no CI, no linter, no formatter config in the repo.
- CHANGELOG follows Keep a Changelog / SemVer.
