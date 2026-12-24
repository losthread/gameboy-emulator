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
 #include <string>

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

  PPU ppu = {};
  Memory memory = {};
  ROM cartridge = {};
  Timer timer = {};
  Serial serial = {};
  Joypad joypad = {};
  Interrupt interrupt = {};
  CPU cpu = {};

  Initialize_PPU(&ppu);
  Initialize_memory(&memory);
  Initialize_MBC(&cartridge);
  Initialize_timer(&timer);
  Initialize_serial(&serial);
  Initialize_joypad(&joypad);
  Initialize_interrupt(&interrupt);
  Initialize_CPU(&cpu, &memory, &interrupt);

  memory.ppu = &ppu;
  memory.timer = &timer;
  memory.serial = &serial;
  memory.joypad = &joypad;
  memory.rom = &cartridge;
  memory.interrupt = &interrupt;

  if (!Load_ROM(&cartridge, argv[1]))
  {
    std::cerr << "Failed to load ROM\n";
    return 1;
  }

  Initialize_memory(&memory);
  Initialize_CPU(&cpu, &memory, &interrupt);

  while (true)
  {
    Step_CPU(&cpu); // cycles += 4
    uint32_t c = cpu.cycles;
    cpu.cycles = 0;
    Update_timer(&timer, c, &interrupt.flags); // check arg type
    Update_PPU(&ppu, c, &interrupt);
    Update_serial(&serial, c, &interrupt);

    static bool was_active = false;
    static std::string output;
    bool active = serial.control & 0x80;
    if (was_active && !active && serial.data != 0)
    {
      char ch = static_cast<char>(serial.data);
      std::cout << ch << std::flush;
      output += ch;
    }
    was_active = active;

    if (output.find("Passed") != std::string::npos || output.find("Failed") != std::string::npos)
      break;
  }

  return 0;
 }