cmake_minimum_required(VERSION 3.16)
project(R6S_External CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ─── Client (usermode) ──────────────────────────────────────────

set(CLIENT_SOURCES
    client/main.cpp
    client/driver_interface.cpp
    client/game.cpp
    client/aimbot.cpp
    client/esp.cpp
    client/overlay.cpp
    client/renderer.cpp
    client/menu.cpp
    client/config.cpp
)

# ImGui sources (download from https://github.com/ocornut/imgui)
set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/client/imgui)
set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_impl_win32.cpp
    ${IMGUI_DIR}/imgui_impl_dx11.cpp
)

add_executable(r6s_client WIN32 ${CLIENT_SOURCES} ${IMGUI_SOURCES})

target_include_directories(r6s_client PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/shared
    ${IMGUI_DIR}
)

target_link_libraries(r6s_client PRIVATE
    d3d11
    dxgi
    d3dcompiler
    dwmapi
    ntdll
)

target_compile_definitions(r6s_client PRIVATE
    _CRT_SECURE_NO_WARNINGS
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

# ─── Mapper ──────────────────────────────────────────────────────

set(MAPPER_SOURCES
    mapper/main.cpp
    mapper/kdmapper.cpp
    mapper/intel_driver.cpp
    mapper/portable_executable.cpp
)

add_executable(r6s_mapper ${MAPPER_SOURCES})

target_include_directories(r6s_mapper PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/shared
)

target_link_libraries(r6s_mapper PRIVATE
    ntdll
    advapi32
)

target_compile_definitions(r6s_mapper PRIVATE
    _CRT_SECURE_NO_WARNINGS
    WIN32_LEAN_AND_MEAN
)

# ─── Driver (requires WDK — build separately) ───────────────────
# The kernel driver must be built with the Windows Driver Kit (WDK).
# Use Visual Studio with WDK integration or the WDK command-line tools.
#
# Driver source files:
#   driver/entry.cpp
#   driver/memory.cpp
#
# Driver build settings:
#   - Kernel mode driver (KMDF or WDM)
#   - Target: x64
#   - C++ exceptions: disabled
#   - No CRT
#   - Entry point: DriverEntry
