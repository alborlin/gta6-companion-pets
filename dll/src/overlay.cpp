#include "cp_overlay.h"
#include "cp_config.h"
#include "cp_log.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#include <windows.h>
#include <objidl.h>

// GDI+ (cute rounded UI). Linked via gdiplus.lib in CMake.
#include <gdiplus.h>

namespace cp {
namespace {

using namespace Gdiplus;

HWND g_hwnd = nullptr;
HWND g_game = nullptr;
DWORD g_game_tid = 0;
wchar_t g_game_title[512]{};
wchar_t g_game_class[256]{};
ULONG_PTR g_gdiplus_token = 0;
std::mutex g_mu;
std::string g_hud_name, g_hud_state, g_hud_breed;
int g_hud_icon = 0;
std::string g_toast;
ULONGLONG g_toast_until = 0;
std::vector<std::string> g_menu;
std::vector<int> g_icons;
int g_cursor = 0;
bool g_menu_on = false;
bool g_hud_enabled = true;
bool g_running = false;
bool g_dirty = true;
std::wstring g_last_paint_key;
ULONGLONG g_last_fg_check = 0;
bool g_fg_title_ok = true;
bool g_fg_gate_was_ok = false;
std::wstring g_fg_match_wide;
int g_overlay_x = 0;
int g_overlay_y = 0;
int g_overlay_w = 0;
int g_overlay_h = 0;
bool g_overlay_bounds_ok = false;

// Size/pos sync is synchronous so UpdateLayeredWindow never races a stale HWND size.
constexpr UINT kSwpSafe = SWP_NOACTIVATE | SWP_NOSENDCHANGING;

struct Candidate {
    HWND hwnd = nullptr;
    DWORD tid = 0;
    int area = 0;
    int score = 0;
    wchar_t title[512]{};
    wchar_t cls[256]{};
};
std::vector<Candidate> g_enum_buf;

float dpi_scale(HWND hwnd) {
    UINT dpi = 96;
    HMODULE user = GetModuleHandleW(L"user32.dll");
    if (user) {
        using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
        auto fn = reinterpret_cast<GetDpiForWindowFn>(GetProcAddress(user, "GetDpiForWindow"));
        if (fn && hwnd) dpi = fn(hwnd);
    }
    if (dpi < 96) dpi = 96;
    return dpi / 96.f;
}

int sx(float v, float scale) { return (int)std::lround(v * scale); }

std::wstring utf8_to_wide(const char* utf8) {
    if (!utf8 || !*utf8) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(static_cast<size_t>(n - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w.data(), n);
    return w;
}

bool contains_ci(const wchar_t* hay, const wchar_t* needle) {
    if (!hay || !needle || !*needle) return false;
    for (const wchar_t* p = hay; *p; ++p) {
        const wchar_t* h = p;
        const wchar_t* n = needle;
        while (*h && *n) {
            wchar_t a = *h, b = *n;
            if (a >= L'A' && a <= L'Z') a = static_cast<wchar_t>(a - L'A' + L'a');
            if (b >= L'A' && b <= L'Z') b = static_cast<wchar_t>(b - L'A' + L'a');
            if (a != b) break;
            ++h;
            ++n;
        }
        if (!*n) return true;
    }
    return false;
}

bool is_foreign_mod_window(const wchar_t* title, const wchar_t* cls, HINSTANCE inst) {
    static const wchar_t* kBad[] = {
        L"worldsmith", L"optiscaler", L"opti scaler", L"reshade", L"specialk", L"rtss",
        L"companionpets", L"companion-pets", L"companion pets overlay",
    };
    for (auto* bad : kBad) {
        if (contains_ci(title, bad) || contains_ci(cls, bad)) return true;
    }
    if (inst) {
        wchar_t mod[MAX_PATH]{};
        if (GetModuleFileNameW(inst, mod, MAX_PATH)) {
            for (auto* bad : kBad) {
                if (contains_ci(mod, bad)) return true;
            }
            if (contains_ci(mod, L"\\mods\\") || contains_ci(mod, L"/mods/")) {
                if (!contains_ci(mod, L"companion-pets")) return true;
            }
        }
    }
    return false;
}

int score_candidate(const Candidate& c) {
    int score = c.area / 1000;
    if (contains_ci(c.title, L"larp") || contains_ci(c.title, L"americas") ||
        contains_ci(c.title, L"victory") || contains_ci(c.title, L"darner") ||
        contains_ci(c.title, L"gta") || contains_ci(c.title, L"grand theft")) {
        score += 50000;
    }
    if (contains_ci(c.title, L"fps") || contains_ci(c.title, L"ms/frame")) score += 20000;
    if (contains_ci(c.cls, L"unreal") || contains_ci(c.cls, L"scarlett") || contains_ci(c.cls, L"larp"))
        score += 10000;
    if (wcslen(c.title) == 0) score -= 5000;
    if (contains_ci(c.title, L"_menu") || contains_ci(c.cls, L"_menu")) score -= 40000;
    return score;
}

BOOL CALLBACK enum_windows_cb(HWND hwnd, LPARAM self) {
    if (!IsWindowVisible(hwnd)) return TRUE;
    DWORD pid = 0;
    DWORD tid = GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId()) return TRUE;
    if (hwnd == reinterpret_cast<HWND>(self)) return TRUE;
    if (GetWindow(hwnd, GW_OWNER)) return TRUE;
    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    if (!(style & WS_VISIBLE)) return TRUE;
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    RECT rc{};
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if ((ex & WS_EX_TOOLWINDOW) && !(style & WS_CAPTION) && !(style & WS_THICKFRAME)) {
        if (w < 640 || h < 360) return TRUE;
    }
    if (w < 320 || h < 240) return TRUE;

    Candidate c;
    c.hwnd = hwnd;
    c.tid = tid;
    c.area = w * h;
    GetWindowTextW(hwnd, c.title, 512);
    GetClassNameW(hwnd, c.cls, 256);
    HINSTANCE inst = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(hwnd, GWLP_HINSTANCE));
    if (is_foreign_mod_window(c.title, c.cls, inst)) {
        char narrow[512]{};
        WideCharToMultiByte(CP_UTF8, 0, c.title, -1, narrow, 512, nullptr, nullptr);
        logf("overlay: reject foreign HWND=%p title=\"%s\"", hwnd, narrow);
        return TRUE;
    }
    c.score = score_candidate(c);
    g_enum_buf.push_back(c);
    return TRUE;
}

bool adopt_candidate(const Candidate& c) {
    g_game = c.hwnd;
    g_game_tid = c.tid;
    wcsncpy_s(g_game_title, c.title, _TRUNCATE);
    wcsncpy_s(g_game_class, c.cls, _TRUNCATE);
    char narrow[512]{};
    WideCharToMultiByte(CP_UTF8, 0, g_game_title, -1, narrow, 512, nullptr, nullptr);
    logf("overlay: captured game HWND=%p tid=%lu title=\"%s\" score=%d", g_game, (unsigned long)g_game_tid, narrow,
         c.score);
    return true;
}

bool capture_game_window(HWND overlay) {
    g_enum_buf.clear();
    EnumWindows(enum_windows_cb, reinterpret_cast<LPARAM>(overlay));
    if (g_enum_buf.empty()) {
        if (g_game && !IsWindow(g_game)) {
            g_game = nullptr;
            g_game_tid = 0;
        }
        return g_game != nullptr;
    }
    auto best = std::max_element(g_enum_buf.begin(), g_enum_buf.end(), [](const Candidate& a, const Candidate& b) {
        if (a.score != b.score) return a.score < b.score;
        return a.area < b.area;
    });
    const Candidate* pick = &(*best);
    if (contains_ci(pick->title, L"_menu") || contains_ci(pick->cls, L"_menu")) {
        pick = nullptr;
        for (const auto& c : g_enum_buf) {
            if (contains_ci(c.title, L"_menu") || contains_ci(c.cls, L"_menu")) continue;
            if (!pick || c.score > pick->score || (c.score == pick->score && c.area > pick->area)) pick = &c;
        }
        if (!pick) return false;
    }
    if (g_game == pick->hwnd) return true;
    return adopt_candidate(*pick);
}

void restore_game_title_if_stolen() {
    if (!g_game || !IsWindow(g_game) || !g_game_title[0]) return;
    wchar_t now[512]{};
    if (!GetWindowTextW(g_game, now, 512)) return;
    if (wcscmp(now, g_game_title) == 0) return;
    if (!(wcsstr(now, L"Companion") || wcsstr(now, L"companion") || wcslen(now) == 0)) return;
    static wchar_t pending[512];
    wcsncpy_s(pending, g_game_title, _TRUNCATE);
    PostMessageW(g_game, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(pending));
}

// --- Vector icons (original geometric art; no third-party assets) ---

void draw_icon(Graphics& g, int icon, float x, float y, float s, Color fill) {
    SolidBrush br(fill);
    Pen pen(fill, (std::max)(1.f, s * 0.08f));
    pen.SetLineJoin(LineJoinRound);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);

