/**
 * @author: Parth Naik
 * gameboy serial communication module
 * Handles serial data transfer and control
 * 
 * Register   Address   Purpose
 * SB         0xFF01    stores serial transfer data
 * SC         0xFF02    control serial transfer
 */

#include "serial.hpp"
#include "interrupt.hpp"

// init serial module
void Initialize_serial(Serial *serial)
{
  serial->data = 0;
  serial->control = 0;
  serial->cycles = 0;
}


// read serial module
uint8_t Read_serial(Serial *serial, uint16_t address)
{
  switch (address)
  {
    case 0xFF01:
      return serial->data;

    case 0xFF02:
      return serial->control | 0x7E;
  
    default:
      return 0xFF;
  }
}


// write serial module
void Write_serial(Serial *serial, uint16_t address, uint8_t value)
{
  switch (address)
  {
    case 0xFF01:
      serial->data = value;
      break;
    
    case 0xFF02:
      serial->control = value & 0x81;
      serial->cycles = 0;
      break;
  }
}


// update serial module
void Update_serial(Serial *serial, uint32_t cycles, Interrupt *interrupt)
{
  // check if transfer is active and uses internal clock
  if (!(serial->control & 0x80) || !(serial->control & 0x01))
    return;

  serial->cycles += cycles;

  // normal DMG serial transfer takes 4096 T-cycles
  if (serial->cycles >= 4096)
  {
    serial->cycles = 0;

    // complete transfer
    serial->control &= ~0x80;

    // request serial interrupt
    Request_interrupt(interrupt, 3);
  }
}