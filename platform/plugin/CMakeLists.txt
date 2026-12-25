# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis
#
# Tessera as a plugin (phase 0 spike): CLAP, VST3 and a standalone app from one CLAP implementation, through
# clap-wrapper (MIT). The CLAP SDK (MIT), clap-wrapper and the VST3 SDK (MIT since 3.8) are downloaded at configure
# time. The core is Tessera's core API (platform/core/tess_core.h) as the web simulator builds it (web/sim/sim.c, for
# its demos, over platform/core/core_unit.c).
#
#   cmake -S platform/plugin -B build/plugin -DCMAKE_BUILD_TYPE=Release
#   cmake --build build/plugin --config Release
#
# Windows: the firmware sources need clang, so configure with  -T ClangCL  (Visual Studio's LLVM toolset).
cmake_minimum_required(VERSION 3.21)
# macOS 10.15 at least: projfile.cpp's std::filesystem and fstream on a path need it (Catalina, 2019)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "the oldest macOS the plugin runs on")
# the plugin's version: what the DAW shows (CLAP, VST3, AU) and the bundles carry. A beta passes its own, e.g.
# -DTESS_VERSION=0.1-beta1 (plugin-release.yml, from the branch plugin/0.1-beta1); bundles take its numeric part
set(TESS_VERSION "0.0.1" CACHE STRING "the plugin's version, e.g. 0.1-beta1")
string(REGEX MATCH "^[0-9]+(\\.[0-9]+)*" TESS_VERSION_NUM "${TESS_VERSION}")
if (NOT TESS_VERSION_NUM)
    message(FATAL_ERROR "TESS_VERSION ${TESS_VERSION}: start it with a number, e.g. 0.1-beta1")
