# Changelog

## 1.3.0 (K9 fork) — 2026-12-17

### Changed

- **New HUD, drawn from scratch** in the game's own style, under the health bars. A face for your pet and three chips: what it is doing, whether it defends you (defending / passive / attacks off), and how it tackles (hold / lethal). `HURT` and `LETHAL` now show together. A chip shows its word for two seconds when it changes. *(Tested in game.)*
- **Health bar** for the pet, only while it is below full health or was just hit.
- **Drug search** shows an arrow to the pet, the distance and the drug found.
- **Messages** are cards with a coloured tab (pink for danger, gold for drugs) and wrap instead of being cut off.
- **F6 menu** in the same style. Rows no longer have icons.
- **Size:** the HUD scales with the game's height. Before it followed the Windows DPI setting, which made it tiny at 1440p under Proton.
- **Follows the game's HUD:** it shows when the game's does (the show-HUD key `V`, your health or stamina going down, aiming, combat, and your pet fighting, sniffing or hurt), fades after 10 quiet seconds, and hides on loading screens, fades to black, cutscenes, the pause menu and the map. *(Tested in game.)*
- **Fonts:** two open fonts ship in `mods\companion-pets\fonts` (Barlow Condensed, Lexend; SIL Open Font License). Copy the folder with the DLL.

### Fixed

- **Clipped HUD:** the HUD window was resized for every message and its sizes were fixed numbers, so text was cut off (worst on Linux). It now keeps one size and measures its text.
- **Black box and smeared chips under Proton:** Wine never redrew a fully transparent pixel of the HUD window, so its empty part stayed black and moving chips left trails. Each frame now starts from an almost-transparent background (alpha 1 of 255), which Wine does redraw. *(Tested in game.)*
- **No crash dump on every pause:** the watchdog took a paused game (pause menu, map, loading) for a stuck mod and wrote a `companion-pets-hang-*.dmp` each time. Now only a stall inside the mod's own tick counts. *(Tested in game.)*
- The HUD window has a title (`Buddy HUD`), so a Linux compositor rule can pick it out. See the README.

### For modders

- Translations are frozen: the Turkish strings and the Turkish and Chinese READMEs are kept but no longer updated. New text may stay English in Turkish mode.
- `tools/hud_tool`: `hud-tool.exe --selftest` checks the HUD's logic and layout, `--render <folder>` writes a PNG of every state. Runs under Wine, no game needed.
- New in `cp_overlay.h`: `overlay_set_hud_state`, `overlay_toast_kind`, `overlay_set_menu_words`, `overlay_set_visibility` (shown / faded / hidden, set by `hud_vis.cpp`). `overlay_set_hud_card` is gone.

## 1.2.2 (K9 fork) — 2026-12-17

### Added

- **More drugs:** the dog sniffs out weed, crystal meth and lean (purple drank) too, next to acid and cocaine. Tested.
- **Healing:** feeding (Numpad `6`) heals the pet fully and petting (Numpad `7`) by a quarter. It also heals by itself 10 s after the last hit, back to full in about 30 s. The card says `HURT` below half health. Before, a hurt pet stayed hurt until you called a new one. Not tested in the game yet.
- **Less idle barking:** the dog's own barks get through once every `IdleBarkSeconds` (new in `companion-pets.ini`, default 30, `0` = no limit). Fights, drug finds and fetch always bark. Not tested in the game yet.
- **Stays inside at home:** when you are inside the house, the home roam keeps the pet in it. If it gets out, it walks back to where it last was inside and roams on in a smaller circle. In the yard it roams as before. Not tested in the game yet.
- **Watcher:** logs the objects close to you that disappear, so a pickup names its model. This is how the new drugs were found.

### Fixed

- **Sniffing:** the dog walks up to the drugs themselves and stops a metre short, so it reaches drugs on a shelf, upstairs or in the next room. Before, it stopped several metres off. Tested.
- **Sniffing:** a way round a wall or through a door no longer counts as stuck, the dog gets 5 s to get up and find its way, and it tries once more before giving up. Partly tested.
- **Sniffing:** a second stash in the next room or upstairs gets its own find. Before, anything within 8 m of a find counted as the same one; now it is 2.5 m (one pile). Not tested in the game yet.
- **Helicopters:** a closed cabin pushed the sitting pet up onto the rotor. When sitting lifts it out of the seat, it now stands in that vehicle at once, for the rest of the session. Not tested in the game yet.
- **Invincible** is given again every second, and the menu switch works at once: the game was seen to let an invincible pet get hurt.

## 1.2.1 (K9 fork) — 2026-12-16

### Added

- **Sniffing:** the dog knows cocaine too.

### Fixed

- **Sniffing:** finds drugs that the game's "closest object" call missed (cocaine). It now goes through the list of objects around. Tested.
- **Sniffing:** for drugs on a table or shelf the dog goes to the nearest place it can stand, instead of not moving at all. Not tested in the game yet.
- **Safer for you:** a pet that turns on you nearby is pulled off at once instead of after 1.5 s, and its bites can no longer hurt you. Not tested in the game yet.
- Numpad `2` (stay) was ignored while the pet slept by the bed or sniffed at a find.
- Numpad `+` no longer makes a cat or alligator stand up for nothing.
- A large `SearchRadius` is no longer cut short by the teleport.
- At bedtime the pet always comes to you first.

## 1.2.0 (K9 fork) — 2026-12-16

This version is about the dog companion; cats and alligators are still in, but little changed for them. Tested in the game, mostly with a Belgian Malinois. Everything below works except the looks.

### Added

