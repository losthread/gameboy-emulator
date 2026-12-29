/**
 * @author: Parth Naik
 * Gameboy ROM loader module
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

  bool cgb;               // CGB flag

  uint8_t mbc_type;       // memory bank controller
  uint8_t rom_bank;
  uint8_t ram_bank;
  uint8_t banking_mode;
  bool external_ram_enabled;
};

// load ROM file into memory
bool Load_ROM(ROM* rom, const char* path);

// parse the rom header
bool Parse_ROM_header(ROM* rom);

// init memory bank controller
void Initialize_MBC(ROM* rom);

// read from cartridge ROM
uint8_t Read_ROM(ROM* rom, uint16_t address);

// write to cartridge ROM
void Write_MBC(ROM* rom, uint16_t address, uint8_t value);

// read cartridge RAM
uint8_t Read_cartridge_RAM(ROM* rom, uint16_t address);

// write to cartridge RAM
void Write_cartridge_RAM(ROM* rom, uint16_t address, uint8_t value);

#endif