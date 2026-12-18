#include "cp_overlay.h"
#include "cp_hud_fonts.h"
#include "cp_hud_paint.h"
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

// GDI+. Linked via gdiplus.lib in CMake. The drawing itself is in hud_paint.cpp.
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
HudState g_state;       // the script tick's last snapshot
int g_hud_pos = 0;
int g_visibility = 0;   // 0 shown, 1 faded, 2 hidden (set by the game side)
std::string g_toast;
ToastKind g_toast_kind = ToastKind::Normal;
std::string g_menu_title = "COMPANION PETS", g_menu_on_word = "On", g_menu_off_word = "Off";
ULONGLONG g_toast_until = 0;
std::vector<std::string> g_menu;
int g_cursor = 0;
bool g_menu_on = false;
bool g_hud_enabled = true;
bool g_running = false;
bool g_dirty = true;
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
// Last placed menu/HUD window rect (screen coords). The HUD window keeps one size (hud_measure_max) so that it is
// not resized for every message: constant resizing is what made the old card clip.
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


// --- Presenting and placing the window ---

// alpha: whole-window opacity (the faded state).
bool present_bitmap(HWND hwnd, Bitmap& bmp, int w, int h, POINT pt_dst, BYTE alpha) {
    HBITMAP hbmp = nullptr;
    if (bmp.GetHBITMAP(Color(0, 0, 0, 0), &hbmp) != Ok || !hbmp) return false;
    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    HGDIOBJ old = SelectObject(mem, hbmp);
    SIZE size{w, h};
    POINT pt_src{0, 0};
    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = alpha;
    blend.AlphaFormat = AC_SRC_ALPHA;
    BOOL ok = UpdateLayeredWindow(hwnd, screen, &pt_dst, &size, mem, &pt_src, 0, &blend, ULW_ALPHA);
    SelectObject(mem, old);
    DeleteObject(hbmp);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
    return ok != FALSE;
}

// Game client top-left in screen coords (position anchor only).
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

// Puts the layered HWND at its HUD position inside the game client (hud_place). Overlay thread only.
// SetWindowPos only when the rect actually changes. Never parent / AttachThreadInput to the game.
bool place_overlay_menu(int w, int h, float u, bool menu, bool log_always, int pos = 0) {
    POINT origin{};
    if (!game_client_origin(&origin)) return false;
    int gw = 0, gh = 0;
    if (!game_client_size(&gw, &gh)) return false;
    const HudRect r = hud_place(pos, gw, gh, w, h, u, menu);
    const int x = origin.x + r.x, y = origin.y + r.y;
    w = r.w;
    h = r.h;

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
    HudSize size;
    int first = 0;    // first row shown
    int visible = 0;  // rows shown
};

