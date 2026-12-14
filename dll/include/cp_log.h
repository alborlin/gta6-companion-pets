#pragma once
#include <string>

namespace cp {
void log_init(const std::wstring& dll_dir);
// High-frequency / per-tick lines — queued; background thread writes + flushes ~100 ms.
void logf(const char* fmt, ...);
// Rare important events (keys, summon/dismiss, fetch steps, new-entity natives).
// WriteFile synchronously (no FlushFileBuffers) so the OS cache survives a hard process death.
void logi(const char* fmt, ...);
void logfw(const char* prefix, const wchar_t* wmsg);
// Drain the async queue and FlushFileBuffers. VEH / unhandled crash paths only.
void log_flush_sync();
// Install SetUnhandledExceptionFilter + vectored continue handler + minidump writer.
void log_install_crash_handlers();
std::wstring dll_directory();
}  // namespace cp
