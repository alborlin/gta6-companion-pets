# Changelog

## 1.0.0 — 2026-12-14

First clean stable DLL release for Larp / Scarlett 1.0.2.1.

### Added

- F6 toggles the **full menu**; while closed, only a compact corner **HUD** (name, state, `F6` hint) is shown. Toasts flash briefly then fade.
- Ini **`ShowHud=1`** (set `0` to hide the mini HUD). Esc closes the menu. `Tab` switches TR/EN even with the menu closed.
- Multi-language docs: `README.md` (EN), `README.tr.md`, `README.zh-CN.md`.
- Windows version resource (`1.0.0`) + CMake `VERSION 1.0.0`.

### Included from 0.1.x

- Crash-safe boot, `REQUEST_MODEL` spawn, visibility / `IS_PED_READY_TO_RENDER`, Enter debounce
- Vehicle passenger (`TASK_ENTER_VEHICLE` + `SET_PED_INTO_VEHICLE` warp), Numpad8 carry, far teleport (`TeleportDistance`)
- Invalid breed filter (`crm_cat_shorthairamerican_m_01` removed)

## 0.1.4 — 2026-12-14

Vehicle passenger fix + warp, carry (N8), teleport, hide invalid breeds.

## 0.1.3 — 2026-12-14

Invisible ped fix: keep pin after status=5, visibility natives, ambient human test, debounce.

## 0.1.2 — 2026-12-14

`REQUEST_MODEL` before async create; UTF-8 overlay; verbose spawn logs.

## 0.1.1 — 2026-12-14

Crash-safe DllMain / Scarlett wait / SEH / SafeMode.

## 0.1.0 — 2026-12-14

Initial standalone `companion-pets.dll` for Larp `mods\`.
