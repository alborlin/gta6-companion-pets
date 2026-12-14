# gta6-companion-pets (DLL)

**v0.1.0** — Chop tarzı köpek & kedi yoldaş modu: Larp `mods\` klasörüne bırakılan **`companion-pets.dll`**.

> Oyunda test edilmemiştir (`untested-on-hardware`). VISE/Luau sürümü ayrı PR’dadır (#1); bu dal bağımsız native DLL’dir.

## Neden C++ (Rust değil)?

Referans ekosistem (ViceHook, ScriptHook VI, WorldSmith tarzı trainer DLL’ler) C/C++. Bu iş için **SEH** (`__try/__except`) ile native çağrı koruması ve **MinHook** kritik; C++ burada maddi olarak daha güvenilir. Algoritma ViceHook’un açık MIT kaynaklarından yeniden uygulandı; WorldSmith GPL kodu kopyalanmadı (yalnızca `DllMain` + `mods\` yükleme deseni incelendi — `NOTICE.md`).

## Kurulum

1. Release’den `companion-pets.dll` indirin.
2. Şuraya kopyalayın (mevcut `worldsmith.dll` / `optiscaler.dll` / `winmm.dll` yanına):
   - `%LOCALAPPDATA%\Larp-Ayran\mods\`
   veya Larp’ın kullandığı diğer `mods\` yolu.
3. **`winmm.dll` dosyasını değiştirmeyin.**
4. Ek loader gerekmez. Larp `LoadLibraryW` ile `.dll` yükler.
5. Kalıcılık: `mods\companion-pets\pets.json` (oyun kayıtlarına dokunulmaz).
6. Log: `mods\companion-pets.log`

## Kontroller

| Aksiyon | Tuş |
| :--- | :--- |
| Menü | `F6` |
| Çağır / gönder | `F8` |
| Takip / Otur / Gel / Saldır / Bırak / Besle / Sev | `Numpad 1–7` |

Menüde ←/→ veya Enter ile ayar; Tab dil değiştirir.

## Özellikler

Sahiplen (köpek/kedi + ırk + isim), takip, araç yolcusu, saldırı (nişan/hedef), açlık/sevgi, besle/sev, TR/EN, GDI overlay menü/HUD.

## Kesilenler

| Madde | Neden |
| :--- | :--- |
| Ara/Getir | Doğrulanmış getir görevi yok |
| Gerçek otur animasyonu | Sit scenario yok; `TASK_STAND_STILL` |
| ViceHook / VISE zorunluluğu | Bu DLL kendi invoker’ını taşır |
| Oyunda doğrulama | GTA VI burada çalıştırılamıyor |

## Native’ler (NativeDB / ViceHook)

`PLAYER_PED_ID`, `GET_FRAME_COUNT`, `GET_ID_OF_THIS_THREAD`, `VI_CREATE_PED_ASYNC`, `TASK_FOLLOW_TO_OFFSET_OF_ENTITY`, `TASK_STAND_STILL`, `TASK_GO_TO_ENTITY`, `TASK_COMBAT_*`, `TASK_ENTER_VEHICLE`, `TASK_LEAVE_ANY_VEHICLE`, `IS_PLAYER_FREE_AIMING`, `GET_ENTITY_PLAYER_IS_FREE_AIMING_AT`, `GET_PLAYER_TARGET_ENTITY`, relationship / entity / vehicle / blip yardımcıları. Ped spawn: async task + pin/unpin pattern (ViceHook SPAWNING notları).

## Derleme

```bat
cmake -S dll -B build -A x64
cmake --build build --config Release
```

Çıktı: `build/Release/companion-pets.dll`

## Lisans

MIT. Üçüncü taraf: `NOTICE.md`. Araştırma: `RESEARCH.md`.
