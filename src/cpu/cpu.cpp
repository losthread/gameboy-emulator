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

/**
 * CPU clock cycles per opcode
 * for opcodes that that variable clocks like 8/12 based on their execution
 * we defined the base clocks like 8, and add extra depending upon the execution
 * in the Step_CPU() function
 * 0 for illegal instructions
 */
static const uint8_t OPCODE_CLOCK_CYCLES[256] = {
//0 1 2 3 4 5 6 7 8 9 A B C D E F
  4, 12, 8, 8, 4, 4, 8, 4, 20, 8, 8, 8, 4, 4, 8, 4,
  4, 12, 8, 8, 4, 4, 8, 4, 12, 8, 8, 8, 4, 4, 8, 4,
  8, 12, 8, 8, 4, 4, 8, 4, 8, 8, 8, 8, 4, 4, 8, 4,
  8, 12, 8, 8, 12, 12, 12, 4, 8, 8, 8, 8, 4, 4, 8, 4,
  4, 4, 4, 4, 4, 4, 8, 4, 4, 4, 4, 4, 4, 4, 8, 4,
  4, 4, 4, 4, 4, 4, 8, 4, 4, 4, 4, 4, 4, 4, 8, 4,
  4, 4, 4, 4, 4, 4, 8, 4, 4, 4, 4, 4, 4, 4, 8, 4,
  8, 8, 8, 8, 8, 8, 4, 8, 4, 4, 4, 4, 4, 4, 8, 4,
  4, 4, 4, 4, 4, 4, 8, 4, 4, 4, 4, 4, 4, 4, 8, 4,
  4, 4, 4, 4, 4, 4, 8, 4, 4, 4, 4, 4, 4, 4, 8, 4,
  4, 4, 4, 4, 4, 4, 8, 4, 4, 4, 4, 4, 4, 4, 8, 4,
  4, 4, 4, 4, 4, 4, 8, 4, 4, 4, 4, 4, 4, 4, 8, 4,
  8, 12, 12, 16, 12, 16, 8, 16, 8, 16, 12, 0, 12, 24, 8, 16,
  8, 12, 12, 0, 12, 16, 8, 16, 8, 16, 12, 0, 12, 0, 8, 16,
  12, 12, 8, 0, 0, 16, 8, 16, 16, 4, 16, 0, 0, 0, 8, 16,
  12, 12, 8, 4, 0, 16, 8, 16, 12, 8, 16, 4, 0, 0, 8, 16
};

/**
 * CPU Flags and helpers
 */
static constexpr uint8_t FLAG_Z = 0x80;
static constexpr uint8_t FLAG_N = 0x40;
static constexpr uint8_t FLAG_H = 0x20;
static constexpr uint8_t FLAG_C = 0x10;
// read flag register
static bool get_flag(CPU *cpu, uint8_t flag)
{
  return (cpu->f & flag) != 0;
}
// write to flag register
static void set_flag(CPU *cpu, uint8_t flag, bool on)
{
  cpu->f = ((cpu->f & ~flag) | (on ? flag : 0)) & 0xF0;
}

/**
 * Initialize CPU
 */
void Initialize_CPU(CPU *cpu, Memory *memory, Interrupt *interrupt)
{
  // post boot register values
  if (memory->rom != nullptr && memory->rom->cgb)
  {
    // CGB: A = 0x11 lets software detect CGB mode
    cpu->a = 0x11;
    cpu->f = 0x80;
    cpu->b = 0x00;
    cpu->c = 0x00;
    cpu->d = 0xFF;
    cpu->e = 0x56;
    cpu->h = 0x00;
    cpu->l = 0x0D;
  }
  else
  {
    cpu->a = 0x01; // accumulator
    cpu->f = 0xB0; // flags register (upper nibble holds Z, N, H, C flags)
    cpu->b = 0x00;
    cpu->c = 0x13;
    cpu->d = 0x00;
    cpu->e = 0xD8;
    cpu->h = 0x01;
    cpu->l = 0x4D;
  }

  cpu->sp = 0xFFFE; // stack pointer
  cpu->pc = 0x0100; // program counter

  cpu->ime = false; // interrupt master enable flag
  cpu->halted = false; // CPU halted
  cpu->stopped = false; // CPU stop on low power
  cpu->double_speed = false; // CGB double speed mode
  cpu->halt_bug = false; // DMG halt bug condition
  cpu->ime_delay = 0; // delay to enable/disable IME after EI/DI

  cpu->cycles = 0; // reset elapsed cycle counter

  cpu->memory = memory; // main memory
  cpu->interrupt = interrupt; // interrupt controller
}

// tick peripherals and record elapsed cycles
static void tick_cpu(CPU *cpu, uint32_t cycles)
{
  // double speed handled per peripheral in Tick_memory
  Tick_memory(cpu->memory, cycles, cpu->double_speed);
  cpu->cycles += cycles;
}

// place read timing, data consumes one M-cycle after read
static uint8_t bus_read(CPU *cpu, uint16_t address)
{
  uint8_t value = Read_memory(cpu->memory, address);
  tick_cpu(cpu, 4);
  return value;
}

// fix write timing, data consumes one M-cycle after write
static void bus_write(CPU *cpu, uint16_t address, uint8_t value)
{
  Write_memory(cpu->memory, address, value);
  tick_cpu(cpu, 4);
}


/**
 * Memory helpers
 */
// fetch an opcode without advancing timer yet, remaining cycles tick at end
static uint8_t fetch_opcode(CPU *cpu)
{
  uint8_t value = Read_memory(cpu->memory, cpu->pc);

  if (cpu->halt_bug)
    cpu->halt_bug = false; // halt bug: do not advance PC on next fetch
  else
    cpu->pc++;

  return value;
}

// fetch a data byte from cpu
static uint8_t fetch_byte(CPU *cpu)
{
  uint8_t value = fetch_opcode(cpu);
  tick_cpu(cpu, 4);
  return value;
}

// fetch a data word from cpu
static uint16_t fetch_word(CPU *cpu)
{
  uint16_t low = static_cast<uint16_t>(fetch_byte(cpu));
  uint16_t high = static_cast<uint16_t>(fetch_byte(cpu));

  return (high << 8) | low;
}


/**
 * Register helpers
 * Order: B, C, D, E, H, L, (HL), A
 * Register encodings
 * r8 (0..7): 0=B, 1=C, 2=D, 3=E, 4=H, 5=L, 6=(HL), 7=A
 * r16 (0..3): 0=BC, 1=DE, 2=HL, 3=SP
 * check condition (0..3): 0=NZ, 1=Z, 2=NC, 3=C
 * operation (0..7): 0=ADD, 1=ADC, 2=SUB, 3=SBC, 4=AND, 5=XOR, 6=OR, 7=CP
 */
// read 8 bit register
static uint8_t read_r8(CPU* cpu, uint8_t reg)
{
  switch (reg)
  {
    case 0: return cpu->b;
    case 1: return cpu->c;
    case 2: return cpu->d;
    case 3: return cpu->e;
    case 4: return cpu->h;
    case 5: return cpu->l;
    case 6: return bus_read(cpu, (static_cast<uint16_t>(cpu->h) << 8) | cpu->l);
    case 7: return cpu->a;
    default: return 0xFF;
  }
}

// write to 8 bit register
static void write_r8(CPU* cpu, uint8_t reg, uint8_t value)
{
  switch (reg)
  {
    case 0: cpu->b = value; break;
    case 1: cpu->c = value; break;
    case 2: cpu->d = value; break;
    case 3: cpu->e = value; break;
    case 4: cpu->h = value; break;
    case 5: cpu->l = value; break;
    case 6: bus_write(cpu, (static_cast<uint16_t>(cpu->h) << 8) | cpu->l, value); break;
    case 7: cpu->a = value; break;
  }
}

