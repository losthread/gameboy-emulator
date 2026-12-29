/**
 * @author: Parth Naik
 * gameboy CPU module
 */

#ifndef CPU_HPP
#define CPU_HPP

#include <cstdint>

#include "memory.hpp"
#include "interrupt.hpp"

struct CPU
{
  // 8 bit registers
  uint8_t a;
  uint8_t f;
  uint8_t b;
  uint8_t c;
  uint8_t d;
  uint8_t e;
  uint8_t h;
  uint8_t l;

  // 16 bit registers
  uint16_t sp;
  uint16_t pc;

  // CPU state
  bool ime;
  bool halted;
  bool stopped;
  bool double_speed; // CGB double speed mode (KEY1)
  bool halt_bug;
  uint8_t ime_delay;

  // clock cycles
  uint32_t cycles; // base cycles for variable speed opcodes
  uint32_t extra_cycles; // added onto base when conditions are met

  Memory *memory;
  Interrupt *interrupt;
};

// init CPU
void Initialize_CPU(CPU *cpu, Memory *memory, Interrupt *interrupt);

// one CPU cycle
void Step_CPU(CPU *cpu);

// interrupt handler
void Handle_interrupt(CPU *cpu);

#endif