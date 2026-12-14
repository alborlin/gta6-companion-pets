#include "cp_log.h"

#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <windows.h>

namespace cp {
namespace {
std::mutex g_mu;
FILE* g_file = nullptr;
std::wstring g_dir;
}  // namespace

void log_init(const std::wstring& dll_dir) {
    std::lock_guard lock(g_mu);
    g_dir = dll_dir;
    std::wstring path = dll_dir + L"\\companion-pets.log";
    _wfopen_s(&g_file, path.c_str(), L"a+, ccs=UTF-8");
    if (g_file) {
        fputws(L"\n==== companion-pets.dll start ====\n", g_file);
        fflush(g_file);
    }
}

std::wstring dll_directory() { return g_dir; }

void logf(const char* fmt, ...) {
    std::lock_guard lock(g_mu);
    if (!g_file) return;
    SYSTEMTIME t{};
    GetLocalTime(&t);
    fprintf(g_file, "[%02d:%02d:%02d.%03d] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_file, fmt, ap);
    va_end(ap);
    fputc('\n', g_file);
    fflush(g_file);
}

}  // namespace cp
