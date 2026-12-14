# Changelog

## 0.1.4 — 2026-12-14

### Fixed

- Dropped invalid `crm_cat_shorthairamerican_m_01` (not in cdimage); hide other invalid breeds via `IS_MODEL_VALID` / `IS_MODEL_IN_CDIMAGE` when natives are ready.
- Vehicle passenger: enter was marked complete before the pet sat — now `TASK_ENTER_VEHICLE` when close, **`SET_PED_INTO_VEHICLE` warp** on timeout/far, leave + warp-out, verbose veh logs.

### Added

- **Carry** (Numpad 8 / menu): attach small pets (cats, Chihuahua/Maltese/Yorkie) to player chest bone; large dogs show “too big”; auto-drop then seat when entering a vehicle.
- **Teleport** when farther than `TeleportDistance` (ini, default 50 m) or stuck — warp behind player using ground/safe coords. Skips while carried or in a vehicle.

## 0.1.3 — 2026-12-14

### Fixed

- Spawned peds had collision but were **invisible** — human test *and* F8 dogs (`crm_dog_*`): early unpin at status=5 before drawable ready.
- Menu Enter spam created multiple test peds within ~1 s — **1 s debounce** + one-at-a-time + orphan cleanup.

### Changed

- Human test model: `ambient_malebody` (fallback `ambient_femalebody`) instead of `player_story000_00`.
- After status=5: keep task **pinned**, apply `SET_ENTITY_VISIBLE` / alpha / component candidates, wait `IS_PED_READY_TO_RENDER`, then unpin. Same path for F8 pets.
- Dog fallbacks lead with `cmp_chop_m_00`. Verbose visibility diagnostics each spawn.

## 0.1.2 — 2026-12-14

### Fixed

- F8 spawn stuck at `spawn_begin: task pinned`: Scarlett needs **`REQUEST_MODEL` / `HAS_MODEL_LOADED`** before `VI_CREATE_PED_ASYNC`. Verbose spawn + dog fallbacks + menu **Test: spawn human**.
- Overlay UTF-8 `DrawTextW`; no window title steal.

## 0.1.1 — 2026-12-14

### Fixed

- Crash-safe DllMain / Scarlett wait / SEH / SafeMode.

## 0.1.0 — 2026-12-14

### Added

- Standalone `companion-pets.dll` for Larp `mods\`.
