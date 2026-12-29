/**
 * @author: Parth Naik
 * Gameboy memory specs:
 * 1. 16 bit address bus capable of addressing 64KB (65,536 Bytes)
 * 2. Address range: 0x0000 to 0xFFFF
 * 3. Cartridge ROM: 0x0000 - 0x7FFF
 * 4. Video RAM (VRAM): 0x8000 - 0x9FFF
 * 5. Cartridge RAM: 0xA000 - 0xBFFF
 * 6. Work RAM (WRAM): 0xC000 - 0xDFFF
 * 7. Echo RAM: 0xE000 - 0xFDFF
 * 8. Object Attribute Memory (OAM): 0xFE00 - 0xFE9F
 * 9. I/O Registers: 0xFF00 - 0xFF7F
 * 10. High RAM (HRAM): 0xFF80 - 0xFFFE
 * 11. Interrupt Enable Register: 0xFFFF
 */

#include <memory.hpp>
#include <cstring>

// initialize memory
void Initialize_memory(Memory *memory)
{
  std::memset(memory->data, 0, sizeof(memory->data));
  memory->key1 = 0;
}


// read a byte from memory
uint8_t Read_memory(Memory *memory, uint16_t address)
{
  // cartridge ROM
  if (address <= 0x7FFF)
    return Read_ROM(memory->rom, address);

  // VRAM
  if (address <= 0x9FFF)
    return Read_PPU(memory->ppu, address);

  // cartridge RAM
  if (address <= 0xBFFF)
    return Read_cartridge_RAM(memory->rom, address);

  /**
   * WRAM and echo RAM
   * since WRAM is just normal 8Kb memory and echo RAM is just its mirror
   * and its not a part of any other hardware component either so no separate module for it (same for OAM)
   */
  // WRAM
  if (address <= 0xDFFF)
    return memory->data[address];

  if (address <= 0xFDFF)
    return memory->data[address - 0x2000];

  // OAM
  if (address <= 0xFE9F)
    return Read_PPU(memory->ppu, address);

  // unusable memory
  if (address <= 0xFEFF)
    return 0xFF;

  // I/O registers
  if (address <= 0xFF7F)
  {
    if (address <= 0xFF00)  
      return Read_joypad(memory->joypad);
    if (address <= 0xFF02)  
      return Read_serial(memory->serial, address);
    if (address <= 0xFF07)
      return Read_timer(memory->timer, address);
    if (address == 0xFF0F) 
      return Read_interrupt(memory->interrupt, address);
    if (address >= 0xFF10 && address <= 0xFF3F)
      return Read_APU(memory->apu, address);
    if (address >= 0xFF40 && address <= 0xFF4B)
      return Read_PPU(memory->ppu, address);

    // CGB KEY1: bit 7 has current speed, bit 0 has switch armed, others read 1
    if (address == 0xFF4D)
      return memory->rom->cgb ? ((memory->key1 & 0x81) | 0x7E) : 0xFF;

    return 0xFF;
  }

  // HRAM
  if (address <= 0xFFFE)
    return memory->data[address];

  // IE
  return Read_interrupt(memory->interrupt, address);
}


// write a byte to memory
void Write_memory(Memory *memory, uint16_t address, uint8_t value)
{
  // cartridge ROM / MBC registers
  if (address <= 0x7FFF)
  {
    Write_MBC(memory->rom, address, value);
    return;
  }

  // VRAM
  if (address <= 0x9FFF)
  {
    Write_PPU(memory->ppu, address, value, memory->interrupt);
    return;
  }

  // cartridge RAM
  if (address <= 0xBFFF)
  {
    Write_cartridge_RAM(memory->rom, address, value);
    return;
  }

  // WRAM
  if (address <= 0xDFFF)
  {
    memory->data[address] = value;
    return;
  }

  // Echo RAM
  if (address <= 0xFDFF)
  {
    memory->data[address - 0x2000] = value;
    return;
  }

  // OAM
  if (address <= 0xFE9F)
  {
    Write_PPU(memory->ppu, address, value, memory->interrupt);
    return;
  }

  // Unusable memory
  if (address <= 0xFEFF)
    return;

  // I/O registers, HRAM and IE
  if (address <= 0xFF7F)
  {
    if (address <= 0xFF00)  
    {
      Write_joypad(memory->joypad, value);
      return;
    }
    if (address <= 0xFF02)  
    {
      Write_serial(memory->serial, address, value);
      return;
    }
    if (address <= 0xFF07)
    {
      Write_timer(memory->timer, address, value);
      return;
    }
    if (address == 0xFF0F) 
    {
      Write_interrupt(memory->interrupt, address, value);
      return;
    }
    if (address >= 0xFF10 && address <= 0xFF3F)
    {
      Write_APU(memory->apu, address, value);
      return;
    }
    if (address == 0xFF46)
    {
      // OAM DMA: copy 160 bytes from value << 8 into OAM
      uint16_t source = value << 8;
      for (uint16_t i = 0; i < 0xA0; i++)
        memory->ppu->oam[i] = Read_memory(memory, source + i);
      return;
    }
    if (address >= 0xFF40 && address <= 0xFF4B)
    {
      Write_PPU(memory->ppu, address, value, memory->interrupt);
      return;
    }
    if (address == 0xFF4D)
    {
      if (memory->rom->cgb)
        memory->key1 = value & 0x01;
      return;
    }
  }

  // HRAM
  if (address <= 0xFFFE)
  {
    memory->data[address] = value;
    return;
  }

  // IE
  Write_interrupt(memory->interrupt, address, value);
}


// advance timer, PPU and serial for elapsed T-cycles
void Tick_memory(Memory *memory, uint32_t cycles, bool double_speed)
{
  // in double speed DIV/timer run at 2x, but PPU, serial and APU stay at real-time speed
  uint32_t slow_cycles = double_speed ? cycles / 2 : cycles;

  Update_timer(memory->timer, cycles, &memory->interrupt->flags);
  Update_PPU(memory->ppu, slow_cycles, memory->interrupt);
  Update_serial(memory->serial, slow_cycles, memory->interrupt);
  Update_APU(memory->apu, slow_cycles);
}