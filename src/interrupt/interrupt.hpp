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
void Initialize_interrupt(Interrupt *interrupt);

// read interrupt registers
uint8_t Read_interrupt(Interrupt *interrupt, uint16_t address);

// write interrupt register
void Write_interrupt(Interrupt *interrupt, uint16_t address, uint8_t value);

// request an interrupt
void Request_interrupt(Interrupt *interrupt, uint8_t bit);

// check for pending interrupts
bool Has_pending_interrupt(Interrupt *interrupt);

// get the highest priority interrupt
uint16_t Get_interrupt_vector(Interrupt *interrupt);

// clear an interrupt request
void Clear_interrupt(Interrupt *interrupt, uint8_t bit);

#endif