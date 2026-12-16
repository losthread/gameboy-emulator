/**
 * @author: Parth Naik
 * Game Boy emulator entrypoint
 */

 #include <iostream>

 #include <cpu.hpp>
 #include <memory.hpp>
 #include <cartridge.hpp>

 int main(int argc, char* argv[]) 
 {
  if (argc < 2)
  {
    std::cerr << "Usage: gameboy <rom>\n";
    return 1;
  }

  Memory memory = {};
  Cartridge cartridge = {};
  CPU cpu = {};

  if (!loadCartridge(&cartridge, argv[i]))
  {
    std::cerr << "Failed to load ROM\n";
    return 1;
  }

  initMemory(&memory, &cartridge);
  initCPU(&cpu, &memory);

  while (true)
  {
    cpuStep(&cpu);
  }

  return 0;
 }