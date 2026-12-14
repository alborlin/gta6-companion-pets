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

namespace cp {
namespace {
std::mutex g_mu;
std::wstring g_path;
std::wstring g_dir;
std::deque<std::string> g_queue;
std::atomic<bool> g_thread_run{false};
HANDLE g_wake = nullptr;
HANDLE g_thread = nullptr;

// Append-only. Never CREATE_ALWAYS / truncate / DeleteFile.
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
    // Coalesce into one write to avoid open/close per line on the logger thread.
    size_t total = 0;
    for (auto& s : g_queue) total += s.size();
    std::string blob;
    blob.reserve(total);
    for (auto& s : g_queue) blob += s;
    g_queue.clear();
    if (!blob.empty()) write_bytes_unlocked(blob.data(), static_cast<DWORD>(blob.size()), flush);
}

DWORD WINAPI logger_thread_main(void*) {
    while (g_thread_run.load(std::memory_order_acquire)) {
        WaitForSingleObject(g_wake, 100);  // ~100 ms cadence, or wake on backlog
        std::lock_guard lock(g_mu);
        drain_queue_to_disk_unlocked(true);
    }
    std::lock_guard lock(g_mu);
    drain_queue_to_disk_unlocked(true);
    return 0;
}

void enqueue_line_unlocked(std::string line) {
    g_queue.push_back(std::move(line));
    // Cap memory if something spams; drop oldest.
    while (g_queue.size() > 4000) g_queue.pop_front();
    if (g_wake && g_queue.size() >= 32) SetEvent(g_wake);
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
        // Header goes through the queue; first bg tick flushes it. Boot is not the script tick.
        enqueue_line_unlocked(std::string(header, static_cast<size_t>(n)));
        if (g_wake) SetEvent(g_wake);
    }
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
    // Never FlushFileBuffers on the caller's thread (script tick / overlay). Queue only.
    enqueue_line_unlocked(std::string(line, static_cast<size_t>(m)));
}

void log_flush_sync() {
    std::lock_guard lock(g_mu);
    drain_queue_to_disk_unlocked(true);
}

void logfw(const char* prefix, const wchar_t* wmsg) {
    std::string u8 = narrow(wmsg);
    if (prefix && *prefix)
        logf("%s%s", prefix, u8.c_str());
    else
        logf("%s", u8.c_str());
}

}  // namespace cp
