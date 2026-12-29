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
#include "apu.hpp"

int main(int argc, char* argv[]) 
{
  if (argc < 2)
  {
    std::cerr << "Usage: gameboy <rom>\n";
    return 1;
  }

  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO))
  {
    std::cerr << "SDL_Init Error: " << SDL_GetError() << "\n";
    return 1;
  }

  // upscaled by 4x
  SDL_Window *window = SDL_CreateWindow("Game Boy", 160 * 4, 144 * 4, 0);
  if (window == nullptr)
  {
    std::cerr << "SDL_CreateWindow Error: " << SDL_GetError() << "\n";
    SDL_Quit();
    return 1;
  }

  SDL_Renderer *renderer = SDL_CreateRenderer(window, NULL);
  if (renderer == nullptr)
  {
    std::cerr << "SDL_CreateRenderer Error: " << SDL_GetError() << "\n";
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }

  // streaming texture for PPU
  SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 160, 144);

  if (texture == nullptr)
  {
    std::cerr << "SDL_CreateTexture Error: " << SDL_GetError() << "\n";
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }

  // 2 = stereo, 44100 = APU_SAMPLE_RATE
  SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, APU_SAMPLE_RATE};
  SDL_AudioStream *audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);

  if (audio == nullptr)
  {
    std::cerr << "SDL_OpenAudioDeviceStream Error: " << SDL_GetError() << "\n";
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }

  SDL_ResumeAudioStreamDevice(audio);

  // green colors
  static const uint32_t PALETTE[4] = {0xFFE0F8D0, 0xFF88C070, 0xFF346856, 0xFF081820};
  uint32_t pixels[160 * 144];
  double next_frame = SDL_GetTicks();

  PPU ppu = {};
  APU apu = {};
  Memory memory = {};
  ROM cartridge = {};
  Timer timer = {};
  Serial serial = {};
  Joypad joypad = {};
  Interrupt interrupt = {};
  CPU cpu = {};

  Initialize_PPU(&ppu);
  Initialize_APU(&apu);
  Initialize_timer(&timer);
  Initialize_serial(&serial);
  Initialize_joypad(&joypad);
  Initialize_interrupt(&interrupt);
  Initialize_CPU(&cpu, &memory, &interrupt);

  memory.ppu = &ppu;
  memory.apu = &apu;
  memory.timer = &timer;
  memory.serial = &serial;
  memory.joypad = &joypad;
  memory.rom = &cartridge;
  memory.interrupt = &interrupt;

  if (!Load_ROM(&cartridge, argv[1]) || !Parse_ROM_header(&cartridge))
  {
    std::cerr << "Failed to load ROM\n";
    return 1;
  }

  apu.cgb = cartridge.cgb;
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
      frame_cycles += cpu.double_speed ? cpu.cycles / 2 : cpu.cycles;
      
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

    // map 2 bit PPU color index to green palette
    for (uint8_t y = 0; y < 144; y++)
    {
      for (uint8_t x = 0; x < 160; x++)
      {
        pixels[y * 160 + x] = PALETTE[ppu.framebuffer[y][x] & 3];
      }
    }

    SDL_UpdateTexture(texture, nullptr, pixels, 160 * 4);
    SDL_RenderClear(renderer);
    SDL_RenderTexture(renderer, texture, nullptr, nullptr);
    SDL_RenderPresent(renderer);

    // queue this frame's audio samples
    if (apu.sample_count > 0)
    {
      // remove if queue backed up (> ~0.25s)
      if (SDL_GetAudioStreamQueued(audio) < APU_SAMPLE_RATE * 2 * (int)sizeof(float) / 4)
        SDL_PutAudioStreamData(audio, apu.buffer, apu.sample_count * 2 * sizeof(float));

      apu.sample_count = 0;
    }

    // event names
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
      if (event.type == SDL_EVENT_QUIT)
        running = false;
      else if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE)
        running = false;
      else if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP)
      {
        bool pressed = event.type == SDL_EVENT_KEY_DOWN;

        switch (event.key.key)
        {
          case SDLK_D:
          case SDLK_RIGHT:
            Set_joypad_button(&joypad, RIGHT, pressed, &interrupt);
            break;

          case SDLK_A:
          case SDLK_LEFT:
            Set_joypad_button(&joypad, LEFT, pressed, &interrupt);
            break;

          case SDLK_W:
          case SDLK_UP:
            Set_joypad_button(&joypad, UP, pressed, &interrupt);
            break;

          case SDLK_S:
          case SDLK_DOWN:
            Set_joypad_button(&joypad, DOWN, pressed, &interrupt);
            break;

          case SDLK_Z:
            Set_joypad_button(&joypad, BUTTON_A, pressed, &interrupt);
            break;

          case SDLK_X:
            Set_joypad_button(&joypad, BUTTON_B, pressed, &interrupt);
            break;

          case SDLK_RETURN:
            Set_joypad_button(&joypad, BUTTON_START, pressed, &interrupt);
            break;

          case SDLK_RSHIFT:
            Set_joypad_button(&joypad, BUTTON_SELECT, pressed, &interrupt);
            break;
        }
      }

      else if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST)
      {
        // release all
        for (uint8_t button = RIGHT; button <= BUTTON_START; button++)
        {
          Set_joypad_button(&joypad, button, false, &interrupt);
        }
      }
    }

    // pace to 59.73Hz (around 70k T cyles/frame)
    next_frame += 1000.0 / 59.73;
    uint64_t now = SDL_GetTicks();
    if (now > next_frame + 100)
      next_frame = now;
    else if (next_frame > now)
      SDL_Delay(static_cast<uint32_t>(next_frame - now));
  }

  // clear memory
  SDL_DestroyAudioStream(audio);
  SDL_DestroyTexture(texture);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();

  return 0;
}