/**
 * @author: Parth Naik
 * Gameboy ROM loader header
 */

#ifndef ROM_HPP
#define ROM_HPP

#include <cstdint>
#include <string>
#include <vector>

struct ROM
{
  std::vector<uint8_t> data;
  std::vector<uint8_t> ram;

  std::string title;

  uint8_t cartridge_type;
  uint8_t rom_size;
  uint8_t ram_size;

  uint32_t rom_bytes;
  uint32_t ram_bytes;

  uint8_t mbc_type;       // memory bank controller
  uint8_t rom_bank;
  uint8_t ram_bank;
  uint8_t banking_mode;
  bool external_ram_enabled;
};

bool LoadROM(ROM* rom, const char* path);
bool ParseROMHeader(ROM* rom);

void InitMBC(ROM* rom);

uint8_t ReadROM(ROM* rom, uint16_t address);
void WriteMBC(ROM* rom, uint16_t address, uint8_t value);

uint8_t ReadCartridgeRAM(ROM* rom, uint16_t address);
void WriteCartridgeRAM(ROM* rom, uint16_t address, uint8_t value);

#endif