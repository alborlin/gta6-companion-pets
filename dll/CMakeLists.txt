cmake_minimum_required(VERSION 3.20)
project(companion_pets VERSION 1.0.4 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(minhook STATIC
  third_party/minhook/src/buffer.c
  third_party/minhook/src/hook.c
  third_party/minhook/src/trampoline.c
  third_party/minhook/src/hde/hde64.c
)
target_include_directories(minhook PUBLIC third_party/minhook/include third_party/minhook/src)

add_library(companion_pets SHARED
  src/dll_entry.c
  src/dllmain.cpp
  src/log.cpp
  src/config.cpp
  src/veh.cpp
  src/invoker.cpp
  src/patterns.cpp
  src/spawn.cpp
  src/natives.cpp
  src/breeds.cpp
  src/i18n.cpp
  src/persist.cpp
  src/looks.cpp
  src/pet.cpp
  src/menu.cpp
  src/overlay.cpp
  src/hud_model.cpp
  src/hud_fonts.cpp
  src/hud_paint.cpp
  src/hud_vis.cpp
  src/input.cpp
  src/watchdog.cpp
  src/watch.cpp
  src/whistle.cpp
  src/version.rc
)
target_include_directories(companion_pets PRIVATE include third_party/minhook/include)
target_link_libraries(companion_pets PRIVATE minhook
  psapi
  user32
  gdi32
  gdiplus
  shlwapi
  msimg32
  dbghelp
  winmm
)
set_target_properties(companion_pets PROPERTIES
  OUTPUT_NAME "companion-pets"
  PREFIX ""
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
target_compile_definitions(companion_pets PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
if(MSVC)
  # /EHa: SEH with C++ objects. /utf-8: source + execution charset UTF-8 (Turkish i18n).
  target_compile_options(companion_pets PRIVATE /W3 /EHa /utf-8 /permissive-)
endif()

# The HUD's fonts sit in a folder next to the DLL (mods/companion-pets/fonts).
add_custom_command(TARGET companion_pets POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/fonts $<TARGET_FILE_DIR:companion_pets>/companion-pets/fonts)

# Test tool for the HUD: checks the timing logic and renders every state to PNG without the game.
#   wine hud-tool.exe --selftest        wine hud-tool.exe --render <folder>
add_executable(hud_tool
  ../tools/hud_tool/main.cpp
  src/hud_model.cpp
  src/hud_fonts.cpp
  src/hud_paint.cpp
  src/i18n.cpp
)
target_include_directories(hud_tool PRIVATE include)
target_link_libraries(hud_tool PRIVATE user32 gdi32 gdiplus)
set_target_properties(hud_tool PROPERTIES
  OUTPUT_NAME "hud-tool"
  MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)
target_compile_definitions(hud_tool PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX CP_HUD_TOOL)
if(MSVC)
  target_compile_options(hud_tool PRIVATE /W3 /EHa /utf-8 /permissive-)
endif()
