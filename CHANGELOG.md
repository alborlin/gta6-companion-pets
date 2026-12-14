# Changelog

## 1.0.4-test10 — 2026-12-14

Test build only (no merge/tag/release). Remap summon/dismiss off F8.

### Changed

- **Summon / dismiss hotkey:** `F8` removed entirely. Among F-keys only `F6` (menu) remains. Summon/dismiss is **Numpad0** (`VK_NUMPAD0`); Num1–8 unchanged; Num9 stays unused. Same `PetOp` lock/cooldown on Num0; F6 menu summon/dismiss row unchanged.
- **Hints / i18n:** TR/EN `help_keys` and README/ini hotkey docs say Num0 instead of F8.

## 1.0.4-test9 — 2026-12-14

Test build only (no merge/tag/release). Fix Americas FG-title gate deadlock found by test8 watchdog.

### Fixed

- **Game freeze / hang minidump (ROOT CAUSE):** `refresh_fg_title_gate` / `overlay_game_foreground` no longer call `GetWindowTextW` on a foreign HWND. That API does cross-thread `SendMessage(WM_GETTEXT)` and deadlocks when the game window thread waits on the script thread (our `PLAYER_PED_ID` hook). Title reads use `InternalGetWindowText` (no message) or HWND/PID match vs the captured game window. Gate is computed only on the overlay thread and published via `std::atomic<bool>`; the script thread only reads the atomic + `GetForegroundWindow()` / same-PID.
- **HUD `hud_disabled` with ShowHud=1:** `pet_init` forces `settings.hud=true` when ini `ShowHud=1` overrides a stale `pets.json` `hud=false`; `pet_apply_config` runs after settings load so the AND is correct.

### Kept

- test8 hang watchdog + hang minidump. HUD always-on when enabled. Fetch removed. UEF-only crash dump.

## 1.0.4-test8 — 2026-12-14

Test build only (no merge/tag/release). Hang diagnostics + HUD visibility + overlay lock audit.

### Fixed

- **Hang after menu close / F8 silent death:** overlay paint no longer holds its mutex across `ShowWindow`/`SetWindowPos`/`logf` (deadlock window with script-tick `logi` → overlay lock). Hide/show via `SetWindowPos` + `SWP_ASYNCWINDOWPOS|SWP_NOACTIVATE` only.
- **HUD invisible with FG match:** HUD draws whenever `ShowHud`/settings HUD is on and the FG gate is ON — even with no live pet / empty name (shows Companion + status + F6 hint). Logs `hud: visible/hidden reason=...` on each change.
- **Watchdog:** background thread every 500 ms; if script or overlay heartbeat stalls >2 s, sync-log `HANG script|overlay stalled N ms`, SuspendThread + GetThreadContext (RIP as module+offset + top stack qwords), ResumeThread; repeat every 2 s while stalled (max 10). One hang minidump on first detection.

### Kept

- Fetch removed (test7). Safer F8 dismiss + pin/unpin. UEF-only crash dump (no vectored-continue).

## 1.0.4-test7 — 2026-12-14

Test build only (no merge/tag/release). Remove fetch; fix crash spam; safer F8 dismiss.

### Removed

- **Fetch / Give ball** entirely: `FetchHotkey`/Numpad9, menu row, prop validation, object-spawn path, and all ball code. No fetch path is reachable.

### Fixed

- **Crash-reporting spam:** removed `AddVectoredContinueHandler` (first-chance 0xC0000005 from larp-image-* produced dozens of minidumps and stalled the game). Only `SetUnhandledExceptionFilter` writes **one** `MiniDumpNormal` dump per session. VEH no longer logs first-chance AVs whose fault address is outside companion-pets.dll. Sync `logi` for rare events kept.
- **F8 dismiss crash:** save the real CREATE_PED pin handle and keep the ped pinned until dismiss; unpin with that handle **before** `DELETE_ENTITY`. Dismiss is staged: `CLEAR_PED_TASKS` → `SET_ENTITY_AS_MISSION_ENTITY` → clear refs this tick; unpin + delete on the next tick; require several consecutive `DOES_ENTITY_EXIST=0` frames (do not trust same-frame gone). Gate all pet cmds/AI on `PetOp` so nothing touches the handle after clear refs. FOLLOW log now prints both pet and player `(a,b)`.

## 1.0.4-test6 — 2026-12-14

Test build only (no merge/tag/release). Rapid F8 crash + Numpad9 hard-crash hardening.

### Fixed

