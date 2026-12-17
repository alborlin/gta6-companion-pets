#include "cp_overlay.h"
#include "cp_config.h"
#include "cp_log.h"
#include "cp_watchdog.h"

#include <algorithm>
#include <atomic>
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
int g_hud_pos = 0;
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
bool g_fg_title_ok = true;                      // overlay-thread local cache
std::atomic<bool> g_fg_gate_ok{true};            // published for script thread (no Win32 text)
bool g_fg_gate_was_ok = false;
std::wstring g_fg_match_wide;

// NEVER call GetWindowTextW on a foreign HWND from any thread that can block the game:
// GetWindowTextW → SendMessage(WM_GETTEXT) to the owner thread → deadlock when that
// thread waits on the script/game thread (our PLAYER_PED_ID hook). Use InternalGetWindowText
// (user32 export, no message) or HWND/PID compare instead.
using PFN_InternalGetWindowText = int(WINAPI*)(HWND, LPWSTR, int);
PFN_InternalGetWindowText resolve_internal_get_window_text() {
    static PFN_InternalGetWindowText p = reinterpret_cast<PFN_InternalGetWindowText>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "InternalGetWindowText"));
    return p;
}

int safe_window_text(HWND hwnd, wchar_t* buf, int cch) {
    if (!hwnd || !buf || cch <= 0) return 0;
    buf[0] = 0;
    if (auto p = resolve_internal_get_window_text()) {
        int n = p(hwnd, buf, cch);
        if (n > 0) return n;
    }
    // Same-thread only fallback — never SendMessage to a foreign window proc.
    if (GetWindowThreadProcessId(hwnd, nullptr) == GetCurrentThreadId())
        return GetWindowTextW(hwnd, buf, cch);
    return 0;
}

bool same_process_as_game(HWND fg) {
    if (!fg || !g_game) return false;
    if (fg == g_game) return true;
    DWORD fg_pid = 0, game_pid = 0;
    GetWindowThreadProcessId(fg, &fg_pid);
    GetWindowThreadProcessId(g_game, &game_pid);
    return fg_pid != 0 && fg_pid == game_pid;
}
// Last placed menu/HUD window rect (screen coords). Size = content; pos = game client origin + (16,48).
int g_overlay_x = 0;
int g_overlay_y = 0;
int g_overlay_w = 0;
int g_overlay_h = 0;
bool g_overlay_placed = false;
bool g_hud_vis = false;
char g_hud_vis_reason[64] = "init";

// Overlay-thread only. Match v1.0.3: ASYNC so SetWindowPos never blocks the painter
// (and never runs on the game script thread). Never hold g_mu across these.
constexpr UINT kSwpSafe = SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS | SWP_NOSENDCHANGING;

