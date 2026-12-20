/**
 * @author: Parth Naik
 * gameboy serial communication module
 */

#ifndef SERIAL_HPP
#define SERIAL_HPP

#include <cstdint>

struct Interrupt;

struct Serial
{
  uint8_t data;
  uint8_t control;
  uint32_t cycles;
};

// init serial registers
void Initialize_serial(Serial *serial);

// read serial registers
uint8_t Read_serial(Serial *serial, uint16_t address);

// write serial registers
void Write_serial(Serial *serial, uint16_t address, uint8_t value);

// update serial transfer
void Update_serial(Serial *serial, uint32_t cycles, Interrupt *interrupt);

#endif