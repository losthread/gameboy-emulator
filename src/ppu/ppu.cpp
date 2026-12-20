/**
 * @author: Parth Naik
 * gameboy pixel processing unit
 * handles graphics, LCD timing and interrupts
 * 
 * Memory         Address            Purpose
 * VRAM           0x8000-0x9FFF      tile and map data
 * 0AM            0xFE00-0xFE9F      sprite attributes
 * 
 * Registers
 * LCDC           0xFF40             LCD control
 * STAT           0xFF41             LCD status
 * SCY            0xFF42             background Y control
 * SCX            0xFF43             background X control
 * LY             0xFF44             current scanline
 * LYC            0xFF45             scanline comparison
 * BGP            0xFF47             background palette
 * 0BP0           0xFF48             sprite palette 0
 * 0BP1           0xFF49             sprite palette 1
 * WY             0xFF4A             window Y position
 * WX             0xFF4B             window X position
 */

#include "ppu.hpp"
#include "interrupt.hpp"

// Get current LCD mode
static uint8_t get_mode(PPU *ppu)
{
  return ppu->stat & 0x03;
}


// update STAT register and req LCD interrupt
static void update_stat(PPU *ppu, Interrupt *interrupt)
{
  bool coincidence = (ppu->ly == ppu->lyc);

  if (coincidence)
    ppu->stat |= 0x04;
  else
    ppu->stat &= ~0x04;

  bool interrupt_line = false;

  if (get_mode(ppu) == 0 && (ppu->stat & 0x08))
    interrupt_line = true;

  if (get_mode(ppu) == 1 && (ppu->stat & 0x10))
    interrupt_line = true;

  if (get_mode(ppu) == 2 && (ppu->stat & 0x20))
    interrupt_line = true;

  if (coincidence && (ppu->stat & 0x40))
    interrupt_line = true;

  // req interrupt only on a rising edge
  if (interrupt_line && !ppu->stat_line)
    Request_interrupt(interrupt, 1);

  ppu->stat_line = interrupt_line;
}


// set LCD mode
static void set_mode(PPU *ppu, uint8_t mode, Interrupt *interrupt)
{
  ppu->stat = (ppu->stat & 0xFC) | (mode & 0x03);

  update_stat(ppu, interrupt);
}


// convert palette color ID into a shade
static uint8_t get_palette_color(uint8_t palette, uint8_t color)
{
  return (palette >> (color * 2)) & 0x03;
}


// get color ID from tile data
static uint8_t get_tile_color(PPU *ppu, uint16_t tile_address, uint8_t x, uint8_t y)
{
  uint8_t low = ppu->vram[tile_address + y * 2];
  uint8_t high = ppu->vram[tile_address + y * 2 + 1];

  uint8_t bit = 7 - x;

  return ((high >> bit) & 1) << 1 | ((low >> bit) & 1);
}


// get tile data address
static uint16_t get_tile_address(PPU *ppu, uint8_t tile)
{
  if (ppu->lcdc & 0x10)
    return tile * 16;

  int8_t signed_tile = static_cast<int8_t>(tile);

  return 0x1000 + signed_tile * 16;
}


// render background and window
static void render_background(PPU *ppu, uint8_t *bg_colors)
{
  bool bg_enabled = ppu->lcdc & 0x01;
  bool window_enabled = bg_enabled && (ppu->lcdc & 0x20) && ppu->ly >= ppu->wy && ppu->wx <= 166;
  bool window_drawn = false;

  for (uint16_t x = 0; x < 160; x++)
  {
    uint8_t color = 0;

    if (bg_enabled)
    {
      bool use_window = window_enabled && x >= static_cast<int>(ppu->wx) - 7;

      uint8_t pixel_x;
      uint8_t pixel_y;
      uint16_t map_address;

      if (use_window)
      {
        pixel_x = x - (ppu->wx - 7);
        pixel_y = ppu->window_line;

        map_address = (ppu->lcdc & 0x40) ? 0x1C00 : 0x1800;

        window_drawn = true;
      }
      else
      {
        pixel_x = (x + ppu->scx) & 0xFF;
        pixel_y = (ppu->ly + ppu->scy) & 0xFF;

        map_address = (ppu->lcdc & 0x08) ? 0x1C00 : 0x1800;
      }

      uint16_t tile_x = pixel_x / 8;
      uint16_t tile_y = pixel_y / 8;
      uint16_t tile_map_index = map_address + tile_y * 32 + tile_x;
      uint8_t tile = ppu->vram[tile_map_index];
      uint16_t tile_address = get_tile_address(ppu, tile);

      color = get_tile_color(ppu, tile_address, pixel_x & 7, pixel_y & 7);
    }

    bg_colors[x] = color;
    ppu->framebuffer[ppu->ly][x] = get_palette_color(ppu->bgp, color);
  }

  if (window_drawn)
    ppu->window_line++;
}


