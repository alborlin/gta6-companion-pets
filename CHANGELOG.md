# Changelog

## 1.0.2 — 2026-12-14

Gameplay fixes for attack & vehicle seating, plus a cute GDI+ overlay redesign.

### Fixed

- **Attack (Num4):** robust target acquisition (free-aim → player target → nearest ped ahead/nearby). Rejects player/self/dead/non-ped. Uses `TASK_GO_TO_ENTITY` then `TASK_COMBAT_PED`, re-issues while the target moves, returns to follow on loss/death/timeout. Full logging of target handle, coords, distance, and tasks. No target → keep following (no random run-off).
- **Vehicle passenger:** animals skip unreliable `TASK_ENTER_VEHICLE`. Warp tries seats `-2,0..5` and **only** marks seated after `IS_PED_IN_VEHICLE` / confirm. Attempt backoff (max 4, 2.5s cooldown) — never spam every tick. Fallback: attach hitch to vehicle bone, then hide/escort until player exits. `in_vehicle` state stays consistent with reality.
- **Menu Enter:** every Left/Right/Enter action logs what changed or why it was refused.

### Added

- **Cute overlay UI (GDI+):** pastel banner with paw/dog/cat icons, per-row vector icons, rounded selection highlight, soft translucent panel + shadow, DPI-aware fonts. Mini HUD is a corner pill/card (icon, name, state/breed, `F6 Menu`). Per-pixel alpha via `UpdateLayeredWindow`; redraw on change (~20 Hz cap). Original geometric icons (no third-party art).
- Docs mockup: `docs/ui-mockup.png`.

## 1.0.1 — 2026-12-14

Hang-on-load fix when other mods (e.g. worldsmith / optiscaler) are present, plus safer hotkeys and release packaging.

### Fixed

- **Load hang / deadlock:** overlay no longer grabs another mod's HWND (e.g. `worldsmith_menu`). Capture requires this process, visible top-level game window; foreign mod windows (title/class/module under `mods\`) are rejected. Retries until the real game window appears.
- **Non-blocking Win32:** overlay layout uses `SWP_ASYNCWINDOWPOS | SWP_NOACTIVATE`; title restore uses `PostMessage` (never `SendMessage` / sync `SetWindowText` to foreign windows). `SetWindowPos` runs only on the overlay thread — not from the `PLAYER_PED_ID` tick.
- **Breed validity:** deferred until `PLAYER_PED_ID` returns a valid ped **and** the game HWND exists for several consecutive script ticks (bootstrap-thread natives were no-ops and permanently hid every breed).
- **Hotkeys:** `GetAsyncKeyState` only while the captured game window is foreground (WndProc subclass skipped — unsafe with other mods). Reduces antivirus “keylogger” false positives.

### Added

- Release zip includes `companion-pets.ini` (defaults); ini is also a separate release asset.
- README note: antivirus false positive — no networking, no keystroke logging, hotkeys only, source is public.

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