    auto oval = [&](float ox, float oy, float w, float h) {
        g.FillEllipse(&br, x + ox * s, y + oy * s, w * s, h * s);
    };

    switch (icon) {
        case OverlayIconPaw:
            oval(0.32f, 0.42f, 0.36f, 0.40f);
            oval(0.08f, 0.18f, 0.22f, 0.26f);
            oval(0.30f, 0.08f, 0.22f, 0.26f);
            oval(0.52f, 0.08f, 0.22f, 0.26f);
            oval(0.70f, 0.18f, 0.22f, 0.26f);
            break;
        case OverlayIconDog: {
            // Head + floppy ear + snout
            oval(0.22f, 0.22f, 0.50f, 0.50f);
            PointF ear[] = {{x + 0.18f * s, y + 0.30f * s},
                            {x + 0.05f * s, y + 0.70f * s},
                            {x + 0.32f * s, y + 0.55f * s}};
            g.FillPolygon(&br, ear, 3);
            oval(0.55f, 0.40f, 0.32f, 0.22f);
            break;
        }
        case OverlayIconCat: {
            oval(0.22f, 0.28f, 0.56f, 0.50f);
            PointF earL[] = {{x + 0.22f * s, y + 0.38f * s},
                             {x + 0.30f * s, y + 0.08f * s},
                             {x + 0.42f * s, y + 0.32f * s}};
            PointF earR[] = {{x + 0.58f * s, y + 0.32f * s},
                             {x + 0.70f * s, y + 0.08f * s},
                             {x + 0.78f * s, y + 0.38f * s}};
            g.FillPolygon(&br, earL, 3);
            g.FillPolygon(&br, earR, 3);
            break;
        }
        case OverlayIconAlligator: {
            // Long snout + body + eye bump
            oval(0.08f, 0.38f, 0.72f, 0.28f);
            PointF jaw[] = {{x + 0.70f * s, y + 0.42f * s},
                            {x + 0.96f * s, y + 0.50f * s},
                            {x + 0.70f * s, y + 0.62f * s}};
            g.FillPolygon(&br, jaw, 3);
            oval(0.22f, 0.28f, 0.18f, 0.16f);
            break;
        }
        case OverlayIconCar: {
            g.FillRectangle(&br, x + 0.10f * s, y + 0.38f * s, 0.80f * s, 0.28f * s);
            PointF roof[] = {{x + 0.28f * s, y + 0.38f * s},
                             {x + 0.38f * s, y + 0.18f * s},
                             {x + 0.68f * s, y + 0.18f * s},
                             {x + 0.78f * s, y + 0.38f * s}};
            g.FillPolygon(&br, roof, 4);
            SolidBrush dark(Color(255, 40, 36, 40));
            g.FillEllipse(&dark, x + 0.22f * s, y + 0.58f * s, 0.20f * s, 0.20f * s);
            g.FillEllipse(&dark, x + 0.58f * s, y + 0.58f * s, 0.20f * s, 0.20f * s);
            break;
        }
        case OverlayIconAttack: {
            PointF star[] = {{x + 0.50f * s, y + 0.08f * s}, {x + 0.62f * s, y + 0.38f * s},
                             {x + 0.92f * s, y + 0.38f * s}, {x + 0.68f * s, y + 0.58f * s},
                             {x + 0.78f * s, y + 0.88f * s}, {x + 0.50f * s, y + 0.70f * s},
                             {x + 0.22f * s, y + 0.88f * s}, {x + 0.32f * s, y + 0.58f * s},
                             {x + 0.08f * s, y + 0.38f * s}, {x + 0.38f * s, y + 0.38f * s}};
            g.FillPolygon(&br, star, 10);
            break;
        }
        case OverlayIconShield: {
            PointF sh[] = {{x + 0.50f * s, y + 0.10f * s}, {x + 0.82f * s, y + 0.22f * s},
                           {x + 0.78f * s, y + 0.58f * s}, {x + 0.50f * s, y + 0.90f * s},
                           {x + 0.22f * s, y + 0.58f * s}, {x + 0.18f * s, y + 0.22f * s}};
            g.FillPolygon(&br, sh, 6);
            break;
        }
        case OverlayIconBlip: {
            oval(0.30f, 0.18f, 0.40f, 0.40f);
            PointF tip[] = {{x + 0.32f * s, y + 0.48f * s},
                            {x + 0.50f * s, y + 0.90f * s},
                            {x + 0.68f * s, y + 0.48f * s}};
            g.FillPolygon(&br, tip, 3);
            break;
        }
        case OverlayIconHud:
            g.FillRectangle(&br, x + 0.12f * s, y + 0.22f * s, 0.76f * s, 0.56f * s);
            break;
        case OverlayIconCarry:
            oval(0.28f, 0.18f, 0.44f, 0.36f);
            g.FillRectangle(&br, x + 0.22f * s, y + 0.48f * s, 0.56f * s, 0.30f * s);
            break;
        case OverlayIconHuman:
            oval(0.34f, 0.08f, 0.32f, 0.32f);
            g.FillRectangle(&br, x + 0.30f * s, y + 0.40f * s, 0.40f * s, 0.48f * s);
            break;
        case OverlayIconSummon:
            oval(0.18f, 0.18f, 0.64f, 0.64f);
            g.FillRectangle(&br, x + 0.44f * s, y + 0.28f * s, 0.12f * s, 0.44f * s);
            g.FillRectangle(&br, x + 0.28f * s, y + 0.44f * s, 0.44f * s, 0.12f * s);
            break;
        case OverlayIconTag:
            g.FillRectangle(&br, x + 0.18f * s, y + 0.28f * s, 0.64f * s, 0.40f * s);
            oval(0.18f, 0.28f, 0.20f, 0.40f);
            break;
        case OverlayIconHelp:
            oval(0.22f, 0.12f, 0.56f, 0.56f);
            break;
        case OverlayIconLang:
            oval(0.18f, 0.18f, 0.64f, 0.64f);
            g.DrawEllipse(&pen, x + 0.30f * s, y + 0.18f * s, 0.40f * s, 0.64f * s);
            break;
        case OverlayIconBall:
            oval(0.18f, 0.18f, 0.64f, 0.64f);
            oval(0.38f, 0.30f, 0.16f, 0.16f);
            break;
        default:
            oval(0.25f, 0.25f, 0.50f, 0.50f);
            break;
    }
}