- **Rapid F8 crash:** pet op state machine `Idle→Spawning→Ready` / `Ready→Dismissing→Cooldown→Idle`; F8/menu summon-dismiss/breed/fetch gated by op lock; dismiss waits `DOES_ENTITY_EXIST` false or 3 s then 1.5 s cooldown; post-spawn 1.5 s before dismiss; HUD `Bekle…` / `Please wait`; clear all runtime refs before `SET_MISSION`+`DELETE_PED` on the script thread; full entity `{a,b}` compare.
- **Numpad9 fetch hard-crash (empty log after world online):** hotkey only sets a request flag; all natives run on the script tick. Lazy prop validation one model/tick; `REQUEST_MODEL` + wait `HAS_MODEL_LOADED` across ticks; `CREATE_OBJECT` networked=false/script=true; skip unverified `ATTACH_ENTITY_TO_ENTITY` — place with `SET_ENTITY_COORDS_NO_OFFSET` and follow hand/mouth each tick. Weapon-collection give disabled (likely hard-fail). Fetch requires Ready + same op lock/cooldown as summon/dismiss.
- **Logging:** rare important events (keys, fetch steps, summon/dismiss, new-entity natives) write synchronously via `WriteFile` without `FlushFileBuffers` so the OS cache survives process death; high-frequency per-tick lines stay async. `SetUnhandledExceptionFilter` + `AddVectoredContinueHandler` write `mods\companion-pets-crash-<time>.dmp` (`MiniDumpWriteDump`, `MiniDumpNormal`).

## 1.0.4-test5 — 2026-12-14

Test build only (no merge/tag/release). F8 summon hang fix + async log.

### Fixed

- **F8 summon hang:** ped `spawn_tick` / poll path matches v1.0.3; root cause was synchronous `FlushFileBuffers` (open/write/flush/close per line) on the elected script thread during spawn poll, stalling frames so `VI_CREATE_PED_ASYNC` never left status=3. Logger now queues in memory; a background thread writes+flushes ~100 ms; `log_flush_sync` only from the VEH crash handler.
- **Overlay dirty spam:** HUD/menu setters no-op when unchanged; menu lines pushed only while F6 is open so HWND sizes from real row content (`compute_menu_geom`), not the 280×96 HUD pill. Restored `SWP_ASYNCWINDOWPOS`.

## 1.0.4-test4 — 2026-12-14

Test build only (no merge/tag/release). Stability + fit-on-screen menu.

### Fixed

- **Black screen / freeze:** reverted full-client layered overlay. Menu HWND is content-sized again, positioned inside the game client (origin + margin). `SetWindowPos` only when the rect changes; overlay-thread only; no parent/`AttachThreadInput`.
- **Menu too tall:** height clamped to ~90% of game client; width clamped to client; row/font scale from `client_h/40`. Overflow uses a scrolling visible-row window that follows the cursor with ▲/▼ indicators.
- **Fetch give crash:** CREATE_OBJECT only via script-thread `object_spawn_tick`; log+flush before each attach native; entity-handle checks; hand bone fallback; give debounce (ignore while pending).
- **World-ready hitch:** fetch prop/weapon validation is lazy and spread across ticks (not 26 checks in one tick).
- **Logger:** every line `FlushFileBuffers`; append-only session header (never truncate/delete on start).

## 1.0.4-test3 — 2026-12-14

Test build only (no merge/tag/release). Overlay size fix (superseded — caused black screen).

### Fixed

- **Overlay menu size (reverted in test4):** full-client layered HWND approach — caused black screen / freeze on RONIN.

## 1.0.4-test2 — 2026-12-14

Test build only (no merge/tag/release). Fetch + overlay focus fix.

### Fixed

- **Fetch props/weapons:** replaced GTA V names with Scarlett `prop_am_*` / `weapon_sports_*` candidates from vi-data dumps; runtime VALID log at world-ready; prop-hand + impulse throw fallback when weapon give fails.
- **Overlay alt-tab:** show overlay / accept hotkeys only when FG window title contains `OverlayWindowMatch` (default `Americas`); empty = always show. Re-check ~200 ms.

## 1.0.4-test — 2026-12-14

Test build only (no merge/tag/release). Fetch ball gameplay.

### Added

