/**
 * @author: Parth Naik
 * ROM module for the gameboy
 * Loads ROM data separately from RAM.
 * Cartridge maps ROM data into the memory address space.
 * 
 * Memory Map
 * Start	End	Description
 * 0000	3FFF	16 KiB ROM bank 00	From cartridge, usually a fixed bank
 * 4000	7FFF	16 KiB ROM Bank 01–NN	From cartridge, switchable bank via mapper (if any)
 * 8000	9FFF	8 KiB Video RAM (VRAM)	In CGB mode, switchable bank 0/1
 * A000	BFFF	8 KiB External RAM	From cartridge, switchable bank if any
 * C000	CFFF	4 KiB Work RAM (WRAM0)	
 * D000	DFFF	4 KiB Work RAM (WRAMX)	In CGB mode, switchable bank 1–7
 * E000	FDFF	Echo RAM (mirror of C000–DDFF),	Nintendo says use of this area is prohibited.
 * FE00	FE9F	Object attribute memory (OAM)	
 * FEA0	FEFF	Not usable,	Nintendo says use of this area is prohibited.
 * FF00	FF7F	I/O Registers	
 * FF80	FFFE	High RAM (HRAM)	
 * FFFF	FFFF	Interrupt Enable register (IE)
 * 
 * for the ROM and MBCs we only need the 1st, 2nd and 4th part
 */

#include "rom.hpp"
#include <fstream>
#include <iterator>

// load ROM file into memory
bool Load_ROM(ROM *rom, const char* path)
{
  // read the file
  std::ifstream file(path, std::ios::binary);

  if (!file)
    return false;

  // load file data into ROM
  rom->data = std::vector<uint8_t>(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());

  // check if ROM is empty
  if (rom->data.empty())
    return false;

  return true;
}


// parse the rom header
bool Parse_ROM_header(ROM *rom)
{
  /**
   * address          content
   * 0x134-0x143      Game title
   * 0x0147           Cartridge type
   * 0x0148           ROM size
   * 0x0149           RAM size
   */

  if (rom->data.size() < 0x150)
    return false;

  // extract cartridge metadata
  rom->title = std::string(rom->data.begin() + 0x134, rom->data.begin() + 0x143);

  rom->cgb = (rom->data[0x143] & 0x80) != 0; // 0x80 or 0xC0 = CGB capable

  rom->cartridge_type = rom->data[0x147];

  // the header only stores the size codes not the actual size
  rom->rom_size = rom->data[0x148];
  rom->ram_size = rom->data[0x149];

  // so we have to decode the codes into actual sizes in bytes
  // decode ROM size
  if (rom->rom_size <= 8)
    rom->rom_bytes = 32768u << rom->rom_size;
  else
    return false;

  // decode RAM size
  switch (rom->ram_size)
  {
    case 0x00: rom->ram_bytes = 0; break;
    case 0x01: rom->ram_bytes = 2048; break;
    case 0x02: rom->ram_bytes = 8192; break;
    case 0x03: rom->ram_bytes = 32768; break;
    case 0x04: rom->ram_bytes = 131072; break;
    case 0x05: rom->ram_bytes = 65536; break;

    default: return false;
  }

  // check if loaded ROM matches the declared ROM size
  if (rom->data.size() != rom->rom_bytes)
    return false;

  return true;
}


// init memory bank controller
void Initialize_MBC(ROM* rom)
{
  // initialize the banking state
  rom->rom_bank = 1;
  rom->ram_bank = 0;
  rom->banking_mode = 0;
  rom->external_ram_enabled = false;

  // identify the MBC type
  switch (rom->cartridge_type)
  {
    // ROM only
    case 0x00:
      rom->mbc_type = 0;
      break;

    // MBC 1
    case 0x01:
    case 0x02:
    case 0x03:
      rom->mbc_type = 1;
      break;

    // MBC 3
    case 0x0F:
    case 0x10:
    case 0x11:
    case 0x12:
    case 0x13:
      rom->mbc_type = 3;
      break;

    default:
      rom->mbc_type = 0xFF;
      break;
  }

  // allocate cartridge RAM
  rom->ram.resize(rom->ram_bytes, 0);
}


// read from the ROM cartridge
uint8_t Read_ROM(ROM* rom, uint16_t address)
{
  /**
   * each rom bank is 0x4000 bytes = 16kb
   * offset = (bank * 0x4000) + (address % 0x4000)
   * bank * 0x4000 finds the start of the selected bank
   * address % 0x4000 finds the byte's position within that bank
   * translates the Game Boy address into an index in rom->data
   */

  uint32_t bank = 0;
  
  // fixed ROM bank (0x0000 - 0x3FFF) (1st)
  if (address < 0x4000)
  {
    if (rom->mbc_type == 1 && rom->banking_mode == 1)
      bank = static_cast<uint32_t>(rom->ram_bank) << 5;
  }

  // switchable ROM bank (2nd)
  else if (address < 0x8000)
  {
    bank = rom->rom_bank;
  }

  else
    return 0xFF;

  uint32_t offset = (bank * 0x4000) + (address & 0x3FFF);

  if (offset >= rom->data.size())
    return 0xFF;

  return rom->data[offset];
}


// handle memory bank register writes
void Write_MBC(ROM* rom, uint16_t address, uint8_t value)
{
  if (rom->mbc_type != 1 && rom->mbc_type != 3)
    return;

  // enable RAM if lower nibble is 0x0A
  if (address < 0x2000)
    rom->external_ram_enabled = (value & 0x0F) == 0x0A;

  // lower ROM bank bits
  else if (address < 0x4000)
  {
    rom->rom_bank = value & (rom->mbc_type == 3 ? 0x7F : 0x1F);

    if (rom->rom_bank == 0)
      rom->rom_bank = 1;
  }

  // upper ROM bank bits (RAM bank)
  else if (address < 0x6000)
    rom->ram_bank = (rom->mbc_type == 3) ? (value <= 0x03 ? value : 0) : (value & 0x03);

  // banking mode
  else if (address < 0x8000 && rom->mbc_type == 1)
    rom->banking_mode = value & 0x01;
}


// read cartridge RAM
uint8_t Read_cartridge_RAM(ROM* rom, uint16_t address)
{
  if (!rom->external_ram_enabled || rom->ram.empty())
    return 0xFF;

  if (address < 0xA000 || address > 0xBFFF)
    return 0xFF;

  uint32_t bank = 0;

  if (rom->mbc_type == 1 && rom->banking_mode == 1)
    bank = rom->ram_bank;

  uint32_t offset = (bank * 0x2000) + (address - 0xA000);

  if (offset >= rom->ram.size())
    return 0xFF;

  return rom->ram[offset];
}


// write cartridge RAM
void Write_cartridge_RAM(ROM* rom, uint16_t address, uint8_t value)
{
  if (!rom->external_ram_enabled || rom->ram.empty())
    return;

  if (address < 0xA000 || address > 0xBFFF)
    return;

  uint32_t bank = 0;

  if (rom->mbc_type == 1 && rom->banking_mode == 1)
    bank = rom->ram_bank;

  uint32_t offset = (bank * 0x2000) + (address - 0xA000);

  if (offset >= rom->ram.size())
    return;

  rom->ram[offset] = value;
}