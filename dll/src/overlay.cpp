#include "cp_overlay.h"
#include "cp_log.h"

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
wchar_t g_game_title[512]{};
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

BOOL CALLBACK enum_windows_cb(HWND hwnd, LPARAM self) {
    if (!IsWindowVisible(hwnd)) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId()) return TRUE;
    if (hwnd == reinterpret_cast<HWND>(self)) return TRUE;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    if ((rc.right - rc.left) < 200 || (rc.bottom - rc.top) < 200) return TRUE;
    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    if (!(style & WS_VISIBLE)) return TRUE;
    if (GetWindow(hwnd, GW_OWNER)) return TRUE;
    g_game = hwnd;
    GetWindowTextW(hwnd, g_game_title, 512);
    return FALSE;
}

void capture_game_window(HWND overlay) {
    g_game = nullptr;
    g_game_title[0] = 0;
    EnumWindows(enum_windows_cb, reinterpret_cast<LPARAM>(overlay));
    if (g_game) {
        char narrow[512]{};
        WideCharToMultiByte(CP_UTF8, 0, g_game_title, -1, narrow, 512, nullptr, nullptr);
        logf("overlay: captured game HWND=%p title=\"%s\" (will not rename it)", g_game, narrow);
    } else {
        logf("overlay: no game HWND found to protect");
    }
}

void restore_game_title_if_stolen() {
    if (!g_game || !IsWindow(g_game) || !g_game_title[0]) return;
    wchar_t now[512]{};
    GetWindowTextW(g_game, now, 512);
    if (wcscmp(now, g_game_title) != 0) {
        if (wcsstr(now, L"Companion") || wcsstr(now, L"companion") || wcslen(now) == 0) {
            SetWindowTextW(g_game, g_game_title);
            logf("overlay: restored game window title");
        }
    }
}

void apply_layout_unlocked() {
    if (!g_hwnd || !IsWindow(g_hwnd)) return;
    bool show_menu = g_menu_on;
    bool show_hud = g_hud_enabled && !g_hud.empty();
    bool toast_live = !g_toast.empty() && GetTickCount64() < g_toast_until;
    bool want_visible = show_menu || (g_hud_enabled && (show_hud || toast_live));

    if (!want_visible) {
        ShowWindow(g_hwnd, SW_HIDE);
        return;
    }

    int w = show_menu ? kMenuW : kHudW;
    int h = show_menu ? kMenuH : kHudH;
    if (!show_menu && toast_live) h = kHudH + 22;
    BYTE alpha = show_menu ? kMenuAlpha : kHudAlpha;
    SetWindowPos(g_hwnd, HWND_TOPMOST, 16, 48, w, h, SWP_NOACTIVATE);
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
        capture_game_window(g_hwnd);
        restore_game_title_if_stolen();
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
        if ((++tick % 30) == 0) restore_game_title_if_stolen();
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
    std::lock_guard lock(g_mu);
    g_menu_on = on;
    apply_layout_unlocked();
}

void overlay_set_hud_enabled(bool on) {
    std::lock_guard lock(g_mu);
    g_hud_enabled = on;
}

}  // namespace cp
