# Changelog

## 0.1.1 — 2026-12-14

### Fixed

- Crash during early init on Larp-Ayran (process died before `found game image`).
- **Never treat `larp.exe` as the game image.** Larp loads `mods\*.dll` via `LoadLibraryW` *before* mapping the title as `larp-image-*.dll`; scanning/hooking the host exe is unsafe.
- DllMain only starts a worker thread; scan/hook wait for boot delay + layer image.
- SEH around every init step; VEH logs exception code + `module+offset` and disables the mod when the fault IP is inside this DLL.
- Log every line with open/append/`FlushFileBuffers`/close (no buffered `fprintf` `%ls` path).

### Added

- Kill switch: `companion-pets.ini` `Disable=1` or env `COMPANION_PETS_DISABLE=1`.
- Safe mode: `SafeMode=1` / `COMPANION_PETS_SAFE=1` — probe & log only, never hook.
- `BootDelay` / `ImageWait` (and `COMPANION_PETS_BOOT_DELAY`) for boot timing.
- Fail-soft when layer image / natives / patterns are missing (`unsupported build`).

## 0.1.0 — 2026-12-14

### Added

- Standalone `companion-pets.dll` for Larp `mods\` (C++, x64, MinHook + embedded invoker).
- Adopt dog/cat + breed + name; follow; vehicle passenger; attack aim/target; hunger/affection; feed/pet.
- TR/EN overlay menu (F6) and hotkeys (F8, Numpad 1–7).
- Persistence in `mods\companion-pets\pets.json` (never game saves).
- Windows CI build + release artifact workflow.
- Research notes: Larp LoadLibrary-only loader; ViceHook/WorldSmith/ScriptHook-VI native path.

### Cut

- Fetch / true sit animation / in-game hardware validation.
- VISE/Luau path (remains on PR #1 only).
