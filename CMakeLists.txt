cmake_minimum_required(VERSION 3.20)

project(
  gameboy-emulator
  VERSION 0.1.0
  LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(
  gameboy
  src/main.cpp
  src/apu/apu.cpp
  src/cpu/cpu.cpp
  src/interrupt/interrupt.cpp
  src/joypad/joypad.cpp
  src/memory/memory.cpp
  src/ppu/ppu.cpp
  src/rom/rom.cpp
  src/serial/serial.cpp
  src/timer/timer.cpp
)

target_include_directories(gameboy PRIVATE
  src
  src/apu
  src/cpu
  src/interrupt
  src/joypad
  src/memory
  src/ppu
  src/rom
  src/serial
  src/timer
)

# SDL3 config target and fetch it if not installed
find_package(SDL3 CONFIG QUIET)
if(NOT TARGET SDL3::SDL3)
  include(FetchContent)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.2.20
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(SDL3)
endif()
target_link_libraries(gameboy PRIVATE SDL3::SDL3-static)