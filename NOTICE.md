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

Studied only for how a Larp `mods\` DLL bootstraps (`DllMain` + worker thread) and
that a self-contained invoker is feasible. **No WorldSmith code, signatures, or
invoker implementation was copied.** Their NOTICE asks credit when methods are
studied: **"worldsmith by worldsmithh"**.
https://git.gtahub.st/WorldSmith/WorldSmithTrainerVI

## worldsmith by worldsmithh

How the game's "give item" call is used to hand the player a flying disc (play mode) was learned from **worldsmith by
worldsmithh** (<https://git.gtahub.st/WorldSmith/WorldSmithTrainerVI>, GPL-3.0-or-later). The code here is our own
implementation; no worldsmith code is included.
