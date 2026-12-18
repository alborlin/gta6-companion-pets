![Companion Pets: K9](docs/brand/banner-1280x720.png)

# Companion Pets: K9

**English** · [Türkçe](README.tr.md) · [简体中文](README.zh-CN.md)

**v1.3.0** — a **dog companion** for **vodka**. He follows you, defends you with the game's own police-dog takedown, sniffs out drugs, rides in your passenger seat, plays fetch and sleeps next to your bed. It works with **larp, vodka and other builds that load DLLs from a `mods\` folder** (Scarlett `1.0.2.1` title).

**This fork is mostly about the dog.** The original's cats and alligators are still in, but the new features are made for dogs and tested with dogs only: sniffing and searching are for dogs, and takedowns probably do not work with the others.

> **This is a fork** of [Companion Pets](https://github.com/kadiratesdev/gta6-companion-pets) v1.0.4 by **Kadir Ates**, who made the mod itself. See [what this fork adds](#what-this-fork-adds). Please report problems with the fork here, not to him.

## What this fork adds

- **Real takedowns.** The pet uses the same grapple the game's police dogs use on you, ordered directly instead of left to chance. In the original, touching an enemy killed it at once (a damage value was passed in the wrong format).
- **Hold, don't kill.** A pinned target survives if it has 50 health or more and gets back up. Below that, the pin finishes it.
- **Call it off** in the middle of a pin, with a mouse button.
- **Auto-defend.** With no orders, the pet goes for the closest person who is targeting you, one after the other. It skips people who are already knocked out.
- **Lethal mode** on a key, for when every pin should kill.
- **Targeting that forgives.** It takes whoever is closest to your crosshair, not only someone exactly under it.
- **Roam and homes.** The pet wanders around a spot instead of following or sitting. Mark your safehouses in the F6 menu and it does that there by itself.
- **Drug dog.** It notices drugs near you, or searches the area on a key, walks up to the find (on a shelf, upstairs or in the next room) and barks until you come. Knows acid, cocaine, weed, crystal meth and lean.
- **Rides properly.** It sits in the passenger seat, changes places on a key, and stays aboard on boats.
- **Home life.** It sleeps next to your bed while you are in it, stays inside while you are in the house, and comes by itself when the game starts.
- **Healing.** Feeding heals it fully and petting by a quarter; after a fight it heals by itself. The card says `HURT` when it needs it.
- **Fetch** with a flying disc (experimental).
- **Watcher.** A read-only recorder that logs what a game animal does in a fight. It is how the takedown was found.

How it works inside, with the measurements behind it: [docs/K9.md](docs/K9.md).

### The dog in a fight

| You want | Do this |
| :--- | :--- |
| Send it at someone | Aim near them, Mouse `5` |
| Spare them | Mouse `4` while they are pinned; they get up again. Only for pins that spare: not in lethal mode or with the target under 50 health |
| Finish them | Aim at them while they are pinned (look away first if you were already aiming) |
| Let it defend you | Leave it on follow and give no orders |
| Let go and go on with the others | Mouse `4`; it leaves that one alone for 20 seconds, unless you send it |
| Keep it out of a fight | Numpad `3` (come); it stays out until nobody has targeted you for 5 seconds |
| Kill with every pin | Numpad `-`; the HUD shows `LETHAL`. Off again at each game start |

**Good to know**

- Police count as enemies when they are after you.
- Story partners are only left alone if the game puts them in your own group, and that has not been checked for all of them. Save first.
- The pet needs some room and a run-up. Against a wall it tends to bite instead of tackle.
- Tested with dogs only. Cats and alligators use the same code, but probably have no takedown.

## Features

- Adopt a **dog**, **cat**, or **alligator** (Scarlett breed catalog: German Shepherd, Labrador, Yorkshire, Chop, feral/domestic cats, American alligator, and more)
- **Follow**, sit/stay, come, attack, roam, feed, pet
- **Carry** any pet (Numpad 8) — attach offset scales for large breeds / alligator
- **Vehicle passenger** — cabin hitch with tunable `VehSeatOffset*`; alligators teleport-follow instead of entering
- **Teleport** when the pet is farther than `TeleportDistance` (default 50 m)
- F6 **full menu** (hidden until opened); a game-styled **HUD** under the health bars when closed (see [The HUD](#the-hud))
- Turkish / English UI (F6 menu language row; preference saved). The Turkish text is no longer updated: newer messages may show in English
- Crash-safe boot (DllMain = `CreateThread` only; waits for Scarlett title)

## Requirements

| Item | Detail |
| :--- | :--- |
| Loader | **larp**, **vodka**, or any other vodka build that loads DLLs from a `mods\` folder (plain `LoadLibrary`) |
| Game | vodka **Scarlett 1.0.2.1** (`game_scarlett_master` / `larp-image-*.dll`) |
| OS | Windows x64 |

Retail-PC byte patterns may not match Scarlett. Builds with a different title image stand down without hooks (check `companion-pets.log`).

## Installation

1. Get `companion-pets.dll`: from this fork's [releases](https://github.com/alborlin/gta6-companion-pets/releases), or [build it](#build-from-source). The original's releases do not have the features above.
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
| Follow; in a fight: let go of this one | Numpad `1`, or Mouse `4` |
| Sit / stay; while riding: front seat, back seat, truck bed | Numpad `2` |
| Come | Numpad `3` |
| Watch (log a game dog's attack: aim at it, then Numpad `.`; again to stop) | Numpad `.` |
| Attack | Numpad `4`, or Mouse `5` for the ped you aim at, lock on to, or have closest to the crosshair |
| Play fetch with a flying disc (experimental) | Numpad `5` gives you a disc; press it again for another |
| Search for drugs around you (again = stop) | Numpad `+` |
| Lethal tackles on / off | Numpad `-` (every pin kills; shown on the HUD) |
| Feed (heals fully) | Numpad `6` |
| Pet (heals a quarter) | Numpad `7` |
| Carry / put down | Numpad `8` |
| Roam here (wander around this spot) | Numpad `9` |
| Language TR ↔ EN | F6 menu → language row (saved to `pets.json`) |

While the menu is **closed**, only the HUD is drawn unless `ShowHud=0`. Its position is a row in the menu.

### The HUD

![The HUD: healthy, hurt, lethal, a drug find](docs/hud/overview.png)

It sits under the game's own bars and scales with the game's height, like the game's HUD.

| Part | Shows |
|------|-------|
| Face | Your pet (dog, cat or alligator). Turns pink when it is hurt |
| First chip | What it is doing: following, staying, coming, roaming, attacking (filled pink), in a vehicle, carried. A gold scent mark while it sniffs |
| Shield chip | Tick = defends you by itself. Empty = passive (AutoDefend off, or you called it off for this fight). Struck out = attacks switched off in the menu |
| Last chip | Cuffs = tackles pin and spare. Filled pink skull = lethal (Numpad `-`) |
| Plus chip | Under half health |
| Health bar | Only while the pet is below full health or was just hit; it fades out once it is fine again |
| Scent pill | During a search or a find: an arrow to the pet, the distance, and the drug once found |
| Message card | What just happened; the tab is pink for danger and gold for drugs |

A chip shows its word for two seconds when it changes, then shrinks back to its icon.

It comes and goes with the game's own HUD: it shows when you press `V` (the game's show-HUD key), when your health or stamina goes down, while you aim or fight, and while your pet fights, sniffs or is hurt. After 10 quiet seconds it fades, and it hides on loading screens, fades to black, cutscenes, the pause menu and the map.

![The F6 menu](docs/hud/menu.png)

**Fonts:** the HUD's fonts are in `mods\companion-pets\fonts` (three `.ttf` files, see `NOTICE.md`). Copy that folder along with the DLL. Without it the HUD still works, in a plain system font.

**Linux (Proton/Wine):** the HUD is a small window of its own, titled `Buddy HUD`, class `steam_app_default` under umu. A tiling compositor may round, animate or try to focus it. It needs no rule to work, but if you see cut corners or a flicker, tell your compositor to leave it alone: float, never focus, no border, no rounding, no shadow, no blur, no animation, and ignore its fullscreen/maximize requests. On Hyprland that is a set of `windowrule` lines matching the title `^(Buddy HUD)$`, written in the syntax of your Hyprland version.

## `companion-pets.ini`

| Option | Default | Meaning |
| :--- | :--- | :--- |
| `Disable` | `0` | `1` = kill switch (load does nothing). Env: `COMPANION_PETS_DISABLE=1` |
| `SafeMode` | `0` | `1` = probe/log only, never hook. Env: `COMPANION_PETS_SAFE=1` |
| `BootDelay` | `20` | Seconds after attach before looking for the Scarlett title |
| `ImageWait` | `600` | Max seconds to wait for `larp-image-*` / `game_scarlett_master.pdb` |
| `TitleSettle` | `15` | Extra seconds after the title first appears, before scan/hook |
| `TeleportDistance` | `50` | Warp pet behind player when farther than this (meters) |
| `WhistleVolume` | `50` | Your whistle when you call the pet to follow: 0 (none) to 100 |
| `IdleBarkSeconds` | `30` | Idle barking: at most one of the dog's own barks this often. `0` = no limit. Fights, finds and fetch always bark |
| `SearchRadius` | `20` | Search (Numpad +): look for drugs within this many meters of you |
| `RoamRadius` | `8` | Roam (Numpad 9): wander within this many meters of the spot |
| `RoamWait` | `8` | Roam: seconds the pet idles between walks |
| `ShowHud` | `1` | `0` = hide the mini corner HUD completely |
| `VehSeatOffsetX/Y/Z` | `0` | Cabin hitch offset in vehicle-local meters (`0` = auto) |
| `AttackLethal` | `1` | Extra scripted damage while attacking. Only used with `AttackHold=0` |
| `AttackDps` | `45` | The amount of it, per second in melee range |
| `AttackHold` | `1` | Police-dog hold: the pet tackles and pins the target, which survives (see `HoldKillBelow`). Aim at it to finish it, Mouse4 makes the pet let go |
| `HoldSeconds` | `120` | Hold mode: the pet lets go after this many seconds |
| `AttackCharge` | `0` | `1` = charge from a distance: one lunge, after which the pet stops. Off, the pet fights like the game's own dogs |
| `WatchAuto` | `0` | `1` = the watcher starts by itself when a game dog near you attacks (read-only log, for mod development) |
| `HoldKillBelow` | `50` | Hold mode: a pin spares a target with this much health or more and kills one below it. The first pin of a send never kills a target that started above it. `0` = never kill |
| `HoldFastPin` | `1` | Hold mode: drop the target to 45% health when the pet gets close (but to no less than `HoldKillBelow` + 10), so the pin comes early instead of after a long fight |
| `HoldForcePin` | `1` | Hold mode: order tackles with the game's own grapple task instead of waiting for the AI to pick them: at once when the pet reaches the target, and again a few seconds after each pin |
| `AutoDefend` | `1` | With no target of its own, the pet goes for the closest ped that is fighting you. Call it off (Num3, come) and it stays out of that fight |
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
| Numpad keys do nothing | Turn Num Lock on. With it off, Numpad `0` sends Insert, which some mod loaders use themselves |
| Dog bites but does not tackle | Normal against walls and cover. In the log, `force: try` is an order and `force: grab` one that landed |
| Dog does not defend you | It must be on follow. `auto:` lines in the log show who it sees targeting you |
| Antivirus “keylogger” alert | See note below — false positive |

Log file: same folder as the DLL → `companion-pets.log` (or `mods\companion-pets.log` depending on layout).

### Antivirus false positive

Some antivirus products flag mods that read keyboard state. This DLL has **no networking** and **does not log what you type**; its log file only names its own hotkeys. It only polls a small set of hotkeys (F6, the numpad, arrows, Enter, Esc, Mouse 4 and 5) while the **game window is in the foreground**. Full source is public on GitHub — review `dll/src/input.cpp` if your AV complains.

## Build from source

```bat
cmake -S dll -B build -A x64
cmake --build build --config Release
```

Output: `build\Release\companion-pets.dll`

On Linux, with `clang-cl`, `lld-link`, `llvm-rc`, `ninja` and the Windows SDK from [xwin](https://github.com/Jake-Shadle/xwin) (or from `cargo-xwin`, the default path):

```sh
cmake -S dll -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$PWD/tools/linux-cross.cmake
cmake --build build      # XWIN_DIR=/path/to/xwin if the SDK is elsewhere
```

## Disclaimer

This is an unofficial fan project for a private/static-recompilation loader. It is **not** affiliated with Rockstar Games, Take-Two, or Larp. Use at your own risk. No gameplay footage, FPS claims, or “official” endorsement is implied.

## License

MIT, like the original — see [LICENSE](LICENSE). Companion Pets is © Kadir Ates, the changes in this fork © alborlin. Third-party notices: [NOTICE.md](NOTICE.md). Design notes: [RESEARCH.md](RESEARCH.md).
