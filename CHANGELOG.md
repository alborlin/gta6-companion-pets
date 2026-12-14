# Changelog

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
