/**
 * @author: Parth Naik
 * Gameboy memory specs:
 * 1. 16 bit address bus capable of addressing 64KB (65,536 Bytes)
 * 2. Address range: 0x0000 to 0xFFFF
 * 3. Cartridge ROM: 0x0000 - 0x7FFF
 * 4. Video RAM (VRAM): 0x8000 - 0x9FFF
 * 5. External RAM: 0xA000 - 0xBFFF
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
void initMemory(Memory *memory)
{
  std::memset(memory->data, 0, sizeof(memory->data));
}

// read a byte from memory
uint8_t readMemory(Memory* memory, uint16_t address)
{
  return memory->data[address];
}

// write a byte to memory
void writeMemory(Memory *memory, uint16_t address, uint8_t value)
{
  memory->data[address] = value;
}