// read 16 bit register
static uint16_t read_r16(CPU *cpu, uint8_t reg)
{
  switch (reg)
  {
    case 0: return (static_cast<uint16_t>(cpu->b) << 8 | cpu->c);
    case 1: return (static_cast<uint16_t>(cpu->d) << 8 | cpu->e);
    case 2: return (static_cast<uint16_t>(cpu->h) << 8 | cpu->l);
    case 3: return cpu->sp;
    default: return 0xFF;
  }
}

// write to 16 bit register
static void write_r16(CPU *cpu, uint8_t reg, uint16_t value)
{
  switch (reg)
  {
    case 0: cpu->b = value >> 8; cpu->c = value & 0xFF; break;
    case 1: cpu->d = value >> 8; cpu->e = value & 0xFF; break;
    case 2: cpu->h = value >> 8; cpu->l = value & 0xFF; break;
    case 3: cpu->sp = value; break;
  }
}


/**
 * Arithematic helpers
 * ADD, SUB, AND, OR, XOR, INC, DEC, ADD_HL
 */
// add two 8 bit numbers
static uint8_t add8(CPU *cpu, uint8_t value, uint8_t carry)
{
  uint16_t sum = cpu->a + value + carry;
  set_flag(cpu, FLAG_Z, (sum & 0xFF) == 0);
  set_flag(cpu, FLAG_N, false);
  set_flag(cpu, FLAG_H, ((cpu->a & 0xF) + (value & 0xF) + carry) > 0xF);
  set_flag(cpu, FLAG_C, sum > 0xFF);
  cpu->a = sum & 0xFF;
  return cpu->a;
}
// subtract two 8 bit numbers
static uint8_t sub8(CPU *cpu, uint8_t value, uint8_t carry, bool store)
{
  uint8_t a = cpu->a;
  uint8_t result = a - value - carry;
  set_flag(cpu, FLAG_Z, result == 0);
  set_flag(cpu, FLAG_N, true);
  set_flag(cpu, FLAG_H, (a & 0xF) < (value & 0xF) + carry);
  set_flag(cpu, FLAG_C, a < value + carry);
  if (store)
    cpu->a = result;
  return result;
}
// logical AND two 8 bitwise numbers
static uint8_t and8(CPU *cpu, uint8_t value)
{
  cpu->a &= value;
  set_flag(cpu, FLAG_Z, cpu->a == 0);
  set_flag(cpu, FLAG_N, false);
  set_flag(cpu, FLAG_H, true);
  set_flag(cpu, FLAG_C, false);
  return cpu->a;
}
// logical OR two 8 bit numbers
static uint8_t or8(CPU *cpu, uint8_t value)
{
  cpu->a |= value;
  set_flag(cpu, FLAG_Z, cpu->a == 0);
  set_flag(cpu, FLAG_N, false);
  set_flag(cpu, FLAG_H, false);
  set_flag(cpu, FLAG_C, false);
  return cpu->a;
}
// logical XOR two 8 bit numbers
static uint8_t xor8(CPU *cpu, uint8_t value)
{
  cpu->a ^= value;
  set_flag(cpu, FLAG_Z, cpu->a == 0);
  set_flag(cpu, FLAG_N, false);
  set_flag(cpu, FLAG_H, false);
  set_flag(cpu, FLAG_C, false);
  return cpu->a;
}
// increment an 8 bit number
static uint8_t inc8(CPU *cpu, uint8_t value)
{
  uint8_t result = value + 1;
  set_flag(cpu, FLAG_Z, result == 0);
  set_flag(cpu, FLAG_N, false);
  set_flag(cpu, FLAG_H, (value & 0xF) == 0xF);
  return result;
}
// decrement an 8 bit number
static uint8_t dec8(CPU *cpu, uint8_t value)
{
  uint8_t result = value - 1;
  set_flag(cpu, FLAG_Z, result == 0);
  set_flag(cpu, FLAG_N, true);
  set_flag(cpu, FLAG_H, (value & 0xF) == 0);
  return result;
}
// add two 16 bit numbers
static uint16_t add_hl(CPU *cpu, uint16_t value)
{
  uint16_t hl = (static_cast<uint16_t>(cpu->h) << 8) | cpu->l;
  uint32_t sum = hl + value;
  set_flag(cpu, FLAG_N, false);
  set_flag(cpu, FLAG_H, ((hl & 0xFFF) + (value & 0xFFF)) > 0xFFF);
  set_flag(cpu, FLAG_C, sum > 0xFFFF);
  cpu->h = (sum >> 8) & 0xFF;
  cpu->l = sum & 0xFF;
  return sum & 0xFFFF;
}

/**
 * Stack helpers
 * no separate stack since its inside the data[0x10000] itself
 */
// push to stack memory
static void push(CPU *cpu, uint16_t value)
{
  cpu->sp--;
  Write_memory(cpu->memory, cpu->sp, value >> 8);
  cpu->sp--;
  Write_memory(cpu->memory, cpu->sp, value & 0xFF);
}

// pop from stack memory
static uint16_t pop(CPU *cpu)
{
  uint16_t low = Read_memory(cpu->memory, cpu->sp++);
  uint16_t high = Read_memory(cpu->memory, cpu->sp++);
  return (high << 8) | low;
}

// interrupt handler
void Handle_interrupt(CPU *cpu)
{
  if (!Has_pending_interrupt(cpu->interrupt))
    return;

  if (cpu->halted)
    cpu->halted = false;

  if (!cpu->ime)
    return;

  cpu->ime = false;
  cpu->halted = false;

  uint16_t vector = Get_interrupt_vector(cpu->interrupt);

  if (vector == 0)
    return;

  push(cpu, cpu->pc);
  Clear_interrupt(cpu->interrupt, (vector - 0x40) / 8);

  cpu->pc = vector;
  tick_cpu(cpu, 20);
  cpu->extra_cycles += 20;
}


// returns true if flag condition cc (0 = NZ, 1 = Z, 2 = NC, 3 = C) is true
static bool check_condition(CPU *cpu, uint8_t condition)
{
  switch (condition)
  {
    case 0: return !get_flag(cpu, FLAG_Z);
    case 1: return get_flag(cpu, FLAG_Z);
    case 2: return !get_flag(cpu, FLAG_C);
    case 3: return get_flag(cpu, FLAG_C);
    default: return false;
  }
}

// dispatches ALU op (0 = ADD, 1 = ADC, 2 = SUB, 3 = SBC, 4 = AND, 5 = XOR, 6 = OR, 7 = CP) on A with value.
static void alu_operation(CPU *cpu, uint8_t operation, uint8_t value)
{
  switch (operation)
  {
    case 0: add8(cpu, value, 0); break;
    case 1: add8(cpu, value, get_flag(cpu, FLAG_C)); break;
    case 2: sub8(cpu, value, 0, true); break;
    case 3: sub8(cpu, value, get_flag(cpu, FLAG_C), true); break;
    case 4: and8(cpu, value); break;
    case 5: xor8(cpu, value); break;
    case 6: or8(cpu, value); break;
    case 7: sub8(cpu, value, 0, false); break;
  }
}

