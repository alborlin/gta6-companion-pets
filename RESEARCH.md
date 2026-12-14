# Research: Larp mods\ + standalone companion-pets.dll

## Larp-Ayran load path (confirmed from user fork `apps/larp/src`)

### `main.rs` (~280–293, `--execute`)

1. `host_name::apply` renames the **main module** to `LARP_HOST_NAME` (`victory.exe`).
2. **`mods::load_all(host)` runs on the MAIN thread**.
3. Only then does `run::run` start the game / map the title.

At `DllMain(DLL_PROCESS_ATTACH)` time: **no title exists**, the game is not running, and the loader lock is held.

### `mods.rs`

- `load_all`: `load_mfg()` → `load_winmm()` → `load_mods()`, then `drop(host)` restores the module name.
- `load_library` = plain **`LoadLibraryW`** — no `GetProcAddress`, no init export.
- Scans `<root>\mods`, `<bin>\mods`, `%LOCALAPPDATA%\larp\mods` for `.dll` / `.asi`.
- `LARP_NO_MODS=1` skips. `.asi` left to a plugin host loaded first.
- Forks may also use `%LOCALAPPDATA%\Larp-Ayran\mods`.

### Title image (Scarlett)

- Larp is a **static recompilation** host. Gameplay is the **Xbox Series (Scarlett)** image (`game_scarlett_master.exe` in play.log HLE bind), mapped later as `larp-image-<hash>.dll` (or `victory-image-*` / `darner-image-*` on other loaders).
- Content check used by rhaihook / similar: CodeView PDB ends with **`game_scarlett_master.pdb`**; PE `TimeDateStamp` `1794606036` = known 1.0.2.1.
- **Never** treat `larp.exe` / temporary `victory.exe` host rename as the game.

### Crash symptom (v0.1.0)

Without the DLL, boot continues to Scarlett HLE bind + DLSS/FG. With it: play.log ends at `Mod companion-pets loaded`, our log only had the start banner — death inside/just after attach while the loader was still running `load_all`. v0.1.0 also used `fprintf(..., "%ls", ...)` on a UTF-8 `FILE*`, which can AV on the first post-banner line.

## How Larp-aware mods find the title

| Project | Approach |
| :--- | :--- |
| **rhaihook** | Poll modules for `larp-/victory-/darner-image-*` **or** `game_scarlett_master.pdb`; min 64 MiB; record PE timestamp |
| **ghst-trainer** | `LdrRegisterDllNotification` for `*-image-<hex>.dll` (work under that callback is carefully limited) |
| **ViceHook (retail notes)** | pdata handler scan + MinHook `PLAYER_PED_ID`; pin/unpin **byte patterns for PC build** — may **not** match Scarlett recompilation |
| **WorldSmith** | GPL; same handler-scan idea; credit **"worldsmith by worldsmithh"** if studying methods |

This DLL follows the **rhaihook-style poll** (safer than doing work under Ldr notifications / loader lock): boot delay → wait for layer/PDB → settle → SEH scan → optional hook. If handlers/patterns don't bind → **unsupported build**, no hooks.

## Decision for this DLL

- `dll_entry.c`: **DllMain = CreateThread only** (C, no C++).
- Worker: flushed log, kill switch / safe mode, VEH (faults in this DLL only), never hook the host exe.
- Pin/unpin patterns are best-effort; missing them disables spawn helpers, not the whole fail-soft stand-down path (stand-down is for missing natives / scan fault).

## Ped spawn (Scarlett 1.0.2.1)

There is **no sync `CREATE_PED`**. Path (ViceHook `docs/SPAWNING.md` / `spawnlab.cpp`):

1. `IS_MODEL_VALID` / `IS_MODEL_IN_CDIMAGE` on the **64-bit** model key (Murmur3 x64_128 low64 of lowercase name).
2. `REQUEST_MODEL` → poll `HAS_MODEL_LOADED`.
3. `VI_CREATE_PED_ASYNC` with the elected script program's ped task token → engine **pin** → poll status byte `+0x12 == 5` → entity at `+0x28`.
4. **Do not unpin immediately at status 5** — entity can exist with collision while drawable/outfit is still streaming. Keep pin → `SET_ENTITY_VISIBLE` / alpha / component candidates → poll `IS_PED_READY_TO_RENDER` → then unpin.
5. Prefer ambient bodies (`ambient_malebody` / `ambient_femalebody`) over `player_story000_00` for human tests (story/player models need outfit streaming). Dogs: `crm_dog_*`, `cmp_chop_m_00`.

v0.1.1 pinned the task without step 2 → stuck at `spawn_begin: task pinned`.
v0.1.2 completed spawn but ped was invisible (collision-only) with status=5 at frame 1.

## Risks

- Visibility/ready-to-render path still experimental on user hardware (v0.1.3).
- `SET_PED_*_COMPONENT_VARIATION` hashes are **candidates** (unnamed handlers) — called under SEH.
