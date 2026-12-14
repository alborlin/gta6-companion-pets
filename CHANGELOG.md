# Changelog

## 0.1.2 — 2026-12-14

### Fixed

- F8 spawn stuck at `spawn_begin: task pinned`: Scarlett needs **`REQUEST_MODEL` / `HAS_MODEL_LOADED`** before `VI_CREATE_PED_ASYNC` (ViceHook spawnlab). Verbose per-step spawn logging + dog model fallbacks + menu **Test: spawn human**.
- Spawn driven only from elected script-thread `pet_tick` → `spawn_tick` (queue on keypress).
- Overlay no longer titles itself `CompanionPets` / renames the game window; empty tool-window title + restore guard.
- Turkish menu glyphs: UTF-8 source (`/utf-8`), `MultiByteToWideChar(CP_UTF8)` + `DrawTextW` + Segoe UI.

### Added

- CI `tools/check_i18n_utf8.py` (UTF-8↔UTF-16 round-trip + no DrawTextA).
- Key-press logging (`key F6`, `key F8`, …).

## 0.1.1 — 2026-12-14

### Fixed

- Crash during early init on Larp-Ayran (process died right after `Mod companion-pets loaded`; log only start banner).
- DllMain is C `CreateThread` only; wait for Scarlett `larp-image-*` / `game_scarlett_master.pdb`.
- Flushing log; SEH/VEH; kill switch + SafeMode.

## 0.1.0 — 2026-12-14

### Added

- Standalone `companion-pets.dll` for Larp `mods\` (C++, x64, MinHook + embedded invoker).