void fill_round_rect(Graphics& g, Brush& brush, float x, float y, float w, float h, float r) {
    GraphicsPath path;
    float d = r * 2.f;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
    g.FillPath(&brush, &path);
}

std::wstring paint_key_unlocked() {
    std::wstring k;
    k += g_menu_on ? L"M" : L"H";
    k += L"|";
    k += std::to_wstring(g_cursor);
    k += L"|";
    k += utf8_to_wide(g_hud_name.c_str());
    k += L"|";
    k += utf8_to_wide(g_hud_state.c_str());
    k += L"|";
    k += utf8_to_wide(g_toast.c_str());
    k += L"|";
    k += (GetTickCount64() < g_toast_until) ? L"1" : L"0";
    for (size_t i = 0; i < g_menu.size(); i++) {
        k += L";";
        k += utf8_to_wide(g_menu[i].c_str());
    }
    return k;
}

bool present_bitmap(HWND hwnd, Bitmap& bmp, int w, int h, POINT pt_dst) {
    HBITMAP hbmp = nullptr;
    if (bmp.GetHBITMAP(Color(0, 0, 0, 0), &hbmp) != Ok || !hbmp) return false;
    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    HGDIOBJ old = SelectObject(mem, hbmp);
    SIZE size{w, h};
    POINT pt_src{0, 0};
    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = 255;
    blend.AlphaFormat = AC_SRC_ALPHA;
    BOOL ok = UpdateLayeredWindow(hwnd, screen, &pt_dst, &size, mem, &pt_src, 0, &blend, ULW_ALPHA);
    SelectObject(mem, old);
    DeleteObject(hbmp);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
    return ok != FALSE;
}

