/**
 * @author: Parth Naik
 * Game Boy timer module.
 */

#ifndef TIMER_HPP
#define TIMER_HPP

#include <cstdint>

struct Timer
{
  uint16_t divider;
  uint8_t counter;
  uint8_t modulo;
  uint8_t control;
  uint8_t reload_delay;
};

// Initialize the timer
void Initialize_timer(Timer *timer);

// Update timer based on CPU clock cycles
void Update_timer(Timer *timer, uint32_t cycles, uint8_t *interrupt_flags);

// Read timer registers
uint8_t Read_timer(Timer *timer, uint16_t address);

// Write timer registers
void Write_timer(Timer *timer, uint16_t address, uint8_t value);

#endif