// render sprites
static void render_sprites(PPU *ppu, uint8_t *bg_colors)
{
  if (!(ppu->lcdc & 0x02))
    return;

  uint8_t sprite_height = (ppu->lcdc & 0x04) ? 16 : 8;

  uint8_t selected[10];
  uint8_t count = 0;

  // select the first ten sprites on this scanline
  for (uint8_t i = 0; i < 40 && count < 10; i++)
  {
    uint8_t y = ppu->oam[i * 4];
    int16_t top = y - 16;

    if (ppu->ly >= top && ppu->ly < top + sprite_height)
      selected[count++] = i;
  }

  for (uint16_t x = 0; x < 160; x++)
  {
    int16_t best_x = 256;
    uint8_t best_index = 0xFF;
    uint8_t best_color = 0;
    uint8_t best_flags = 0;

    for (uint8_t i = 0; i < count; i++)
    {
      uint8_t index = selected[i];

      uint8_t y = ppu->oam[index * 4];
      uint8_t sprite_x = ppu->oam[index * 4 + 1];
      uint8_t tile = ppu->oam[index * 4 + 2];
      uint8_t flags = ppu->oam[index * 4 + 3];

      int16_t left = sprite_x - 8;
      int16_t top = y - 16;

      if (x < left || x >= left + 8)
        continue;

      uint8_t pixel_x = x - left;
      uint8_t pixel_y = ppu->ly - top;

      // horizontal flip
      if (flags & 0x20)
        pixel_x = 7 - pixel_x;

      // vertical flip
      if (flags & 0x40)
        pixel_y = sprite_height - 1 - pixel_y;

      // 8x16 sprites use two tiles
      if (sprite_height == 16)
      {
        tile &= 0xFE;
        tile += pixel_y / 8;
        pixel_y %= 8;
      }

      uint16_t tile_address = tile * 16;

      uint8_t color = get_tile_color(ppu, tile_address, pixel_x, pixel_y);

      // zero is transparent
      if (color == 0)
        continue;

      // DMG sprite priority
      if (sprite_x < best_x || (sprite_x == best_x && index < best_index))
      {
        best_x = sprite_x;
        best_index = index;
        best_color = color;
        best_flags = flags;
      }
    }

    if (best_color == 0)
      continue;

    // sprite priority behind bg pixels
    if ((best_flags & 0x80) && bg_colors[x] != 0)
      continue;

    uint8_t palette = (best_flags & 0x10) ? ppu->obp1 : ppu->obp0;

    ppu->framebuffer[ppu->ly][x] = get_palette_color(palette, best_color);
  }
}


// render current scanline
static void render_scanline(PPU *ppu)
{
  if (ppu->ly >= 144)
    return;

  uint8_t bg_colors[160] = {};

  render_background(ppu, bg_colors);
  render_sprites(ppu, bg_colors);
}


// initialize PPU
void Initialize_PPU(PPU *ppu)
{
  *ppu = {};

  ppu->lcdc = 0x91;
  ppu->stat = 0;
  ppu->bgp = 0xFC;
  ppu->obp0 = 0xFF;
  ppu->obp1 = 0xFF;

  ppu->stat = 0x02;
}


