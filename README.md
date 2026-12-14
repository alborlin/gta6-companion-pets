# gta6-companion-pets (DLL)

**v0.1.4** — Chop tarzı köpek & kedi yoldaş: Larp `mods\` klasörüne bırakılan **`companion-pets.dll`**.

> v0.1.3 görünürlüğü düzeltti; v0.1.4 araç yolcusu (warp yedek), kucağa alma (N8), uzaksa ışınlanma, geçersiz ırk gizleme. VISE/Luau: PR #1 (dokunulmaz).

## Kurulum

1. Release’den `companion-pets.dll` indirin.
2. Şuraya kopyalayın (`worldsmith.dll` / `optiscaler.dll` / `winmm.dll` yanına):
   - `%LOCALAPPDATA%\Larp-Ayran\mods\`
3. **`winmm.dll` dosyasını değiştirmeyin.**
4. İlk çalıştırmada yanına `companion-pets.ini` yazılır.
5. Kalıcılık: `mods\companion-pets\pets.json` · Log: `mods\companion-pets.log`

### Kill switch / safe mode

| Ayar | `companion-pets.ini` | Ortam |
| :--- | :--- | :--- |
| Tamamen kapat | `Disable=1` | `COMPANION_PETS_DISABLE=1` |
| Sadece tara/logla, hook yok | `SafeMode=1` | `COMPANION_PETS_SAFE=1` |
| Boot beklemesi (sn) | `BootDelay=15` | `COMPANION_PETS_BOOT_DELAY` |
| Layer image max bekleme | `ImageWait=600` | — |

**Öneri:** ilk testte `SafeMode=1` ile log’a bakın (`using game image`, `natives bound`, pattern satırları). Sorun yoksa `SafeMode=0`.

## Kontroller

| Aksiyon | Tuş |
| :--- | :--- |
| Menü | `F6` |
| Çağır / gönder | `F8` |
| Takip / Otur / Gel / Saldır / Bırak / Besle / Sev | `Numpad 1–7` |
| Kucağa al / bırak (küçük pet) | `Numpad 8` |

`companion-pets.ini`: `TeleportDistance=50` (metre; pet bundan uzaksa yanına ışınlanır).

## Neden C++?

SEH (`__try/__except`) + MinHook. Invoker: ViceHook MIT algoritması (yeniden uygulama). WorldSmith GPL kopyalanmadı.

## Larp notu

Larp-Ayran `mods::load_all`’ı **main thread’de**, `run::run`’dan **önce** çalıştırır (`LoadLibraryW`, export yok). DllMain anında Scarlett title yok. Oyun görüntüsü host değil; sonradan map edilen `larp-image-*.dll` + `game_scarlett_master.pdb` (Xbox Series). Bu DLL host’a hook atmaz; title/handler yoksa **unsupported build** deyip kapanır.

## Derleme

```bat
cmake -S dll -B build -A x64
cmake --build build --config Release
```

## Lisans

MIT. Üçüncü taraf: `NOTICE.md`. Araştırma: `RESEARCH.md`.
