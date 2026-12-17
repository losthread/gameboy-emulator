/**
 * @author: Parth Naik
 * Gameboy ROM loader header
 */

#ifndef ROM_HPP
#define CARTRIDGE_HPP

#include <cstdint>
#include <string>
#include <vector>

struct ROM
{
  std::vector<uint8_t> data;
};

bool LoadROM(ROM *rom, const std::string &path);

#endif CARTRIDGE_HPP