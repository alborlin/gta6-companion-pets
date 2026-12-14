#pragma once

namespace cp {

// Install a process-wide vectored exception handler that logs AV/abort info
// (code + fault address + module+offset) then continues search so SEH can
// catch and disable the mod. Call once from the worker thread.
void veh_install();
void veh_remove();

// If true, invoker must not install hooks / must stand down.
bool mod_disabled_by_fault();
void disable_mod_after_fault(const char* where);

}  // namespace cp
