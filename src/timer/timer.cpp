/**
 * @author: Parth Naik
 * gameboy timer module.
 * Handles the system divider and programmable timer.
 *
 * Register   Address   Purpose
 * DIV        0xFF04    Counts system clock cycles.
 * TIMA       0xFF05    Increases at a selected timer frequency.
 * TMA        0xFF06    Stores the value TIMA resets to after overflow.
 * TAC        0xFF07    Controls the timer and selects its frequency.
 */

#include "timer.hpp"

// get the timer signal based on TAC and DIV
static bool timer_signal(Timer *timer)
{
  if (!(timer->control & 0x04))
    return false;

  static const uint8_t bits[4] = {9, 3, 5, 7};

  uint8_t bit = bits[timer->control & 0x03];

  return (timer->divider & (1 << bit)) != 0;
}


// increment TIMA
static void increment_counter(Timer *timer)
{
  if (timer->reload_delay > 0)
    return;

  timer->counter++;

  // Handle TIMA overflow
  if (timer->counter == 0)
    timer->reload_delay = 4;
}


// init the timer
void Initialize_timer(Timer *timer)
{
  timer->divider = 0;
  timer->counter = 0;
  timer->modulo = 0;
  timer->control = 0;
  timer->reload_delay = 0;
}


// update timer based on CPU clock cycles
void Update_timer(Timer *timer, uint32_t cycles, uint8_t *interrupt_flags)
{
  while (cycles--)
  {
    // handle delayed TIMA reload
    if (timer->reload_delay > 0)
    {
      timer->reload_delay--;

      if (timer->reload_delay == 0)
      {
        timer->counter = timer->modulo;
        *interrupt_flags |= 0x04;
      }
    }

    // check timer signal before incrementing DIV
    bool old_signal = timer_signal(timer);

    timer->divider++;

    // detect falling edge
    bool new_signal = timer_signal(timer);

    if (old_signal && !new_signal)
      increment_counter(timer);
  }
}


// read timer registers
uint8_t Read_timer(Timer *timer, uint16_t address)
{
  switch (address)
  {
    case 0xFF04: return timer->divider >> 8;
    case 0xFF05: return timer->counter;
    case 0xFF06: return timer->modulo;
    case 0xFF07: return timer->control | 0xF8;

    default: return 0xFF;
  }
}


// write timer registers
void Write_timer(Timer *timer, uint16_t address, uint8_t value)
{
  switch (address)
  {
    case 0xFF04:
    {
      bool old_signal = timer_signal(timer);

      timer->divider = 0;

      bool new_signal = timer_signal(timer);

      if (old_signal && !new_signal)
        increment_counter(timer);

      break;
    }

    case 0xFF05:
      timer->counter = value;
      timer->reload_delay = 0;
      break;

    case 0xFF06:
      timer->modulo = value;
      break;

    case 0xFF07:
    {
      bool old_signal = timer_signal(timer);

      timer->control = value & 0x07;

      bool new_signal = timer_signal(timer);

      if (old_signal && !new_signal)
        increment_counter(timer);

      break;
    }
  }
}