endif()
project(tessera-plugin VERSION ${TESS_VERSION_NUM} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # static, as clap-wrapper builds its parts
set(TESS_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
option(TESS_PLUGIN_TESTS "Build the render test (a minimal CLAP host; not on Windows)" ON)
# several instances: the plugin carries this many private copies of the core (core_copies.h), one per instance
set(TESS_PLUGIN_COPIES 8 CACHE STRING "Tesseras at once in one DAW project (1..16): each a copy of the core")

if (NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "Tessera's firmware sources build with clang (on Windows: -T ClangCL)")
endif()

# the generated headers (build/gen): fonts, tables, the simulator's demos
# TESS_GEN OFF: build/gen is already there (on Windows, Pillow has no Raqm for the UI font: run gen.py in WSL, or
# take build/gen from the Linux CI job, as plugin.yml does)
option(TESS_GEN "Run platform/plugin/gen.py at configure time" ON)
if (TESS_GEN)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    execute_process(COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/gen.py RESULT_VARIABLE TESS_GEN_RC)
    if (NOT TESS_GEN_RC EQUAL 0)
        message(FATAL_ERROR "platform/plugin/gen.py failed (needs Python 3 with Pillow (with Raqm) and fontTools)")
    endif()
elseif (NOT EXISTS ${TESS_ROOT}/build/gen/sim_demos.h OR NOT EXISTS ${TESS_ROOT}/build/gen/core_syms.h OR
        NOT EXISTS ${TESS_ROOT}/build/gen/plugin_demos.h)
    message(FATAL_ERROR "TESS_GEN is OFF but build/gen has no generated headers: run platform/plugin/gen.py first")
endif()

include(FetchContent)
FetchContent_Declare(clap GIT_REPOSITORY https://github.com/free-audio/clap GIT_TAG 1.2.10 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(clap)
set(CLAP_WRAPPER_DOWNLOAD_DEPENDENCIES ON CACHE BOOL "" FORCE)
# v0.18.0: its Windows standalone snaps the window to the plugin's sizes while it is dragged (WM_SIZING through
# adjust_size), as our patch did for v0.17.0 (now gone). clap_wrapper_standalone.patch, for the standalone app:
# MIDI out sent at the moment its frame is heard (it went out a block at a time when a 1 ms poll woke; 15.6 ms on
# Windows), the ports past the mix on the interface's next outputs (CLOCK first, then the tracks), and the plugin asked
# before the window closes or the app quits (quit_ext.h: unsaved work, SAVE / DON'T SAVE / CANCEL)
FetchContent_Declare(clap-wrapper GIT_REPOSITORY https://github.com/free-audio/clap-wrapper GIT_TAG v0.18.0
                     GIT_SHALLOW TRUE
                     PATCH_COMMAND ${CMAKE_COMMAND} -DPATCH=${CMAKE_CURRENT_SOURCE_DIR}/clap_wrapper_standalone.patch
                                   -P ${CMAKE_CURRENT_SOURCE_DIR}/apply_patch.cmake)
FetchContent_MakeAvailable(clap-wrapper)

# ---- the core: the firmware, as web/sim/build.sh builds it for the browser, with the plugin's options (core_defs.txt,
# which gen.py reads too). tessera-core: one copy under its own names (the panel and sync tests); tessera-copies: the
# plugin's TESS_PLUGIN_COPIES private copies (core_copy.c, each with the prefix tc<k>_), one per instance
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/core_defs.txt TESS_CORE_DEFS)
function(tess_core_options tgt)
    target_include_directories(${tgt} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${TESS_ROOT}/platform/core
        PRIVATE ${TESS_ROOT}/build/gen ${TESS_ROOT}/firmware/src)
    if (WIN32)
        target_include_directories(${tgt} BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/compat)
    endif()
    target_compile_definitions(${tgt} PRIVATE ${TESS_CORE_DEFS})
    set_target_properties(${tgt} PROPERTIES POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)
    if (MSVC)
        target_compile_options(${tgt} PRIVATE -w /fp:precise -clang:-ffp-contract=off)
    else()
        target_compile_options(${tgt} PRIVATE -w -ffp-contract=off)
    endif()
endfunction()
# MACRO's Plaits voice (MELODEE_PLAITS in core_defs.txt; firmware/third_party/mi, MIT): C++, built once and shared by
# every copy of the core (it keeps no state of its own: each voice lives in its track's memory, eng_macro.c)
set(TESS_MI ${TESS_ROOT}/firmware/third_party/mi)
file(GLOB TESS_MI_SRCS ${TESS_MI}/plaits/dsp/*.cc ${TESS_MI}/plaits/dsp/*/*.cc ${TESS_MI}/plaits/resources.cc
     ${TESS_MI}/stmlib/dsp/*.cc ${TESS_MI}/stmlib/utils/*.cc)
add_library(tessera-plaits STATIC ${TESS_MI_SRCS} ${TESS_ROOT}/firmware/src/macro_glue.cc)
target_include_directories(tessera-plaits PRIVATE ${TESS_MI} ${TESS_ROOT}/firmware/src)
target_compile_definitions(tessera-plaits PRIVATE TEST PLAITS_LEAN PLAITS_SAMPLE_RATE=44100.0f
    PLAITS_SAMPLE_RATE_EXACT PLAITS_BLOCK_SIZE=16 _USE_MATH_DEFINES)
set_target_properties(tessera-plaits PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)
if (MSVC)
    target_compile_options(tessera-plaits PRIVATE -w /FIstdio.h)
else()
    target_compile_options(tessera-plaits PRIVATE -w -fno-exceptions -fno-rtti -include stdio.h)
endif()

add_library(tessera-core STATIC ${TESS_ROOT}/web/sim/sim.c)
tess_core_options(tessera-core)
target_link_libraries(tessera-core PUBLIC tessera-plaits)

if (TESS_PLUGIN_COPIES LESS 1 OR TESS_PLUGIN_COPIES GREATER 16)
    message(FATAL_ERROR "TESS_PLUGIN_COPIES: 1 to 16")
endif()
set(TESS_COPY_OBJECTS "")
math(EXPR TESS_COPY_LAST "${TESS_PLUGIN_COPIES} - 1")
foreach (k RANGE ${TESS_COPY_LAST})
    add_library(tessera-core-copy${k} OBJECT core_copy.c)
    tess_core_options(tessera-core-copy${k})
    target_compile_definitions(tessera-core-copy${k} PRIVATE TESS_PFX=tc${k}_)
    list(APPEND TESS_COPY_OBJECTS $<TARGET_OBJECTS:tessera-core-copy${k}>)
endforeach()
add_library(tessera-copies STATIC core_copies.c ${TESS_COPY_OBJECTS})
target_include_directories(tessera-copies PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${TESS_ROOT}/platform/core)
target_compile_definitions(tessera-copies PRIVATE TESS_PLUGIN_COPIES=${TESS_PLUGIN_COPIES})
set_target_properties(tessera-copies PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(tessera-copies PUBLIC tessera-plaits)

# ---- the CLAP implementation, then every format from it
# the window: the panel drawn in software, in a native child window (Win32, X11, Cocoa)
add_library(tessera-panel STATIC panel.cpp)   # (the core's types only: it calls no core)
target_include_directories(tessera-panel PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${TESS_ROOT}/platform/core
    PRIVATE ${TESS_ROOT}/firmware/src)

if (WIN32)
    set(TESS_GUI gui_win32.cpp)
    set(TESS_FM1 fm1_midi_win.cpp)
elseif (APPLE)
    enable_language(OBJCXX)
    set(TESS_GUI gui_mac.mm)
    set_source_files_properties(gui_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    set(TESS_FM1 fm1_midi_mac.cpp)
else()
    set(TESS_GUI gui_x11.cpp)
    set(TESS_FM1 fm1_midi_linux.cpp)
endif()
# an FM-1 on USB plays the plugin (fm1_link.h): the link, and the FM-1's ports on this platform
add_library(tessera-fm1 STATIC fm1_link.cpp ${TESS_FM1})
target_include_directories(tessera-fm1 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${TESS_ROOT}/platform/core)
set_target_properties(tessera-fm1 PROPERTIES POSITION_INDEPENDENT_CODE ON)
find_package(Threads REQUIRED)
target_link_libraries(tessera-fm1 PUBLIC Threads::Threads)
if (WIN32)
    target_link_libraries(tessera-fm1 PUBLIC winmm)
elseif (APPLE)
    target_link_libraries(tessera-fm1 PUBLIC "-framework CoreMIDI" "-framework CoreFoundation")
endif()
add_library(tessera-impl STATIC tessera_clap.cpp projfile.cpp presets.cpp midifile.cpp midirender.cpp samples.cpp ${TESS_GUI})
target_link_libraries(tessera-impl PUBLIC clap tessera-copies tessera-panel tessera-fm1)
target_compile_definitions(tessera-impl PRIVATE TESS_VERSION_STR="${TESS_VERSION}")
target_include_directories(tessera-impl PRIVATE ${TESS_ROOT}/build/gen)   # (plugin_demos.h: presets.cpp)
if (WIN32)
    target_link_libraries(tessera-impl PUBLIC comdlg32 shell32 ole32 uuid)
elseif (APPLE)
    target_link_libraries(tessera-impl PUBLIC "-framework Cocoa" "-framework QuartzCore")
elseif (UNIX AND NOT APPLE)
    find_package(Threads REQUIRED)
    target_link_libraries(tessera-impl PUBLIC Threads::Threads)
endif()
if (UNIX AND NOT APPLE)
    find_package(X11 REQUIRED)
    target_link_libraries(tessera-impl PUBLIC X11::X11)
endif()

if (WIN32)
    set(TESS_FORMATS CLAP VST3)
    set(TESS_STANDALONE standalone "Cosmati" "io.github.rastapopolix.tessera")
elseif (APPLE)
    set(TESS_FORMATS CLAP VST3 AUV2)
    set(TESS_STANDALONE standalone "Cosmati" "io.github.rastapopolix.tessera")
else()
    set(TESS_FORMATS CLAP VST3)   # (a Linux standalone needs ALSA / JACK headers: not in the spike)
    set(TESS_STANDALONE "")
endif()

make_clapfirst_plugins(
    TARGET_NAME tessera
    IMPL_TARGET tessera-impl
    OUTPUT_NAME "Cosmati"         # the plugin's name (Tessera is the firmware; Audio Damage has a plugin called Tessera)
    ENTRY_SOURCE tessera_entry.cpp
    BUNDLE_IDENTIFIER "io.github.rastapopolix.tessera"   # (the ids, codes and ~/.config/tessera stay: saved songs load)
    BUNDLE_VERSION ${PROJECT_VERSION}
    COPY_AFTER_BUILD FALSE
    PLUGIN_FORMATS ${TESS_FORMATS}
    ASSET_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/out
    AUV2_MANUFACTURER_NAME "Rastapopolix"
    AUV2_MANUFACTURER_CODE "Tess"
    AUV2_SUBTYPE_CODE "Tsra"
    AUV2_INSTRUMENT_TYPE "aumu"
    STANDALONE_CONFIGURATIONS ${TESS_STANDALONE}
    STANDALONE_WINDOWS_ICON ${CMAKE_CURRENT_SOURCE_DIR}/icons/cosmati.ico    # Cosmati's own logo (icons/make_icons.py)
    STANDALONE_MACOS_ICON ${CMAKE_CURRENT_SOURCE_DIR}/icons/cosmati.icns
)

# ---- the render test: loads the built .clap as a host would
if (TESS_PLUGIN_TESTS AND NOT WIN32)
    add_executable(tessera-render-test render_test.cpp midifile.cpp)
    target_link_libraries(tessera-render-test PRIVATE clap ${CMAKE_DL_LIBS})
    if (APPLE)   # (the window's part: Objective-C++, Cocoa)
        set_source_files_properties(render_test.cpp PROPERTIES LANGUAGE OBJCXX COMPILE_OPTIONS "-fobjc-arc")
        target_link_libraries(tessera-render-test PRIVATE "-framework Cocoa")
    else()
        target_link_libraries(tessera-render-test PRIVATE X11::X11)
    endif()
    add_dependencies(tessera-render-test tessera_clap)
    add_executable(tessera-session-test session_test.cpp)   # (a DAW's session saved and opened again)
    target_link_libraries(tessera-session-test PRIVATE clap ${CMAKE_DL_LIBS})
    add_dependencies(tessera-session-test tessera_clap)
    add_executable(tessera-clock-test clock_test.cpp)   # (CLOCK OUT: the CLOCK port's pulses and MIDI clock)
    target_link_libraries(tessera-clock-test PRIVATE clap ${CMAKE_DL_LIBS})
    add_dependencies(tessera-clock-test tessera_clap)
    add_executable(tessera-presets-test presets_test.cpp)   # (the DAW's preset browser: discovery and loading)
    target_link_libraries(tessera-presets-test PRIVATE clap ${CMAKE_DL_LIBS})
    add_dependencies(tessera-presets-test tessera_clap)
    if (NOT APPLE)   # (the presets through the VST3 wrapper: a VST3 host over Cosmati.vst3; only the SDK's headers)
        add_executable(tessera-vst3-presets-test vst3_presets_test.cpp)
        target_include_directories(tessera-vst3-presets-test PRIVATE $<TARGET_PROPERTY:base-sdk-vst3,INTERFACE_INCLUDE_DIRECTORIES>)
        target_link_libraries(tessera-vst3-presets-test PRIVATE ${CMAKE_DL_LIBS} Threads::Threads)
        add_dependencies(tessera-vst3-presets-test tessera_vst3)
    else()   # (the presets through the AU wrapper: an AU host over the installed Cosmati.component)
        add_executable(tessera-au-presets-test au_presets_test.cpp)
        target_link_libraries(tessera-au-presets-test PRIVATE "-framework AudioToolbox" "-framework CoreFoundation")
    endif()
endif()

# ---- the window's test: the core and the panel, no host (every platform)
if (TESS_PLUGIN_TESTS)
    add_executable(tessera-panel-test panel_test.cpp)
    target_link_libraries(tessera-panel-test PRIVATE tessera-panel tessera-core)
    find_package(Threads REQUIRED)
    add_executable(tessera-copies-test copies_test.cpp midifile.cpp midirender.cpp)   # (+ MIDI's N bars offline)
    target_link_libraries(tessera-copies-test PRIVATE tessera-copies Threads::Threads)
    target_include_directories(tessera-copies-test PRIVATE ${TESS_ROOT}/build/gen)   # (sim_demos.h: STILL TIDE)
    add_executable(tessera-resample-test resample_test.cpp)   # (the resampler alone: resample.h)
    add_executable(tessera-pulse-test pulse_test.cpp)   # (CLOCK's pulses alone: pulse.h)
    add_executable(tessera-midifile-test midifile_test.cpp midifile.cpp)   # (the MIDI clip: midifile.h)
    add_executable(tessera-listen-test listen_test.cpp)   # (LISTEN alone: listen.h)
    add_executable(tessera-samples-test samples_test.cpp samples.cpp)   # (user samples alone: samples.h)
    add_executable(tessera-projfile-test projfile_test.cpp projfile.cpp)
    target_link_libraries(tessera-projfile-test PRIVATE tessera-core)
    add_executable(tessera-sync-test sync_test.cpp)
    target_link_libraries(tessera-sync-test PRIVATE tessera-core)
    add_executable(tessera-zones-test zones_test.cpp)
    target_link_libraries(tessera-zones-test PRIVATE tessera-core)
    target_include_directories(tessera-zones-test PRIVATE ${TESS_ROOT}/build/gen)
    add_executable(tessera-fm1-test fm1_link_test.cpp)   # (an FM-1 on USB: the decoder, the names, the link)
    target_link_libraries(tessera-fm1-test PRIVATE tessera-fm1)
endif()

# ---- what an instance costs: 1, 4 and 8 instances over the built .clap (measures only)
if (TESS_PLUGIN_TESTS AND NOT WIN32)
    add_executable(tessera-cpu-bench cpu_bench.cpp)
    target_link_libraries(tessera-cpu-bench PRIVATE clap Threads::Threads ${CMAKE_DL_LIBS})
    add_dependencies(tessera-cpu-bench tessera_clap)
endif()
