# Research: Larp mods\ + standalone companion-pets.dll

## Larp loading (upstream `apps/larp` / public mirrors)

- Loads every `.dll` / `.asi` under `<larp-root>\mods`, `<exe-dir>\mods`, `%LOCALAPPDATA%\larp\mods` (forks may use `Larp-Ayran`).
- Mechanism: **`LoadLibraryW` only** — no `GetProcAddress` mod API, no init export contract.
- Order in `main` / run path: **`mods::load_all` runs before `run::run`**, which maps the title image (`larp-image-<hash>.dll`). Mods therefore attach while only the **host** (`larp.exe`) is present.
- `winmm.dll` beside the exe is a separate delay-load / MFG path — **must not replace**.
- Larp is a **static recompilation**: gameplay code lives in the mapped layer image, **not** in `larp.exe`. Treating the host as the game (scan/hook) can AV and kill the process with little/no WER.

## How WorldSmith / ViceHook / ScriptHook-VI call natives

| Project | Licence | Approach |
| :--- | :--- | :--- |
| **ViceHook** | MIT | Scan PE exception table for handlers (`cmp [rcx+10h],0` + imm64 id); MinHook `PLAYER_PED_ID` for tick; async spawn + pin/unpin patterns (build-specific) |
| **WorldSmith** | GPL-3.0 + NOTICE | Same handler-scan idea in Rust; trampoline on `PLAYER_PED_ID`. Studying methods requires credit **"worldsmith by worldsmithh"** |
| **ScriptHook VI** | GPL / NativeDB CC BY 4.0 | Host + NativeDB ids |
| **VISE** | (Luau) | Not used in this DLL PR |

## Patterns vs Larp builds

- ViceHook pin/unpin byte patterns are published for a specific retail-ish build (e.g. 1.0.2.1 notes). A Larp layer may or may not match.
- Handler-scan (pdata / `.text`) is the primary readiness signal: if fewer than ~1000 unique native handlers bind, or `PLAYER_PED_ID` / frame / thread natives are missing → **unsupported build**, no hooks.
- Safe mode (`SafeMode=1`) logs image base/size, pdata count, pattern hit/miss, then exits without MinHook.

## Decision for this DLL

- Drop-in `companion-pets.dll`: embedded invoker (ViceHook MIT reimplemented; MinHook BSD).
- DllMain: thread only. Worker: boot delay → wait for `larp-image-*` / `victory-image-*` / `darner-image-*` / game PDB → SEH-guarded scan → optional hooks.
- Kill switch + safe mode via ini/env.
- VEH logs faults whose IP is inside this DLL (`module+offset`), then SEH stands the mod down instead of aborting the process from our code paths.

## Risks

- Untested on real GTA VI / Larp hardware in this environment (user PC validates).
- Pin/unpin may miss on Larp layers → spawn may fail while other features work.
- Animal model keys (`crm_dog_*` / `crm_cat_*`) may be absent on some builds.
