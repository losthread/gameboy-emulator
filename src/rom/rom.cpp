/**
 * @author: Parth Naik
 * ROM module for the gameboy
 * Loads ROM data separately from RAM.
 * Cartridge maps ROM data into the memory address space.
 */

#include <rom.hpp>
#include <fstream>
#include <iterator>

// load ROM file into memory
bool LoadROM(ROM* rom, const char* path)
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