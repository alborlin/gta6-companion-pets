# Third-party notices

## ViceHook (MIT)

Standalone invoker algorithm (exception-table native scan, `PLAYER_PED_ID` tick,
async ped spawn + pin/unpin patterns, TLS script-program lookup) reimplemented from
public ViceHook sources and docs: https://github.com/0x000NULL/vicehook

No ViceHook binary is required at runtime; this DLL does not vendor ViceHook sources.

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
