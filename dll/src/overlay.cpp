#include "cp_overlay.h"

#include <mutex>
#include <string>
#include <vector>
#include <windows.h>

namespace cp {
namespace {

HWND g_hwnd = nullptr;
HFONT g_font = nullptr;
std::mutex g_mu;
std::string g_hud;
std::string g_toast;
ULONGLONG g_toast_until = 0;
std::vector<std::string> g_menu;
int g_cursor = 0;
bool g_menu_on = false;
bool g_running = false;

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        HBRUSH br = CreateSolidBrush(RGB(16, 20, 24));
        FillRect(hdc, &rc, br);
        DeleteObject(br);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(255, 255, 255));
        SelectObject(hdc, g_font);
        std::lock_guard lock(g_mu);
        int y = 8;
        if (!g_hud.empty()) {
            RECT r{12, y, rc.right - 12, y + 22};
            DrawTextA(hdc, g_hud.c_str(), -1, &r, DT_LEFT | DT_SINGLELINE);
            y += 26;
        }
        if (g_menu_on) {
            for (int i = 0; i < (int)g_menu.size(); i++) {
                if (i == g_cursor) {
                    RECT hi{8, y - 2, rc.right - 8, y + 20};
                    HBRUSH sel = CreateSolidBrush(RGB(60, 60, 70));
                    FillRect(hdc, &hi, sel);
                    DeleteObject(sel);
                }
                RECT r{16, y, rc.right - 12, y + 20};
                DrawTextA(hdc, g_menu[i].c_str(), -1, &r, DT_LEFT | DT_SINGLELINE);
                y += 22;
            }
        }
        if (!g_toast.empty() && GetTickCount64() < g_toast_until) {
            RECT r{12, rc.bottom - 40, rc.right - 12, rc.bottom - 12};
            SetTextColor(hdc, RGB(255, 220, 120));
            DrawTextA(hdc, g_toast.c_str(), -1, &r, DT_LEFT | DT_SINGLELINE);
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
    wc.lpszClassName = L"CompanionPetsOverlay";
    RegisterClassW(&wc);
    g_hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE,
                             wc.lpszClassName, L"CompanionPets", WS_POPUP, 20, 80, 420, 360, nullptr, nullptr,
                             wc.hInstance, nullptr);
    SetLayeredWindowAttributes(g_hwnd, 0, 230, LWA_ALPHA);
    ShowWindow(g_hwnd, SW_SHOWNOACTIVATE);
    g_font = CreateFontW(18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                         CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    MSG msg;
    while (g_running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
        Sleep(33);
    }
    if (g_hwnd) DestroyWindow(g_hwnd);
    g_hwnd = nullptr;
    if (g_font) DeleteObject(g_font);
    g_font = nullptr;
    return 0;
}

}  // namespace

void overlay_start() {
    if (g_running) return;
    g_running = true;
    HANDLE h = CreateThread(nullptr, 0, overlay_thread, nullptr, 0, nullptr);
    if (h) CloseHandle(h);
}

void overlay_stop() {
    g_running = false;
}

void overlay_toast(const char* utf8) {
    std::lock_guard lock(g_mu);
    g_toast = utf8 ? utf8 : "";
    g_toast_until = GetTickCount64() + 3500;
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
}

}  // namespace cp