bool game_client_screen_rect(RECT* out) {
    if (!out || !g_game || !IsWindow(g_game)) return false;
    RECT cr{};
    if (!GetClientRect(g_game, &cr)) return false;
    POINT tl{cr.left, cr.top};
    POINT br{cr.right, cr.bottom};
    if (!ClientToScreen(g_game, &tl) || !ClientToScreen(g_game, &br)) return false;
    out->left = tl.x;
    out->top = tl.y;
    out->right = br.x;
    out->bottom = br.y;
    return (br.x > tl.x) && (br.y > tl.y);
}

// Keep the layered HWND sized to the game client rect (DPI-aware physical pixels).
// Hide paths must not call this with a zero size — only ShowWindow(SW_HIDE).
bool sync_overlay_to_game(bool log_always) {
    RECT gr{};
    if (!game_client_screen_rect(&gr)) return false;
    const int x = gr.left;
    const int y = gr.top;
    const int w = gr.right - gr.left;
    const int h = gr.bottom - gr.top;
    if (w < 64 || h < 64) return false;

    const bool changed = !g_overlay_bounds_ok || x != g_overlay_x || y != g_overlay_y || w != g_overlay_w ||
                         h != g_overlay_h;
    if (changed) {
        SetWindowPos(g_hwnd, HWND_TOPMOST, x, y, w, h, kSwpSafe);
        g_overlay_x = x;
        g_overlay_y = y;
        g_overlay_w = w;
        g_overlay_h = h;
        g_overlay_bounds_ok = true;
        logf("overlay: resize game=(%d,%d %dx%d) overlay=(%d,%d %dx%d)", x, y, w, h, x, y, w, h);
    } else if (log_always) {
        logf("overlay: gate ON game=(%d,%d %dx%d) overlay=(%d,%d %dx%d)", x, y, w, h, g_overlay_x, g_overlay_y,
             g_overlay_w, g_overlay_h);
    }
    return true;
}

