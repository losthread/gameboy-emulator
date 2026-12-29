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
#include "apu.hpp"
#include "timer.hpp"
#include <cstdint>

struct Memory
{
  uint8_t data[0x10000];
  uint8_t key1; // CGB KEY1 speed switch register (0xFF4D)

  ROM *rom;
  PPU *ppu;
  APU *apu;
  Interrupt *interrupt;
  Joypad *joypad;
  Serial *serial;
  Timer *timer;
};

// init memory module
void Initialize_memory(Memory *memory);

// read from memory
uint8_t Read_memory(Memory *memory, uint16_t address);

// write to memory
void Write_memory(Memory *memory, uint16_t address, uint8_t value);

// advance timer, PPU and serial for elapsed T-cycles
void Tick_memory(Memory *memory, uint32_t cycles, bool double_speed = false);

#endif