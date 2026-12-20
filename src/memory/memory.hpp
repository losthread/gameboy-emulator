/**
 * @author: Parth Naik
 * RAM module for the emulator
 */

#ifndef MEMORY_HPP
#define MEMORY_HPP

#include "rom.hpp"
#include "interrupt.hpp"
#include "joypad.hpp"
#include "serial.hpp"
#include "ppu.hpp"
#include "timer.hpp"
#include <cstdint>

struct Memory
{
  uint8_t data[0x10000];

  ROM *rom;
  PPU *ppu;
  Interrupt *interrupt;
  Joypad *joypad;
  Serial *serial;
  Timer *timer;
};

// init memory module
void initMemory(Memory *memory);

// read from memory
uint8_t readMemory(Memory *memory, uint16_t address);

// write to memory
void writeMemory(Memory *memory, uint16_t address, uint8_t value);

#endif