void paint_menu(Graphics& g, float scale, int W, int H, const std::vector<std::string>& menu,
                const std::vector<int>& icons, int cursor, const std::string& toast, bool toast_live) {
    SolidBrush shadow(Color(90, 0, 0, 0));
    fill_round_rect(g, shadow, sx(10, scale), sx(12, scale), (float)W - sx(14, scale), (float)H - sx(16, scale),
                    (float)sx(22, scale));
    SolidBrush panel(Color(220, 28, 24, 32));
    fill_round_rect(g, panel, sx(6, scale), sx(6, scale), (float)W - sx(18, scale), (float)H - sx(22, scale),
                    (float)sx(20, scale));

    SolidBrush banner(Color(235, 255, 158, 170));
    fill_round_rect(g, banner, sx(18, scale), sx(18, scale), (float)W - sx(42, scale), (float)sx(56, scale),
                    (float)sx(16, scale));
    draw_icon(g, OverlayIconPaw, (float)sx(28, scale), (float)sx(28, scale), (float)sx(36, scale),
              Color(255, 90, 50, 60));
    draw_icon(g, OverlayIconDog, (float)sx(66, scale), (float)sx(30, scale), (float)sx(28, scale),
              Color(255, 110, 70, 55));
    draw_icon(g, OverlayIconCat, (float)sx(96, scale), (float)sx(30, scale), (float)sx(28, scale),
              Color(255, 90, 70, 110));
    draw_icon(g, OverlayIconAlligator, (float)sx(126, scale), (float)sx(32, scale), (float)sx(28, scale),
              Color(255, 60, 110, 70));

    FontFamily ff(L"Segoe UI");
    Font title(&ff, 16.f * scale, FontStyleBold, UnitPixel);
    SolidBrush titleBr(Color(255, 55, 35, 45));
    g.DrawString(L"Companion Pets", -1, &title, PointF((REAL)sx(130, scale), (REAL)sx(32, scale)), &titleBr);

    Font rowFont(&ff, 13.5f * scale, FontStyleRegular, UnitPixel);
    Font rowFontBold(&ff, 13.5f * scale, FontStyleBold, UnitPixel);
    int y = sx(86, scale);
    int rowH = sx(30, scale);
    int padX = sx(22, scale);
    int innerW = W - sx(48, scale);

    for (int i = 0; i < (int)menu.size(); i++) {
        bool sel = (i == cursor);
        if (sel) {
            SolidBrush hi(Color(230, 255, 176, 140));
            fill_round_rect(g, hi, (float)padX, (float)y, (float)innerW, (float)rowH, (float)sx(12, scale));
        }
        int icon = (i < (int)icons.size()) ? icons[i] : OverlayIconPaw;
        Color ic = sel ? Color(255, 120, 55, 40) : Color(255, 230, 220, 225);
        draw_icon(g, icon, (float)(padX + sx(8, scale)), (float)(y + sx(4, scale)), (float)sx(22, scale), ic);

        auto wline = utf8_to_wide(menu[i].c_str());
        SolidBrush textBr(sel ? Color(255, 50, 30, 35) : Color(255, 245, 240, 245));
        RectF tr((REAL)(padX + sx(36, scale)), (REAL)(y + sx(4, scale)), (REAL)(innerW - sx(44, scale)),
                 (REAL)(rowH - sx(4, scale)));
        StringFormat fmt;
        fmt.SetAlignment(StringAlignmentNear);
        fmt.SetLineAlignment(StringAlignmentCenter);
        fmt.SetTrimming(StringTrimmingEllipsisCharacter);
        g.DrawString(wline.c_str(), -1, sel ? &rowFontBold : &rowFont, tr, &fmt, &textBr);
        y += rowH + sx(4, scale);
    }

    if (toast_live) {
        Font toastFont(&ff, 12.f * scale, FontStyleItalic, UnitPixel);
        SolidBrush toastBr(Color(255, 255, 220, 140));
        auto tw = utf8_to_wide(toast.c_str());
        g.DrawString(tw.c_str(), -1, &toastFont, PointF((REAL)sx(24, scale), (REAL)(H - sx(36, scale))), &toastBr);
    }
}