- **Looks (does not work yet: the game refuses these ids):** F6 menu → *Look* goes through the looks the game has for the breed (162 in all, for example 10 for the German Shepherd). Each breed keeps the one you pick.
- **Homes:** F6 menu → *Make this a home*. With you on foot at a home, the pet roams there by itself and follows again when you leave. Any order you give there stops that until your next visit.
- **Sitting:** the pet sits down, in vehicles and on the sit command, if its breed has the pose. Before, it only stood still.
- **Seats:** Numpad `2` while riding moves the pet: front seat, back seat, truck bed. The last place is remembered.
- **Fetch (experimental):** Numpad `5` hands you a flying disc. While you wind up the pet barks at you, then it runs after the disc and brings it back. The way the disc is handed over was learned from *worldsmith by worldsmithh*.
- **Bedtime:** get into bed at a home and the pet comes, lies down next to it and sleeps until you get up. Also when you sit down there.
- **Sniffing:** a dog that follows you finds drugs lying within 20 m: it walks there, sniffs and barks until you come, and a message says what it is. The card shows how far away the dog is and in which direction. Once per place; on/off in the F6 menu. Only acid is known so far.
- **Search:** Numpad `+` sends the dog around you (`SearchRadius`, 20 m) to look for drugs; it stops at the first find and barks until you come. Press it again to stop.
- **Whistle:** you whistle when you call the pet to follow (`WhistleVolume`, 0 = off).
- **Spawn on boot:** the pet comes by itself once per game start, as soon as you start walking. Switch it off in the F6 menu.
- **HUD position:** F6 menu, six places to choose from. The default is now beside the minimap, because the top left covers the game's health bars.

### Changed

- **Mouse `4` and Numpad `1` (follow):** the pet lets go of its target but stays in the fight and defends you against anyone else. Before, both kept it out of the whole fight; Numpad `3` (come) still does. The separate stand-down command is gone.
- **Getting up:** on an order to follow or come the pet gets up with its own animation, turned to you, instead of snapping to its feet. A second press skips that.
- **Getting in is immediate.** The mod used to try for a real seat for 7.5 s first, which the game never allows for an animal (0 of 630 tries).
- **Boats:** the pet stays aboard while you walk around on deck, instead of getting off as soon as you leave the wheel.
- **HUD:** smaller card with name and state only, `LETHAL` in red, and nothing at all when no pet is out.
- The debug row *Spawn human* is gone from the menu.

### Fixed

- **Sitting in vehicles:** the pet no longer sinks into the floor of a truck bed, and its sitting place moves with the vehicle.
- **Lag and missed keys:** the mod could end up on a game script thread that runs only two or three times a second, most often after a pause. It now notices and moves to a faster one, and keys are read independently of it.

## 1.1.0 (K9 fork) — 2026-12-16

First version of the fork, based on 1.0.4 by Kadir Ates.

### Added

- **Takedowns:** tackles are ordered with the game's own `TASK_GRAPPLE` (`HoldForcePin`), from the distance at which they land, and again after a miss or a few seconds after each pin. `HoldFastPin` weakens the target on contact, because the game's own AI was never seen to pin anyone above half health.
- **Hold** (`AttackHold`, `HoldSeconds`, `HoldKillBelow`): a target pinned with 50 health or more survives; below that the pin kills. Aiming at a pinned target finishes it.
- **Auto-defend** (`AutoDefend`): attacks the closest ped targeting the player; skips the knocked out; swaps a target after three missed tackles; stays out of a fight it was called off from.
- **Lethal tackles** on Numpad `-`, shown on the HUD.
- **Mouse `5`** attacks, **Mouse `4`** calls off.
- **Targeting:** remembers who was aimed at for 0.7 s, takes the ped closest to the crosshair, and keeps looking for 0.5 s after the press.
- **Roam** on Numpad `9` (`RoamRadius`, `RoamWait`).
- **Watcher** on Numpad `.` (`WatchAuto`): logs a game ped's melee and grapple state, for development.
- Linux cross-build toolchain file.

### Changed

- The pet stays in the game's normal combat task instead of being re-ordered every 2 seconds, which cancelled its attacks.
- A second press on the current target does nothing.

### Fixed

- **Instant kills on touch:** `APPLY_DAMAGE_TO_PED` takes an integer; a float was passed, which reads as about a billion damage.
- **Calling the pet off did not end a pin** and the target died: that needs the immediate task clear.
- **Attacks cancelled for no reason:** the owner-safety check trusted `IS_PED_IN_COMBAT`, which can say yes without looking at who, and single frames. It now needs 1.5 s.
- **Possible crash:** the game's target natives fail on a ped that is being streamed out; that is now checked first.

### Known limits

- Against walls or cover the pet often bites instead of tackling.
- Detecting people who lie down without being knocked out does not work yet (the head bone is not found).
- The last two changes (tackling only from the right distance, swapping a target after three misses) were reviewed but had not been played when this was written.

## 1.0.4 — 2026-12-14

Stable release: summon/dismiss on Numpad0, overlay freeze fix, safer despawn, HUD + hang diagnostics.

### Changed

- **Summon / dismiss:** moved to Numpad `0`. `F8` removed; among F-keys only `F6` opens the menu. Numpad `1–8` commands unchanged.

### Fixed

- **Menu / overlay freeze:** foreground title gate no longer uses cross-thread window text reads that could deadlock the game while the menu or hotkeys ran.
- **Safer dismiss / despawn:** summon and dismiss are serialized with a cooldown so rapid re-summon no longer crashes or leaves a bad ped handle.
- **HUD while focused:** mini corner HUD stays visible when the game window is in the foreground (`ShowHud=1`).

### Added

- **Crash / hang diagnostics:** background watchdog logs stalls with module+offset RIP; one hang or crash minidump per session.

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
