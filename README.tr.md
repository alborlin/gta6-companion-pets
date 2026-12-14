# Yoldaş Hayvanlar (Companion Pets)

[English](README.md) · **Türkçe** · [简体中文](README.zh-CN.md)

**v1.0.0** — **GTA VI** için **Larp / Larp-Ayran** (Scarlett `1.0.2.1`) üzerinde Chop tarzı köpek & kedi yoldaşı. `companion-pets.dll` dosyasını Larp `mods\` klasörüne bırakın.

> Eski VISE/Luau deneyi PR #1’dedir; bu DLL ile ilgili değildir.

## Özellikler

- **Köpek** veya **kedi** sahiplenme (Scarlett ırk kataloğu)
- Takip, otur/bekle, gel, saldır (isteğe bağlı), bırak, besle, sev
- Küçük petleri **kucağa alma** (Numpad 8) — büyük köpekler “çok büyük” uyarısı verir
- **Araç yolcusu** — oyuncu bineince boş koltuğa oturur; gerekirse warp
- `TeleportDistance` aşılınca **yanına ışınlanma** (varsayılan 50 m)
- F6 **tam menü** (kapalıyken gizli); köşede küçük **HUD**
- Türkçe / İngilizce (`Tab`); UTF-8 `DrawTextW`
- Güvenli boot (DllMain yalnızca `CreateThread`; Scarlett title bekler)

## Gereksinimler

| Öğe | Ayrıntı |
| :--- | :--- |
| Yükleyici | **Larp-Ayran** / Larp (`mods\` LoadLibrary) |
| Oyun | GTA VI **Scarlett 1.0.2.1** |
| Sistem | Windows x64 |

## Kurulum

1. [Release](https://github.com/kadiratesdev/gta6-companion-pets/releases) sayfasından `companion-pets.dll` indirin.
2. Şuraya kopyalayın (`winmm.dll` **değiştirilmez**):

   `%LOCALAPPDATA%\Larp-Ayran\mods\`
3. İlk çalıştırmada yanına `companion-pets.ini` yazılır.
4. Kalıcılık: `mods\companion-pets\pets.json` · Log: `companion-pets.log`

## Kontroller

| Aksiyon | Tuş |
| :--- | :--- |
| Menü aç/kapa | `F6` (Esc kapatır) |
| Çağır / gönder | `F8` |
| Takip / Otur / Gel / Saldır / Bırak / Besle / Sev | Numpad `1–7` |
| Kucağa al / bırak | Numpad `8` |
| Dil TR ↔ EN | `Tab` |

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

Log dosyasına bakın: DLL’nin yanında `companion-pets.log`. Spawn / araç satırları (`spawn …`, `veh …`) ayrıntılıdır.

## Kaynaktan derleme

```bat
cmake -S dll -B build -A x64
cmake --build build --config Release
```

## Uyarı

Resmi olmayan hayran projesidir; Rockstar / Take-Two / Larp ile bağlantılı değildir. Kendi sorumluluğunuzda kullanın.

## Lisans

MIT — [LICENSE](LICENSE). Üçüncü taraf: [NOTICE.md](NOTICE.md).
