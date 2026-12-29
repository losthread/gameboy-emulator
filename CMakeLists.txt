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

# SDL3 config target
find_package(SDL3 REQUIRED CONFIG)
target_link_libraries(gameboy PRIVATE SDL3::SDL3)