cmake_minimum_required(VERSION 3.24)
project(Lust LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static CRT: the exe runs on a clean Windows 11 without installing the VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(
  imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG        v1.91.9b
  GIT_SHALLOW    TRUE
)
FetchContent_GetProperties(imgui)
if(NOT imgui_POPULATED)
  FetchContent_Populate(imgui)
endif()

add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui PUBLIC d3d11 dxgi d3dcompiler dwmapi)
target_compile_definitions(imgui PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)

# Source tree is split by concern (core/memory/game/offsets/features/math/ui). Every file still
# includes its neighbors by bare filename ("Game.hpp", not "../game/Game.hpp"), so every one of
# these folders is on the include path for both targets below.
set(LUST_INCLUDE_DIRS
  src
  src/core
  src/memory
  src/game
  src/offsets
  src/features
  src/math
  src/ui
)

add_executable(Lust WIN32
  src/core/main.cpp
  src/memory/Memory.cpp
  src/game/Game.cpp
  src/features/Features.cpp
  src/offsets/Offsets.cpp
  src/ui/Ui.cpp
)
target_include_directories(Lust PRIVATE ${LUST_INCLUDE_DIRS})
target_link_libraries(Lust PRIVATE imgui user32 gdi32)
target_compile_definitions(Lust PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
if(MSVC)
  target_compile_options(Lust PRIVATE /W4 /permissive- /utf-8 /MP)
  target_link_options(Lust PRIVATE /INCREMENTAL:NO)
else()
  target_compile_options(Lust PRIVATE -Wall -Wextra)
  target_link_options(Lust PRIVATE -static -static-libgcc -static-libstdc++)
endif()

# Platform-independent logic tests (offset parser, math, aim). Native build only.
if(NOT WIN32)
  enable_testing()
  add_executable(logic_tests tests/logic_tests.cpp src/offsets/Offsets.cpp)
  target_include_directories(logic_tests PRIVATE src src/math src/offsets)
  target_compile_definitions(logic_tests PRIVATE AZ_DUMP_PATH="${CMAKE_SOURCE_DIR}/tests/dump_reference.txt")
  add_test(NAME logic_tests COMMAND logic_tests)
endif()
