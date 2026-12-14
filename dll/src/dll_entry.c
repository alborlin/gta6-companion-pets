/* Ultra-thin entry: C only. No C++ statics, no CRT work beyond DllMain itself.
 *
 * Larp-Ayran (apps/larp/src/main.rs): under --execute, host_name::apply renames
 * the main module to LARP_HOST_NAME (victory.exe), then mods::load_all runs on
 * the MAIN thread BEFORE run::run. LoadLibraryW of mods\*.dll therefore happens
 * while the loader lock is held and NO title image exists yet.
 *
 * Anything beyond CreateThread here can deadlock or kill the process before
 * play.log even finishes the "Mod … loaded" line. */
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif
DWORD WINAPI cp_bootstrap(void* module);
#ifdef __cplusplus
}
#endif

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        HANDLE h = CreateThread(NULL, 0, cp_bootstrap, module, 0, NULL);
        if (h) CloseHandle(h);
    }
    /* DETACH: worker owns cleanup; do nothing under loader lock. */
    return TRUE;
}
