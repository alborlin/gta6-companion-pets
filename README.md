# gta6-companion-pets

**v0.1.0** — Chop tarzı köpek & kedi yoldaş modu (GTA VI PC / [VISE](https://github.com/letilav0/VISE) Luau).

> **Uyarı / Warning:** Bu sürüm **oyunda test edilmemiştir** (`untested-on-hardware`). VISE natives ve `crm_dog_*` / `crm_cat_*` model adları kaynaklardan doğrulanmış veya topluluk wildlife dump’larından alınmıştır; spawn veya görev davranışı farklı olabilir.

Türkçe arayüz varsayılandır; menüden İngilizceye geçilebilir.  
In-game UI defaults to Turkish with an English language toggle.

---

## English

### Features (v0.1.0)

1. **Adopt / summon** a dog or cat breed, pick a name, summon or dismiss.
2. **Follow** on foot; attempt to **enter the player vehicle as passenger** and leave with them (if natives succeed).
3. Commands: Follow, Sit/Stay, Come, Attack (free-aim / last target), Stand down, Feed, Pet.
4. **Needs:** hunger & affection (0–100) decay over time; feed/pet with cooldowns; low needs slow obedience.
5. **Persistence** via `vise.storage` only (script JSON under `scripts/.data/` — **never** `GameUI.save_*` / story saves).
6. **Config** in the F6 overlay (language, HUD, invincibility, blip, vehicle passenger, attack rules).

### Install

1. Install **VISE** for your runner (VODKA, LarpCity, CNF-Larp, etc.): [VISE releases](https://github.com/letilav0/VISE/releases/latest).
2. Copy into the runner `scripts/` folder:
   - `companion_pets.luau`
   - `lib/companion_*.luau` (all companion modules)
3. Launch the game. VISE hot-reloads `.luau` scripts. Check `vise.log`.

Release zip layout mirrors this (`release/gta6-companion-pets-v0.1.0/scripts/...`).

Optional: if VISE’s `scripts/lib/menu_bridge.luau` is present, a submenu also appears under **VISE Menu → Extensions & Custom Menus**.

### Controls (defaults)

| Action | Key |
| :--- | :--- |
| Mod menu overlay | `F6` |
| Summon / dismiss | `F8` |
| Follow | `Numpad 1` |
| Sit / Stay | `Numpad 2` |
| Come | `Numpad 3` |
| Attack | `Numpad 4` |
| Stand down | `Numpad 5` |
| Feed | `Numpad 6` |
| Pet (must be near) | `Numpad 7` |

VISE Menu itself uses `F4` / `Insert` — left alone on purpose.

### Known limitations (cut or unverified)

| Item | Reason |
| :--- | :--- |
| **Fetch / Ara-Getir** | No verified animal retrieve/bring-object task in VISE `1.0.2.1` bindings for this use. |
| **Inventory treats** | No verified pet-treat inventory path; feeding is cooldown-only. |
| **True sit animation** | Dog/cat sit scenarios not listed in VISE scenario catalog; stay uses `TASK_STAND_STILL`. |
| **Dog/cat models** | `crm_dog_*` / `crm_cat_*` come from wildlife dumps (GTADB / guides), **not** VISE’s built-in 94-animal trainer catalog. MM3-64 hashes computed offline; may fail if a model is missing from a given build. |
| **Blip style** | `MAP::BLIP_ADD_FOR_ENTITY` style hash not tuned for pets. |
| **Custom typed names** | No free-text keyboard wiring in v0.1.0; cycle presets (or edit `vise.storage`). |
| **In-game validation** | Cannot run GTA VI here — treat all behaviour as provisional. |

### Natives used (verified present in VISE sources)

`VISE::_CREATE_PED`, `PLAYER::PLAYER_PED_ID`, `PLAYER::GET_PLAYER_INDEX`, `PLAYER::IS_PLAYER_FREE_AIMING`, `PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT` (buf out), `PLAYER::GET_PLAYER_TARGET_ENTITY` (fallback), `ENTITY::*` (coords/heading/model/exist/invincible/mission/delete/visible), `PED::GET_VEHICLE_PED_IS_USING`, `PED::IS_PED_IN_ANY_VEHICLE`, `PED::GET_CLOSEST_PED`, `PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS`, `PED::SET_PED_RELATIONSHIP_GROUP_HASH`, `PED::SET_RELATIONSHIP_BETWEEN_GROUPS`, `PED::SET_PED_MOVE_RATE_OVERRIDE`, `TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY`, `TASK::TASK_GO_TO_ENTITY`, `TASK::TASK_STAND_STILL`, `TASK::TASK_COMBAT_PED`, `TASK::TASK_COMBAT_ANIMAL_CHARGE_PED`, `TASK::TASK_FLEE_PED`, `TASK::TASK_ENTER_VEHICLE`, `TASK::TASK_LEAVE_ANY_VEHICLE`, `TASK::CLEAR_PED_TASKS(_IMMEDIATELY)`, `VEHICLE::IS_VEHICLE_SEAT_FREE`, `MAP::BLIP_ADD_FOR_ENTITY`, `MAP::REMOVE_BLIP` (TODO confirm Luau ABI).

### License

MIT © 2026 Abdulkadir Ateş (`kadiratesdev`). Ideas only from Chop / Menyoo / GTA V pet mods — no incompatible code copied.

---

## Türkçe

### Özellikler (v0.1.0)

1. Menüden köpek/kedi ırkı seç, isim ver, çağır / gönder.
2. Yaya takip; oyuncu araca binince yolcu olarak binmeye çalışır, inince çıkar.
3. Komutlar: Takip et, Otur/Bekle, Gel, Saldır, Bırak, Besle, Sev.
4. Açlık ve sevgi (0–100); zamanla düşer; düşük değerler itaati yavaşlatır.
5. Kayıt: yalnızca `vise.storage` (hikâye kaydına dokunulmaz).
6. F6 menüsünden dil, HUD, ölümsüzlük, blip, araç, saldırı seçenekleri.

### Kurulum

1. Koşucunuz için **VISE** kurun: [VISE releases](https://github.com/letilav0/VISE/releases/latest).
2. `companion_pets.luau` ve `lib/companion_*.luau` dosyalarını koşucu `scripts/` klasörüne kopyalayın.
3. Oyunu açın; `vise.log` dosyasını kontrol edin.

### Bilinen sınırlamalar

- **Ara/Getir** yok (doğrulanmış görev native’i yok).
- Mama envanteri yok (sadece bekleme süresiyle besleme).
- Gerçek oturma animasyonu yok (`TASK_STAND_STILL`).
- Köpek/kedi modelleri VISE’nin 94’lü hayvan kataloğunda değil; dump kaynaklı — spawn başarısız olabilir.
- **Oyunda test edilmedi.**

### Desteklenen ortam (VISE README)

VODKA, LarpCity, CNF-Larp ve VISE’nin listelediği diğer offline `1.0.2.1` koşucuları.