// Decimal adjust accumulator: decimal adjusts A after BCD add/sub using N, H, C flags and updates Z, H, C.
static void DAA(CPU *cpu)
{
  uint16_t a = cpu->a;
  bool n = get_flag(cpu, FLAG_N);
  bool h = get_flag(cpu, FLAG_H);
  bool c = get_flag(cpu, FLAG_C);

  if (!n)
  {
    if (h || (a & 0xF) > 9)
      a += 0x06;
    if (c || a > 0x9F)
    {
      a += 0x60;
      c = true;
    }
  }
  else
  {
    if (h)
      a -= 0x06;
    if (c)
      a -= 0x60;
  }

  cpu->a = a;
  set_flag(cpu, FLAG_Z, cpu->a == 0);
  set_flag(cpu, FLAG_H, false);
  set_flag(cpu, FLAG_C, c);
}

// adds signed offset to SP, sets Z=0, N=0, H/C from lower nibble/byte carry
static uint16_t add_signed_to_stack_pointer(CPU *cpu, int8_t offset)
{
  uint16_t sp = cpu->sp;
  uint8_t u = static_cast<uint8_t>(offset);
  set_flag(cpu, FLAG_Z, false);
  set_flag(cpu, FLAG_N, false);
  set_flag(cpu, FLAG_H, ((sp & 0xF) + (u & 0xF)) > 0xF);
  set_flag(cpu, FLAG_C, ((sp & 0xFF) + u) > 0xFF);

  return sp + offset;
}

// executes remaining 256 0xCB-prefixed opcodes: rotate/shift, BIT, RES, or SET on a register
static void cb_prefix_operation(CPU *cpu, uint8_t operation)
{
  uint8_t x = operation >> 6;
  uint8_t y = (operation >> 3) & 7;
  uint8_t z = operation & 7;
  uint8_t v = read_r8(cpu, z);
  uint8_t r = v;

  switch (x)
  {
    case 0:
    {
      bool c = false;
      switch (y)
      {
        case 0: c = v >> 7; r = (v << 1) | c; break; // RLC
        case 1: c = v & 1; r = (v >> 1) | (c << 7); break; // RRC
        case 2: c = v >> 7; r = (v << 1) | get_flag(cpu, FLAG_C); break; // RL
        case 3: c = v & 1; r = (v >> 1) | (get_flag(cpu, FLAG_C) << 7); break; // RR
        case 4: c = v >> 7; r = v << 1; break; // SLA
        case 5: c = v & 1; r = (v >> 1) | (v & 0x80); break; // SRA
        case 6: r = (v >> 4) | (v << 4); break; // SWAP
        case 7: c = v & 1; r = v >> 1; break; // SRL
      }
      set_flag(cpu, FLAG_Z, r == 0);
      set_flag(cpu, FLAG_N, false);
      set_flag(cpu, FLAG_H, false);
      set_flag(cpu, FLAG_C, c);
      break;
    }
    case 1: // BIT
      set_flag(cpu, FLAG_Z, (v & (1 << y)) == 0);
      set_flag(cpu, FLAG_N, false);
      set_flag(cpu, FLAG_H, true);
      return;
    case 2: r = v & ~(1 << y); break; // RES
    case 3: r = v | (1 << y); break;   
  }

  write_r8(cpu, z, r);
}


