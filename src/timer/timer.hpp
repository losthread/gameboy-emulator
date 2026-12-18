
/**
 * @author: Parth Naik
 * Game Boy timer module.
 * Handles the system divider and programmable timer.
 *
 * Register Address Purpose
 * DIV   0xFF04  Counts system clock cycles.
 * TIMA  0xFF05  Increases at a selected timer frequency.
 * TMA   0xFF06  Stores the value TIMA resets to after overflow.
 * TAC   0xFF07  Controls the timer and selects its frequency.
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
void InitTimer(Timer* timer);

// Update timer based on CPU clock cycles
void UpdateTimer(Timer* timer, uint32_t cycles, uint8_t* interrupt_flags);

// Read timer registers
uint8_t ReadTimer(Timer* timer, uint16_t address);

// Write timer registers
void WriteTimer(Timer* timer, uint16_t address, uint8_t value);

#endif