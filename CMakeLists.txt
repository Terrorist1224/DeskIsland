cmake_minimum_required(VERSION 3.22)
project(DeskIsland VERSION 1.0.1 LANGUAGES CXX RC)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS assets/icon.ps1 assets/DeskIsland.png)
execute_process(COMMAND powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass
    -File "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon.ps1" -OutputPath "${CMAKE_CURRENT_BINARY_DIR}/DeskIsland.ico"
    COMMAND_ERROR_IS_FATAL ANY)
configure_file(src/app/version.rc.in version.rc @ONLY)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/version.iss" CONTENT "#define AppVersion \"${PROJECT_VERSION}\"\n")
set(CMAKE_CXX_STANDARD 20)
# The installed executable must run without a separately installed MSVC runtime.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/utf-8;/W4;/permissive-;/EHsc;/MP>")
add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
include_directories(src)
add_library(core STATIC src/core/store.cpp src/features/countdown/service.cpp
 src/features/todo/service.cpp src/features/search/service.cpp src/features/audio/service.cpp)
target_link_libraries(core PUBLIC windowsapp ole32 shell32 shlwapi propsys uuid)
add_executable(DeskIsland WIN32 "${CMAKE_CURRENT_BINARY_DIR}/version.rc" src/app/DeskIsland.manifest src/app/main.cpp src/app/controller.cpp src/platform/desktop.cpp src/platform/glass.cpp
 src/ui/renderer/canvas.cpp src/ui/components/input.cpp src/ui/windows/window.cpp src/ui/windows/control.cpp
 src/features/search/view.cpp src/features/audio/view.cpp src/features/todo/view.cpp src/features/countdown/view.cpp)
target_link_libraries(DeskIsland PRIVATE core dwmapi d2d1 dwrite comctl32 comdlg32 shcore wtsapi32 windowscodecs CoreMessaging)
target_precompile_headers(DeskIsland PRIVATE src/app/controller.h)
enable_testing()
add_executable(checks tests/checks.cpp)
target_link_libraries(checks PRIVATE core)
foreach(s store layout todo clock search audio)
 add_test(NAME ${s} COMMAND checks ${s})
endforeach()
add_executable(measure tests/measure.cpp)
target_link_libraries(measure PRIVATE psapi)
add_dependencies(measure DeskIsland)
add_test(NAME glass COMMAND measure --snapshot)
set_tests_properties(glass PROPERTIES TIMEOUT 25)
target_include_directories(DeskIsland SYSTEM PRIVATE third_party)
