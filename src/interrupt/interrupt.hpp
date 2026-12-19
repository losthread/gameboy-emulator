/**
 * @author: Parth Naik
 * handles interrupt reqs, enabling, priority and servicing
 */

#ifndef INTERRUPT_HPP
#define INTERRUPT_HPP

#include <cstdint>

struct Interrupt
{
  // IF register is interrupt flags
  // IE register is interrupt enable
  uint8_t flags;
  uint8_t enable;
};

// init interrupt registers
void InitializeInterrupt(Interrupt *interrupt);

// read interrupt registers
uint8_t ReadInterrupt(Interrupt *interrupt, uint16_t address);

// write interrupt register
void WriteInterrupt(Interrupt *interrupt, uint16_t address, uint8_t value);

// request an interrupt
void RequestInterrupt(Interrupt *interrupt, uint8_t bit);

// check for pending interrupts
bool HasPendingInterrupt(Interrupt *interrupt);

// get the highest priority interrupt
uint16_t GetInterruptVector(Interrupt *interrupt);

// clear an interrupt request
void ClearInterrupt(Interrupt *interrupt, uint8_t bit);

#endif