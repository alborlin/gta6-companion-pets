// hud-tool: tests the HUD without the game (run it under Wine on Linux, since that is what the game uses).
//   hud-tool.exe --selftest            checks the timing logic, the fonts and the layout bounds
//   hud-tool.exe --render <folder>     writes a PNG of every HUD state, English and Turkish, at three sizes
//   hud-tool.exe --shot <png> <folder> draws the HUD and the menu on a game screenshot
//   --fonts <folder>                   where the .ttf files are (default: companion-pets\fonts next to the exe)

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>
#include <vector>

#include "cp_hud.h"
#include "cp_hud_fonts.h"
#include "cp_hud_paint.h"
#include "cp_i18n.h"
#include "cp_log.h"
#include "cp_overlay.h"

namespace cp {
// The tool has no log file: the DLL's log calls print here.
void logf(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}
}  // namespace cp

using namespace cp;
using namespace Gdiplus;

namespace {

int g_failed = 0;
void check(bool ok, const char* name) {
    printf("%s %s\n", ok ? "ok  " : "FAIL", name);
    if (!ok) g_failed++;
}

std::wstring g_font_dir;

HudState base_state(Lang lang) {
    HudState s;
    s.present = true;
    s.species_icon = OverlayIconDog;
    s.name = "Buddy";
    s.mode_label = tr(lang, "hud_following");
    s.stance_label = tr(lang, "hud_defending");
    s.tackle_label = tr(lang, "hud_hold");
    s.hurt_label = tr(lang, "hud_hurt");
    return s;
}

// ---------- logic ----------

void test_logic() {
    {
        HudAnim a;
        hud_anim_apply(a, base_state(Lang::En), 1000);
        check(!a.mode_flash_until && !a.stance_flash_until && !a.tackle_flash_until && !a.hurt_flash_until,
              "first_snapshot_no_flash");
    }
    {
        HudAnim a;
        HudState s = base_state(Lang::En);
        hud_anim_apply(a, s, 1000);
        s.lethal = true;
        hud_anim_apply(a, s, 2000);
        check(a.tackle_flash_until == 4200 && !a.mode_flash_until && !a.stance_flash_until, "lethal_toggle_flashes_tackle");
        s.lethal = false;
        hud_anim_apply(a, s, 3000);
        check(a.tackle_flash_until == 5200 && !a.shown.lethal, "refire_restarts_timer");
        s.stance = HudStance::Passive;
        hud_anim_apply(a, s, 3100);
        check(a.stance_flash_until == 5300 && a.tackle_flash_until == 0, "one_label_at_a_time");
    }
    {
        HudAnim a;
        HudState s = base_state(Lang::En);
        hud_anim_apply(a, s, 1000);
        s.sniff = HudSniff::Going;
        hud_anim_apply(a, s, 2000);
        const bool flashed = a.mode_flash_until == 4200;
        s.mode = HudMode::Staying;
        hud_anim_apply(a, s, 2500);
        check(flashed && a.mode_flash_until == 4200, "mode_and_sniff_share_chip");
    }
    {
        HudAnim a;
        HudState s = base_state(Lang::En);
        hud_anim_apply(a, s, 1000);
        s.health = 0.8f;
        hud_anim_apply(a, s, 2000);
        check(a.hit_until == 7000 && hud_bar_wanted(a, 6999), "hit_starts_timer");
        s.health = 1.f;
        hud_anim_apply(a, s, 3000);
        check(hud_bar_wanted(a, 6999) && !hud_bar_wanted(a, 7001), "full_health_hides_bar");
    }
    {
        HudAnim a;
        HudState s = base_state(Lang::En);
        s.health = 0.5f;
        hud_anim_apply(a, s, 1000);
        s.health = 0.9f;
        hud_anim_apply(a, s, 2000);
        check(a.hit_until == 0 && hud_bar_wanted(a, 2000), "heal_no_timer");
    }
    {
        HudAnim a;
        HudState s = base_state(Lang::En);
        hud_anim_apply(a, s, 1000);
        s.health = std::numeric_limits<float>::quiet_NaN();
        hud_anim_apply(a, s, 2000);
        const bool nan_ok = a.shown.health == 1.f && a.hit_until == 0;
        s.health = 7.f;
        hud_anim_apply(a, s, 2100);
        const bool hi_ok = a.shown.health == 1.f;
        s.health = -3.f;
        hud_anim_apply(a, s, 2200);
        check(nan_ok && hi_ok && a.shown.health == 0.f, "garbage_health_clamped");
    }
    {
        HudAnim a;
        HudState s = base_state(Lang::En);
        s.health = 0.6f;
        hud_anim_apply(a, s, 1000);
        hud_anim_tick(a, 1300, 300);
        const bool half = a.bar_alpha > 0.45f && a.bar_alpha < 0.55f;
        const bool moving = hud_anim_tick(a, 1600, 300);
        check(half && a.bar_alpha == 1.f && !moving && !hud_anim_tick(a, 1700, 100), "bar_alpha_eases");
    }
    {
        HudAnim a;
        HudState s = base_state(Lang::En);
        hud_anim_apply(a, s, 1000);
        const bool idle = hud_panel_opacity(1, a, false, 1000) == kHudFadedOpacity;
        const bool toast = hud_panel_opacity(1, a, true, 1000) == 1.f;
        s.lethal = true;
        hud_anim_apply(a, s, 2000);
        check(idle && toast && hud_panel_opacity(1, a, false, 2100) == 1.f && hud_panel_opacity(1, a, false, 4300) ==
                                                                                 kHudFadedOpacity &&
                  hud_panel_opacity(2, a, true, 2100) == 0.f && hud_panel_opacity(0, a, false, 9000) == 1.f,
              "opacity_rules");
    }
    {
        HudAnim a;
        HudState s;
        hud_anim_apply(a, s, 1000);
        check(!hud_bar_wanted(a, 1000) && !hud_anim_tick(a, 1100, 100), "dismissed");
        // A pet that has just been summoned does not flash everything.
        hud_anim_apply(a, base_state(Lang::En), 2000);
        check(!hud_flash_live(a, 2001), "appearing_pet_no_flash");
    }
    {
        // The overlay only repaints when something it drew from has changed: an open word closing must count.
        HudAnim a;
        HudState s = base_state(Lang::En);
        hud_anim_apply(a, s, 1000);
        const int closed = hud_flash_bits(a, 1500);
        s.lethal = true;
        hud_anim_apply(a, s, 2000);
        const int open = hud_flash_bits(a, 4199);
        check(closed == 0 && open != 0 && hud_flash_bits(a, 4200) == 0, "label_closing_is_a_change");
    }
}

// ---------- fonts and strings ----------

void test_fonts_and_strings() {
    hud_fonts_free();
    const HudFonts& missing = hud_fonts_load(L"Z:\\no\\such\\folder");
    check(missing.caps && missing.text && missing.text_bold && !missing.bundled, "fonts_missing_fallback");
    hud_fonts_free();
    const HudFonts& f = hud_fonts_load(g_font_dir.c_str());
    check(f.caps && f.text && f.text_bold && f.bundled, "fonts_bundled");

    static const char* keys[] = {"hud_following", "hud_staying", "hud_coming", "hud_roaming", "hud_attacking",
                                 "hud_vehicle", "hud_entering", "hud_carried", "hud_spawning", "hud_defending",
                                 "hud_passive", "hud_attacks_off", "hud_hold", "hud_lethal", "hud_hurt",
                                 "hud_searching", "hud_scent", "hud_found", "hud_menu_title"};
    bool all = true;
    for (const char* k : keys) {
        for (Lang l : {Lang::Tr, Lang::En}) {
            const char* v = tr(l, k);
            if (!v || !*v || std::string(v) == k) all = false;
        }
    }
    // U+0130, the dotted capital I, as UTF-8.
    all = all && std::string(tr(Lang::Tr, "hud_following")).find("\xC4\xB0") != std::string::npos;
    check(all, "i18n_caps_present");
}

// ---------- layout bounds ----------

HudState worst_state(Lang lang) {
    HudState s = base_state(lang);
    s.mode = HudMode::EnteringVehicle;
    s.mode_label = tr(lang, "hud_entering");
    s.stance = HudStance::AttacksOff;
    s.stance_label = tr(lang, "hud_attacks_off");
    s.lethal = true;
    s.tackle_label = tr(lang, "hud_lethal");
    s.hurt = true;
    s.health = 0.3f;
    s.name = "Buddy the very long named dog of Leonida";
    s.sniff = HudSniff::Found;
    s.sniff_label = tr(lang, "hud_found");
    s.sniff_m = 123.f;
    s.sniff_dir = HudDir::Left;
    s.drug = "meth (crystal)";
    return s;
}

std::string help_text(Lang lang, int times) {
    std::string t;
    for (int i = 0; i < times; i++) t += std::string(i ? " " : "") + tr(lang, "help_keys");
    return t;
}

// True when nothing was drawn outside the w x h box that sits `band` pixels inside the bitmap.
bool band_clear(Bitmap& bmp, int band, int w, int h) {
    for (int y = 0; y < static_cast<int>(bmp.GetHeight()); y++) {
        for (int x = 0; x < static_cast<int>(bmp.GetWidth()); x++) {
            if (x >= band && x < band + w && y >= band && y < band + h) continue;
            Color c;
            bmp.GetPixel(x, y, &c);
            if (c.GetA() != 0) {
                printf("     pixel %d,%d (box %d..%d, %d..%d) alpha %d\n", x, y, band, band + w - 1, band, band + h - 1, c.GetA());
                return false;
            }
        }
    }
    return true;
}

void test_layout() {
    const HudFonts& f = hud_fonts_load(g_font_dir.c_str());
    bool clear = true, short_enough = true;
    for (float u : {0.5f, 0.75f, 1.0f}) {
        const HudSize sz = hud_measure_max(u);
        for (Lang lang : {Lang::En, Lang::Tr}) {
            for (int open = 0; open < 4; open++) {
                for (int corner = 0; corner < 4; corner++) {
                    HudAnim a;
                    a.shown = worst_state(lang);
                    a.primed = true;
                    a.bar_alpha = 1.f;
                    (open == 0 ? a.mode_flash_until : open == 1 ? a.stance_flash_until
                     : open == 2 ? a.tackle_flash_until : a.hurt_flash_until) = 999999;
                    if (open == 0) a.shown.sniff = HudSniff::None;  // the doing chip shows the mode word
                    HudToast t{help_text(lang, 3), ToastKind::Drugs, true};
                    const int band = 8;
                    Bitmap bmp(sz.w + 2 * band, sz.h + 2 * band, PixelFormat32bppPARGB);
                    Graphics g(&bmp);
                    g.Clear(Color(0, 0, 0, 0));
                    g.TranslateTransform(static_cast<REAL>(band), static_cast<REAL>(band));
                    hud_paint(g, f, a, t, u, sz.w, sz.h, (corner & 1) != 0, (corner & 2) != 0, 1000);
                    if (!band_clear(bmp, band, sz.w, sz.h)) {
                        clear = false;
                        printf("     outside its box: u=%.2f lang=%d open=%d corner=%d\n", u, static_cast<int>(lang), open, corner);
                    }
                    if (hud_toast_height(g, f, t, u) > 110.f * u + 0.5f) short_enough = false;
                }
            }
        }
    }
    check(clear, "max_size_holds_everything");

    // Words far longer than any translation: they are cut, never drawn outside the window.
    bool long_ok = true;
    const std::string huge(90, 'W');
    for (float u : {0.5f, 1.0f}) {
        const HudSize sz = hud_measure_max(u);
        for (int open = 0; open < 4; open++) {
            for (int corner = 0; corner < 4; corner++) {
                HudAnim a;
                a.shown = worst_state(Lang::En);
                a.shown.mode_label = a.shown.stance_label = a.shown.tackle_label = a.shown.hurt_label = huge;
                a.shown.sniff_label = huge;
                a.shown.drug = huge;
                a.shown.name = huge;
                a.primed = true;
                a.bar_alpha = 1.f;
                (open == 0 ? a.mode_flash_until : open == 1 ? a.stance_flash_until
                 : open == 2 ? a.tackle_flash_until : a.hurt_flash_until) = 999999;
                HudToast t{huge + ": " + huge, ToastKind::Danger, true};
                const int band = 8;
                Bitmap bmp(sz.w + 2 * band, sz.h + 2 * band, PixelFormat32bppPARGB);
                Graphics g(&bmp);
                g.Clear(Color(0, 0, 0, 0));
                g.TranslateTransform(static_cast<REAL>(band), static_cast<REAL>(band));
                hud_paint(g, f, a, t, u, sz.w, sz.h, (corner & 1) != 0, (corner & 2) != 0, 1000);
                if (!band_clear(bmp, band, sz.w, sz.h)) long_ok = false;
            }
        }
    }
    check(long_ok, "overlong_words_stay_inside");
    check(short_enough, "toast_never_taller");

    bool menu_ok = true;
    for (int cursor : {0, 9, 17}) {
        int first = -1, vis = -1;
        const HudSize m = hud_measure_menu(18, cursor, 0.5f, 200, &first, &vis);
        if (m.h > 200 || vis >= 18 || vis < 3 || cursor < first || cursor >= first + vis || first < 0 || first + vis > 18)
            menu_ok = false;
    }
    int first = -1, vis = -1;
    const HudSize all = hud_measure_menu(18, 5, 1.f, 1200, &first, &vis);
    menu_ok = menu_ok && first == 0 && vis == 18 && all.h <= 1200;
    check(menu_ok, "menu_fits_client");

    // The window sits under the game's bars by default and never leaves the client, even a tiny one.
    const HudRect d = hud_place(0, 2560, 1440, 442, 237, 1.f, false);
    check(d.x == 47 && d.y == 157 && d.w == 442 && d.h == 237, "default_under_bars");
    bool inside = true;
    for (int pos = 0; pos <= 5; pos++) {
        for (int ch : {1440, 1080, 720, 240}) {
            const int cw = ch == 240 ? 320 : ch * 16 / 9;
            const float u = static_cast<float>(ch) / 1440.f < 0.25f ? 0.25f : static_cast<float>(ch) / 1440.f;
            for (bool menu : {false, true}) {
                HudSize sz = menu ? hud_measure_menu(18, 9, u, ch, nullptr, nullptr) : hud_measure_max(u);
                const HudRect r = hud_place(pos, cw, ch, sz.w, sz.h, u, menu);
                if (r.x < 0 || r.y < 0 || r.x + r.w > cw || r.y + r.h > ch || r.w <= 0 || r.h <= 0) inside = false;
            }
        }
    }
    check(inside, "placement_inside_client");
    // One HUD size per client height: the window is not resized for messages (what made the old card clip).
    check(hud_measure_max(1.f).w == hud_measure_max(1.f).w && hud_measure_max(1.f).h == 237, "steady_hud_size");
}

// ---------- rendering ----------

int png_clsid(CLSID* out) {
    UINT n = 0, bytes = 0;
    GetImageEncodersSize(&n, &bytes);
    if (!bytes) return -1;
    std::vector<BYTE> buf(bytes);
    auto* info = reinterpret_cast<ImageCodecInfo*>(buf.data());
    GetImageEncoders(n, bytes, info);
    for (UINT i = 0; i < n; i++) {
        if (wcscmp(info[i].MimeType, L"image/png") == 0) {
            *out = info[i].Clsid;
            return 0;
        }
    }
    return -1;
}

std::wstring g_out;
CLSID g_png;
int g_written = 0;

void save(Bitmap& bmp, const char* name, Lang lang, int client_h) {
    wchar_t file[512];
    swprintf(file, 512, L"%s\\%hs_%hs_%d.png", g_out.c_str(), name, lang == Lang::Tr ? "tr" : "en", client_h);
    if (bmp.Save(file, &g_png, nullptr) == Ok) g_written++;
    else printf("could not write %ls\n", file);
}

struct Shot {
    const char* name;
    std::function<void(HudState&, HudAnim&, HudToast&, Lang)> set;
    bool right = false;
    float opacity = 1.f;
    bool only_1440 = false;
};

void render_hud(const HudFonts& f, const Shot& shot, Lang lang, int client_h) {
    const float u = static_cast<float>(client_h) / 1440.f;
    const HudSize sz = hud_measure_max(u);
    const int pad = static_cast<int>(24 * u);
    HudAnim a;
    a.shown = base_state(lang);
    a.primed = true;
    HudToast t;
    shot.set(a.shown, a, t, lang);
    if (a.shown.health < 0.999f) a.bar_alpha = 1.f;

    Bitmap layer(sz.w, sz.h, PixelFormat32bppPARGB);
    {
        Graphics g(&layer);
        g.Clear(Color(0, 0, 0, 0));
        hud_paint(g, f, a, t, u, sz.w, sz.h, shot.right, false, 1000);
    }
    Bitmap out(sz.w + 2 * pad, sz.h + 2 * pad, PixelFormat32bppARGB);
    Graphics g(&out);
    g.Clear(Color(255, 0x1B, 0x1F, 0x3A));
    Pen box(Color(60, 255, 255, 255), 1.f);  // the window's edge, to judge margins
    g.DrawRectangle(&box, pad - 1, pad - 1, sz.w + 1, sz.h + 1);
    ColorMatrix cm = {{{1, 0, 0, 0, 0}, {0, 1, 0, 0, 0}, {0, 0, 1, 0, 0}, {0, 0, 0, shot.opacity, 0}, {0, 0, 0, 0, 1}}};
    ImageAttributes at;
    at.SetColorMatrix(&cm);
    g.DrawImage(&layer, Rect(pad, pad, sz.w, sz.h), 0, 0, sz.w, sz.h, UnitPixel, &at);
    save(out, shot.name, lang, client_h);
}

void render_menu(const HudFonts& f, const char* name, Lang lang, int client_h, int max_h, int cursor, bool toast) {
    const float u = static_cast<float>(client_h) / 1440.f;
    HudMenu m;
    m.title = tr(lang, "hud_menu_title");
    m.on_word = tr(lang, "on");
    m.off_word = tr(lang, "off");
    m.cursor = cursor;
    const std::string on = m.on_word, off = m.off_word;
    auto kv = [&](const char* key, const std::string& v) { return std::string(tr(lang, key)) + ": " + v; };
    m.lines = {tr(lang, "lang_toggle"), kv("species_dog", "") , kv("breed", "Rottweiler"), "Look: 3 / 8", kv("name", "Buddy"),
               tr(lang, "dismiss"), tr(lang, "cmd_carry"), tr(lang, "cmd_roam"), tr(lang, "home_add"),
               kv("opt_sniff", on), kv("opt_boot", on), kv("opt_invincible", off), kv("opt_blip", on), kv("opt_hud", on),
               kv("opt_hud_pos", tr(lang, "hud_pos_0")), kv("opt_vehicle", on), kv("opt_attack", on), tr(lang, "help_keys")};
    m.lines[1] = std::string(lang == Lang::Tr ? "Tür" : "Species") + ": " + tr(lang, "species_dog");
    int first = 0, vis = 0;
    const HudSize sz = hud_measure_menu(static_cast<int>(m.lines.size()), cursor, u, max_h, &first, &vis);
    const int pad = static_cast<int>(24 * u);
    Bitmap layer(sz.w, sz.h, PixelFormat32bppPARGB);
    {
        Graphics g(&layer);
        g.Clear(Color(0, 0, 0, 0));
        HudToast t{toast ? tr(lang, "home_set") : "", ToastKind::Normal, toast};
        hud_paint_menu(g, f, m, t, u, sz.w, sz.h, first, vis);
    }
    Bitmap out(sz.w + 2 * pad, sz.h + 2 * pad, PixelFormat32bppARGB);
    Graphics g(&out);
    g.Clear(Color(255, 0x1B, 0x1F, 0x3A));
    g.DrawImage(&layer, pad, pad, sz.w, sz.h);
    save(out, name, lang, client_h);
}

int render_all() {
    if (png_clsid(&g_png) != 0) {
        printf("no PNG encoder\n");
        return 1;
    }
    const HudFonts& f = hud_fonts_load(g_font_dir.c_str());
    using S = HudState;
    using A = HudAnim;
    using T = HudToast;
    auto mode = [](HudMode m, const char* key) {
        return [=](S& s, A& a, T&, Lang l) {
            s.mode = m;
            s.mode_label = tr(l, key);
            a.mode_flash_until = 999999;
        };
    };
    std::vector<Shot> shots = {
        {"healthy", [](S&, A&, T&, Lang) {}},
        {"hurt", [](S& s, A&, T&, Lang) { s.hurt = true; s.health = 0.34f; }},
        {"hit_but_fine", [](S& s, A& a, T&, Lang) { s.health = 0.82f; a.hit_until = 999999; }},
        {"lethal_hurt", [](S& s, A& a, T&, Lang l) {
             s.hurt = true; s.health = 0.2f; s.lethal = true; s.tackle_label = tr(l, "hud_lethal"); a.tackle_flash_until = 999999; }},
        {"label_open_hold", [](S&, A& a, T&, Lang) { a.tackle_flash_until = 999999; }},
        {"defending", [](S&, A& a, T&, Lang) { a.stance_flash_until = 999999; }},
        {"passive", [](S& s, A& a, T&, Lang l) { s.stance = HudStance::Passive; s.stance_label = tr(l, "hud_passive"); a.stance_flash_until = 999999; }},
        {"attacks_off", [](S& s, A& a, T&, Lang l) { s.stance = HudStance::AttacksOff; s.stance_label = tr(l, "hud_attacks_off"); a.stance_flash_until = 999999; }},
        {"mode_following", mode(HudMode::Following, "hud_following")},
        {"mode_staying", mode(HudMode::Staying, "hud_staying")},
        {"mode_coming", mode(HudMode::Coming, "hud_coming")},
        {"mode_roaming", mode(HudMode::Roaming, "hud_roaming")},
        {"mode_attacking", mode(HudMode::Attacking, "hud_attacking")},
        {"mode_vehicle", mode(HudMode::Vehicle, "hud_vehicle")},
        {"mode_entering", mode(HudMode::EnteringVehicle, "hud_entering")},
        {"mode_carried", mode(HudMode::Carried, "hud_carried")},
        {"mode_spawning", mode(HudMode::Spawning, "hud_spawning")},
        {"sniff_searching", [](S& s, A&, T& t, Lang l) {
             s.sniff = HudSniff::Searching; s.sniff_label = tr(l, "hud_searching"); s.sniff_m = 12; s.sniff_dir = HudDir::Ahead;
             t = {l == Lang::Tr ? "Buddy arıyor" : "Buddy is searching", ToastKind::Drugs, true}; }},
        {"sniff_going_left", [](S& s, A& a, T&, Lang l) {
             s.sniff = HudSniff::Going; s.sniff_label = tr(l, "hud_scent"); s.sniff_m = 8; s.sniff_dir = HudDir::Left; a.mode_flash_until = 999999; }},
        {"sniff_found_cocaine", [](S& s, A&, T& t, Lang l) {
             s.sniff = HudSniff::Found; s.sniff_label = tr(l, "hud_found"); s.sniff_m = 3; s.sniff_dir = HudDir::Behind; s.drug = "cocaine";
             t = {l == Lang::Tr ? "Buddy uyuşturucu buldu: cocaine" : "Buddy found drugs: cocaine", ToastKind::Drugs, true}; }},
        {"toast_short", [](S&, A&, T& t, Lang l) { t = {tr(l, "status_following"), ToastKind::Normal, true}; }},
        {"toast_danger", [](S& s, A&, T& t, Lang l) { s.lethal = true; s.tackle_label = tr(l, "hud_lethal"); t = {"Lethal tackles: ON", ToastKind::Danger, true}; }},
        {"toast_three_lines", [](S&, A&, T& t, Lang l) { t = {help_text(l, 1), ToastKind::Normal, true}; }},
        {"toast_too_long", [](S&, A&, T& t, Lang l) { t = {help_text(l, 3), ToastKind::Normal, true}; }},
        {"toast_no_pet", [](S& s, A&, T& t, Lang l) { s.present = false; t = {tr(l, "status_dismissed"), ToastKind::Normal, true}; }},
        {"faded", [](S&, A&, T&, Lang) {}, false, kHudFadedOpacity, true},
        {"right_aligned", [](S& s, A& a, T& t, Lang l) { s.hurt = true; s.health = 0.4f; a.stance_flash_until = 999999; t = {tr(l, "status_fed"), ToastKind::Normal, true}; }, true, 1.f, true},
        {"cat", [](S& s, A&, T&, Lang) { s.species_icon = OverlayIconCat; s.name = "Luna"; s.health = 0.7f; }, false, 1.f, true},
        {"alligator", [](S& s, A&, T&, Lang) { s.species_icon = OverlayIconAlligator; s.name = "Rex"; s.health = 0.7f; }, false, 1.f, true},
    };
    for (const Shot& shot : shots) {
        for (Lang lang : {Lang::En, Lang::Tr}) {
            for (int ch : {1440, 1080, 720}) {
                if (shot.only_1440 && (ch != 1440 || lang != Lang::En)) continue;
                render_hud(f, shot, lang, ch);
            }
        }
    }
    for (Lang lang : {Lang::En, Lang::Tr}) {
        render_menu(f, "menu", lang, 1440, 1200, 9, false);
        render_menu(f, "menu_toast", lang, 1080, 900, 8, true);
        render_menu(f, "menu_scrolled", lang, 720, 230, 12, false);
    }
    // The same pictures with the system font, as a player without the fonts folder would see them.
    hud_fonts_free();
    const HudFonts& fb = hud_fonts_load(L"Z:\\no\\such\\folder");
    Shot fallback{"fallback_fonts", [](S& s, A& a, T& t, Lang l) {
                      s.hurt = true; s.health = 0.4f; a.stance_flash_until = 999999;
                      t = {l == Lang::Tr ? "Buddy uyuşturucu buldu: cocaine" : "Buddy found drugs: cocaine", ToastKind::Drugs, true}; }};
    for (Lang lang : {Lang::En, Lang::Tr}) render_hud(fb, fallback, lang, 1440);
    printf("wrote %d PNGs\n", g_written);
    return g_written > 0 ? 0 : 1;
}

std::wstring widen(const char* s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring w(static_cast<size_t>(n > 0 ? n - 1 : 0), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    return w;
}

// Draws the HUD at its default place on a game screenshot, to judge it against the game's own HUD.
int render_on_shot(const std::wstring& in, const std::wstring& out_dir) {
    if (png_clsid(&g_png) != 0) return 1;
    const HudFonts& f = hud_fonts_load(g_font_dir.c_str());
    struct Case { const char* name; int n; };
    for (const Case& c : {Case{"shot_healthy", 0}, Case{"shot_hurt_lethal", 1}, Case{"shot_drugs", 2}, Case{"shot_menu", 3}}) {
        Bitmap shot(in.c_str());
        if (shot.GetLastStatus() != Ok || !shot.GetHeight()) {
            printf("could not read the screenshot\n");
            return 1;
        }
        const int cw = static_cast<int>(shot.GetWidth()), ch = static_cast<int>(shot.GetHeight());
        const float u = static_cast<float>(ch) / 1440.f;
        HudAnim a;
        a.shown = base_state(Lang::En);
        a.primed = true;
        HudToast t;
        if (c.n == 1) {
            a.shown.hurt = true;
            a.shown.health = 0.3f;
            a.shown.lethal = true;
            a.shown.tackle_label = tr(Lang::En, "hud_lethal");
            a.shown.mode = HudMode::Attacking;
            a.tackle_flash_until = 999999;
            a.bar_alpha = 1.f;
            t = {"Lethal tackles: ON", ToastKind::Danger, true};
        } else if (c.n == 2) {
            a.shown.sniff = HudSniff::Found;
            a.shown.sniff_label = tr(Lang::En, "hud_found");
            a.shown.sniff_m = 3;
            a.shown.sniff_dir = HudDir::Left;
            a.shown.drug = "cocaine";
            t = {"Buddy found drugs: cocaine", ToastKind::Drugs, true};
        }
        Graphics g(&shot);
        if (c.n == 3) {
            HudMenu m;
            m.title = tr(Lang::En, "hud_menu_title");
            m.on_word = "On";
            m.off_word = "Off";
            m.cursor = 9;
            m.lines = {"Language: English", "Species: Dog", "Breed: Rottweiler", "Look: 3 / 8", "Name: Buddy", "Dismiss",
                       "Pick up / put down", "Roam here", "Make this a home", "Sniff out drugs: On", "Spawn on boot: On",
                       "Invincibility: Off", "Map blip: On", "Show HUD: On", "HUD position: top left",
                       "Vehicle passenger: On", "Attack command: On", tr(Lang::En, "help_keys")};
            int first = 0, vis = 0;
            const HudSize sz = hud_measure_menu(18, 9, u, ch - static_cast<int>((kHudTop + 24.f) * u), &first, &vis);
            const HudRect r = hud_place(0, cw, ch, sz.w, sz.h, u, true);
            g.TranslateTransform(static_cast<REAL>(r.x), static_cast<REAL>(r.y));
            hud_paint_menu(g, f, m, t, u, r.w, r.h, first, vis);
        } else {
            const HudSize sz = hud_measure_max(u);
            const HudRect r = hud_place(0, cw, ch, sz.w, sz.h, u, false);
            g.TranslateTransform(static_cast<REAL>(r.x), static_cast<REAL>(r.y));
            hud_paint(g, f, a, t, u, r.w, r.h, false, false, 1000);
        }
        const std::wstring file = out_dir + L"\\" + widen(c.name) + L".png";
        if (shot.Save(file.c_str(), &g_png, nullptr) == Ok) g_written++;
    }
    printf("wrote %d screenshots\n", g_written);
    return g_written ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    bool selftest = false, render = false;
    std::wstring shot_in;
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring dir = exe;
    dir = dir.substr(0, dir.find_last_of(L"\\/"));
    g_font_dir = dir + L"\\companion-pets\\fonts";
    for (int i = 1; i < argc; i++) {
        const std::string arg = argv[i];
        if (arg == "--selftest") selftest = true;
        else if (arg == "--render" && i + 1 < argc) {
            render = true;
            g_out = widen(argv[++i]);
        } else if (arg == "--fonts" && i + 1 < argc) g_font_dir = widen(argv[++i]);
        else if (arg == "--shot" && i + 2 < argc) {  // --shot <game screenshot> <folder>
            shot_in = widen(argv[++i]);
            g_out = widen(argv[++i]);
        }
    }
    if (!selftest && !render && shot_in.empty()) {
        printf("usage: hud-tool --selftest | --render <folder> | --shot <screenshot.png> <folder>  [--fonts <folder>]\n");
        return 2;
    }
    GdiplusStartupInput in;
    ULONG_PTR token = 0;
    if (GdiplusStartup(&token, &in, nullptr) != Ok) {
        printf("GDI+ did not start\n");
        return 1;
    }
    int rc = 0;
    if (selftest) {
        test_logic();
        test_fonts_and_strings();
        test_layout();
        printf("%s\n", g_failed ? "SELFTEST FAILED" : "selftest passed");
        rc = g_failed ? 1 : 0;
    }
    if (render && rc == 0) rc = render_all();
    if (!shot_in.empty() && rc == 0) rc = render_on_shot(shot_in, g_out);
    hud_fonts_free();
    GdiplusShutdown(token);
    return rc;
}