void paint_hud_pill(Graphics& g, float scale, int W, int H, const std::string& name, const std::string& state,
                    const std::string& breed, int hud_icon, const std::string& toast, bool toast_live) {
    SolidBrush shadow(Color(70, 0, 0, 0));
    fill_round_rect(g, shadow, sx(4, scale), sx(6, scale), (float)W - sx(6, scale), (float)H - sx(8, scale),
                    (float)sx(22, scale));
    SolidBrush pill(Color(200, 32, 28, 36));
    fill_round_rect(g, pill, sx(2, scale), sx(2, scale), (float)W - sx(10, scale), (float)H - sx(12, scale),
                    (float)sx(20, scale));

    int icon = hud_icon ? hud_icon : OverlayIconPaw;
    draw_icon(g, icon, (float)sx(14, scale), (float)sx(14, scale), (float)sx(36, scale), Color(255, 255, 170, 160));

    FontFamily ff(L"Segoe UI");
    Font nameFont(&ff, 13.f * scale, FontStyleBold, UnitPixel);
    Font stateFont(&ff, 11.5f * scale, FontStyleRegular, UnitPixel);
    Font hintFont(&ff, 10.5f * scale, FontStyleRegular, UnitPixel);
    SolidBrush nameBr(Color(255, 255, 245, 248));
    SolidBrush stateBr(Color(255, 255, 190, 170));
    SolidBrush hintBr(Color(200, 200, 190, 200));

    auto wname = utf8_to_wide(name.c_str());
    auto wstate = utf8_to_wide(state.c_str());
    auto wbreed = utf8_to_wide(breed.c_str());
    float tx = (float)sx(58, scale);
    g.DrawString(wname.c_str(), -1, &nameFont, PointF(tx, (REAL)sx(10, scale)), &nameBr);
    std::wstring line2 = wstate;
    if (!wbreed.empty()) {
        line2 += L" · ";
        line2 += wbreed;
    }
    g.DrawString(line2.c_str(), -1, &stateFont, PointF(tx, (REAL)sx(30, scale)), &stateBr);
    g.DrawString(L"F6 Menu", -1, &hintFont, PointF(tx, (REAL)sx(50, scale)), &hintBr);

    if (toast_live) {
        SolidBrush toastBr(Color(255, 255, 220, 130));
        auto tw = utf8_to_wide(toast.c_str());
        g.DrawString(tw.c_str(), -1, &hintFont, PointF((REAL)sx(14, scale), (REAL)(H - sx(22, scale))), &toastBr);
    }
}

bool refresh_fg_title_gate(bool force) {
    ULONGLONG now = GetTickCount64();
    if (!force && g_last_fg_check && now - g_last_fg_check < 200) return g_fg_title_ok;
    g_last_fg_check = now;

    const std::string& match = config_get().overlay_window_match;
    if (match.empty()) {
        if (!g_fg_title_ok) logf("overlay: OverlayWindowMatch empty — always show");
        g_fg_title_ok = true;
        g_fg_match_wide.clear();
        return true;
    }

    // Rebuild wide needle if config string changed.
    std::wstring want = utf8_to_wide(match.c_str());
    if (want != g_fg_match_wide) {
        g_fg_match_wide = std::move(want);
        logf("overlay: OverlayWindowMatch=\"%s\"", match.c_str());
    }

    HWND fg = GetForegroundWindow();
    wchar_t title[512]{};
    if (!fg || !GetWindowTextW(fg, title, 512)) {
        if (g_fg_title_ok) logf("overlay: FG title gate OFF (no foreground title)");
        g_fg_title_ok = false;
        return false;
    }
    bool ok = contains_ci(title, g_fg_match_wide.c_str());
    if (ok != g_fg_title_ok) {
        char narrow[512]{};
        WideCharToMultiByte(CP_UTF8, 0, title, -1, narrow, 512, nullptr, nullptr);
        logf("overlay: FG title gate %s title=\"%s\" match=\"%s\"", ok ? "ON" : "OFF", narrow, match.c_str());
    }
    g_fg_title_ok = ok;
    return ok;
}

