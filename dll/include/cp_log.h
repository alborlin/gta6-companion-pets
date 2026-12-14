#pragma once
#include <string>

namespace cp {
void log_init(const std::wstring& dll_dir);
void logf(const char* fmt, ...);
void logfw(const char* prefix, const wchar_t* wmsg);
std::wstring dll_directory();
}  // namespace cp
