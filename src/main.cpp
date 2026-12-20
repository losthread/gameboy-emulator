/**
 * @author: Parth Naik
 * Game Boy emulator entrypoint
 * 
 * Specs
 * 8 bit CPU registers
 * 4 MHz master clock and 1 MHz system clock
 * 8Kb work RAM
 * 8KB VRAM
 * 4.7cm x 4.3cm LCD, 160 x 144 resolution
 * 8 x 8 or 8 x 16 max 40 sprites per screen, 10 per line
 * 4 shades or green color
 * horizontal sync = 9 KHz vertical sync = 60 Hz
 * Sound: 4 channel with stereo output
 */

 #include <iostream>

 #include "cpu.hpp"
 #include "memory.hpp"
 #include "rom.hpp"

 int main(int argc, char* argv[]) 
 {
  if (argc < 2)
  {
    std::cerr << "Usage: gameboy <rom>\n";
    return 1;
  }

  Memory memory = {};
  ROM cartridge = {};
  Interrupt interrupt = {};
  CPU cpu = {};

  if (!Load_ROM(&cartridge, argv[1]))
  {
    std::cerr << "Failed to load ROM\n";
    return 1;
  }

  Init_memory(&memory);
  Initialize_CPU(&cpu, &memory, &interrupt);

  while (true)
  {
    Step_CPU(&cpu);
  }

  return 0;
 }