void overlay_hide_async() {
    if (!g_hwnd || !IsWindow(g_hwnd)) return;
    SetWindowPos(g_hwnd, nullptr, 0, 0, 0, 0, kSwpSafe | SWP_HIDEWINDOW | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
}

void overlay_show_async() {
    if (!g_hwnd || !IsWindow(g_hwnd)) return;
    SetWindowPos(g_hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                 kSwpSafe | SWP_SHOWWINDOW | SWP_NOMOVE | SWP_NOSIZE);
}

void log_hud_visibility(bool visible, const char* reason) {
    if (g_hud_vis == visible && strcmp(g_hud_vis_reason, reason) == 0) return;
    g_hud_vis = visible;
    snprintf(g_hud_vis_reason, sizeof(g_hud_vis_reason), "%s", reason ? reason : "?");
    logi("hud: %s reason=%s", visible ? "visible" : "hidden", g_hud_vis_reason);
}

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
    safe_window_text(hwnd, c.title, 512);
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
    if (!safe_window_text(g_game, now, 512)) return;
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

// Game client top-left in screen coords (position anchor only — never used as overlay size).
bool game_client_origin(POINT* out) {
    if (!out || !g_game || !IsWindow(g_game)) return false;
    RECT cr{};
    if (!GetClientRect(g_game, &cr)) return false;
    POINT tl{cr.left, cr.top};
    if (!ClientToScreen(g_game, &tl)) return false;
    *out = tl;
    return true;
}

bool game_client_size(int* out_w, int* out_h) {
    if (!out_w || !out_h || !g_game || !IsWindow(g_game)) return false;
    RECT cr{};
    if (!GetClientRect(g_game, &cr)) return false;
    *out_w = cr.right - cr.left;
    *out_h = cr.bottom - cr.top;
    return *out_w > 0 && *out_h > 0;
}

// Place the menu-sized layered HWND inside the game client (top-left + margin). Overlay thread only.
// SetWindowPos only when the rect actually changes. Never parent / AttachThreadInput to the game.
bool place_overlay_menu(int w, int h, int margin_x, int margin_y, bool log_always, int pos = 0) {
    POINT origin{};
    if (!game_client_origin(&origin)) return false;
    int gw = 0, gh = 0;
    if (!game_client_size(&gw, &gh)) return false;
    if (margin_x < 4) margin_x = 4;
    if (margin_y < 4) margin_y = 4;
    // Keep the whole menu HWND inside the client rect.
    if (w > gw - 2 * margin_x) w = std::max(64, gw - 2 * margin_x);
    if (h > gh - 2 * margin_y) h = std::max(64, gh - 2 * margin_y);
    int x = origin.x + margin_x;
    int y = origin.y + margin_y;
    if (pos == 1) x = origin.x + (gw - w) / 2;
    if (pos == 2 || pos == 3) x = origin.x + gw - margin_x - w;
    if (pos == 3 || pos == 4) y = origin.y + gh - margin_y - h;
    if (pos == 5) {
        // Measured at 2560x1440: the map ends at x=445 (its icons at 465) and y=1402. The game's HUD scales with height.
        x = origin.x + gh * 490 / 1440;
        y = origin.y + gh * 1402 / 1440 - h;
    }
    if (x + w > origin.x + gw - margin_x) x = origin.x + gw - margin_x - w;
    if (y + h > origin.y + gh - margin_y) y = origin.y + gh - margin_y - h;
    if (x < origin.x) x = origin.x;
    if (y < origin.y) y = origin.y;

    const bool changed = !g_overlay_placed || x != g_overlay_x || y != g_overlay_y || w != g_overlay_w ||
                         h != g_overlay_h;
    if (changed) {
        SetWindowPos(g_hwnd, HWND_TOPMOST, x, y, w, h, kSwpSafe);
        g_overlay_x = x;
        g_overlay_y = y;
        g_overlay_w = w;
        g_overlay_h = h;
        g_overlay_placed = true;
        logf("overlay: place game=(%d,%d %dx%d) overlay=(%d,%d %dx%d)", origin.x, origin.y, gw, gh, x, y, w, h);
    } else if (log_always) {
        logf("overlay: gate ON game=(%d,%d %dx%d) overlay=(%d,%d %dx%d)", origin.x, origin.y, gw, gh, g_overlay_x,
             g_overlay_y, g_overlay_w, g_overlay_h);
    }
    return true;
}

struct MenuGeom {
    float scale = 1.f;
    int W = 280;
    int H = 200;
    int rowH = 30;
    int rowGap = 4;
    int bannerH = 56;
    int bannerTop = 18;
    int rowsTop = 86;
    int footer = 40;
    int bottomPad = 28;
    int padX = 22;
    int marginX = 16;
    int marginY = 24;
    int scroll_first = 0;
    int visible = 0;
    bool show_up = false;
    bool show_down = false;
    int indH = 0;
};

// Content-sized menu, height clamped to ~90% of game client; scrolls when rows overflow.
MenuGeom compute_menu_geom(int n, int cursor, int client_w, int client_h) {
    MenuGeom g;
    if (client_h < 240) client_h = 240;
    if (client_w < 320) client_w = 320;
    if (n < 0) n = 0;
    if (cursor < 0) cursor = 0;
    if (n > 0 && cursor >= n) cursor = n - 1;

    // Row ≈ client_h/40; fonts scale from the old 30px design row.
    g.rowH = std::max(18, client_h / 40);
    g.scale = (float)g.rowH / 30.f;
    g.rowGap = std::max(2, g.rowH / 8);
    g.bannerH = std::max(36, (int)std::lround(56.f * g.scale));
    g.bannerTop = std::max(10, (int)std::lround(18.f * g.scale));
    g.rowsTop = g.bannerTop + g.bannerH + std::max(8, (int)std::lround(12.f * g.scale));
    g.footer = std::max(24, (int)std::lround(40.f * g.scale));
    g.bottomPad = std::max(12, (int)std::lround(20.f * g.scale));
    g.padX = std::max(12, (int)std::lround(22.f * g.scale));
    g.marginX = std::max(8, client_w / 160);
    g.marginY = std::max(8, client_h / 60);
    g.indH = std::max(14, g.rowH / 2);

    const int maxH = std::max(120, (int)std::lround(client_h * 0.90f));
    const int maxW = std::max(160, client_w - 2 * g.marginX);
    g.W = std::min(std::max(200, (int)std::lround(460.f * g.scale)), maxW);

    // Chrome without row list (banner + footer). Indicators added only when scrolling.
    int chrome = g.rowsTop + g.footer + g.bottomPad;
    int avail = maxH - chrome;
    if (avail < g.rowH) avail = g.rowH;
    int fit = 1;
    if (g.rowH + g.rowGap > 0) fit = std::max(1, (avail + g.rowGap) / (g.rowH + g.rowGap));
    // If we need scroll indicators, reserve their height and recompute fit.
    bool need_scroll = n > fit;
    if (need_scroll) {
        chrome += 2 * g.indH;
        avail = maxH - chrome;
        if (avail < g.rowH) avail = g.rowH;
        fit = std::max(1, (avail + g.rowGap) / (g.rowH + g.rowGap));
        need_scroll = n > fit;
    }
    g.visible = n > 0 ? std::min(n, fit) : 0;
    if (!need_scroll) g.indH = 0;

    // Keep the selected row inside the visible window.
    g.scroll_first = 0;
    if (n > g.visible && g.visible > 0) {
        g.scroll_first = cursor - g.visible / 2;
        if (g.scroll_first < 0) g.scroll_first = 0;
        if (g.scroll_first > n - g.visible) g.scroll_first = n - g.visible;
    }
    g.show_up = g.scroll_first > 0;
    g.show_down = (g.scroll_first + g.visible) < n;

    const int rows_h = g.visible > 0 ? (g.visible * g.rowH + (g.visible - 1) * g.rowGap) : 0;
    const int ind_total = (need_scroll ? 2 * g.indH : 0);
    g.H = g.rowsTop + ind_total + rows_h + g.footer + g.bottomPad;
    if (g.H > maxH) g.H = maxH;
    if (g.H < 120) g.H = 120;
    return g;
}

void paint_menu(Graphics& gdi, const MenuGeom& geom, const std::vector<std::string>& menu,
                const std::vector<int>& icons, int cursor, const std::string& toast, bool toast_live) {
    const float scale = geom.scale;
    const int W = geom.W;
    const int H = geom.H;
    SolidBrush shadow(Color(90, 0, 0, 0));
    fill_round_rect(gdi, shadow, sx(10, scale), sx(12, scale), (float)W - sx(14, scale), (float)H - sx(16, scale),
                    (float)sx(22, scale));
    SolidBrush panel(Color(220, 28, 24, 32));
    fill_round_rect(gdi, panel, sx(6, scale), sx(6, scale), (float)W - sx(18, scale), (float)H - sx(22, scale),
                    (float)sx(20, scale));

    SolidBrush banner(Color(235, 255, 158, 170));
    fill_round_rect(gdi, banner, (float)geom.padX - sx(4, scale), (float)geom.bannerTop, (float)W - 2 * geom.padX,
                    (float)geom.bannerH, (float)sx(16, scale));
    const int iconSz = std::max(16, geom.rowH);
    draw_icon(gdi, OverlayIconPaw, (float)geom.padX, (float)(geom.bannerTop + geom.bannerH / 5), (float)iconSz,
              Color(255, 90, 50, 60));
    draw_icon(gdi, OverlayIconDog, (float)(geom.padX + iconSz + 4), (float)(geom.bannerTop + geom.bannerH / 4),
              (float)(iconSz * 3 / 4), Color(255, 110, 70, 55));
    draw_icon(gdi, OverlayIconCat, (float)(geom.padX + 2 * iconSz), (float)(geom.bannerTop + geom.bannerH / 4),
              (float)(iconSz * 3 / 4), Color(255, 90, 70, 110));
    draw_icon(gdi, OverlayIconAlligator, (float)(geom.padX + 3 * iconSz), (float)(geom.bannerTop + geom.bannerH / 4),
              (float)(iconSz * 3 / 4), Color(255, 60, 110, 70));

    FontFamily ff(L"Segoe UI");
    Font title(&ff, std::max(11.f, 16.f * scale), FontStyleBold, UnitPixel);
    SolidBrush titleBr(Color(255, 55, 35, 45));
    gdi.DrawString(L"Companion Pets", -1, &title,
                   PointF((REAL)(geom.padX + 4 * iconSz + 8), (REAL)(geom.bannerTop + geom.bannerH / 3)), &titleBr);

    Font rowFont(&ff, std::max(10.f, 13.5f * scale), FontStyleRegular, UnitPixel);
    Font rowFontBold(&ff, std::max(10.f, 13.5f * scale), FontStyleBold, UnitPixel);
    Font indFont(&ff, std::max(9.f, 12.f * scale), FontStyleBold, UnitPixel);
    SolidBrush indBr(Color(220, 255, 200, 160));

    int y = geom.rowsTop;
    const int innerW = W - 2 * geom.padX;
    const int n = (int)menu.size();

    if (geom.show_up || geom.indH > 0) {
        StringFormat cfmt;
        cfmt.SetAlignment(StringAlignmentCenter);
        cfmt.SetLineAlignment(StringAlignmentCenter);
        RectF upRc((REAL)geom.padX, (REAL)y, (REAL)innerW, (REAL)geom.indH);
        if (geom.show_up) gdi.DrawString(L"▲", -1, &indFont, upRc, &cfmt, &indBr);
        y += geom.indH;
    }

    const int last = (geom.visible > 0) ? std::min(n, geom.scroll_first + geom.visible) : 0;
    for (int i = geom.scroll_first; i < last; i++) {
        bool sel = (i == cursor);
        if (sel) {
            SolidBrush hi(Color(230, 255, 176, 140));
            fill_round_rect(gdi, hi, (float)geom.padX, (float)y, (float)innerW, (float)geom.rowH,
                            (float)std::max(8, geom.rowH / 3));
        }
        int icon = (i < (int)icons.size()) ? icons[i] : OverlayIconPaw;
        Color ic = sel ? Color(255, 120, 55, 40) : Color(255, 230, 220, 225);
        const int ico = std::max(14, geom.rowH - 8);
        draw_icon(gdi, icon, (float)(geom.padX + 6), (float)(y + (geom.rowH - ico) / 2), (float)ico, ic);

        auto wline = utf8_to_wide(menu[i].c_str());
        SolidBrush textBr(sel ? Color(255, 50, 30, 35) : Color(255, 245, 240, 245));
        RectF tr((REAL)(geom.padX + ico + 14), (REAL)y, (REAL)(innerW - ico - 20), (REAL)geom.rowH);
        StringFormat fmt;
        fmt.SetAlignment(StringAlignmentNear);
        fmt.SetLineAlignment(StringAlignmentCenter);
        fmt.SetTrimming(StringTrimmingEllipsisCharacter);
        gdi.DrawString(wline.c_str(), -1, sel ? &rowFontBold : &rowFont, tr, &fmt, &textBr);
        y += geom.rowH + geom.rowGap;
    }

    if (geom.show_down || geom.indH > 0) {
        // Undo last gap before indicator.
        if (geom.visible > 0) y -= geom.rowGap;
        StringFormat cfmt;
        cfmt.SetAlignment(StringAlignmentCenter);
        cfmt.SetLineAlignment(StringAlignmentCenter);
        RectF dnRc((REAL)geom.padX, (REAL)y, (REAL)innerW, (REAL)geom.indH);
        if (geom.show_down) gdi.DrawString(L"▼", -1, &indFont, dnRc, &cfmt, &indBr);
    }

    if (toast_live) {
        Font toastFont(&ff, std::max(9.f, 12.f * scale), FontStyleItalic, UnitPixel);
        SolidBrush toastBr(Color(255, 255, 220, 140));
        auto tw = utf8_to_wide(toast.c_str());
        gdi.DrawString(tw.c_str(), -1, &toastFont, PointF((REAL)geom.padX, (REAL)(H - geom.footer)), &toastBr);
    }
}

// One small card: icon, name, state. The third text ("LETHAL") is a warning and drawn in red. Messages go below,
// or stand alone when no pet is out.
void paint_hud_pill(Graphics& g, float scale, int W, int H, const std::string& name, const std::string& state,
                    const std::string& warning, int hud_icon, const std::string& toast, bool toast_live) {
    SolidBrush pill(Color(175, 24, 22, 28));
    fill_round_rect(g, pill, 0.f, 0.f, (float)W - 1.f, (float)H - 1.f, (float)sx(12, scale));

    FontFamily ff(L"Segoe UI");
    Font nameFont(&ff, 13.f * scale, FontStyleBold, UnitPixel);
    Font stateFont(&ff, 11.5f * scale, FontStyleRegular, UnitPixel);
    Font warnFont(&ff, 11.5f * scale, FontStyleBold, UnitPixel);
    SolidBrush nameBr(Color(255, 255, 245, 248));
    SolidBrush stateBr(Color(230, 210, 205, 212));
    SolidBrush warnBr(Color(255, 255, 92, 82));
    SolidBrush toastBr(Color(255, 255, 220, 130));

    if (!name.empty()) {
        draw_icon(g, hud_icon ? hud_icon : OverlayIconPaw, (float)sx(10, scale), (float)sx(10, scale),
                  (float)sx(30, scale), Color(255, 255, 170, 160));
        const float tx = (float)sx(48, scale);
        auto wname = utf8_to_wide(name.c_str());
        auto wstate = utf8_to_wide(state.c_str());
        g.DrawString(wname.c_str(), -1, &nameFont, PointF(tx, (REAL)sx(7, scale)), &nameBr);
        g.DrawString(wstate.c_str(), -1, &stateFont, PointF(tx, (REAL)sx(25, scale)), &stateBr);
        if (!warning.empty()) {
            auto wwarn = utf8_to_wide(warning.c_str());
            RectF box;
            g.MeasureString(wwarn.c_str(), -1, &warnFont, PointF(0.f, 0.f), &box);
            g.DrawString(wwarn.c_str(), -1, &warnFont, PointF((REAL)W - box.Width - (REAL)sx(8, scale), (REAL)sx(8, scale)),
                         &warnBr);
        }
    }
    if (toast_live) {
        auto tw = utf8_to_wide(toast.c_str());
        g.DrawString(tw.c_str(), -1, &stateFont, PointF((REAL)sx(12, scale), (REAL)(H - sx(name.empty() ? 28 : 24, scale))),
                     &toastBr);
    }
}

// OVERLAY THREAD ONLY. Publishes g_fg_gate_ok for the script thread.
// Must never run on the game/script thread (PLAYER_PED_ID hook).
bool refresh_fg_title_gate(bool force) {
    ULONGLONG now = GetTickCount64();
    if (!force && g_last_fg_check && now - g_last_fg_check < 200) return g_fg_title_ok;
    g_last_fg_check = now;

    const std::string& match = config_get().overlay_window_match;
    if (match.empty()) {
        if (!g_fg_title_ok) logf("overlay: OverlayWindowMatch empty — always show");
        g_fg_title_ok = true;
        g_fg_match_wide.clear();
        g_fg_gate_ok.store(true, std::memory_order_release);
        return true;
    }

    // Rebuild wide needle if config string changed.
    std::wstring want = utf8_to_wide(match.c_str());
    if (want != g_fg_match_wide) {
        g_fg_match_wide = std::move(want);
        logf("overlay: OverlayWindowMatch=\"%s\"", match.c_str());
    }

    HWND fg = GetForegroundWindow();
    bool ok = false;
    wchar_t title[512]{};
    if (!fg) {
        ok = false;
    } else if (safe_window_text(fg, title, 512) > 0) {
        ok = contains_ci(title, g_fg_match_wide.c_str());
    } else if (same_process_as_game(fg)) {
        // Title unreadable without SendMessage — trust HWND/PID vs captured game.
        ok = true;
        title[0] = 0;
    } else {
        ok = false;
    }

    if (ok != g_fg_title_ok) {
        char narrow[512]{};
        if (title[0])
            WideCharToMultiByte(CP_UTF8, 0, title, -1, narrow, 512, nullptr, nullptr);
        else
            snprintf(narrow, sizeof(narrow), "(hwnd/pid match)");
        logf("overlay: FG title gate %s title=\"%s\" match=\"%s\"", ok ? "ON" : "OFF", narrow, match.c_str());
    }
    g_fg_title_ok = ok;
    g_fg_gate_ok.store(ok, std::memory_order_release);
    return ok;
}

void paint_frame() {
    if (!g_hwnd || !IsWindow(g_hwnd)) return;
    watchdog_beat_overlay();

    const bool gate_ok = refresh_fg_title_gate(false);
    const bool gate_on_edge = gate_ok && !g_fg_gate_was_ok;
    g_fg_gate_was_ok = gate_ok;

    // Never hold g_mu across ShowWindow/SetWindowPos/logf (deadlock with script tick).
    if (!gate_ok) {
        overlay_hide_async();
        log_hud_visibility(false, "fg_gate");
        return;
    }

    if (!g_game || !IsWindow(g_game)) capture_game_window(g_hwnd);

    bool menu_on = false, hud_on = false, dirty = false;
    std::string name, state, breed, toast;
    std::vector<std::string> menu;
    std::vector<int> icons;
    int cursor = 0, hud_icon = 0, hud_pos = 0;
    ULONGLONG toast_until = 0;
    std::wstring key;
    bool want = false;
    bool toast_live = false;
    bool skip_paint = false;
    bool reanchor = false;
    int reanchor_w = 0, reanchor_h = 0, reanchor_mx = 16, reanchor_my = 24;
    {
        std::lock_guard lock(g_mu);
        menu_on = g_menu_on;
        hud_on = g_hud_enabled;
        name = g_hud_name;
        state = g_hud_state;
        breed = g_hud_breed;
        hud_icon = g_hud_icon;
        hud_pos = g_hud_pos;
        toast = g_toast;
        toast_until = g_toast_until;
        menu = g_menu;
        icons = g_icons;
        cursor = g_cursor;
        dirty = g_dirty;
        key = paint_key_unlocked();
        toast_live = !toast.empty() && GetTickCount64() < toast_until;
        // With no pet out there is nothing to show, apart from a message.
        want = menu_on || (hud_on && (!name.empty() || toast_live));
        if (!want) {
            g_last_paint_key.clear();
        } else if (!gate_on_edge && !dirty && key == g_last_paint_key && !toast_live) {
            skip_paint = true;
            if (g_overlay_placed && g_overlay_w > 0 && g_overlay_h > 0) {
                reanchor = true;
                reanchor_w = g_overlay_w;
                reanchor_h = g_overlay_h;
            }
        } else {
            g_last_paint_key = key;
            g_dirty = false;
        }
    }

    if (!want) {
        overlay_hide_async();
        log_hud_visibility(false, "hud_disabled");
        return;
    }

    if (skip_paint) {
        if (reanchor) {
            int cw = 0, ch = 0;
            if (game_client_size(&cw, &ch)) {
                reanchor_mx = std::max(8, cw / 160);
                reanchor_my = std::max(8, ch / 60);
            }
            place_overlay_menu(reanchor_w, reanchor_h, reanchor_mx, reanchor_my, false, menu_on ? 0 : hud_pos);
        }
        log_hud_visibility(true, menu_on ? "menu" : "fg+menu_closed+show_hud");
        return;
    }

    toast_live = !toast.empty() && GetTickCount64() < toast_until;
    int client_w = 1920, client_h = 1080;
    game_client_size(&client_w, &client_h);
    float dpi = dpi_scale(g_game ? g_game : g_hwnd);

    int W, H;
    int margin_x = 16, margin_y = 24;
    MenuGeom menu_geom{};
    if (menu_on) {
        menu_geom = compute_menu_geom((int)menu.size(), cursor, client_w, client_h);
        W = menu_geom.W;
        H = menu_geom.H;
        margin_x = menu_geom.marginX;
        margin_y = menu_geom.marginY;
    } else {
        W = std::min(sx(toast_live ? 250 : 190, dpi), std::max(160, client_w - 32));
        H = name.empty() ? sx(40, dpi) : toast_live ? sx(70, dpi) : sx(50, dpi);
        margin_x = std::max(8, client_w / 160);
        margin_y = std::max(8, client_h / 60);
    }

    // Menu-sized window only (never full-screen). Kept inside the game client rect.
    if (!place_overlay_menu(W, H, margin_x, margin_y, gate_on_edge, menu_on ? 0 : hud_pos)) {
        overlay_hide_async();
        log_hud_visibility(false, "no_game_hwnd");
        return;
    }
    W = g_overlay_w;
    H = g_overlay_h;

    Bitmap bmp(W, H, PixelFormat32bppPARGB);
    Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    g.SetCompositingMode(CompositingModeSourceOver);
    g.Clear(Color(0, 0, 0, 0));

    if (menu_on) {
        menu_geom.W = W;
        menu_geom.H = H;
        paint_menu(g, menu_geom, menu, icons, cursor, toast, toast_live);
    } else if (hud_on) {
        paint_hud_pill(g, dpi, W, H, name, state, breed, hud_icon, toast, toast_live);
    }

    POINT dst{g_overlay_x, g_overlay_y};
    present_bitmap(g_hwnd, bmp, W, H, dst);
    overlay_show_async();
    log_hud_visibility(true, menu_on ? "menu" : "fg+menu_closed+show_hud");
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

    // Menu-sized popup (not parented to the game). First paint places it at client origin+(16,48).
    g_hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE,
                             wc.lpszClassName, L"", WS_POPUP, 16, 48, 280, 80, nullptr, nullptr, wc.hInstance,
                             nullptr);
    if (g_hwnd) {
        overlay_hide_async();
        if (!capture_game_window(g_hwnd))
            logf("overlay: game HWND not ready yet — will retry");
    }

    logf("overlay: started HWND=%p (GDI+ menu-sized, client-relative pos, DPI-aware)", g_hwnd);
    watchdog_beat_overlay();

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
    // SCRIPT-THREAD SAFE (also used from overlay). Never call GetWindowTextW /
    // refresh_fg_title_gate here — that SendMessage(WM_GETTEXT) deadlocks the game.
    // Overlay thread alone computes the title gate into g_fg_gate_ok.
    if (!g_fg_gate_ok.load(std::memory_order_acquire)) return false;

    HWND fg = GetForegroundWindow();
    if (!fg) return false;

    HWND game = g_game;
    if (!game) {
        // Gate already says title matched; no captured HWND yet (early boot).
        return true;
    }
    if (fg == game) return true;

    DWORD fg_pid = 0, game_pid = 0;
    GetWindowThreadProcessId(fg, &fg_pid);
    GetWindowThreadProcessId(game, &game_pid);
    return fg_pid != 0 && fg_pid == game_pid;
}