// one cpu cycle (fetch, decode, execute)
void Step_CPU(CPU *cpu)
{
  /**
   * read opcode from memory address pointed by PC
   * increment PC
   * decode instruction
   * execute instruction
   * run a memory cycle
   * update ime and handle interrupts
   */
  cpu->cycles = 0;
  cpu->extra_cycles = 0;

  Handle_interrupt(cpu);

  if (cpu->halted || cpu->stopped)
  {
    tick_cpu(cpu, 4);
    return;
  }

  uint8_t opcode = fetch_opcode(cpu);

  switch (opcode)
  {
    case 0x00: // NOP
    {
    break;
    }

    case 0x01: // LD BC, u16
    {
      write_r16(cpu, 0, fetch_word(cpu));
      break;
    }
  
    case 0x02: // LD (BC), A
    {
      bus_write(cpu, (cpu->b << 8) | cpu->c, cpu->a);
      break; 
    }

    case 0x03: // INC BC
    {
      write_r16(cpu, 0, read_r16(cpu, 0) + 1);
      break;;
    }

    case 0x04: // INC B
    {
      write_r8(cpu, 0, inc8(cpu, read_r8(cpu, 0)));
      break;
    }

    case 0x05: // DEC B
    {
      write_r8(cpu, 0, dec8(cpu, read_r8(cpu, 0)));
      break;
    }

    case 0x06: // LD B, u8
    {
      write_r8(cpu, 0, fetch_byte(cpu));
      break;
    }
    
    // rotate the contents of reg A to the left by one bit, content of bit 7 are placed in both C flag and reg A's bit 0
    case 0x07: // RLCA
    {
      bool carry = cpu->a >> 7;
      cpu->a = (cpu->a << 1) | carry;
      set_flag(cpu, FLAG_Z, false);
      set_flag(cpu, FLAG_N, false);
      set_flag(cpu, FLAG_H, false);
      set_flag(cpu, FLAG_C, carry);
      break;
    }

    case 0x08: // LD (u16), SP
    {
      uint16_t address = fetch_word(cpu);
      bus_write(cpu, address, cpu->sp & 0xFF);
      bus_write(cpu, address + 1, cpu->sp >> 8);
      break;
    }

    case 0x09: // ADD HL, BC
    {
      add_hl(cpu, read_r16(cpu, 0));
      break;
    }

    case 0x0A: // LD A, (BC)
    {
      cpu->a = bus_read(cpu, (cpu->b << 8) | cpu->c);
      break;
    }

    case 0x0B: // DEC BC
    {
      write_r16(cpu, 0, read_r16(cpu, 0) - 1);
      break;
    }

    case 0x0C: // INC C
    {
      write_r8(cpu, 1, inc8(cpu, read_r8(cpu, 1)));
      break;
    }

    case 0x0D: // DEC C
    {
      write_r8(cpu, 1, dec8(cpu, read_r8(cpu, 1)));
      break;
    }

    case 0x0E: // LD c, u8
    {
      write_r8(cpu, 1, fetch_byte(cpu));
      break;
    }

    // rotate the contents of reg A to the right by one bit, content of bit 0 are placed in both CY flag and reg A's bit 7
    case 0x0F: // RRCA
    {
      bool carry = cpu->a & 1;
      cpu->a = (cpu->a >> 1) | (carry << 7);
      set_flag(cpu, FLAG_Z, false);
      set_flag(cpu, FLAG_N, false);
      set_flag(cpu, FLAG_H, false);
      set_flag(cpu, FLAG_C, carry);
      break;
    }

    // stops both system clock, oscillator circuit and LCD controller, Internal RAM register ports remain unchanged
    // can be cancelled by a RESET signal, if RESET terminal goes low in STOP mode, it becomes that of a normal reset status
    // Conditions: All IE flags are reset input to P10-P13 should be LOW for all
    case 0x10: // STOP
    {
      fetch_byte(cpu);

      // CGB speed switch: KEY1 bit 0 is armed and STOP toggles speed
      if (cpu->memory->rom->cgb && (cpu->memory->key1 & 0x01))
      {
        cpu->double_speed = !cpu->double_speed;
        cpu->memory->key1 = (cpu->memory->key1 & ~0x01) | (cpu->double_speed ? 0x80 : 0x00);
        break;
      }

      cpu->stopped = true;
      break;
    }
    
    case 0x11: // LD DE, u16
    {
      write_r16(cpu, 1, fetch_word(cpu));
      break;
    }

    case 0x12: // LD (DE), A
    {
      bus_write(cpu, (cpu->d << 8) | cpu->e, cpu->a);
      break;
    }

    case 0x13: // INC DE
    {
      write_r16(cpu, 1, read_r16(cpu, 1) + 1);
      break;
    }
    
    case 0x14: // INC D
    {
      write_r8(cpu, 2, inc8(cpu, read_r8(cpu, 2)));
      break;
    }

    case 0x15: // DEC D
    {
      write_r8(cpu, 2, dec8(cpu, read_r8(cpu, 2)));
      break;
    }

    case 0x16: // LD D, u8
    {
      write_r8(cpu, 2, fetch_byte(cpu));
      break;
    }
    
    // rotate contents of register A to the left by 1 bit, prev contents of carry flag are copied to bit 0
    case 0x17: // RLA
    {
      bool carry  = cpu->a >> 7;
      cpu->a = (cpu->a << 1) | get_flag(cpu, FLAG_C);
      set_flag(cpu, FLAG_Z, false);
      set_flag(cpu, FLAG_N, false);
      set_flag(cpu, FLAG_H, false);
      set_flag(cpu, FLAG_C, carry);
      break;
    }

    // unconditional jump by 8 bits 
    case 0x18: // JR i8
    {
      cpu->pc += static_cast<int8_t>(fetch_byte(cpu));
      break;
    }
    
    case 0x19: // ADD HL, DE
    {
      add_hl(cpu, read_r16(cpu, 1));
      break;
    }

    case 0x1A: // LD A, (DE)
    {
      cpu->a = bus_read(cpu, (cpu->d << 8) | cpu->e);
      break;
    }

    case 0x1B: // DEC DE
    {
      write_r16(cpu, 1, read_r16(cpu, 1) - 1);
      break;
    }

    case 0x1C: // INC E
    {
      write_r8(cpu, 3, inc8(cpu, read_r8(cpu, 3)));
      break;
    }

    case 0x1D: // DEC E
    {
      write_r8(cpu, 3, dec8(cpu, read_r8(cpu, 3)));
      break;
    }

    case 0x1E: // LD E, u8
    {
      write_r8(cpu, 3, fetch_byte(cpu));
      break;
    }

    // rotate reg A contents by 1 bit to the right through C, and prev contents of the flag are copied to bit 7
    case 0x1F: // RRA
    {
      bool carry = cpu->a & 1;
      cpu->a = (cpu->a >> 1) | (get_flag(cpu, FLAG_C) << 7);
      set_flag(cpu, FLAG_Z, false);
      set_flag(cpu, FLAG_N, false);
      set_flag(cpu, FLAG_H, false);
      set_flag(cpu, FLAG_C, carry);
      break;
    }

    // check Z flag if z is 0 then add signed offset to PC and spend the extra M-cycle doing the adjustment, if z is 1 then move to next instruction
    case 0x20: // JR NZ, i8
    {
      int8_t offset = static_cast<int8_t>(fetch_byte(cpu));
      if (check_condition(cpu, 0))
      {
        cpu->pc += offset;
        cpu->extra_cycles += 4;
      }
      break;
    }

    case 0x21: // LD HL, u16
    {
      write_r16(cpu, 2, fetch_word(cpu));
      break;
    }

    case 0x22: // LD (HL+), A
    {
      uint16_t hl = (static_cast<uint16_t>(cpu->h) << 8) | cpu->l;
      bus_write(cpu, hl, cpu->a);
      hl++;
      cpu->h = hl >> 8;
      cpu->l = hl & 0xFF;
      break;
    }

    case 0x23: // INC HL 
    {
      write_r16(cpu, 2, read_r16(cpu, 2) + 1);
      break;
    }

    case 0x24: // INC H
    {
      write_r8(cpu, 4, inc8(cpu, read_r8(cpu, 4)));
      break;
    }

    case 0x25: // DEC H
    {
      write_r8(cpu, 4, dec8(cpu, read_r8(cpu, 4)));
      break;
    }

    case 0x26: // LD H, u8
    {
      write_r8(cpu, 4,  fetch_byte(cpu));
      break;
    }

    case 0x27: // DAA
    {
      DAA(cpu);
      break;
    }

    // if Z flag is 1 jump i8 steps from current address stored in PC, if not go to next instruction
    case 0x28: // JR Z, i8
    {
      int8_t offset = static_cast<int8_t>(fetch_byte(cpu));
      if (check_condition(cpu, 1))
      {
        cpu->pc += offset;
        cpu->extra_cycles += 4;
      }
      break;
    }

    case 0x29: // ADD HL, HL
    {
      add_hl(cpu, read_r16(cpu, 2));
      break;
    }

    case 0x2A: // LD A, (HL+)
    {
      uint16_t hl = (static_cast<uint16_t>(cpu->h) << 8) | cpu->l;
      cpu->a = bus_read(cpu, hl);
      hl++;
      cpu->h = hl >> 8;
      cpu->l = hl & 0xFF;
      break;
    }

    case 0x2B: // DEC HL
    {
      write_r16(cpu, 2, read_r16(cpu, 2) - 1);
      break;
    }
    
    case 0x2C: // INC L
    {
      write_r8(cpu, 5, inc8(cpu, read_r8(cpu, 5)));
      break;
    }
    
    case 0x2D: // DEC L
    {
      write_r8(cpu, 5, dec8(cpu, read_r8(cpu, 5)));
      break;
    }

    case 0x2E: // LD L, u8
    {
      write_r8(cpu, 5, fetch_byte(cpu));
      break;
    }

    // flip every bit in reg A and sets flags N and H to 1 while other remain unchanged
    case 0x2F: // CPL
    {
      cpu->a = ~cpu->a;
      set_flag(cpu, FLAG_N, true);
      set_flag(cpu, FLAG_H, true);
      break;
    }

    // if C FLAG is 0, jump i8 steps from current address in PC, else move to next instruction as usual
    case 0x30: // JR NC, i8
    {
      int8_t offset = static_cast<int8_t>(fetch_byte(cpu));
      if (check_condition(cpu, 2))
      {
        cpu->pc += offset;
        cpu->extra_cycles += 4;
      }
      break;
    }  

    case 0x31: // LD SP, u16
    {
      write_r16(cpu, 3, fetch_word(cpu));
      break;
    }

    case 0x32: // LD (HL-), A
    {
      uint16_t hl = (static_cast<uint16_t>(cpu->h) << 8) | cpu->l;
      bus_write(cpu, hl, cpu->a);
      hl--;
      cpu->h = hl >> 8;
      cpu->l = hl & 0xFF;
      break;
    }

    case 0x33: // INC SP
    {
      write_r16(cpu, 3, read_r16(cpu, 3) + 1);
      break;
    }

    case 0x34: // INC (HL)
    {
      write_r8(cpu, 6, inc8(cpu, read_r8(cpu, 6)));
      break;
    }

    case 0x35: // DEC (HL)
    {
      write_r8(cpu, 6, dec8(cpu, read_r8(cpu, 6)));
      break;
    }

    case 0x36: // LD (HL), u8
    {
      write_r8(cpu, 6, fetch_byte(cpu));
      break;
    }

    // set C flag to true and N and H flag to false, Z unchanged
    case 0x37: // SCF
    {
      set_flag(cpu, FLAG_N, false);
      set_flag(cpu, FLAG_H, false);
      set_flag(cpu, FLAG_C, true);
      break;
    }

    // if C flag is 1 then jump i8 steps from current address in pc, else move to the next instruction as usual
    case 0x38: // JR C, i8
    {
      int8_t offset = static_cast<int8_t>(fetch_byte(cpu));
      if (check_condition(cpu, 3))
      {
        cpu->pc += offset;
        cpu->extra_cycles += 4;
      }
      break;
    }

    case 0x39: // ADD HL, SP
    {
      add_hl(cpu, read_r16(cpu, 3));
      break;
    }
    
    case 0x3A: // LD A, (HL-)
    {
      uint16_t hl = (static_cast<uint16_t>(cpu->h) << 8) | cpu->l;
      cpu->a = bus_read(cpu, hl);
      hl--;
      cpu->h = hl >> 8;
      cpu->l = hl & 0xFF;
      break;
    }

    case 0x3B: // DEC SP
    {
      write_r16(cpu, 3, read_r16(cpu, 3) - 1);
      break;
    }

    case 0x3C: // INC A
    {
      write_r8(cpu, 7, inc8(cpu, read_r8(cpu, 7)));
      break;
    }

    case 0x3D: // DEC A
    {
      write_r8(cpu, 7, dec8(cpu, read_r8(cpu, 7)));
      break;
    }

    case 0x3E: // LD A, u8
    {
      write_r8(cpu, 7, fetch_byte(cpu));
      break;
    }

    // flip the carry flag C and set flags N and H to false
    case 0x3F: // CCF
    {
      set_flag(cpu, FLAG_N, false);
      set_flag(cpu, FLAG_H, false);
      set_flag(cpu, FLAG_C, !get_flag(cpu, FLAG_C));
      break;
    }

    case 0x40: // LD B, B
    {
      write_r8(cpu, 0, read_r8(cpu, 0));
      break;
    }

    case 0x41: // LD B, C
    {
      write_r8(cpu, 0, read_r8(cpu, 1));
      break;
    }

    case 0x42: // LD B, D
    {
      write_r8(cpu, 0, read_r8(cpu, 2));
      break;
    }

    case 0x43: // LD B, E
    {
      write_r8(cpu, 0, read_r8(cpu, 3));
      break;
    }

    case 0x44: // LD B, H
    {
      write_r8(cpu, 0, read_r8(cpu, 4));
      break;
    }

    case 0x45: // LD B, L
    {
      write_r8(cpu, 0, read_r8(cpu, 5));
      break;
    }

    case 0x46: // LD B, (HL)
    {
      write_r8(cpu, 0, read_r8(cpu, 6));
      break;
    }

    case 0x47: // LD B, A
    {
      write_r8(cpu, 0, read_r8(cpu, 7));
      break;
    }

    case 0x48: // LD C, B
    {
      write_r8(cpu, 1, read_r8(cpu, 0));
      break;
    }

    case 0x49: // LD C, C
    {
      write_r8(cpu, 1, read_r8(cpu, 1));
      break;
    }

    case 0x4A: // LD C, D
    {
      write_r8(cpu, 1, read_r8(cpu, 2));
      break;
    }

    case 0x4B: // LD C, E
    {
      write_r8(cpu, 1, read_r8(cpu, 3));
      break;
    }

    case 0x4C: // LD C, H
    {
      write_r8(cpu, 1, read_r8(cpu, 4));
      break;
    }

    case 0x4D: // LD C, L
    {
      write_r8(cpu, 1, read_r8(cpu, 5));
      break;
    }

    case 0x4E: // LD C, (HL)
    {
      write_r8(cpu, 1, read_r8(cpu, 6));
      break;
    }

    case 0x4F: // LD C, A
    {
      write_r8(cpu, 1, read_r8(cpu, 7));
      break;
    }

    case 0x50: // LD D, B
    {
      write_r8(cpu, 2, read_r8(cpu, 0));
      break;
    }

    case 0x51: // LD D, C
    {
      write_r8(cpu, 2, read_r8(cpu, 1));
      break;
    }

    case 0x52: // LD D, D
    {
      write_r8(cpu, 2, read_r8(cpu, 2));
      break;
    }

    case 0x53: // LD D, E
    {
      write_r8(cpu, 2, read_r8(cpu, 3));
      break;
    }

    case 0x54: // LD D, H
    {
      write_r8(cpu, 2, read_r8(cpu, 4));
      break;
    }

    case 0x55: // LD D, L
    {
      write_r8(cpu, 2, read_r8(cpu, 5));
      break;
    }

    case 0x56: // LD D, (HL)
    {
      write_r8(cpu, 2, read_r8(cpu, 6));
      break;
    }

    case 0x57: // LD D, A
    {
      write_r8(cpu, 2, read_r8(cpu, 7));
      break;
    }

    case 0x58: // LD E, B
    {
      write_r8(cpu, 3, read_r8(cpu, 0));
      break;
    }

    case 0x59: // LD E, C
    {
      write_r8(cpu, 3, read_r8(cpu, 1));
      break;
    }

    case 0x5A: // LD E, D
    {
      write_r8(cpu, 3, read_r8(cpu, 2));
      break;
    }

    case 0x5B: // LD E, E
    {
      write_r8(cpu, 3, read_r8(cpu, 3));
      break;
    }

    case 0x5C: // LD E, H
    {
      write_r8(cpu, 3, read_r8(cpu, 4));
      break;
    }

    case 0x5D: // LD E, L
    {
      write_r8(cpu, 3, read_r8(cpu, 5));
      break;
    }

    case 0x5E: // LD E, (HL)
    {
      write_r8(cpu, 3, read_r8(cpu, 6));
      break;
    }

    case 0x5F: // LD E, A
    {
      write_r8(cpu, 3, read_r8(cpu, 7));
      break;
    }

    case 0x60: // LD H, B
    {
      write_r8(cpu, 4, read_r8(cpu, 0));
      break;
    }

    case 0x61: // LD H, C
    {
      write_r8(cpu, 4, read_r8(cpu, 1));
      break;
    }

    case 0x62: // LD H, D
    {
      write_r8(cpu, 4, read_r8(cpu, 2));
      break;
    }

    case 0x63: // LD H, E
    {
      write_r8(cpu, 4, read_r8(cpu, 3));
      break;
    }

    case 0x64: // LD H, H
    {
      write_r8(cpu, 4, read_r8(cpu, 4));
      break;
    }

    case 0x65: // LD H, L
    {
      write_r8(cpu, 4, read_r8(cpu, 5));
      break;
    }

    case 0x66: // LD H, (HL)
    {
      write_r8(cpu, 4, read_r8(cpu, 6));
      break;
    }

    case 0x67: // LD H, A
    {
      write_r8(cpu, 4, read_r8(cpu, 7));
      break;
    }

    case 0x68: // LD L, B
    {
      write_r8(cpu, 5, read_r8(cpu, 0));
      break;
    }

    case 0x69: // LD L, C
    {
      write_r8(cpu, 5, read_r8(cpu, 1));
      break;
    }

    case 0x6A: // LD L, D
    {
      write_r8(cpu, 5, read_r8(cpu, 2));
      break;
    }

    case 0x6B: // LD L, E
    {
      write_r8(cpu, 5, read_r8(cpu, 3));
      break;
    }

    case 0x6C: // LD L, H
    {
      write_r8(cpu, 5, read_r8(cpu, 4));
      break;
    }

    case 0x6D: // LD L, L
    {
      write_r8(cpu, 5, read_r8(cpu, 5));
      break;
    }

    case 0x6E: // LD L, (HL)
    {
      write_r8(cpu, 5, read_r8(cpu, 6));
      break;
    }

    case 0x6F: // LD L, A
    {
      write_r8(cpu, 5, read_r8(cpu, 7));
      break;
    }

    case 0x70: // LD (HL), B
    {
      write_r8(cpu, 6, read_r8(cpu, 0));
      break;
    }

    case 0x71: // LD (HL), C
    {
      write_r8(cpu, 6, read_r8(cpu, 1));
      break;
    }

    case 0x72: // LD (HL), D
    {
      write_r8(cpu, 6, read_r8(cpu, 2));
      break;
    }

    case 0x73: // LD (HL), E
    {
      write_r8(cpu, 6, read_r8(cpu, 3));
      break;
    }

    case 0x74: // LD (HL), H
    {
      write_r8(cpu, 6, read_r8(cpu, 4));
      break;
    }

    case 0x75: // LD (HL), L
    {
      write_r8(cpu, 6, read_r8(cpu, 5));
      break;

    /**
     * stop system clock enter halt mode, oscillator circuit and controller continue,
     * status of internal RAM register ports remains unchanged
     * can be cancelled by an interrupt or reset signal, PC is halted at the step after the HALT instruction, 
     * if both intterupt request flag and corresponding interrupt enable flag are set, halt mode is exited,
     * even if the interrupt master flag is not set, once HALT mode is cancelled, program starts from PC.
     * if IME flag is set, the contents of the PC are pushed to the stack, and control jumps to the
     * starting address of the interrupt, if RESET terminal goes LOW in HALT mode, the mode becomes that of a normal reset
     */
    }
    case 0x76: // HALT
    {
      if (!cpu->ime && Has_pending_interrupt(cpu->interrupt)) 
        cpu->halt_bug = true;
      else
        cpu->halted = true;
      break;
    }

    case 0x77: // LD (HL), A
    {
      write_r8(cpu, 6, read_r8(cpu, 7));
      break;
    }

    case 0x78: // LD A, B
    {
      write_r8(cpu, 7, read_r8(cpu, 0));
      break;
    }

    case 0x79: // LD A, C
    {
      write_r8(cpu, 7, read_r8(cpu, 1));
      break;
    }

    case 0x7A: // LD A, D
    {
      write_r8(cpu, 7, read_r8(cpu, 2));
      break;
    }

    case 0x7B: // LD A, E
    {
      write_r8(cpu, 7, read_r8(cpu, 3));
      break;
    }

    case 0x7C: // LD A, H
    {
      write_r8(cpu, 7, read_r8(cpu, 4));
      break;
    }

    case 0x7D: // LD A, L
    {
      write_r8(cpu, 7, read_r8(cpu, 5));
      break;
    }

    case 0x7E: // LD A, (HL)
    {
      write_r8(cpu, 7, read_r8(cpu, 6));
      break;
    }

    case 0x7F: // LD A, A
    {
      write_r8(cpu, 7, read_r8(cpu, 7));
      break;
    }

    case 0x80: // ADD A, B
    {
      alu_operation(cpu, 0, read_r8(cpu, 0));
      break;
    }

    case 0x81: // ADD A, C
    {
      alu_operation(cpu, 0, read_r8(cpu, 1));
      break;
    }

    case 0x82: // ADD A, D
    {
      alu_operation(cpu, 0, read_r8(cpu, 2));
      break;
    }

    case 0x83: // ADD A, E
    {
      alu_operation(cpu, 0, read_r8(cpu, 3));
      break;
    }

    case 0x84: // ADD A, H
    {
      alu_operation(cpu, 0, read_r8(cpu, 4));
      break;
    }

    case 0x85: // ADD A, L
    {
      alu_operation(cpu, 0, read_r8(cpu, 5));
      break;
    }

    case 0x86: // ADD A, (HL)
    {
      alu_operation(cpu, 0, read_r8(cpu, 6));
      break;
    }

    case 0x87: // ADD A, A
    {
      alu_operation(cpu, 0, read_r8(cpu, 7));
      break;
    }

    case 0x88: // ADC A, B
    {
      alu_operation(cpu, 1, read_r8(cpu, 0));
      break;
    }

    case 0x89: // ADC A, C
    {
      alu_operation(cpu, 1, read_r8(cpu, 1));
      break;
    }

    case 0x8A: // ADC A, D
    {
      alu_operation(cpu, 1, read_r8(cpu, 2));
      break;
    }

    case 0x8B: // ADC A, E
    {
      alu_operation(cpu, 1, read_r8(cpu, 3));
      break;
    }

    case 0x8C: // ADC A, H
    {
      alu_operation(cpu, 1, read_r8(cpu, 4));
      break;
    }

    case 0x8D: // ADC A, L
    {
      alu_operation(cpu, 1, read_r8(cpu, 5));
      break;
    }

    case 0x8E: // ADC A, (HL)
    {
      alu_operation(cpu, 1, read_r8(cpu, 6));
      break;
    }

    case 0x8F: // ADC A, A
    {
      alu_operation(cpu, 1, read_r8(cpu, 7));
      break;
    }

    case 0x90: // SUB B
    {
      alu_operation(cpu, 2, read_r8(cpu, 0));
      break;
    }

    case 0x91: // SUB C
    {
      alu_operation(cpu, 2, read_r8(cpu, 1));
      break;
    }

    case 0x92: // SUB D
    {
      alu_operation(cpu, 2, read_r8(cpu, 2));
      break;
    }

    case 0x93: // SUB E
    {
      alu_operation(cpu, 2, read_r8(cpu, 3));
      break;
    }

    case 0x94: // SUB H
    {
      alu_operation(cpu, 2, read_r8(cpu, 4));
      break;
    }

    case 0x95: // SUB L
    {
      alu_operation(cpu, 2, read_r8(cpu, 5));
      break;
    }

    case 0x96: // SUB (HL)
    {
      alu_operation(cpu, 2, read_r8(cpu, 6));
      break;
    }

    case 0x97: // SUB A
    {
      alu_operation(cpu, 2, read_r8(cpu, 7));
      break;
    }
      
    case 0x98: // SBC A, B
    {
      alu_operation(cpu, 3, read_r8(cpu, 0));
      break;
    }

    case 0x99: // SBC A, C
    {
      alu_operation(cpu, 3, read_r8(cpu, 1));
      break;
    }

    case 0x9A: // SBC A, D
    {
      alu_operation(cpu, 3, read_r8(cpu, 2));
      break;
    }

    case 0x9B: // SBC A, E
    {
      alu_operation(cpu, 3, read_r8(cpu, 3));
      break;
    }

    case 0x9C: // SBC A, H
    {
      alu_operation(cpu, 3, read_r8(cpu, 4));
      break;
    }

    case 0x9D: // SBC A, L
    {
      alu_operation(cpu, 3, read_r8(cpu, 5));
      break;
    }

    case 0x9E: // SBC A, (HL)
    {
      alu_operation(cpu, 3, read_r8(cpu, 6));
      break;
    }

    case 0x9F: // SBC A, A
    {
      alu_operation(cpu, 3, read_r8(cpu, 7));
      break;
    }
      
    case 0xA0: // AND B
    {
      alu_operation(cpu, 4, read_r8(cpu, 0));
      break;
    }

    case 0xA1: // AND C
    {
      alu_operation(cpu, 4, read_r8(cpu, 1));
      break;
    }

    case 0xA2: // AND D
    {
      alu_operation(cpu, 4, read_r8(cpu, 2));
      break;
    }

    case 0xA3: // AND E
    {
      alu_operation(cpu, 4, read_r8(cpu, 3));
      break;
    }

    case 0xA4: // AND H
    {
      alu_operation(cpu, 4, read_r8(cpu, 4));
      break;
    }

    case 0xA5: // AND L
    {
      alu_operation(cpu, 4, read_r8(cpu, 5));
      break;
    }

    case 0xA6: // AND (HL)
    {
      alu_operation(cpu, 4, read_r8(cpu, 6));
      break;
    }

    case 0xA7: // AND A
    {
      alu_operation(cpu, 4, read_r8(cpu, 7));
      break;
    }

    case 0xA8: // XOR B
    {
      alu_operation(cpu, 5, read_r8(cpu, 0));
      break;
    }

    case 0xA9: // XOR C
    {
      alu_operation(cpu, 5, read_r8(cpu, 1));
      break;
    }

    case 0xAA: // XOR D
    {
      alu_operation(cpu, 5, read_r8(cpu, 2));
      break;
    }

    case 0xAB: // XOR E
    {
      alu_operation(cpu, 5, read_r8(cpu, 3));
      break;
    }

    case 0xAC: // XOR H
    {
      alu_operation(cpu, 5, read_r8(cpu, 4));
      break;
    }

    case 0xAD: // XOR L
    {
      alu_operation(cpu, 5, read_r8(cpu, 5));
      break;
    }

    case 0xAE: // XOR (HL)
    {
      alu_operation(cpu, 5, read_r8(cpu, 6));
      break;
    }

    case 0xAF: // XOR A
    {
      alu_operation(cpu, 5, read_r8(cpu, 7));
      break;
    }

    case 0xB0: // OR B
    {
      alu_operation(cpu, 6, read_r8(cpu, 0));
      break;
    }

    case 0xB1: // OR C
    {
      alu_operation(cpu, 6, read_r8(cpu, 1));
      break;
    }

    case 0xB2: // OR D
    {
      alu_operation(cpu, 6, read_r8(cpu, 2));
      break;
    }

    case 0xB3: // OR E
    {
      alu_operation(cpu, 6, read_r8(cpu, 3));
      break;
    }

    case 0xB4: // OR H
    {
      alu_operation(cpu, 6, read_r8(cpu, 4));
      break;
    }

    case 0xB5: // OR L
    {
      alu_operation(cpu, 6, read_r8(cpu, 5));
      break;
    }

    case 0xB6: // OR (HL)
    {
      alu_operation(cpu, 6, read_r8(cpu, 6));
      break;
    }

    case 0xB7: // OR A
    {
      alu_operation(cpu, 6, read_r8(cpu, 7));
      break;
    }

    case 0xB8: // CP B
    {
      alu_operation(cpu, 7, read_r8(cpu, 0));
      break;
    }

    case 0xB9: // CP C
    {
      alu_operation(cpu, 7, read_r8(cpu, 1));
      break;
    }

    case 0xBA: // CP D
    {
      alu_operation(cpu, 7, read_r8(cpu, 2));
      break;
    }

    case 0xBB: // CP E
    {
      alu_operation(cpu, 7, read_r8(cpu, 3));
      break;
    }

    case 0xBC: // CP H
    {
      alu_operation(cpu, 7, read_r8(cpu, 4));
      break;
    }

    case 0xBD: // CP L
    {
      alu_operation(cpu, 7, read_r8(cpu, 5));
      break;
    }

    case 0xBE: // CP (HL)
    {
      alu_operation(cpu, 7, read_r8(cpu, 6));
      break;
    }

    case 0xBF: // CP A
    {
      alu_operation(cpu, 7, read_r8(cpu, 7));
      break;
    }

    // return if not zero
    case 0xC0: // RET NZ
    {
      if (check_condition(cpu, 0))
      {
        cpu->pc = pop(cpu);
        cpu->extra_cycles += 12;
      }
      break;
    }

    // restores a 16 bit val from top of memory stack into BC register
    case 0xC1: // POP BC
    {
      write_r16(cpu, 0, pop(cpu));
      break;
    }

    // sets PC to 16 bit address 
    case 0xC2: // JP NZ, u16
    {
      uint16_t address = fetch_word(cpu);
      if (check_condition(cpu, 0))
      {
        cpu->pc = address;
        cpu->extra_cycles += 4;
      }
      break;
    }

    // PC jumps to immediate 16 bit address
    case 0xC3: // JP u16
    {
      cpu->pc = fetch_word(cpu);
      break;
    }

    // call subroutine at 16 bit address if not zero
    case 0xC4: // CALL NZ, u16
    {
      uint16_t address = fetch_word(cpu);
      if (check_condition(cpu, 0))
      {
        push(cpu, cpu->pc);
        cpu->pc = address;
        cpu->extra_cycles += 12;
      }
      break;
    }

    // decrement SP by 2 and push 16 bit value of BC to stack
    case 0xC5: // PUSH BC
    {
      push(cpu, read_r16(cpu, 0));
      break;
    }

    case 0xC6: // ADD A, u8
    {
      alu_operation(cpu, 0, fetch_byte(cpu));
      break;
    }

    // pushes current PC onto stack, decrements SP by 2 and jumps to 0x0000
    case 0xC7: // RST 00h
    {
      push(cpu, cpu->pc);
      cpu->pc = 0x00;
      break;
    }

    // if zero flag true 1 pops 16 bit return address from stack into PC, increments SP by 2
    case 0xC8: // RET Z
    {
      if (check_condition(cpu, 1))
      {
        cpu->pc = pop(cpu);
        cpu->extra_cycles += 12;
      }
      break;
    }

    // pops 16 bit return address from stack top into PC and increments SP by 2
    case 0xC9: // RET
    {
      cpu->pc = pop(cpu);
      break;
    }

    // if zero flag is 1 sets PC to immediate 16 bit address
    case 0xCA: // JP Z, u16
    {
      uint16_t address = fetch_word(cpu);
      if (check_condition(cpu, 1))
      {
        cpu->pc = address;
        cpu->extra_cycles += 4;
      }
      break;
    }

    // the remaining 256 prefix CB opcodes
    case 0xCB: // PREFIX CB
    {
      uint8_t operation = fetch_byte(cpu);
      cb_prefix_operation(cpu, operation);
      cpu->extra_cycles += ((operation & 7) == 6) ? ((operation >> 6) == 1 ? 12 : 16) : 8;
      break;
    }

    // if zero flag is 1: pushes return address PC onto stack, decrements SP by 2 and jumps to address
    case 0xCC: // CALL Z, u16
    {
      uint16_t address = fetch_word(cpu);
      if (check_condition(cpu, 1))
      {
        push(cpu, cpu->pc);
        cpu->pc = address;
        cpu->extra_cycles += 12;
      }
      break;
    }

    // pushes return address PC of the next instruction onto stack, and decrements SP by 2
    case 0xCD: // CALL u16
    {
      uint16_t address = fetch_word(cpu);
      push(cpu, cpu->pc);
      cpu->pc = address;
      break;
    }

    case 0xCE: // ADC A, u8
    {
      alu_operation(cpu, 1, fetch_byte(cpu));
      break;
    }

    // pushes current PC onto the stack decrements SP by 2 and jumps to 0x0008
    case 0xCF: // RST 08h
    {
      push(cpu, cpu->pc);
      cpu->pc = 0x08;
      break;
    }

    // id carry flag is 0 pops 16 bit address from stack into PC, increments SP by 2
    case 0xD0: // RET NC
    {
      if (check_condition(cpu, 2))
      {
        cpu->pc = pop(cpu);
        cpu->extra_cycles += 12;
      }
      break;
    }

    // pops 2 bytes from stack into DE and increments SP by 2
    case 0xD1: // POP DE
    {
      write_r16(cpu, 1, pop(cpu));
      break;
    }

    // if carry flag is 0 sets PC to immediate 16 bit address
    case 0xD2: // JP NC, u16
    {
      uint16_t address = fetch_word(cpu);
      if (check_condition(cpu, 2))
      {
        cpu->pc = address;
        cpu->extra_cycles += 4;
      }
      break;
    }

    case 0xD3: // illegal
    {
      break;
    }

    // if carry flag is 0, pushes the return address PC of the next instruction onto stack, decrements SP by 2 and jumps to u16
    case 0xD4: // CALL NC, u16
    {
      uint16_t address = fetch_word(cpu);
      if (check_condition(cpu, 2))
      {
        push(cpu, cpu->pc);
        cpu->pc = address;
        cpu->extra_cycles += 12;
      }
      break;
    }

    // decrement SP by 2 and push 16 bit value of DE onto stack
    case 0xD5: // PUSH DE
    {
      push(cpu, read_r16(cpu, 1));
      break;
    }

    case 0xD6: // SUB A, u8
    {
      alu_operation(cpu, 2, fetch_byte(cpu));
      break;
    }

    // pushes current PC onto stack, decrements SP by 2 and jumps to fixed address
    case 0xD7: // RST 10h
    {
      push(cpu, cpu->pc);
      cpu->pc = 0x10;
      break;
    }

    // if carry flag is 1, pop the 16 bit address from stack into PC, increment SP by 2
    case 0xD8: // RET C
    {
      if(check_condition(cpu, 3))
      {
        cpu->pc = pop(cpu);
        cpu->extra_cycles += 12;
      }
      break;
    }

    // pops 16 bit return address from stack into PC, increments SP by 2 and enables interrupts ime = 1
    case 0xD9: // RETI  
    {
      cpu->pc = pop(cpu);
      cpu->ime = true;
      break;
    }

    // if carry flag is 1, set PC to immediate address u16
    case 0xDA: // JP C, u16
    {
      uint16_t address = fetch_word(cpu);
      if (check_condition(cpu, 3))
      {
        cpu->pc = address;
        cpu->extra_cycles += 4;
      }
      break;
    }

    case 0xDB: // illegal
    {
      break;
    }

    // if carry flag is 1 then push return address PC onto stack if, decrement SP by 2 and jump to u16
    case 0xDC: // CALL C, u16
    {
      uint16_t address = fetch_word(cpu);
      if (check_condition(cpu, 3))
      {  
        push(cpu, cpu->pc);
        cpu->pc = address;
        cpu->extra_cycles += 12;
      }
      break;
    }

    case 0xDD: // illegal
    {
      break;
    }

    case 0xDE: // SBC A, u8
    {
      alu_operation(cpu, 3, fetch_byte(cpu));
      break;
    }

    // pushes current PC into stac, decrements SP by 2 and jumps to 0x18
    case 0xDF: // RST 10
    {
      push(cpu, cpu->pc);
      cpu->pc = 0x18;
      break;
    }

    // writes value of register A to address 0xFF00 + u8
    case 0xE0: // LDH (u8), A
    {
      bus_write(cpu, 0xFF00 | fetch_byte(cpu), cpu->a);
      break;
    }

    // pops 2 bytes from stack onto HL, increment SP by 2
    case 0xE1: // POP HL
    {
      write_r16(cpu, 2, pop(cpu));
      break;
    }

    // writes value in register A to address 0xFF00 + C
    case 0xE2: // LD (C), A
    {
      bus_write(cpu, 0xFF00 | cpu->c, cpu->a);
      break;
    }

    case 0xE3: // illegal
    {
      break;
    }

    case 0xE4: // illegal
    {
      break;
    }

    // decrement SP by 2 and push 16 bit value of HL onto stack
    case 0xE5: // PUSH HL
    {
      push(cpu, read_r16(cpu, 2));
      break;
    }

    case 0xE6: // AND u8
    {
      alu_operation(cpu, 4, fetch_byte(cpu));
      break;
    }

    // push current PC to stack decrement CP by 2 and jump to 0x20
    case 0xE7: // RST 20
    {
      push(cpu, cpu->pc);
      cpu->pc = 0x20;
      break;
    }

    // adds signed 8 bit i8 to SP
    case 0xE8: // ADD SP, i8
    {
      cpu->sp = add_signed_to_stack_pointer(cpu, static_cast<int8_t>(fetch_byte(cpu)));
      break;
    }

    // loads value in HL into PC
    case 0xE9: // JP HL
    {
      cpu->pc = static_cast<uint16_t>(cpu->h) << 8 | cpu->l;
      break;
    }

    // writes the vlaue in register A to 16 bit memory address u16
    case 0xEA: // LD (u16), A
    {
      bus_write(cpu, fetch_word(cpu), cpu->a);
      break;
    }

    case 0xEB: // illegal
    {
      break;
    }

    case 0xEC: // illegal
    {
      break;
    }

    case 0xED: // illegal
    {
      break;
    }

    case 0xEE: // XOR A, u8
    {
      alu_operation(cpu, 5, fetch_byte(cpu));
      break;
    }

    // pushes current PC to stack, decrements SP by 2 and jumps to address 0x0028
    case 0xEF: // RST 28h
    {
      push(cpu, cpu->pc);
      cpu->pc = 0x28;
      break;
    }

    case 0xF0: // LD A, (FF00+u8)
    {
      cpu->a = bus_read(cpu, 0xFF00 | fetch_byte(cpu));
      break;
    }

    // pops 2 bytes from the stack into F masked with 0xF0 and increments SP by 2
    case 0xF1: // POP AF
    {
      uint16_t v = pop(cpu);
      cpu->a = v >> 8;
      cpu->f = v & 0xF0;
      break;
    }

    case 0xF2: // LD A, (FF00 + C)
    {
      cpu->a = bus_read(cpu, 0xFF00 | cpu->c);
      break;
    }

    
    case 0xF3: // DI
    {
      cpu->ime = false;
      cpu->ime_delay = 0;
      break;
    }

    case 0xF4: // illegal
    {
      break;
    }

    // decrements SP by 2 and pushes AF with lower nibble of F zeroed onto stack
    case 0xF5: // PUSH AF
    {
      push(cpu, (static_cast<uint16_t>(cpu->a) << 8 | cpu->f & 0xF0));
      break;
    }
    
    case 0xF6: // OR u8
    {
      alu_operation(cpu, 6, fetch_byte(cpu));
      break;
    }

    // pushes current PC onto stack, decrements SP by 2 and jumps to 0x0030
    case 0xF7: // RST 30
    {
      push(cpu, cpu->pc);
      cpu->pc = 0x30;
      break;
    }

    case 0xF8: // LD HL, SP + i8
    {
      uint16_t hl = add_signed_to_stack_pointer(cpu, static_cast<int8_t>(fetch_byte(cpu)));
      cpu->h = hl >> 8;
      cpu->l = hl & 0xFF;
      break;
    }

    case 0xF9: // LD SP, HL
    {
      cpu->sp = (static_cast<uint16_t>(cpu->h) << 8) | cpu->l;
      break;
    }

    case 0xFA: // LD A, (u16)
    {
      cpu->a = bus_read(cpu, fetch_word(cpu));
      break;
    }

    case 0xFB: // EI
    {
      cpu->ime_delay = 1;
      break;
    }

    case 0xFC: // illegal
    {
      break;
    }

    case 0xFD: // illegal
    {
      break;
    }
    
    case 0xFE: // CP A, u8
    {
      alu_operation(cpu, 7, fetch_byte(cpu));
      break;
    }

    // pushes current PC onto stack, decrements SP by 2 and jumps to 0x0038
    case 0xFF: // RST 38
    {
      push(cpu, cpu->pc);
      cpu->pc = 0x38;
      break;
    }
  }

  uint32_t total = OPCODE_CLOCK_CYCLES[opcode] + cpu->extra_cycles;
  if (cpu->cycles < total)
    tick_cpu(cpu, total - cpu->cycles);

  if (cpu->ime_delay > 0)
  {
    cpu->ime_delay--;
    if (cpu->ime_delay == 0)
      cpu->ime = true;
  }
}
