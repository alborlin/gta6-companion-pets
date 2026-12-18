# Third-party notices

## Companion Pets by Kadir Ates (MIT)

This is a fork of https://github.com/kadiratesdev/gta6-companion-pets (forked at v1.0.4, commit `f99ebec`). The pets,
spawning, menu, HUD, carrying, vehicles and the whole mod framework are Kadir Ates' work. The fork adds the combat and
roaming features listed in the [changelog](CHANGELOG.md) under 1.1.0.

## ViceHook (MIT)

Standalone invoker algorithm (exception-table native scan, `PLAYER_PED_ID` tick,
async ped spawn + pin/unpin patterns, TLS script-program lookup) reimplemented from
public ViceHook sources and docs: https://github.com/0x000NULL/vicehook

No ViceHook binary is required at runtime; this DLL does not vendor ViceHook sources.
The fork also took some native ids and signatures from its SDK header (`natives.h`).

## MinHook (BSD-2-Clause)

Bundled under `dll/third_party/minhook/` — Tsuda Kageyu.

## ScriptHook VI NativeDB (CC BY 4.0)

64-bit native ids in `dll/include/cp_natives.h` from
https://github.com/modpapi/scripthook-vi (CC BY 4.0).

## worldsmith by worldsmithh (GPL-3.0-or-later)

Studied for how a Larp `mods\` DLL bootstraps (`DllMain` + worker thread) and
that a self-contained invoker is feasible. **No WorldSmith code, signatures, or
invoker implementation was copied.** Their NOTICE asks credit when methods are
studied: **"worldsmith by worldsmithh"**.
https://git.gtahub.st/WorldSmith/WorldSmithTrainerVI

Also: how the game's outfit calls (looks) are used, and its "give item" call to hand the player a flying disc (fetch), was learned from **worldsmith by
worldsmithh** (<https://git.gtahub.st/WorldSmith/WorldSmithTrainerVI>, GPL-3.0-or-later). The code here is our own
implementation; no worldsmith code is included.


## Fonts (SIL Open Font License 1.1)

The HUD's fonts are shipped unmodified in `dll/fonts` (installed as `mods\companion-pets\fonts`), each with its licence text:

- **Barlow Condensed** SemiBold, Copyright 2017 The Barlow Project Authors (https://github.com/jpt/barlow). `OFL-BarlowCondensed.txt`
- **Lexend** Regular and SemiBold, Copyright 2018 The Lexend Project Authors (https://github.com/googlefonts/lexend). `OFL-Lexend.txt`
