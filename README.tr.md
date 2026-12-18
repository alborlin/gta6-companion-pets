# Yoldaş Hayvanlar (Companion Pets)

[English](README.md) · **Türkçe** · [简体中文](README.zh-CN.md)

> **Bu bir fork'tur** (v1.3.0, "K9"). Aşağıdaki metin orijinal v1.0.4 sürümünü anlatır; yeni özellikler için [İngilizce README](README.md).

**v1.0.4** — **vodka** için Chop tarzı köpek, kedi & timsah yoldaşı. **larp, vodka ve `mods\` klasöründen DLL yükleyen diğer build'lerde** çalışır (Scarlett `1.0.2.1` title). `companion-pets.dll` (ve `companion-pets.ini`) dosyasını kendi build'inizin `mods\` klasörüne bırakın.

## Özellikler

- **Köpek**, **kedi** veya **timsah** sahiplenme (Scarlett ırk kataloğu)
- Takip, otur/bekle, gel, saldır (isteğe bağlı, ölümcül DPS), bırak, besle, sev
- Her boyutta peti **kucağa alma** (Numpad 8) — büyük ırklar / timsah için ölçekli offset
- **Araç yolcusu** — kabin hitch + `VehSeatOffset*`; timsah araca binmez, teleport-takip eder
- `TeleportDistance` aşılınca **yanına ışınlanma** (varsayılan 50 m)
- F6 **tam menü** (kapalıyken gizli); köşede küçük **HUD**
- Türkçe / İngilizce (F6 menü dil satırı; tercih kaydedilir); UTF-8 `DrawTextW`
- Güvenli boot (DllMain yalnızca `CreateThread`; Scarlett title bekler)

## Gereksinimler

| Öğe | Ayrıntı |
| :--- | :--- |
| Yükleyici | **larp**, **vodka** veya `mods\` klasöründen DLL yükleyen herhangi bir vodka build'i (düz `LoadLibrary`) |
| Oyun | vodka **Scarlett 1.0.2.1** |
| Sistem | Windows x64 |

## Kurulum

1. [Release](https://github.com/kadiratesdev/gta6-companion-pets/releases) sayfasından `companion-pets.dll` indirin.
2. `companion-pets.dll` (varsa `companion-pets.ini`) dosyasını **kendi build'inizin `mods\` klasörüne**, diğer modların yanına kopyalayın (`winmm.dll` **değiştirilmez**). Örnekler:

   - larp / Larp-Ayran: `%LOCALAPPDATA%\Larp-Ayran\mods\`
   - vodka: vodka kurulumunuzun `mods\` klasörü
   - diğer build'ler: o build'in `.dll` yüklediği klasör
3. İlk çalıştırmada yanına `companion-pets.ini` yazılır.
4. Kalıcılık: `mods\companion-pets\pets.json` · Log: `companion-pets.log`

## Kontroller

| Aksiyon | Tuş |
| :--- | :--- |
| Menü aç/kapa | `F6` (Esc kapatır; tek F tuşu) |
| Çağır / gönder | Numpad `0` |
| Takip / Otur / Gel / Saldır / Oyun (disk) / Besle / Sev | Numpad `1–7` |
| Bırak ve takip et | Mouse `4` |
| Kucağa al / bırak | Numpad `8` |
| Dil TR ↔ EN | F6 menü → dil satırı (`pets.json`’a kaydedilir) |

Menü **kapalıyken** yalnızca küçük yarı saydam HUD görünür (`ShowHud=0` ile tamamen kapanır). Kısa bildirimler HUD’da yanıp söner.

## `companion-pets.ini`

| Seçenek | Varsayılan | Anlamı |
| :--- | :--- | :--- |
| `Disable` | `0` | `1` = tamamen kapalı |
| `SafeMode` | `0` | `1` = sadece log, hook yok |
| `BootDelay` | `20` | Title aramadan önce bekleme (sn) |
| `ImageWait` | `600` | `larp-image-*` için azami bekleme |
| `TitleSettle` | `15` | Title göründükten sonra ek bekleme |
| `TeleportDistance` | `50` | Bu mesafeden uzakta ışınlanma (m) |
| `ShowHud` | `1` | `0` = köşe HUD’unu gizle |

İlk testte `SafeMode=1` önerilir.

## Sorun giderme

Log dosyasına bakın: DLL’nin yanında `companion-pets.log`. Spawn / araç satırları (`spawn …`, `veh …`) ayrıntılıdır. Diğer modlarla (worldsmith vb.) yüklemede kilitlenme 1.0.1’de giderildi.

### Antivirüs yanlış pozitif

Bazı antivirüs ürünleri klavye durumu okuyan modları “keylogger” diye işaretler. Bu DLL’de **ağ yok**, **tuş kaydı yok**; yalnızca oyun penceresi öndeyken birkaç kısayol (F6/Numpad0–8/oklar) okunur. Kaynak GitHub’da açık — `dll/src/input.cpp`.

## Kaynaktan derleme

```bat
cmake -S dll -B build -A x64
cmake --build build --config Release
```

## Uyarı

Resmi olmayan hayran projesidir; Rockstar / Take-Two / Larp ile bağlantılı değildir. Kendi sorumluluğunuzda kullanın.

## Lisans

MIT — [LICENSE](LICENSE). Üçüncü taraf: [NOTICE.md](NOTICE.md).


## HUD (yeni)

![HUD](docs/hud/overview.png)

Menü kapalıyken HUD oyunun can çubuklarının altında durur: hayvanın yüzü ve üç simge (ne yaptığı, sizi koruyup korumadığı, öldürücü olup olmadığı). Can çubuğu yalnızca hayvan yaralıyken görünür. Yazı tipleri `mods\companion-pets\fonts` klasöründedir; DLL ile birlikte kopyalayın. Ayrıntılar: [README.md](README.md#the-hud).
