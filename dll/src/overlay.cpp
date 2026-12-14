#include "cp_overlay.h"
#include "cp_log.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#include <windows.h>

namespace cp {
namespace {

HWND g_hwnd = nullptr;
HWND g_game = nullptr;
DWORD g_game_tid = 0;
wchar_t g_game_title[512]{};
wchar_t g_game_class[256]{};
HFONT g_font = nullptr;
HFONT g_font_small = nullptr;
std::mutex g_mu;
std::string g_hud;
std::string g_toast;
ULONGLONG g_toast_until = 0;
std::vector<std::string> g_menu;
int g_cursor = 0;
bool g_menu_on = false;
bool g_hud_enabled = true;
bool g_running = false;

constexpr int kMenuW = 440;
constexpr int kMenuH = 420;
constexpr int kHudW = 260;
constexpr int kHudH = 78;
constexpr BYTE kMenuAlpha = 230;
constexpr BYTE kHudAlpha = 150;
constexpr UINT kSwpSafe = SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS | SWP_NOSENDCHANGING;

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

void draw_utf8(HDC hdc, const char* utf8, RECT* r, UINT fmt) {
    auto w = utf8_to_wide(utf8);
    if (w.empty()) return;
    DrawTextW(hdc, w.c_str(), -1, r, fmt);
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
            // Reject HWNDs whose creating module is another DLL in mods\, not the game/exe image.
            if (contains_ci(mod, L"\\mods\\") || contains_ci(mod, L"/mods/")) {
                if (!contains_ci(mod, L"companion-pets")) return true;
            }
        }
    }
    return false;
}

int score_candidate(const Candidate& c) {
    int score = c.area / 1000;  // prefer large client area
    if (contains_ci(c.title, L"larp") || contains_ci(c.title, L"americas") ||
        contains_ci(c.title, L"victory") || contains_ci(c.title, L"darner") ||
        contains_ci(c.title, L"gta") || contains_ci(c.title, L"grand theft")) {
        score += 50000;
    }
    if (contains_ci(c.title, L"fps") || contains_ci(c.title, L"ms/frame")) score += 20000;
    if (contains_ci(c.cls, L"unreal") || contains_ci(c.cls, L"chrome_widgetwin") ||
        contains_ci(c.cls, L"scarlett") || contains_ci(c.cls, L"larp")) {
        score += 10000;
    }
    // Tiny / tool-ish titles are suspicious even if large.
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
    if (GetWindow(hwnd, GW_OWNER)) return TRUE;  // top-level only

    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    if (!(style & WS_VISIBLE)) return TRUE;
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    // Prefer real app windows; skip pure tool/layered HUD overlays from other mods.
    if ((ex & WS_EX_TOOLWINDOW) && !(style & WS_CAPTION) && !(style & WS_THICKFRAME)) {
        // Still allow large swapchain-like popups without caption.
        RECT rc_early{};
        GetClientRect(hwnd, &rc_early);
        int aw = rc_early.right - rc_early.left;
        int ah = rc_early.bottom - rc_early.top;
        if (aw < 640 || ah < 360) return TRUE;
    }

    RECT rc{};
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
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
        char cls_n[256]{};
        WideCharToMultiByte(CP_UTF8, 0, c.cls, -1, cls_n, 256, nullptr, nullptr);
        logf("overlay: reject foreign HWND=%p title=\"%s\" class=\"%s\"", hwnd, narrow, cls_n);
        return TRUE;
    }
    c.score = score_candidate(c);
    g_enum_buf.push_back(c);
    return TRUE;
}

bool adopt_candidate(const Candidate& c) {
    g_game = c.hwnd;
    g_game_tid = c.tid;
    wcsncpy(g_game_title, c.title, 511);
    g_game_title[511] = 0;
    wcsncpy(g_game_class, c.cls, 255);
    g_game_class[255] = 0;
    char narrow[512]{};
    WideCharToMultiByte(CP_UTF8, 0, g_game_title, -1, narrow, 512, nullptr, nullptr);
    char cls_n[256]{};
    WideCharToMultiByte(CP_UTF8, 0, g_game_class, -1, cls_n, 256, nullptr, nullptr);
    logf("overlay: captured game HWND=%p tid=%lu title=\"%s\" class=\"%s\" score=%d area=%d", g_game,
         (unsigned long)g_game_tid, narrow, cls_n, c.score, c.area);
    return true;
}

