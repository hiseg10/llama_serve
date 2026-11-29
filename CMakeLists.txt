cmake_minimum_required(VERSION 3.20)
project(llama_serve VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(LLAMA_SERVE_BUILD_TESTS "Build tests" ON)

add_library(llama_serve_core STATIC
  src/app/app.cpp
  src/app/config.cpp
  src/hardware/hardware.cpp
  src/catalog/catalog.cpp
  src/catalog/recommender.cpp
  src/hf/http_client.cpp
  src/hf/api.cpp
  src/hf/downloader.cpp
  src/server/process.cpp
  src/server/supervisor.cpp
  src/server/command_line.cpp
  src/server/health.cpp
  src/tray/tray.cpp
  src/tray/window.cpp
  src/tray/dialogs/main_panel.cpp
  src/tray/dialogs/models_dialog.cpp
  src/tray/dialogs/download_dialog.cpp
  src/tray/dialogs/hardware_dialog.cpp
  src/tray/dialogs/format.cpp
  src/tray/dialogs/dialog_util.cpp
  src/util/log.cpp
  src/util/fs.cpp
  src/util/str.cpp
  src/util/win32.cpp
)

target_include_directories(llama_serve_core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party
)

target_compile_definitions(llama_serve_core PUBLIC
  UNICODE
  _UNICODE
  NOMINMAX
  WIN32_LEAN_AND_MEAN
  LLAMA_SERVE_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(llama_serve_core PUBLIC
  winhttp
  user32
  gdi32
  shell32
  shlwapi
  advapi32
  ole32
  uuid
  dxgi
  comctl32
)

if(MSVC)
  target_compile_options(llama_serve_core PUBLIC /W4 /permissive- /utf-8 /EHsc)
endif()

add_executable(llama_serve src/main.cpp)
target_link_libraries(llama_serve PRIVATE llama_serve_core)

if(LLAMA_SERVE_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
