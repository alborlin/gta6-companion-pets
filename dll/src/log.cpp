#include "cp_log.h"
#include "cp_version.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <windows.h>
#include <dbghelp.h>

namespace cp {
namespace {
std::mutex g_mu;
std::wstring g_path;
std::wstring g_dir;
std::deque<std::string> g_queue;
std::atomic<bool> g_thread_run{false};
std::atomic<bool> g_crash_armed{false};
HANDLE g_wake = nullptr;
HANDLE g_thread = nullptr;
PVOID g_vectored_continue = nullptr;
LPTOP_LEVEL_EXCEPTION_FILTER g_prev_unhandled = nullptr;

void write_bytes_unlocked(const char* data, DWORD n, bool flush) {
    if (g_path.empty() || !data || !n) return;
    HANDLE h = CreateFileW(g_path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(h, data, n, &written, nullptr);
    if (flush) FlushFileBuffers(h);
    CloseHandle(h);
}

void drain_queue_to_disk_unlocked(bool flush) {
    if (g_queue.empty()) return;
    size_t total = 0;
    for (auto& s : g_queue) total += s.size();
    std::string blob;
    blob.reserve(total);
    for (auto& s : g_queue) blob += s;
    g_queue.clear();
    if (!blob.empty()) write_bytes_unlocked(blob.data(), static_cast<DWORD>(blob.size()), flush);
}

void enqueue_line_unlocked(std::string line) {
    g_queue.push_back(std::move(line));
    while (g_queue.size() > 4000) g_queue.pop_front();
    if (g_wake && g_queue.size() >= 32) SetEvent(g_wake);
}

std::string format_line(const char* fmt, va_list ap) {
    char body[2048];
    int n = vsnprintf(body, sizeof(body), fmt, ap);
    if (n < 0) return {};
    SYSTEMTIME t{};
    GetLocalTime(&t);
    char line[2200];
    int m = snprintf(line, sizeof(line), "[%02d:%02d:%02d.%03d] %s\r\n", t.wHour, t.wMinute, t.wSecond,
                     t.wMilliseconds, body);
    if (m <= 0) return {};
    return std::string(line, static_cast<size_t>(m));
}

DWORD WINAPI logger_thread_main(void*) {
    while (g_thread_run.load(std::memory_order_acquire)) {
        WaitForSingleObject(g_wake, 100);
        std::lock_guard lock(g_mu);
        drain_queue_to_disk_unlocked(true);
    }
    std::lock_guard lock(g_mu);
    drain_queue_to_disk_unlocked(true);
    return 0;
}

void write_minidump(EXCEPTION_POINTERS* info) {
    if (g_dir.empty()) return;
    SYSTEMTIME t{};
    GetLocalTime(&t);
    wchar_t path[MAX_PATH]{};
    swprintf_s(path, L"%s\\companion-pets-crash-%04d%02d%02d-%02d%02d%02d.dmp", g_dir.c_str(), t.wYear, t.wMonth,
               t.wDay, t.wHour, t.wMinute, t.wSecond);
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    MINIDUMP_EXCEPTION_INFORMATION mei{};
    mei.ThreadId = GetCurrentThreadId();
    mei.ExceptionPointers = info;
    mei.ClientPointers = FALSE;
    MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file, MiniDumpNormal,
                      info ? &mei : nullptr, nullptr, nullptr);
    FlushFileBuffers(file);
    CloseHandle(file);
}

void crash_log_line(const char* msg) {
    // Direct sync write + flush — bypass queue so the line survives hard death.
    std::lock_guard lock(g_mu);
    if (msg && *msg) write_bytes_unlocked(msg, static_cast<DWORD>(strlen(msg)), true);
    drain_queue_to_disk_unlocked(true);
}

LONG CALLBACK vectored_continue_handler(EXCEPTION_POINTERS* info) {
    if (!info || !info->ExceptionRecord) return EXCEPTION_CONTINUE_SEARCH;
    DWORD code = info->ExceptionRecord->ExceptionCode;
    if (code == EXCEPTION_BREAKPOINT || code == EXCEPTION_SINGLE_STEP) return EXCEPTION_CONTINUE_SEARCH;
    char line[512];
    snprintf(line, sizeof(line),
             "[crash] vectored-continue code=0x%08X addr=%p flags=0x%X\r\n", code,
             info->ExceptionRecord->ExceptionAddress, info->ExceptionRecord->ExceptionFlags);
    crash_log_line(line);
    write_minidump(info);
    return EXCEPTION_CONTINUE_SEARCH;
}

LONG WINAPI unhandled_exception_filter(EXCEPTION_POINTERS* info) {
    DWORD code = info && info->ExceptionRecord ? info->ExceptionRecord->ExceptionCode : 0;
    void* addr = info && info->ExceptionRecord ? info->ExceptionRecord->ExceptionAddress : nullptr;
    char line[512];
    snprintf(line, sizeof(line), "[crash] unhandled code=0x%08X addr=%p\r\n", code, addr);
    crash_log_line(line);
    write_minidump(info);
    if (g_prev_unhandled) return g_prev_unhandled(info);
    return EXCEPTION_EXECUTE_HANDLER;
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

    if (!g_wake) g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!g_thread) {
        g_thread_run.store(true, std::memory_order_release);
        g_thread = CreateThread(nullptr, 0, logger_thread_main, nullptr, 0, nullptr);
    }

    SYSTEMTIME t{};
    GetLocalTime(&t);
    char header[256];
    int n = snprintf(header, sizeof(header),
                     "\r\n==== companion-pets.dll v" CP_VERSION_STRING
                     " session %04d-%02d-%02d %02d:%02d:%02d ====\r\n",
                     t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    if (n > 0) {
        // Session header: sync write so it always lands.
        write_bytes_unlocked(header, static_cast<DWORD>(n), false);
    }
}

void log_install_crash_handlers() {
    if (g_crash_armed.exchange(true)) return;
    if (!g_vectored_continue)
        g_vectored_continue = AddVectoredContinueHandler(1, vectored_continue_handler);
    g_prev_unhandled = SetUnhandledExceptionFilter(unhandled_exception_filter);
    logi("crash handlers installed (UEF + vectored-continue + minidump)");
}

std::wstring dll_directory() { return g_dir; }

void logf(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    std::string line = format_line(fmt, ap);
    va_end(ap);
    if (line.empty()) return;
    std::lock_guard lock(g_mu);
    enqueue_line_unlocked(std::move(line));
}

void logi(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    std::string line = format_line(fmt, ap);
    va_end(ap);
    if (line.empty()) return;
    std::lock_guard lock(g_mu);
    // Sync WriteFile, no FlushFileBuffers — survives TerminateProcess / fast-fail better than a queue.
    write_bytes_unlocked(line.data(), static_cast<DWORD>(line.size()), false);
}

void log_flush_sync() {
    std::lock_guard lock(g_mu);
    drain_queue_to_disk_unlocked(true);
}

void logfw(const char* prefix, const wchar_t* wmsg) {
    std::string u8 = narrow(wmsg);
    if (prefix && *prefix)
        logi("%s%s", prefix, u8.c_str());
    else
        logi("%s", u8.c_str());
}

}  // namespace cp