void paint_frame() {
    if (!g_hwnd || !IsWindow(g_hwnd)) return;

    const bool gate_ok = refresh_fg_title_gate(false);
    const bool gate_on_edge = gate_ok && !g_fg_gate_was_ok;
    g_fg_gate_was_ok = gate_ok;

    // Hide via SW_HIDE only — never shrink/zero the HWND size on gate OFF.
    if (!gate_ok) {
        ShowWindow(g_hwnd, SW_HIDE);
        return;
    }

    if (!g_game || !IsWindow(g_game)) capture_game_window(g_hwnd);

    const bool bounds_before = g_overlay_bounds_ok;
    const int prev_x = g_overlay_x;
    const int prev_y = g_overlay_y;
    const int prev_w = g_overlay_w;
    const int prev_h = g_overlay_h;
    if (!sync_overlay_to_game(gate_on_edge)) {
        // No usable game client yet — stay hidden without touching size.
        ShowWindow(g_hwnd, SW_HIDE);
        return;
    }
    const bool bounds_changed = !bounds_before || prev_x != g_overlay_x || prev_y != g_overlay_y ||
                                prev_w != g_overlay_w || prev_h != g_overlay_h;

    bool menu_on = false, hud_on = false;
    std::string name, state, breed, toast;
    std::vector<std::string> menu;
    std::vector<int> icons;
    int cursor = 0, hud_icon = 0;
    ULONGLONG toast_until = 0;
    {
        std::lock_guard lock(g_mu);
        menu_on = g_menu_on;
        hud_on = g_hud_enabled;
        name = g_hud_name;
        state = g_hud_state;
        breed = g_hud_breed;
        hud_icon = g_hud_icon;
        toast = g_toast;
        toast_until = g_toast_until;
        menu = g_menu;
        icons = g_icons;
        cursor = g_cursor;
        auto key = paint_key_unlocked();
        bool toast_live = !toast.empty() && GetTickCount64() < toast_until;
        bool want = menu_on || (hud_on && (!name.empty() || toast_live));
        if (!want) {
            ShowWindow(g_hwnd, SW_HIDE);
            g_last_paint_key.clear();
            return;
        }
        // Gate ON / game move-resize must redraw even if menu content is unchanged.
        if (!gate_on_edge && !bounds_changed && !g_dirty && key == g_last_paint_key && !toast_live) return;
        g_last_paint_key = std::move(key);
        g_dirty = false;
    }

    bool toast_live = !toast.empty() && GetTickCount64() < toast_until;
    // Scale from the game HWND so menu chrome matches v1.0.3 under the game's DPI.
    float scale = dpi_scale(g_game ? g_game : g_hwnd);
    int content_w = menu_on ? sx(460, scale) : sx(280, scale);
    int content_h;
    if (menu_on) {
        // Height from item count + banner + footer + bottom padding (DPI-scaled).
        const int n = (int)menu.size();
        const int banner = sx(56, scale);
        const int bannerTop = sx(18, scale);
        const int rowsTop = sx(86, scale);
        const int rowH = sx(30, scale);
        const int rowGap = sx(4, scale);
        const int footer = sx(40, scale);
        const int bottomPad = sx(28, scale);
        const int rows = n > 0 ? (n * rowH + (n - 1) * rowGap) : 0;
        content_h = rowsTop + rows + footer + bottomPad;
        (void)banner;
        (void)bannerTop;
        if (content_h < sx(200, scale)) content_h = sx(200, scale);
    } else {
        content_h = toast_live ? sx(96, scale) : sx(78, scale);
    }

    // Menu/HUD content at the same top-left offset as v1.0.3 (16,48), inside the game client.
    constexpr int kContentX = 16;
    constexpr int kContentY = 48;

    Bitmap content(content_w, content_h, PixelFormat32bppPARGB);
    {
        Graphics cg(&content);
        cg.SetSmoothingMode(SmoothingModeAntiAlias);
        cg.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        cg.SetCompositingMode(CompositingModeSourceOver);
        cg.Clear(Color(0, 0, 0, 0));
        if (menu_on) paint_menu(cg, scale, content_w, content_h, menu, icons, cursor, toast, toast_live);
        else if (hud_on) paint_hud_pill(cg, scale, content_w, content_h, name, state, breed, hud_icon, toast, toast_live);
    }

    const int ow = g_overlay_w;
    const int oh = g_overlay_h;
    Bitmap full(ow, oh, PixelFormat32bppPARGB);
    {
        Graphics g(&full);
        g.SetCompositingMode(CompositingModeSourceCopy);
        g.Clear(Color(0, 0, 0, 0));
        g.SetCompositingMode(CompositingModeSourceOver);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.DrawImage(&content, kContentX, kContentY, content_w, content_h);
    }

    POINT dst{g_overlay_x, g_overlay_y};
    present_bitmap(g_hwnd, full, ow, oh, dst);
    ShowWindow(g_hwnd, SW_SHOWNOACTIVATE);
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_DESTROY) return 0;
    // Painting is done via UpdateLayeredWindow from the overlay thread — ignore WM_PAINT.
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        BeginPaint(hwnd, &ps);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, w, l);
}

