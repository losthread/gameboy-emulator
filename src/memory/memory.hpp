/**
 * @author: Parth Naik
 * Header for RAM module for the emulator
 */

#ifndef MEMORY_HPP
#define MEMORY_HPP

#include <cstdint>

struct Memory
{
  uint8_t data[0x10000];
};

void initMemory(Memory *memory);
uint8_t readMemory(Memory *memory, uint16_t address);
void writeMemory(Memory *memory, uint16_t address, uint8_t value);

#endif