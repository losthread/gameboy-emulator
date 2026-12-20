/**
 * @author: Parth Naik
 * Gameboy CPU module
 * 
 * CPU specifications
 * 8 bit sharp LR35902 processor
 * 8 bit registers: A, F, B, C, D, E, H, L
 * 16 bit registers: AF, BC, DE, HL, SP, PC
 * 8 bit data bus
 * 16 bit address bus
 */

#include "cpu.hpp"

#define DEFINE_REGISTER_PAIR(NAME, HI, LOW, LOW_MASK) \
  static uint16_t Get##NAME(CPU* cpu) \
  { \
    return (static_cast<uint16_t>(cpu->HI) << 8) | static_cast<uint16_t>(cpu->LOW & (LOW_MASK)); \
  } \
  static void Set##NAME(CPU* cpu, uint16_t value) \
  { \
    cpu->HI = value >> 8; \
    cpu->LOW = value & (LOW_MASK); \
  }

DEFINE_REGISTER_PAIR(AF, a, f, 0xF0)
DEFINE_REGISTER_PAIR(BC, b, c, 0xFF)
DEFINE_REGISTER_PAIR(DE, d, e, 0xFF)
DEFINE_REGISTER_PAIR(HL, h, l, 0xFF)


// init CPU
void Initialize_CPU(CPU *cpu, Memory *memory, Interrupt *interrupt)
{
  cpu->a = 0x01;
  cpu->f = 0xB0;

  cpu->b = 0x00;
  cpu->c = 0x13;

  cpu->d = 0x00;
  cpu->e = 0xD8;

  cpu->h = 0x01;
  cpu->l = 0x4D;

  cpu->sp = 0xFFFE;
  cpu->pc = 0x0100;

  cpu->ime = false;
  cpu->halted = false;
  cpu->stopped = false;
  cpu->halt_bug = false;
  cpu->ime_delay = 0;

  cpu->cycles = 0;

  cpu->memory = memory;
  cpu->interrupt = interrupt;
}


// fetch a data byte from cpu
static uint8_t fetch_byte(CPU *cpu)
{
  uint8_t value = Read_memory(cpu->memory, cpu->pc);
  cpu->pc++;

  return value;
}

// fetch a data word from cpu
static uint16_t fetch_word(CPU *cpu)
{
  uint16_t low = static_cast<uint16_t>(fetch_byte(cpu));
  uint16_t high = static_cast<uint16_t>(fetch_byte(cpu));

  return (high << 8) | low;
}


// interrupt handler
void Handle_interrupt(CPU *cpu)
{
  if (!Has_pending_interrupt(cpu->interrupt))
    return;

  if (!cpu->ime)
    return;

  cpu->ime = false;
  cpu->halted = false;

  uint16_t vector = Get_interrupt_vector(cpu->interrupt);

  if (vector == 0)
    return;

  cpu->sp--;
  Write_memory(cpu->memory, cpu->sp, cpu->pc & 0xFF);

  cpu->sp--;
  Write_memory(cpu->memory, cpu->sp, cpu->pc >> 8);

  Clear_interrupt(cpu->interrupt, vector);

  cpu->pc = vector;
  cpu->cycles += 20;
}


// one cpu cycle loop (fetch, decode, execute)
void Step_CPU(CPU *cpu)
{
  Handle_interrupt(cpu);
  
  if (cpu->halted || cpu->stopped)
  {
    cpu->cycles += 4;
    return;
  }


  uint8_t opcode = fetch_byte(cpu);

  switch (opcode)
  {
    // ill handle instructions tomorrow 

    default:
      break;
  }

  if (cpu->ime_delay > 0)
  {
    cpu->ime_delay--;
    if (cpu->ime_delay == 0)
      cpu->ime = true;
  }
}
