# Companion Pets

**English** · [Türkçe](README.tr.md) · [简体中文](README.zh-CN.md)

**v1.0.4** — a Chop-style dog, cat & alligator companion mod for **GTA VI**. It works with **larp, vodka and other builds that load DLLs from a `mods\` folder** (Scarlett `1.0.2.1` title). Drop `companion-pets.dll` (and `companion-pets.ini`) into your build's `mods\` folder.

## Features

- Adopt a **dog**, **cat**, or **alligator** (Scarlett breed catalog: German Shepherd, Labrador, Yorkshire, Chop, feral/domestic cats, American alligator, and more)
- **Follow**, sit/stay, come, attack (optional, lethal DPS), stand down, feed, pet
- **Carry** any pet (Numpad 8) — attach offset scales for large breeds / alligator
- **Vehicle passenger** — cabin hitch with tunable `VehSeatOffset*`; alligators teleport-follow instead of entering
- **Teleport** when the pet is farther than `TeleportDistance` (default 50 m)
- F6 **full menu** (hidden until opened); compact corner **HUD** pill when closed — cute GDI+ UI with icons (see [docs/ui-mockup.png](docs/ui-mockup.png))
- Turkish / English UI (F6 menu language row; preference saved); UTF-8 wide text (GDI+ `DrawString`)
- Crash-safe boot (DllMain = `CreateThread` only; waits for Scarlett title)

## Requirements

| Item | Detail |
| :--- | :--- |
| Loader | **larp**, **vodka**, or any other GTA VI build that loads DLLs from a `mods\` folder (plain `LoadLibrary`) |
| Game | GTA VI **Scarlett 1.0.2.1** (`game_scarlett_master` / `larp-image-*.dll`) |
| OS | Windows x64 |

Retail-PC byte patterns may not match Scarlett. Builds with a different title image stand down without hooks (check `companion-pets.log`).

## Installation

1. Download `companion-pets.dll` from the [latest release](https://github.com/kadiratesdev/gta6-companion-pets/releases).
2. Put `companion-pets.dll` (and `companion-pets.ini` if you have one) into **your build's `mods\` folder**, next to your other mods (do **not** replace `winmm.dll`). Examples:

   - larp / Larp-Ayran: `%LOCALAPPDATA%\Larp-Ayran\mods\` (also scanned: `<game>\mods`, `%LOCALAPPDATA%\larp\mods`)
   - vodka: the `mods\` folder of your vodka install
   - other builds: wherever that build loads `.dll` files from
3. On first launch the DLL writes `companion-pets.ini` beside itself.
4. Persistence: `mods\companion-pets\pets.json` · Log: `mods\companion-pets.log`

## Controls

| Action | Key |
| :--- | :--- |
| Toggle menu | `F6` (Esc closes; only F-key) |
| Summon / dismiss | Numpad `0` |
| Follow | Numpad `1` |
| Sit / stay | Numpad `2` |
| Come | Numpad `3` |
| Watch (log a game dog's attack: aim at it, then Numpad `.`; again to stop) | Numpad `.` |
| Attack | Numpad `4`, or Mouse `5` for the ped you aim at, lock on to, or have closest to the crosshair |
| Stand down | Numpad `5` or Mouse `4` |
| Lethal tackles on / off | Numpad `-` (every pin kills; shown on the HUD) |
| Feed | Numpad `6` |
| Pet | Numpad `7` |
| Carry / put down | Numpad `8` |
| Roam here (wander around this spot) | Numpad `9` |
| Language TR ↔ EN | F6 menu → language row (saved to `pets.json`) |

While the menu is **closed**, only a small semi-transparent HUD is drawn (pet name, state, `F6` hint) unless `ShowHud=0`. Short toasts flash on the HUD and fade.

## `companion-pets.ini`

| Option | Default | Meaning |
| :--- | :--- | :--- |
| `Disable` | `0` | `1` = kill switch (load does nothing). Env: `COMPANION_PETS_DISABLE=1` |
| `SafeMode` | `0` | `1` = probe/log only, never hook. Env: `COMPANION_PETS_SAFE=1` |
| `BootDelay` | `20` | Seconds after attach before looking for the Scarlett title |
| `ImageWait` | `600` | Max seconds to wait for `larp-image-*` / `game_scarlett_master.pdb` |
| `TitleSettle` | `15` | Extra seconds after the title first appears, before scan/hook |
| `TeleportDistance` | `50` | Warp pet behind player when farther than this (meters) |
| `RoamRadius` | `8` | Roam (Numpad 9): wander within this many meters of the spot |
| `RoamWait` | `8` | Roam: seconds the pet idles between walks |
| `ShowHud` | `1` | `0` = hide the mini corner HUD completely |
| `VehSeatOffsetX/Y/Z` | `0` | Cabin hitch offset in vehicle-local meters (`0` = auto) |
| `AttackLethal` | `1` | Deal lethal melee DPS while attacking |
| `AttackDps` | `45` | Damage per second in melee range |
| `AttackHold` | `1` | Police-dog hold: the pet tackles and pins the target, which survives (see `HoldKillBelow`). Aim at it to finish it, Num5 calls the pet off |
| `HoldSeconds` | `120` | Hold mode: the pet lets go after this many seconds |
| `AttackCharge` | `0` | `1` = charge from a distance: one lunge, after which the pet stops. Off, the pet fights like the game's own dogs |
| `WatchAuto` | `0` | `1` = the watcher starts by itself when a game dog near you attacks (read-only log, for mod development) |
| `HoldKillBelow` | `50` | Hold mode: a pin spares a target with this much health or more and kills one below it. The first pin of a send never kills a target that started above it. `0` = never kill |
| `HoldFastPin` | `1` | Hold mode: drop the target to 45% health on contact, so the pin comes early instead of after a long fight |
| `HoldForcePin` | `1` | Hold mode: order tackles with the game's own grapple task instead of waiting for the AI to pick them: at once when the pet reaches the target, and again a few seconds after each pin |
| `AutoDefend` | `1` | With no target of its own, the pet goes for the closest ped that is fighting you. Call it off (Num5 / Mouse4) and it stays out of that fight |
| `HoldTakedown` | `0` | Hold mode: knock the target out when the pet reaches it (drops it to 10 hp and looks dead; experimental) |
| `OverlayWindowMatch` | `Americas` | FG window title must contain this to show overlay / accept hotkeys; empty = always |

**Tip:** first run with `SafeMode=1` and check `companion-pets.log` for `using game image` / `natives bound`. Then set `SafeMode=0`.

## Troubleshooting

| Symptom | What to check |
| :--- | :--- |
| No log | DLL not loaded — confirm path under `mods\`, and `LARP_NO_MODS` is unset |
| Log stops early | Keep `SafeMode=1`; look for VEH / fault lines |
| Hang on load with other mods | Fixed in 1.0.1 — overlay must capture the game window, not `worldsmith_menu` / other mod HWNDs |
| Spawn fails | Model must pass `IS_MODEL_VALID` / cdimage; try another breed |
| Invisible ped (pre-1.0) | Fixed in 0.1.3 (`IS_PED_READY_TO_RENDER` + visibility fixups) |
| Pet won’t enter car | Ensure **Vehicle passenger** is on in the menu; check `veh …` lines in the log |
| Antivirus “keylogger” alert | See note below — false positive |

Log file: same folder as the DLL → `companion-pets.log` (or `mods\companion-pets.log` depending on layout).

### Antivirus false positive

Some antivirus products flag mods that read keyboard state. This DLL has **no networking** and **does not log keystrokes**. It only polls a small set of hotkeys (F6/Numpad0–8/arrows) while the **game window is in the foreground**. Full source is public on GitHub — review `dll/src/input.cpp` if your AV complains.

## Build from source

```bat
cmake -S dll -B build -A x64
cmake --build build --config Release
```

Output: `build\Release\companion-pets.dll`

## Disclaimer

This is an unofficial fan project for a private/static-recompilation loader. It is **not** affiliated with Rockstar Games, Take-Two, or Larp. Use at your own risk. No gameplay footage, FPS claims, or “official” endorsement is implied.

## License

MIT — see [LICENSE](LICENSE). Third-party notices: [NOTICE.md](NOTICE.md). Design notes: [RESEARCH.md](RESEARCH.md).
