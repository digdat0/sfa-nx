# Foxhollow (Star Fox Adventures) for Nintendo Switch: an .nro built with devkitA64 GCC.
# Game C + Foxhollow's port layer + Aurora (staged with the deko3d seams) + Dawn Null/Tint + deko3d.
# Build with switch/build.sh (see switch/README.md); Dawn and SDL3 come from switch/build-dawn.sh and
# switch/build-sdl.sh. The renderer (switch/deko, switch/uam) is from Melee-NX/KartPadNX/SwitchWaker.
cmake_minimum_required(VERSION 3.25)
# VERSION is the release version: the NRO's metadata and the in-app updater (SFA_NX_VERSION) use it, so
# bump it for each GitHub release.
# 1.0.0: first SFA-NX release (re-cut with the shader pack outside the NRO and rumble); the updater compares
# release tags against this.
# 1.0.1: linkc pressure pad / gates, widescreen minimap clipping and wall-climb sinking fixes.
project(sfa-nx LANGUAGES C CXX ASM VERSION 1.0.6)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

get_filename_component(_repo "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(FH_ROOT "${_repo}")

# The heap allocator is dlmalloc 2.8.6 (switch/src/malloc_switch.c defines newlib's malloc entry points,
# so newlib's own malloc objects are never linked; build.sh checks that).

# Dawn, SDL3, Aurora (staged copy) and the deko3d renderer.
include("${CMAKE_CURRENT_LIST_DIR}/cmake/Graphics.cmake")

# Foxhollow's other dependencies.
find_package(ZLIB REQUIRED)
set(MUSYX_ENABLE_SDL OFF CACHE BOOL "" FORCE)
add_subdirectory("${FH_ROOT}/extern/musyx" musyx EXCLUDE_FROM_ALL)
find_package(nlohmann_json 3 CONFIG QUIET)
if(NOT TARGET nlohmann_json::nlohmann_json)
  include(FetchContent)
  FetchContent_Declare(nlohmann_json URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz)
  FetchContent_MakeAvailable(nlohmann_json)
endif()

set(FH_C_DIALECT_FLAGS -std=gnu11 -fsigned-char -fcommon)
set(FH_NO_WARN_FLAGS -w -Wno-error=incompatible-pointer-types)
set(FH_FORCE_INCLUDE "SHELL:-include ${FH_ROOT}/port/include/foxhollow_compat.h")

# ---- game: the decompiled C (port/compiling.txt), USA 1.0 code as on the desktop build
file(STRINGS "${FH_ROOT}/port/compiling.txt" FH_GAME_SOURCES)
list(FILTER FH_GAME_SOURCES EXCLUDE REGEX "^ *(#|$)")
list(TRANSFORM FH_GAME_SOURCES PREPEND "${FH_ROOT}/game/src/")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${FH_ROOT}/port/compiling.txt")
add_library(game STATIC ${FH_GAME_SOURCES})
target_include_directories(game PRIVATE "${FH_ROOT}/port/include" "${FH_ROOT}/game/include" "${FH_ROOT}/game")
target_link_libraries(game PRIVATE ZLIB::ZLIB aurora::core musyx)
target_compile_definitions(game PRIVATE BUILD_VERSION=0 VERSION_GSAE01 NDEBUG=1
  # The game's padUpdate() would replace libnx's padUpdate (whole-archive + allow-multiple-definition):
  # the controller check before aurora_main then ran the game's pad code -> "PADRead before PADInit".
  padUpdate=sfaPadUpdate)
target_compile_options(game PRIVATE ${FH_C_DIALECT_FLAGS} ${FH_NO_WARN_FLAGS} ${FH_FORCE_INCLUDE}
  -fno-strict-aliasing -fwrapv
  # The decomp reads ~100 locals before setting them (gcc -Wmaybe-uninitialized). With GCC the stack
  # garbage moved with every codegen change (the float-cast trace build drew spiky geometry everywhere).
  # Zero makes them deterministic.
  -ftrivial-auto-var-init=zero
  # 4 NOPs at every function entry, as on desktop arm64: Foxhollow code mods hook game functions there
  # (switch/src/mod_host_switch.cpp).
  -fpatchable-function-entry=4
  # One code section per file instead of per function: --gc-sections otherwise drops functions that are
  # inlined everywhere (Sfx_FindTrigger, Sfx_FindObjectChannel), and code mods look those up by name.
  # Data sections stay per object (build 1347: changing data layout broke models).
  -fno-function-sections)
# The game code is built with Clang like upstream Foxhollow (switch/cmake/clang-game.sh).
option(SFA_NX_GAME_CLANG "Compile the decompiled game code with Clang" ON)
if(SFA_NX_GAME_CLANG)
  set_target_properties(game PROPERTIES C_COMPILER_LAUNCHER "${CMAKE_CURRENT_LIST_DIR}/cmake/clang-game.sh")
endif()
# Build 1347 tried -fno-data-sections -fno-toplevel-reorder (keep globals in source order): models
# turned into spikes on hardware, so it was reverted.
# Diagnostic: log float -> integer casts that overflow (AArch64 saturates where x86/PowerPC wrap);
# the handler is switch/src/fcast_trace_switch.c. Run 2026-11-16: 12 sites, none of them visible.
option(SFA_NX_FCAST_TRACE "Log overflowing float->int casts in the game code" OFF)
if(SFA_NX_FCAST_TRACE)
  target_compile_options(game PRIVATE -fsanitize=float-cast-overflow -fsanitize-recover=float-cast-overflow)
endif()

# ---- port_shims: Foxhollow's platform layer (no mods/hot patching, no crash handler, no websocket
# client on Switch: those are stubbed in switch/src/fh_switch_stubs.cpp)
file(GLOB FH_SHIM_SOURCES "${FH_ROOT}/port/src/*.c")
list(APPEND FH_SHIM_SOURCES
  "${FH_ROOT}/port/src/foxhollow_ui.cpp"
  "${FH_ROOT}/port/src/foxhollow_controls.cpp"
  "${FH_ROOT}/port/src/foxhollow_splash.cpp")
# Splash font embedded from imgui (fetched by Aurora), as on the desktop build.
FetchContent_GetProperties(imgui)
set(FH_SPLASH_FONT "${imgui_SOURCE_DIR}/misc/fonts/Roboto-Medium.ttf")
if(NOT EXISTS "${FH_SPLASH_FONT}")
  message(FATAL_ERROR "Splash font not found at ${FH_SPLASH_FONT}")
endif()
set(FH_SPLASH_FONT_SOURCE "${CMAKE_BINARY_DIR}/generated/foxhollow_splash_font.c")
if(NOT EXISTS "${FH_SPLASH_FONT_SOURCE}")
  file(READ "${FH_SPLASH_FONT}" _font_hex HEX)
  file(SIZE "${FH_SPLASH_FONT}" _font_size)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _font_bytes "${_font_hex}")
  file(WRITE "${FH_SPLASH_FONT_SOURCE}"
    "#include <stddef.h>\nconst unsigned char gFoxhollowSplashFont[] = {${_font_bytes}};\nconst size_t gFoxhollowSplashFontSize = ${_font_size};\n")