// read PPU memory and registers
uint8_t Read_PPU(PPU *ppu, uint16_t address)
{
  if (address >= 0x8000 && address <= 0x9FFF)
  {
    if ((ppu->lcdc & 0x80) && get_mode(ppu) == 3)
      return 0xFF;

    return ppu->vram[address - 0x8000];
  }

  if (address >= 0xFE00 && address <= 0xFE9F)
  {
    uint8_t mode = get_mode(ppu);

    if ((ppu->lcdc & 0x80) && (mode == 2 || mode == 3))
      return 0xFF;

    return ppu->oam[address - 0xFE00];
  }

  switch (address)
  {
    case 0xFF40: return ppu->lcdc;
    case 0xFF41: return ppu->stat | 0x80;
    case 0xFF42: return ppu->scy;
    case 0xFF43: return ppu->scx;
    case 0xFF44: return ppu->ly;
    case 0xFF45: return ppu->lyc;
    case 0xFF47: return ppu->bgp;
    case 0xFF48: return ppu->obp0;
    case 0xFF49: return ppu->obp1;
    case 0xFF4A: return ppu->wy;
    case 0xFF4B: return ppu->wx;

    default: return 0xFF;
  }
}


// write PPU memory and registers
void Write_PPU(PPU *ppu, uint16_t address, uint8_t value, Interrupt *interrupt)
{
  if (address >= 0x8000 && address <= 0x9FFF)
  {
    if ((ppu->lcdc & 0x80) && get_mode(ppu) == 3)
      return;

    ppu->vram[address - 0x8000] = value;
    return;
  }

  if (address >= 0xFE00 && address <= 0xFE9F)
  {
    uint8_t mode = get_mode(ppu);

    if ((ppu->lcdc & 0x80) && (mode == 2 || mode == 3))
      return;

    ppu->oam[address - 0xFE00] = value;
    return;
  }

  switch (address)
  {
    case 0xFF40:
    {
      bool was_enabled = ppu->lcdc & 0x80;
      bool enabled = value & 0x80;

      ppu->lcdc = value;

      if (was_enabled && !enabled)
      {
        ppu->ly = 0;
        ppu->cycles = 0;
        ppu->window_line = 0;
        ppu->stat_line = false;
        ppu->stat &= 0xFC;
        update_stat(ppu, interrupt);
      }
      else if (!was_enabled && enabled)
      {
        ppu->ly = 0;
        ppu->cycles = 0;
        ppu->window_line = 0;
        ppu->stat_line = false;
        set_mode(ppu, 2, interrupt);
      }

      break;
    }

    case 0xFF41:
      ppu->stat = (ppu->stat & 0x07) | (value & 0x78);
      update_stat(ppu, interrupt);
      break;

    case 0xFF42: 
      ppu->scy = value; break;
    case 0xFF43: 
      ppu->scx = value; break;

    case 0xFF44:
      break;

    case 0xFF45:
      ppu->lyc = value;
      update_stat(ppu, interrupt);
      break;

    case 0xFF47:
      ppu->bgp = value; break;
    case 0xFF48: 
      ppu->obp0 = value; break;
    case 0xFF49: 
      ppu->obp1 = value; break;
    case 0xFF4A: 
      ppu->wy = value; break;
    case 0xFF4B: 
      ppu->wx = value; break;
  }
}


// update PPU timing and rendering
void Update_PPU(PPU *ppu, uint32_t cycles, Interrupt *interrupt)
{
  if (!(ppu->lcdc & 0x80))
    return;

  while (cycles--)
  {
    ppu->cycles++;

    switch (get_mode(ppu))
    {
      // OAM search
      case 2:
        if (ppu->cycles >= 80)
        {
          ppu->cycles = 0;
          set_mode(ppu, 3, interrupt);
        }
        break;

      // draw pixels
      case 3:
        if (ppu->cycles >= 172)
        {
          render_scanline(ppu);
          ppu->cycles = 0;
          set_mode(ppu, 0, interrupt);
        }
        break;

      // horizontal blank
      case 0:
        if (ppu->cycles >= 204)
        {
          ppu->cycles = 0;
          ppu->ly++;

          if (ppu->ly == 144)
          {
            set_mode(ppu, 1, interrupt);
            Request_interrupt(interrupt, 0);
          }
          else
            set_mode(ppu, 2, interrupt);

          update_stat(ppu, interrupt);
        }
        break;

      // vertical blank line
      case 1:
        if (ppu->cycles >= 456)
        {
          ppu->cycles = 0;
          ppu->ly++;

          if (ppu->ly > 153)
          {
            ppu->ly = 0;
            ppu->window_line = 0;
            set_mode(ppu, 2, interrupt);
          }

          update_stat(ppu, interrupt);
        }
        break;
    }
  }
}
