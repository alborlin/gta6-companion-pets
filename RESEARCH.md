# Research: Larp mods\ + standalone companion-pets.dll

## Larp loading (confirmed in upstream `apps/larp/src/mods.rs`)

- Loads every `.dll` / `.asi` under `<larp-root>\mods`, `<exe-dir>\mods`, `%LOCALAPPDATA%\larp\mods` (and forks may use `Larp-Ayran`).
- Mechanism: **`LoadLibraryW` only** — no `GetProcAddress` mod API, no init export contract.
- `winmm.dll` beside the exe is a separate delay-load / MFG path — **must not replace**.
- `.asi` next to `ViceHook.dll` are left for ViceHook; plain `.dll` (e.g. `worldsmith.dll`, `companion-pets.dll`) are loaded by Larp itself.

## How WorldSmith / ViceHook / ScriptHook-VI call natives

| Project | Licence | Approach |
| :--- | :--- | :--- |
| **ViceHook** | MIT | Scan PE exception table for handlers (`cmp [rcx+10h],0` + imm64 id); MinHook `PLAYER_PED_ID` for tick; fiber scripts; async spawn + pin/unpin patterns |
| **WorldSmith** | GPL-3.0 + NOTICE | Same handler-scan idea in Rust; trampoline on `PLAYER_PED_ID`; own menu. Studying methods requires credit **"worldsmith by worldsmithh"** |
| **ScriptHook VI** | GPL / NativeDB CC BY 4.0 | Host + NativeDB ids; spawn notes match ViceHook |
| **VISE** | (Luau) | High-level invoker for scripts — **not** used in this DLL PR |

## Decision for this PR

- **Drop-in `companion-pets.dll`**: embeds a **standalone invoker** (ViceHook MIT algorithm reimplemented; MinHook BSD).
- **No ViceHook.dll required**, no winmm proxy, no Luau/VISE.
- **C++** chosen over Rust: SEH around native calls + MinHook match the working reference stack.

## Risks

- Untested on real GTA VI / Larp hardware in this environment.
- Pin/unpin byte patterns are from ViceHook’s 1.0.2.1 notes; a new build may break spawning until patterns are updated.
- `Sleep` is not used on the game thread for spawn; spawn is async across ticks — still experimental.
- Animal model keys (`crm_dog_*` / `crm_cat_*`) come from wildlife dumps; a build may lack a model.
