# Changelog

## 0.1.1 — 2026-12-14

### Fixed

- Crash during early init on Larp-Ayran (process died right after `Mod companion-pets loaded`; log only start banner).
- **DllMain is now a C file that only `CreateThread`s** — no waits, LoadLibrary, hooks, or scans under the loader lock (Larp runs `mods::load_all` on the main thread before `run::run`).
- **Never treat `larp.exe` / temporary `victory.exe` host rename as the game.** Wait for Scarlett title: `larp-image-*` / `victory-image-*` / `darner-image-*` or PDB `game_scarlett_master.pdb`.
- Removed UTF-8 `fprintf` `%ls` logging (v0.1.0 AV candidate); every line open/append/`FlushFileBuffers`/close.
- SEH around every init step; VEH logs `code` + `module+offset` for faults inside this DLL, then stands down.
- Fail-soft when Scarlett/layer image or pdata handlers are missing (`unsupported build` — retail-PC ViceHook patterns may not apply).

### Added

- Kill switch: `Disable=1` / `COMPANION_PETS_DISABLE=1`.
- Safe mode: `SafeMode=1` / `COMPANION_PETS_SAFE=1` — probe & log only, never hook.
- `BootDelay` / `ImageWait` / `TitleSettle` (+ `COMPANION_PETS_BOOT_DELAY`).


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