// Menu window for n rows below the game's bars; scrolls when the rows do not fit the client.
MenuGeom compute_menu_geom(int n, int cursor, int client_h, float u) {
    MenuGeom geom;
    const int max_h = std::max(120, client_h - static_cast<int>((kHudTop + 24.f) * u));
    geom.size = hud_measure_menu(n, cursor, u, max_h, &geom.first, &geom.visible);
    return geom;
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


// What the last painted frame depended on, besides the state itself.
struct FrameSig {
    int cw = 0, ch = 0, ox = 0, oy = 0, pos = 0, alpha = 0;
    int flash = 0;  // which chips show their word: a word closing is a change too, though no state changed
    bool menu = false, toast = false;
    bool operator==(const FrameSig& o) const {
        return cw == o.cw && ch == o.ch && ox == o.ox && oy == o.oy && pos == o.pos && alpha == o.alpha && flash == o.flash &&
               menu == o.menu && toast == o.toast;
    }
};
FrameSig g_last_sig;
bool g_have_sig = false;
HudAnim g_anim;
ULONGLONG g_last_tick = 0;
bool g_animating = false;  // something is fading or pulsing: paint faster
const HudFonts* g_fonts = nullptr;

// No script tick for this long means the game is paused or showing its map (measured: a pause stops the tick, normal
// play never leaves a gap over 0.4 s). The HUD hides then, like the game's own.
constexpr unsigned long long kPausedAfterMs = 1000;  // a pause stops the tick; a loading hitch can pass 0.5 s

void paint_frame() {
    if (!g_hwnd || !IsWindow(g_hwnd)) return;
    watchdog_beat_overlay();
    g_animating = false;

    const bool gate_ok = refresh_fg_title_gate(false);
    const bool gate_on_edge = gate_ok && !g_fg_gate_was_ok;
    g_fg_gate_was_ok = gate_ok;

    // Never hold g_mu across ShowWindow/SetWindowPos/logf (deadlock with script tick).
    if (!gate_ok) {
        overlay_hide_async();
        log_hud_visibility(false, "fg_gate");
        g_have_sig = false;
        return;
    }

    if (!g_game || !IsWindow(g_game)) capture_game_window(g_hwnd);

    bool menu_on = false, hud_on = false, dirty = false;
    HudState state;
    HudToast toast;
    HudMenu menu;
    int hud_pos = 0, visibility = 0;
    ULONGLONG toast_until = 0;
    {
        std::lock_guard lock(g_mu);
        menu_on = g_menu_on;
        hud_on = g_hud_enabled;
        state = g_state;
        hud_pos = g_hud_pos;
        visibility = g_visibility;
        toast.text = g_toast;
        toast.kind = g_toast_kind;
        toast_until = g_toast_until;
        if (menu_on) {
            menu.lines = g_menu;
            menu.cursor = g_cursor;
            menu.title = g_menu_title;
            menu.on_word = g_menu_on_word;
            menu.off_word = g_menu_off_word;
        }
        dirty = g_dirty;
        g_dirty = false;
    }

    const ULONGLONG now = GetTickCount64();
    toast.live = !toast.text.empty() && now < toast_until;
    const bool changed = hud_anim_apply(g_anim, state, now);
    const unsigned dt = g_last_tick ? static_cast<unsigned>(std::min<ULONGLONG>(now - g_last_tick, 250)) : 0;
    g_last_tick = now;
    const bool animating = hud_anim_tick(g_anim, now, dt);

    if (watchdog_script_age_ms() > kPausedAfterMs) visibility = 2;
    // With no pet out there is nothing to show, apart from a message. Hidden hides messages too; the menu still opens.
    const bool want = menu_on || (hud_on && visibility < 2 && (g_anim.shown.present || toast.live));
    if (!want) {
        overlay_hide_async();
        log_hud_visibility(false, !hud_on ? "hud_disabled" : visibility >= 2 ? "hidden_or_paused" : "nothing_to_show");
        g_have_sig = false;
        return;
    }

    int client_w = 0, client_h = 0;
    POINT origin{};
    if (!game_client_size(&client_w, &client_h) || !game_client_origin(&origin)) {
        overlay_hide_async();
        log_hud_visibility(false, "no_game_hwnd");
        g_have_sig = false;
        return;
    }
    const float u = std::max(0.25f, static_cast<float>(client_h) / 1440.f);

    MenuGeom geom{};
    HudSize size;
    if (menu_on) {
        geom = compute_menu_geom(static_cast<int>(menu.lines.size()), menu.cursor, client_h, u);
        size = geom.size;
    } else {
        size = hud_measure_max(u);
    }
    // Follows the game window when it moves. The size only changes with the client size or the menu.
    if (!place_overlay_menu(size.w, size.h, u, menu_on, gate_on_edge, menu_on ? 0 : hud_pos)) {
        overlay_hide_async();
        log_hud_visibility(false, "no_game_hwnd");
        g_have_sig = false;
        return;
    }
    const int W = g_overlay_w, H = g_overlay_h;

    const float opacity = menu_on ? 1.f : hud_panel_opacity(visibility, g_anim, toast.live, now);
    FrameSig sig;
    sig.cw = client_w;
    sig.ch = client_h;
    sig.ox = origin.x;
    sig.oy = origin.y;
    sig.pos = hud_pos;
    sig.alpha = static_cast<int>(opacity * 255.f + 0.5f);
    sig.menu = menu_on;
    sig.toast = toast.live;
    sig.flash = hud_flash_bits(g_anim, now);
    g_animating = animating && !menu_on;
    const bool need = dirty || changed || g_animating || gate_on_edge || !g_have_sig || !(sig == g_last_sig);
    if (!need) {
        log_hud_visibility(true, menu_on ? "menu" : "fg+menu_closed+show_hud");
        return;
    }
    g_last_sig = sig;
    g_have_sig = true;

    if (!g_fonts) g_fonts = &hud_fonts_load((dll_directory() + L"\\companion-pets\\fonts").c_str());
    Bitmap bmp(W, H, PixelFormat32bppPARGB);
    Graphics g(&bmp);
    g.SetCompositingMode(CompositingModeSourceOver);
    // Alpha 1, not 0 (invisible either way): Wine (Proton Experimental, XWayland) never updates a layered window's
    // pixels whose new alpha is 0, so empty space stayed black and old frames left trails (tested 2026-12-17).
    g.Clear(Color(1, 0, 0, 0));
    if (menu_on) hud_paint_menu(g, *g_fonts, menu, toast, u, W, H, geom.first, geom.visible);
    else hud_paint(g, *g_fonts, g_anim, toast, u, W, H, hud_pos_right(hud_pos), hud_pos_bottom(hud_pos), now);

    POINT dst{g_overlay_x, g_overlay_y};
    present_bitmap(g_hwnd, bmp, W, H, dst, static_cast<BYTE>(sig.alpha));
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

    // Popup, not parented to the game. It has a title so that a compositor rule can pick it out (see the README's
    // Linux notes); the first paint places it.
    g_hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE,
                             wc.lpszClassName, L"Buddy HUD", WS_POPUP, 16, 48, 280, 80, nullptr, nullptr, wc.hInstance,
                             nullptr);
    if (g_hwnd) {
        overlay_hide_async();
        if (!capture_game_window(g_hwnd))
            logf("overlay: game HWND not ready yet — will retry");
    }

    logf("overlay: started HWND=%p (GDI+, steady size, scaled by client height)", g_hwnd);
    watchdog_beat_overlay();

    MSG msg;
    ULONGLONG last_capture = 0;
    while (g_running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        paint_frame();
        const ULONGLONG now = GetTickCount64();
        if (now - last_capture > 750) {
            last_capture = now;
            static int rounds = 0;
            if (!g_game || !IsWindow(g_game)) capture_game_window(g_hwnd);
            else if ((++rounds % 6) == 0) capture_game_window(g_hwnd);
            restore_game_title_if_stolen();
        }
        // ~30 FPS while something fades or pulses, ~20 otherwise; paint_frame early-outs when unchanged.
        Sleep(g_animating ? 33 : 50);
    }

    if (g_hwnd) DestroyWindow(g_hwnd);
    g_hwnd = nullptr;
    g_fonts = nullptr;
    hud_fonts_free();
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

// The setters below run on the script tick: they copy under the mutex and return. Nothing here waits or paints.

void overlay_toast(const char* utf8, int ms) { overlay_toast_kind(utf8, ToastKind::Normal, ms); }

void overlay_toast_kind(const char* utf8, ToastKind kind, int ms) {
    std::lock_guard lock(g_mu);
    g_toast = utf8 ? utf8 : "";
    g_toast_kind = kind;
    g_toast_until = GetTickCount64() + ms;
    g_dirty = true;
}

void overlay_set_menu_lines(const char* const* lines, const int* /*icons*/, int count, int cursor) {
    std::lock_guard lock(g_mu);
    bool changed = (int)g_menu.size() != count || g_cursor != cursor;
    if (!changed) {
        for (int i = 0; i < count; i++) {
            if (g_menu[i] != (lines[i] ? lines[i] : "")) {
                changed = true;
                break;
            }
        }
    }
    if (!changed) return;
    g_menu.clear();
    for (int i = 0; i < count; i++) g_menu.emplace_back(lines[i] ? lines[i] : "");
    g_cursor = cursor;
    g_dirty = true;
}

void overlay_set_menu_words(const char* title, const char* on_word, const char* off_word) {
    std::lock_guard lock(g_mu);
    const char* t = title ? title : "";
    const char* on = on_word ? on_word : "";
    const char* off = off_word ? off_word : "";
    if (g_menu_title == t && g_menu_on_word == on && g_menu_off_word == off) return;
    g_menu_title = t;
    g_menu_on_word = on;
    g_menu_off_word = off;
    g_dirty = true;
}

void overlay_set_hud_state(const HudState& s) {
    std::lock_guard lock(g_mu);
    g_state = s;  // the overlay thread works out what changed (hud_anim_apply)
}

void overlay_set_visibility(int v) {
    std::lock_guard lock(g_mu);
    v = v < 0 ? 0 : v > 2 ? 2 : v;
    if (g_visibility == v) return;
    g_visibility = v;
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