- **Fetch / Give ball:** menu `Top ver` / `Give ball` + configurable `FetchHotkey` (default Numpad 9). Runtime-validates ball weapon/prop hashes; prefers throwable weapon give/equip, falls back to hand-attached ball prop + throw velocity. Pet runs to landed ball, mouth-bone attach, returns to player, loop. Cancels on dismiss / vehicle / attack / carry / 20 s timeout. Never triggers attack; owner-safety guard unchanged. Logs: `fetch: give ball`, `fetch: thrown at`, `fetch: landed`, `fetch: pet picked up`, `fetch: returned`.
- Object spawn path (`VI_CREATE_OBJECT_ASYNC` / pin-poll) for ball props.

## 1.0.3 — 2026-12-14

Stable release: cabin hitch, lethal attack, alligator species, owner-safety, language persistence.

### Fixed

- **Vehicle cabin hitch:** seat/chassis bone with centreline cabin offset (`VehSeatOffsetX/Y/Z`, 0 = auto). Collision off while attached; logs bone/offset/final pos.
- **Attack lethal:** combat ability/attributes + melee DPS (`AttackLethal` / `AttackDps`). No 2 s reissue spam in melee; return to follow on death.
- **Menu height:** panel height from item count + banner/footer/padding so the last row is not clipped.
- **Never attack owner:** companion/respect relationship both ways, player group member, owns-animal, `CAN_ATTACK_FRIENDLY` off; blocking stays on; per-tick guard resets owner-targeted combat.
- **Attack filter:** never selects the player, player vehicle, or our pets.
- **Duplicate spawn:** dismiss leftovers before summon; replace safely on spawn OK.
- **Language preference:** removed global Tab hotkey (weapon-wheel conflict); language only from F6 menu; immediate `pets.json` save; loaded before first HUD/menu draw.

### Added

- **Alligator** species (TR Timsah / EN Alligator / zh 鳄鱼): `a_c_alligator_01`, `crr_alligator_american_m_00/01/02`, `crr_alligator_legendary_m_00`. No vehicle enter (teleport-follow).
- **Carry any size** — size gate removed; attach offset scales for large pets / alligator.

## 1.0.3-test2 — 2026-12-14

Owner-safety hotfix (pre-release).

### Fixed

- **Never attack owner:** companion relationship (Companion/Respect both ways with `PLAYER` and the player's current group), `SET_PED_AS_GROUP_MEMBER`, `SET_PED_OWNS_ANIMAL`, `SET_CAN_ATTACK_FRIENDLY` off, targetting flags. `SET_BLOCKING_OF_NON_TEMPORARY_EVENTS` stays on. Combat attributes only while an attack command is active; safe defaults restored on follow. Per-tick guard: if the pet's target is the player/vehicle → `CLEAR_PED_TASKS_IMMEDIATELY`, reissue follow, log `guard: pet targeted owner — reset`.
- **Attack filter:** never selects the player, the player's vehicle, or another of our pets.
- **Duplicate spawn:** summoning always dismisses/clears any leftover ped before a new spawn; `finish_spawn_ok` replaces an existing handle safely.

## 1.0.3-test — 2026-12-14

Test build. Cabin hitch, lethal attack, dynamic menu height, alligator species, carry for all sizes.

### Fixed

- **Vehicle hitch cabin:** attach uses seat/chassis bone with a vehicle-local offset pulled toward the centreline and up onto the cushion (scaled for small vs large pets). `SET_ENTITY_NO_COLLISION_ENTITY` while attached; faces forward. INI overrides: `VehSeatOffsetX/Y/Z` (0 = auto). Logs bone, computed offset, final position.
- **Attack lethal:** combat ability/attributes + melee damage modifier; while within ~1.5 m applies DPS (`AttackLethal=1`, `AttackDps=45`). Stops 2 s reissue spam in melee; returns to follow when the target dies.
- **Menu height:** panel height computed from item count, row height, banner, footer and bottom padding at current DPI so the last row is not clipped.
- **Carry:** removed “too big” gate — any dog/cat/alligator can be carried; attach offset scales by pet size.

### Added

- **Alligator** species (TR Timsah / EN Alligator / zh 鳄鱼 in docs): `a_c_alligator_01`, `crr_alligator_american_m_00/01/02`, `crr_alligator_legendary_m_00`. Own menu icon. Follow / attack / stay. No vehicle enter (teleport-follow while driving). Invalid models hidden via the usual validity check.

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
- Dog & cat companions with breed cycling, follow / stay / come / attack / feed / pet / carry.
- Vehicle passenger attempts + teleport when too far.
- Safe bootstrap (DllMain only `CreateThread`), Scarlett title wait, UTF-8 overlay text.
