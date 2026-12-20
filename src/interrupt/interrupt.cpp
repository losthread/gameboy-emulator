/**
 * @author: Parth Naik
 * handles interrupt reqs, enabling, priority and servicing
 * 
 * Register Address Purpose
 * IF       0xFF0F  Stores requested interrupts
 * IE       0xFFFF  Enables or disables individual interrupts
 * 
 * Interrupt bits (if these are set to 1 then an interrupt is requested):
 * VBlank   0x0040  vertical blanking interrupt
 * LCD STAT 0x0048  LCD status interrupt
 * Timer    0x0050  timer overflow interrupt
 * Serial   0x0058  serial timer interrupt
 * Joypad   0x0060  joypad input interrupt
 */

#include "interrupt.hpp"

// init the interrupts
void Initialize_interrupt(Interrupt *interrupt)
{
  interrupt->flags = 0;
  interrupt->enable = 0;
}


// read interrupt registers
uint8_t Read_interrupts(Interrupt *interrupt, uint16_t address)
{
  switch (address)
  {
    case 0xFF0F:
      return interrupt->flags | 0xE0;
      break;

    case 0xFFFF:
      return interrupt->enable | 0xE0;
    
    default:
      return 0xFF;
  }
}


// write interrupt registers
void Write_interrupt(Interrupt *interrupt, uint16_t address, uint8_t value)
{
  switch (address)
  {
    case 0xFF0F:
      interrupt->flags = value & 0x1F;
      break;

    case 0xFFFF:
      interrupt->enable = value & 0x1F;
      break;
  }
}


// request an interrupt
void Request_interrupt(Interrupt *interrupt, uint8_t bit)
{
  if (bit < 5)
    interrupt->flags |= (1 << bit);
}


// check for pending interrupts
bool Has_pending_interrupt(Interrupt *interrupt)
{
  return (interrupt->flags & interrupt->enable & 0x1F) != 0;
}


// get the highest priority interrupt vector
uint16_t Get_interrupt_vector(Interrupt *interrupt)
{
  uint8_t pending = interrupt->flags & interrupt->enable & 0x1F;

  for (uint8_t bit = 0; bit < 5; bit++)
  {
    if (pending & (1 << bit))
      return 0x40 + (bit * 8);
  }

  return 0x0000;
}


// clear an interrupt request
void Clear_interrupt(Interrupt *interrupt, uint8_t bit)
{
  if (bit < 5)
    interrupt->flags &= ~(1 << bit);
}