bool capture_game_window(HWND overlay) {
    g_enum_buf.clear();
    EnumWindows(enum_windows_cb, reinterpret_cast<LPARAM>(overlay));
    if (g_enum_buf.empty()) {
        if (g_game && !IsWindow(g_game)) {
            g_game = nullptr;
            g_game_tid = 0;
            g_game_title[0] = 0;
            g_game_class[0] = 0;
        }
        return g_game != nullptr;
    }
    auto best = std::max_element(g_enum_buf.begin(), g_enum_buf.end(),
                                 [](const Candidate& a, const Candidate& b) {
                                     if (a.score != b.score) return a.score < b.score;
                                     return a.area < b.area;
                                 });
    // Prefer non-menu titles; fall back to best remaining candidate.
    const Candidate* pick = &(*best);
    if (contains_ci(pick->title, L"_menu") || contains_ci(pick->cls, L"_menu")) {
        pick = nullptr;
        for (const auto& c : g_enum_buf) {
            if (contains_ci(c.title, L"_menu") || contains_ci(c.cls, L"_menu")) continue;
            if (!pick || c.score > pick->score || (c.score == pick->score && c.area > pick->area)) pick = &c;
        }
        if (!pick) {
            logf("overlay: only menu-like HWNDs visible — waiting for game window");
            return false;
        }
    }
    if (g_game == pick->hwnd) return true;
    return adopt_candidate(*pick);
}

void restore_game_title_if_stolen() {
    // Never SendMessage/SetWindowText to a foreign or game HWND (cross-thread deadlock risk).
    // Only PostMessage WM_SETTEXT if *our* empty/Companion title somehow leaked onto g_game.
    if (!g_game || !IsWindow(g_game) || !g_game_title[0]) return;
    wchar_t now[512]{};
    if (!GetWindowTextW(g_game, now, 512)) return;
    if (wcscmp(now, g_game_title) == 0) return;
    if (!(wcsstr(now, L"Companion") || wcsstr(now, L"companion") || wcslen(now) == 0)) return;
    // Allocate a copy; receiver frees with LocalFree on success for WM_SETTEXT? Actually
    // WM_SETTEXT does not free — use a static buffer and PostMessage (async, no wait).
    static wchar_t pending[512];
    wcsncpy(pending, g_game_title, 511);
    pending[511] = 0;
    if (PostMessageW(g_game, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(pending))) {
        logf("overlay: posted async title restore (no SendMessage)");
    }
}

