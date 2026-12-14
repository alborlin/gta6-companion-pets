# Changelog

All notable changes to **gta6-companion-pets** are documented here.

## [0.1.0] — 2026-12-14

### Added

- First public release scaffold for a Chop-style dog & cat companion on GTA VI PC via VISE Luau.
- Breed catalog: 43 dog + 3 cat `crm_*` models with offline MM3-64 hashes (wildlife dump names; not in VISE’s 94-animal trainer list).
- Summon / dismiss via `VISE::_CREATE_PED` + closest-ped poll.
- Commands: follow, sit/stay (`TASK_STAND_STILL`), come, attack (free-aim / last target), stand down, feed, pet.
- Vehicle passenger enter/leave attempts with verified seat/enter/leave natives.
- Hunger & affection meters with decay, HUD, and obedience slowdown.
- Turkish UI with English toggle; preset name cycling.
- Persistence through `vise.storage` only (no `GameUI.save_*`).
- F6 in-script menu; optional `menu_bridge` Extensions submenu when VISE ships it.
- CI: Selene lint + breed catalog integrity checks.
- Release zip layout under `release/gta6-companion-pets-v0.1.0/`.

### Known limitations

- Untested in-game.
- Fetch cut; inventory treats cut; animal sit scenarios unknown.