DWORD WINAPI overlay_thread(void*) {
    GdiplusStartupInput gdiplus_input;
    if (GdiplusStartup(&g_gdiplus_token, &gdiplus_input, nullptr) != Ok) {
        logf("overlay: GdiplusStartup failed");
        g_running = false;
        return 0;
    }

    WNDCLASSW wc{};
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"CompanionPetsOverlayCls";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    // Start hidden at a placeholder size; first paint syncs to the game client rect.
    g_hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE,
                             wc.lpszClassName, L"", WS_POPUP, 0, 0, 64, 64, nullptr, nullptr, wc.hInstance,
                             nullptr);
    if (g_hwnd) {
        ShowWindow(g_hwnd, SW_HIDE);
        if (!capture_game_window(g_hwnd))
            logf("overlay: game HWND not ready yet — will retry");
        else
            sync_overlay_to_game(true);
    }

    logf("overlay: started HWND=%p (GDI+ cute menu/HUD, game-client-sized, DPI-aware)", g_hwnd);

    MSG msg;
    int tick = 0;
    while (g_running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        paint_frame();
        if ((++tick % 15) == 0) {
            if (!g_game || !IsWindow(g_game)) capture_game_window(g_hwnd);
            else if ((tick % 90) == 0) capture_game_window(g_hwnd);
            restore_game_title_if_stolen();
        }
        // ~20 FPS max; paint_frame early-outs when unchanged.
        Sleep(50);
    }

    if (g_hwnd) DestroyWindow(g_hwnd);
    g_hwnd = nullptr;
    if (g_gdiplus_token) {
        GdiplusShutdown(g_gdiplus_token);
        g_gdiplus_token = 0;
    }
    return 0;
}

}  // namespace

void overlay_start() {
    if (g_running) return;
    g_running = true;
    HANDLE h = CreateThread(nullptr, 0, overlay_thread, nullptr, 0, nullptr);
    if (h) CloseHandle(h);
}

void overlay_stop() { g_running = false; }

bool overlay_game_ready() { return g_game != nullptr && IsWindow(g_game); }
HWND overlay_game_hwnd() { return (g_game && IsWindow(g_game)) ? g_game : nullptr; }

bool overlay_game_foreground() {
    // Hotkeys + menu only while FG window title matches OverlayWindowMatch (default Americas).
    // refresh_fg_title_gate lives in the anon namespace above (same TU).
    if (!refresh_fg_title_gate(false)) return false;

    // Empty match: also require the captured game process (legacy).
    if (config_get().overlay_window_match.empty()) {
        HWND game = overlay_game_hwnd();
        if (!game) return false;
        HWND fg = GetForegroundWindow();
        if (!fg) return false;
        if (fg == game) return true;
        DWORD fg_pid = 0, game_pid = 0;
        DWORD fg_tid = GetWindowThreadProcessId(fg, &fg_pid);
        GetWindowThreadProcessId(game, &game_pid);
        return fg_pid == game_pid && g_game_tid != 0 && fg_tid == g_game_tid;
    }
    return true;
}

void overlay_toast(const char* utf8) {
    std::lock_guard lock(g_mu);
    g_toast = utf8 ? utf8 : "";
    g_toast_until = GetTickCount64() + 2800;
    g_dirty = true;
}

void overlay_set_menu_lines(const char* const* lines, const int* icons, int count, int cursor) {
    std::lock_guard lock(g_mu);
    g_menu.clear();
    g_icons.clear();
    for (int i = 0; i < count; i++) {
        g_menu.emplace_back(lines[i] ? lines[i] : "");
        g_icons.push_back(icons ? icons[i] : OverlayIconPaw);
    }
    g_cursor = cursor;
    g_dirty = true;
}

void overlay_set_hud_card(const char* name, const char* state, const char* breed, int species_icon) {
    std::lock_guard lock(g_mu);
    g_hud_name = name ? name : "";
    g_hud_state = state ? state : "";
    g_hud_breed = breed ? breed : "";
    g_hud_icon = species_icon;
    g_dirty = true;
}

void overlay_show_menu(bool on) {
    std::lock_guard lock(g_mu);
    g_menu_on = on;
    g_dirty = true;
}

void overlay_set_hud_enabled(bool on) {
    std::lock_guard lock(g_mu);
    g_hud_enabled = on;
    g_dirty = true;
}

}  // namespace cp