void overlay_toast(const char* utf8, int ms) {
    std::lock_guard lock(g_mu);
    g_toast = utf8 ? utf8 : "";
    g_toast_until = GetTickCount64() + ms;
    g_dirty = true;
}

void overlay_set_menu_lines(const char* const* lines, const int* icons, int count, int cursor) {
    std::lock_guard lock(g_mu);
    bool changed = (int)g_menu.size() != count || g_cursor != cursor || (int)g_icons.size() != count;
    if (!changed) {
        for (int i = 0; i < count; i++) {
            const char* s = lines[i] ? lines[i] : "";
            int ic = icons ? icons[i] : OverlayIconPaw;
            if (g_menu[i] != s || g_icons[i] != ic) {
                changed = true;
                break;
            }
        }
    }
    if (!changed) return;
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
    const char* n = name ? name : "";
    const char* st = state ? state : "";
    const char* br = breed ? breed : "";
    if (g_hud_name == n && g_hud_state == st && g_hud_breed == br && g_hud_icon == species_icon) return;
    g_hud_name = n;
    g_hud_state = st;
    g_hud_breed = br;
    g_hud_icon = species_icon;
    g_dirty = true;
}

void overlay_show_menu(bool on) {
    std::lock_guard lock(g_mu);
    if (g_menu_on == on) return;
    g_menu_on = on;
    g_dirty = true;
}

void overlay_set_hud_pos(int pos) {
    std::lock_guard lock(g_mu);
    if (g_hud_pos == pos) return;
    g_hud_pos = pos;
    g_dirty = true;
}

void overlay_set_hud_enabled(bool on) {
    std::lock_guard lock(g_mu);
    if (g_hud_enabled == on) return;
    g_hud_enabled = on;
    g_dirty = true;
}

}  // namespace cp
