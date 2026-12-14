#include "cp_log.h"
#include "cp_version.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <windows.h>

namespace cp {
namespace {
std::mutex g_mu;
std::wstring g_path;
std::wstring g_dir;

// Always append. Never CREATE_ALWAYS / truncate / DeleteFile the log.
// Open → write → FlushFileBuffers → close so every line survives a hard crash.
void write_bytes(const char* data, DWORD n) {
    if (g_path.empty() || !data || !n) return;
    HANDLE h = CreateFileW(g_path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(h, data, n, &written, nullptr);
    FlushFileBuffers(h);
    CloseHandle(h);
}

std::string narrow(const wchar_t* w) {
    if (!w || !*w) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return {};
    std::string s(static_cast<size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    return s;
}
}  // namespace

void log_init(const std::wstring& dll_dir) {
    std::lock_guard lock(g_mu);
    g_dir = dll_dir;
    g_path = dll_dir + L"\\companion-pets.log";
    // Append a session header — never truncate or delete the existing log.
    SYSTEMTIME t{};
    GetLocalTime(&t);
    char header[256];
    int n = snprintf(header, sizeof(header),
                     "\r\n==== companion-pets.dll v" CP_VERSION_STRING
                     " session %04d-%02d-%02d %02d:%02d:%02d ====\r\n",
                     t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    if (n > 0) write_bytes(header, static_cast<DWORD>(n));
}

std::wstring dll_directory() { return g_dir; }

void logf(const char* fmt, ...) {
    char body[2048];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(body, sizeof(body), fmt, ap);
    va_end(ap);
    if (n < 0) return;

    SYSTEMTIME t{};
    GetLocalTime(&t);
    char line[2200];
    int m = snprintf(line, sizeof(line), "[%02d:%02d:%02d.%03d] %s\r\n", t.wHour, t.wMinute, t.wSecond,
                     t.wMilliseconds, body);
    if (m <= 0) return;
    std::lock_guard lock(g_mu);
    write_bytes(line, static_cast<DWORD>(m));
}

void logfw(const char* prefix, const wchar_t* wmsg) {
    std::string u8 = narrow(wmsg);
    if (prefix && *prefix)
        logf("%s%s", prefix, u8.c_str());
    else
        logf("%s", u8.c_str());
}

}  // namespace cp
