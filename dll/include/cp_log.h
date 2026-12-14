#pragma once
#include <string>

namespace cp {
void log_init(const std::wstring& dll_dir);
void logf(const char* fmt, ...);
void logfw(const char* prefix, const wchar_t* wmsg);
// Drain the in-memory queue and FlushFileBuffers. Safe from VEH; do not call on the hot script path.
void log_flush_sync();
std::wstring dll_directory();
}  // namespace cp