endif()
list(APPEND FH_SHIM_SOURCES "${FH_SPLASH_FONT_SOURCE}")
add_library(port_shims STATIC ${FH_SHIM_SOURCES})
target_compile_definitions(port_shims PRIVATE FOXHOLLOW_VERSION="${PROJECT_VERSION}-switch")
target_include_directories(port_shims PRIVATE "${FH_ROOT}/port/src" "${FH_ROOT}/port/include"
  "${FH_ROOT}/game/include" "${FH_ROOT}/game")
target_compile_options(port_shims PRIVATE
  $<$<COMPILE_LANGUAGE:C>:${FH_C_DIALECT_FLAGS}> $<$<COMPILE_LANGUAGE:CXX>:-fsigned-char>
  # Keep every port function for code mods' symbol lookups (e.g. AIGetStreamSampleCount), as for the game.
  -fno-function-sections)
target_link_libraries(port_shims PRIVATE aurora::core nlohmann_json::nlohmann_json musyx)

# ---- the executable: Switch bootstrap + Foxhollow's main + the shared Switch layer
file(GLOB SWITCH_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_LIST_DIR}/src/*.c"
  "${CMAKE_CURRENT_LIST_DIR}/src/*.cpp")
# sqlite_vfs.cpp is compiled as part of the sqlite3 library instead (switch/cmake/Graphics.cmake), which
# calls its sqlite3_os_init.
list(REMOVE_ITEM SWITCH_SOURCES "${CMAKE_CURRENT_LIST_DIR}/src/sqlite_vfs.cpp") # built into sqlite3
add_executable(sfa-nx "${FH_ROOT}/src/main.c" ${SWITCH_SOURCES}
  "${CMAKE_CURRENT_LIST_DIR}/deko/host/deko_host_switch.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/deko/host/gpu_submit_diagnostics.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/deko/host/posix_stubs_switch.c")
# src/main.c's main becomes aurora_main (aurora/main.h); switch/src/main_sfa.cpp calls it. aurora::main
# (its one-line main) is not linked.
target_include_directories(sfa-nx PRIVATE "${FH_ROOT}/port/include" "${CMAKE_CURRENT_LIST_DIR}/src")
target_compile_options(sfa-nx PRIVATE $<$<COMPILE_LANGUAGE:C>:${FH_C_DIALECT_FLAGS}>)
# The game links whole-archive: its objects are only reached through function tables and the DLL system,
# so the linker would otherwise drop them. libcurl is for the in-app updater.
target_link_libraries(sfa-nx PRIVATE
  -Wl,--whole-archive game -Wl,--no-whole-archive
  port_shims musyx ZLIB::ZLIB
  aurora::core aurora::gx aurora::vi aurora::os aurora::pad aurora::dvd aurora::card
  aurora::mtx aurora::si aurora::gd aurora::ms aurora::thp
  nlohmann_json::nlohmann_json "${DEVKITPRO}/portlibs/switch/lib/libcurl.a")
target_compile_definitions(sfa-nx PRIVATE SFA_NX_VERSION="${PROJECT_VERSION}" CURL_STATICLIB)
add_dependencies(sfa-nx game)

# Threads get 8 MB stacks and exit tears down cleanly (switch/src/clang_tls_switch.c).
target_link_options(sfa-nx PRIVATE
  "LINKER:--wrap=pthread_create" "LINKER:--wrap=pthread_join" "LINKER:--wrap=pthread_detach"
  "LINKER:--wrap=exit" "LINKER:--wrap=_exit" "LINKER:--wrap=abort")
# PADRead wrapper (switch/src/input_trace_switch.c): input diagnostics, and where the - menu filters the pads.
target_link_options(sfa-nx PRIVATE "LINKER:--wrap=PADRead")
set_source_files_properties("${CMAKE_CURRENT_LIST_DIR}/src/input_trace_switch.c"
  "${CMAKE_CURRENT_LIST_DIR}/src/shader_tour_switch.c" PROPERTIES
  INCLUDE_DIRECTORIES "${FH_ROOT}/game/include;${FH_ROOT}/game"
  COMPILE_DEFINITIONS "VERSION_GSAE01;BUILD_VERSION=0"
  COMPILE_OPTIONS "-include;${FH_ROOT}/port/include/foxhollow_compat.h;-w")
# The native renderer replaces every wgpu entry point in wrap-symbols.txt (switch/deko); the Null
# device's originals stay reachable as __real_<name>.
target_link_options(sfa-nx PRIVATE
  "LINKER:--wrap=nvGpuChannelAppendEntry" "LINKER:--wrap=nvGpuChannelKickoff")
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/deko/wrap-symbols.txt" _deko_wraps)
foreach(_symbol IN LISTS _deko_wraps)
  target_link_options(sfa-nx PRIVATE "LINKER:--wrap=${_symbol}")
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/deko/wrap-symbols.txt")
# --allow-multiple-definition: the game defines a few names libraries also define (its own float trig);
# build.sh fails the build if any of them replaces a libnx or SDL function.
target_link_options(sfa-nx PRIVATE "LINKER:--gc-sections" "LINKER:--allow-multiple-definition")
# Dawn's archives and deko3d after everything else, in a group (they reference each other).
set(CMAKE_CXX_STANDARD_LIBRARIES "-Wl,--start-group ${MELEE_GFX_LINK_LIBS} -lstdc++ -lnx -lm -Wl,--end-group" CACHE STRING "" FORCE)

# ---- Foxhollow code mods built into the NRO (proof of concept; switch/src/mod_host_switch.cpp)
# SFA_NX_STATIC_MODS: ;-separated mod source folders (each with mod.json and its .cpp files at the top),
# each optionally followed by =<alias>, a short SD folder name players can use instead of the mod id
# (e.g. "/e/src/krystal-src=krystal" -> mods/krystal; matched without regard to case). No
# mod source is in this repository: point this at a checkout. Each mod's fh_mod_* exports are renamed
# smod<N>_fh_mod_* and every other symbol it defines is made local (objcopy), so mods cannot clash with the
# game, each other, or libraries (the link uses --allow-multiple-definition, which would hide a clash).
set(SFA_NX_STATIC_MODS "" CACHE STRING "Foxhollow code mod source folders to build into the NRO")
set(_smod_exports initialize update shutdown config_changed draw net_connected net_disconnected net_message
  net_player_joined net_player_left net_host_changed)
set(_smod_decls "")
set(_smod_rows "")
set(_smod_index 0)
foreach(_smod_entry IN LISTS SFA_NX_STATIC_MODS)
  # "folder=alias" or just "folder".
  set(_smod_alias "")
  set(_smod_dir "${_smod_entry}")
  if(_smod_entry MATCHES "^(.+)=([^=/]+)$")
    set(_smod_dir "${CMAKE_MATCH_1}")
    set(_smod_alias "${CMAKE_MATCH_2}")
  endif()
  file(READ "${_smod_dir}/mod.json" _smod_json)
  string(JSON _smod_id GET "${_smod_json}" id)
  file(GLOB _smod_sources "${_smod_dir}/*.cpp" "${_smod_dir}/*.c")
  set(_p "smod${_smod_index}_")
  add_library(${_p}objects OBJECT ${_smod_sources})
  target_include_directories(${_p}objects PRIVATE "${_smod_dir}/include" "${_smod_dir}"
    "${CMAKE_CURRENT_LIST_DIR}/modcompat")
  set(_smod_keep "")
  foreach(_e IN LISTS _smod_exports)
    target_compile_definitions(${_p}objects PRIVATE "fh_mod_${_e}=${_p}fh_mod_${_e}")
    list(APPEND _smod_keep "--keep-global-symbol=${_p}fh_mod_${_e}")
  endforeach()
  target_compile_options(${_p}objects PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++20> -w)
  # One relocatable object per mod (ld -r), then everything but the exports made local.
  set(_smod_object "${CMAKE_BINARY_DIR}/staticmods/${_p}mod.o")
  add_custom_command(OUTPUT "${_smod_object}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/staticmods"
    COMMAND "${CMAKE_CXX_COMPILER}" -r -nostdlib -o "${_smod_object}.r" "$<TARGET_OBJECTS:${_p}objects>"
    COMMAND "${CMAKE_OBJCOPY}" ${_smod_keep} "${_smod_object}.r" "${_smod_object}"
    DEPENDS ${_p}objects "$<TARGET_OBJECTS:${_p}objects>" COMMAND_EXPAND_LISTS VERBATIM)
  target_sources(sfa-nx PRIVATE "${_smod_object}")
  set_source_files_properties("${_smod_object}" PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
  # Table row: weak references, so exports a mod does not define are null.
  foreach(_e IN LISTS _smod_exports)
    string(APPEND _smod_decls "extern \"C\" __attribute__((weak)) void ${_p}fh_mod_${_e}();
")
  endforeach()
  string(APPEND _smod_rows "    {\"${_smod_id}\", \"${_smod_alias}\", (FhModInitializeFn)${_p}fh_mod_initialize, (FhModUpdateFn)${_p}fh_mod_update, (FhModShutdownFn)${_p}fh_mod_shutdown, (FhModConfigChangedFn)${_p}fh_mod_config_changed},
")
  message(STATUS "SFA-NX: code mod ${_smod_id} (folder alias \"${_smod_alias}\") built in from ${_smod_dir}")
  math(EXPR _smod_index "${_smod_index} + 1")
endforeach()
# The table mod_host_switch.cpp reads (always generated; an unused first row keeps the array non-empty).
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/generated/static_mods.cpp" CONTENT [=[
// Generated by switch/CMakeLists.txt (SFA_NX_STATIC_MODS): code mods built into this NRO.
#include "foxhollow_mod_api.h"
#include <stddef.h>
struct SfaStaticMod { const char* id; const char* alias; FhModInitializeFn initialize; FhModUpdateFn update; FhModShutdownFn shutdown; FhModConfigChangedFn configChanged; };
@_smod_decls@
extern "C" const SfaStaticMod gSfaStaticModsAll[] = {
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
@_smod_rows@};
extern "C" const SfaStaticMod* const gSfaStaticModsPtr = gSfaStaticModsAll + 1;
extern "C" const size_t gSfaStaticModCount = sizeof(gSfaStaticModsAll) / sizeof(gSfaStaticModsAll[0]) - 1;
]=] @ONLY)
target_sources(sfa-nx PRIVATE "${CMAKE_BINARY_DIR}/generated/static_mods.cpp")

set_target_properties(sfa-nx PROPERTIES OUTPUT_NAME SFA-NX)
# Code mods' symbol table goes into the ELF (gSfaSymbolBlob, switch/src/mod_host_switch.cpp) right after
# linking, before elf2nro turns it into the NRO: one file, always from the same build.
find_program(SFA_NX_PYTHON NAMES python3 python REQUIRED)
add_custom_command(TARGET sfa-nx POST_BUILD
  COMMAND "${SFA_NX_PYTHON}" -I "${CMAKE_CURRENT_LIST_DIR}/builder/embed-symbols.py"
          "${CMAKE_NM}" "$<TARGET_FILE:sfa-nx>"
  VERBATIM)
# Name and author shown in the homebrew menu's NRO details (the file and folder stay SFA-NX).
nx_generate_nacp(SFA-NX.nacp NAME "Starfox Adventures" AUTHOR "digdat0" VERSION "${PROJECT_VERSION}")
# No RomFS: the shader and pipeline seeds (switch/seed) ship as the separate shader database
# sfa-shaderdb.bin (switch/builder/make-shaderdb.py, run by build.sh), so shaders can be updated without a
# new NRO (switch/src/shaderdb_switch.cpp).
# switch/icon.jpg (256x256 JPEG) is not in git (fan art of the game's cover, see .gitignore); without it the
# NRO gets the default homebrew icon.
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/icon.jpg")
  nx_create_nro(sfa-nx NACP SFA-NX.nacp ICON "${CMAKE_CURRENT_LIST_DIR}/icon.jpg")
else()
  nx_create_nro(sfa-nx NACP SFA-NX.nacp)
endif()