void apply_layout_unlocked() {
    if (!g_hwnd || !IsWindow(g_hwnd)) return;
    bool show_menu = g_menu_on;
    bool show_hud = g_hud_enabled && !g_hud.empty();
    bool toast_live = !g_toast.empty() && GetTickCount64() < g_toast_until;
    bool want_visible = show_menu || (g_hud_enabled && (show_hud || toast_live));

    if (!want_visible) {
        // ShowWindow is fine on our own overlay HWND from the overlay thread.
        ShowWindow(g_hwnd, SW_HIDE);
        return;
    }

    int w = show_menu ? kMenuW : kHudW;
    int h = show_menu ? kMenuH : kHudH;
    if (!show_menu && toast_live) h = kHudH + 22;
    BYTE alpha = show_menu ? kMenuAlpha : kHudAlpha;
    SetWindowPos(g_hwnd, HWND_TOPMOST, 16, 48, w, h, kSwpSafe);
    SetLayeredWindowAttributes(g_hwnd, 0, alpha, LWA_ALPHA);
    ShowWindow(g_hwnd, SW_SHOWNOACTIVATE);
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);

        bool menu_on = false;
        bool hud_on = false;
        std::string hud, toast;
        std::vector<std::string> menu;
        int cursor = 0;
        ULONGLONG toast_until = 0;
        {
            std::lock_guard lock(g_mu);
            menu_on = g_menu_on;
            hud_on = g_hud_enabled;
            hud = g_hud;
            toast = g_toast;
            toast_until = g_toast_until;
            menu = g_menu;
            cursor = g_cursor;
        }

        // Semi-transparent dark panel (layered alpha handles overall opacity).
        COLORREF bg = menu_on ? RGB(16, 20, 24) : RGB(12, 14, 18);
        HBRUSH br = CreateSolidBrush(bg);
        FillRect(hdc, &rc, br);
        DeleteObject(br);
        SetBkMode(hdc, TRANSPARENT);

        if (menu_on) {
            SelectObject(hdc, g_font);
            SetTextColor(hdc, RGB(255, 255, 255));
            int y = 10;
            if (hud_on && !hud.empty()) {
                RECT r{12, y, rc.right - 12, y + 20};
                SetTextColor(hdc, RGB(180, 200, 220));
                draw_utf8(hdc, hud.c_str(), &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
                y += 24;
                SetTextColor(hdc, RGB(255, 255, 255));
            }
            for (int i = 0; i < (int)menu.size(); i++) {
                if (i == cursor) {
                    RECT hi{6, y - 1, rc.right - 6, y + 20};
                    HBRUSH sel = CreateSolidBrush(RGB(55, 58, 68));
                    FillRect(hdc, &hi, sel);
                    DeleteObject(sel);
                }
                RECT r{14, y, rc.right - 10, y + 20};
                draw_utf8(hdc, menu[i].c_str(), &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
                y += 22;
            }
            if (!toast.empty() && GetTickCount64() < toast_until) {
                RECT r{12, rc.bottom - 36, rc.right - 12, rc.bottom - 10};
                SetTextColor(hdc, RGB(255, 220, 120));
                draw_utf8(hdc, toast.c_str(), &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
            }
        } else if (hud_on) {
            // Compact corner HUD: a few lines only.
            SelectObject(hdc, g_font_small ? g_font_small : g_font);
            SetTextColor(hdc, RGB(220, 228, 236));
            int y = 6;
            // HUD may contain newlines from menu_draw.
            const char* p = hud.c_str();
            while (p && *p && y < rc.bottom - 4) {
                const char* nl = strchr(p, '\n');
                char line[192];
                if (nl) {
                    size_t n = (size_t)(nl - p);
                    if (n >= sizeof(line)) n = sizeof(line) - 1;
                    memcpy(line, p, n);
                    line[n] = 0;
                    p = nl + 1;
                } else {
                    snprintf(line, sizeof(line), "%s", p);
                    p = nullptr;
                }
                RECT r{10, y, rc.right - 8, y + 18};
                draw_utf8(hdc, line, &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
                y += 18;
            }
            if (!toast.empty() && GetTickCount64() < toast_until) {
                RECT r{10, y + 2, rc.right - 8, y + 20};
                SetTextColor(hdc, RGB(255, 210, 120));
                draw_utf8(hdc, toast.c_str(), &r, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
            }
        }

        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_DESTROY) return 0;
    return DefWindowProcW(hwnd, msg, w, l);
}

DWORD WINAPI overlay_thread(void*) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"CompanionPetsOverlayCls";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    // Empty title — never steal/rename the game window.
    g_hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE,
                             wc.lpszClassName, L"", WS_POPUP, 16, 48, kHudW, kHudH, nullptr, nullptr, wc.hInstance,
                             nullptr);
    if (g_hwnd) {
        SetWindowTextW(g_hwnd, L"");
        SetLayeredWindowAttributes(g_hwnd, 0, kHudAlpha, LWA_ALPHA);
        // Start hidden until first HUD/menu content — F6 opens the full menu.
        ShowWindow(g_hwnd, SW_HIDE);
        if (!capture_game_window(g_hwnd)) {
            logf("overlay: game HWND not ready yet — will retry (reject foreign mod windows)");
        }
    }

    g_font = CreateFontW(17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                         CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    g_font_small = CreateFontW(15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    logf("overlay: started HWND=%p (DrawTextW UTF-8; menu F6, mini HUD otherwise)", g_hwnd);

    MSG msg;
    int tick = 0;
    while (g_running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        {
            std::lock_guard lock(g_mu);
            apply_layout_unlocked();
        }
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
        // Retry capture until the real game window exists; never block the game thread.
        if ((++tick % 15) == 0) {
            if (!g_game || !IsWindow(g_game)) capture_game_window(g_hwnd);
            else if ((tick % 90) == 0) capture_game_window(g_hwnd);  // re-score periodically
            restore_game_title_if_stolen();
        }
        Sleep(33);
    }
    if (g_hwnd) DestroyWindow(g_hwnd);
    g_hwnd = nullptr;
    if (g_font) DeleteObject(g_font);
    g_font = nullptr;
    if (g_font_small) DeleteObject(g_font_small);
    g_font_small = nullptr;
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
    HWND game = overlay_game_hwnd();
    if (!game) return false;
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    if (fg == game) return true;
    // Accept if foreground is owned by the same thread as the game window (rare child focus).
    DWORD fg_pid = 0, game_pid = 0;
    DWORD fg_tid = GetWindowThreadProcessId(fg, &fg_pid);
    GetWindowThreadProcessId(game, &game_pid);
    return fg_pid == game_pid && g_game_tid != 0 && fg_tid == g_game_tid;
}

void overlay_toast(const char* utf8) {
    std::lock_guard lock(g_mu);
    g_toast = utf8 ? utf8 : "";
    g_toast_until = GetTickCount64() + 2800;
}

void overlay_set_menu_lines(const char* const* lines, int count, int cursor) {
    std::lock_guard lock(g_mu);
    g_menu.clear();
    for (int i = 0; i < count; i++) g_menu.emplace_back(lines[i] ? lines[i] : "");
    g_cursor = cursor;
}

void overlay_set_hud(const char* utf8) {
    std::lock_guard lock(g_mu);
    g_hud = utf8 ? utf8 : "";
}

void overlay_show_menu(bool on) {
    // Flag only — layout/SetWindowPos runs on the overlay thread (never from the game tick).
    std::lock_guard lock(g_mu);
    g_menu_on = on;
}

void overlay_set_hud_enabled(bool on) {
    std::lock_guard lock(g_mu);
    g_hud_enabled = on;
}

}  // namespace cp
