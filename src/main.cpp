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
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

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

  SDL_Init(SDL_INIT_VIDEO);
  SDL_Init(SDL_INIT_AUDIO);

  // upscaled by 4x
  SDL_Window *window = SDL_CreateWindow("Game Boy", 160 * 4, 144 * 4, 0);
  SDL_Renderer *renderer = SDL_CreateRenderer(window, NULL);

  if (window == nullptr)
  {
    std::cerr << "SDL_CreateWindow Error: " << SDL_GetError() << "\n";
    SDL_Quit();
    return 1;
  }

  if (renderer == nullptr)
  {
    std::cerr << "SDL_CreateRenderer Error: " << SDL_GetError() << "\n";
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }

  // streaming texture for 160x144 PPU
  SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 160, 144);

  // green colors
  static const uint32_t PALETTE[4] = {0xFFE0F8D0, 0xFF88C070, 0xFF346856, 0xFF081820};
  uint32_t pixels[160 * 144];
  uint64_t next_frame = SDL_GetTicks();

  PPU ppu = {};
  Memory memory = {};
  ROM cartridge = {};
  Timer timer = {};
  Serial serial = {};
  Joypad joypad = {};
  Interrupt interrupt = {};
  CPU cpu = {};

  Initialize_PPU(&ppu);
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

  Initialize_MBC(&cartridge);
  Initialize_memory(&memory);
  Initialize_CPU(&cpu, &memory, &interrupt);

  bool running = true;
  static bool was_active = false;
  static std::string output;

  while (running)
  {
    uint32_t frame_cycles = 0;

    // 1 gameboy frame is 154 scanlines * 456 Tcycles
    while (frame_cycles < 70224)
    {
      Step_CPU(&cpu);
      frame_cycles += cpu.cycles;
      
      // serial output for Blargg's test ROMs
      bool active = serial.control & 0x80;
      if (was_active && !active && serial.data != 0)
      {
        char ch = static_cast<char>(serial.data);
        std::cout << ch << std::flush;
        output += ch;
      }
      was_active = active;

      if (output.find("Passed") != std::string::npos || output.find("Failed") != std::string::npos)
      {
        running = false;
        break;
      }
    }

    if (!running)
      break;
  }

  return 0;
}