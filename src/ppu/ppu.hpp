/**
 * @author: Parth Naik
 * Gameboy pixel processing unit
 */

#ifndef PPU_HPP
#define PPU_HPP

#include <cstdint>

struct Interrupt;

struct PPU
{
  uint8_t vram[0x2000];
  uint8_t oam[0xA0];

  uint8_t lcdc;
  uint8_t stat;
  uint8_t scy;
  uint8_t scx;
  uint8_t ly;
  uint8_t lyc;

  uint8_t bgp;
  uint8_t obp0;
  uint8_t obp1;

  uint8_t wy;
  uint8_t wx;

  uint8_t framebuffer[144][160];

  uint16_t cycles;
  uint8_t window_line;

  bool stat_line;
};

// initialize PPU
void Initialize_PPU(PPU *ppu);

// read PPU memory and registers
uint8_t Read_PPU(PPU *ppu, uint16_t address);

// write PPU memory and registers
void Write_PPU(PPU *ppu, uint16_t address, uint8_t value, Interrupt *interrupt);

// update PPU timing and rendering
void Update_PPU(PPU *ppu, uint32_t cycles, Interrupt *interrupt);

#endif