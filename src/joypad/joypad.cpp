/**
 * @author: Parth Naik
 * Handles button input and JOYP register
 *
 * Register   Address   Purpose
 * JOYP       0xFF00    Selects buttons and reads their states
 *
 * Buttons
 * Right    Bit 0
 * Left     Bit 1
 * Up       Bit 2
 * Down     Bit 3
 * A        Bit 4
 * B        Bit 5
 * Select   Bit 6
 * Start    Bit 7
 */

#include "joypad.hpp"
#include "interrupt.hpp"

// get the current selected btn states
static uint8_t get_button_state(Joypad* joypad)
{
  uint8_t result = 0x0F;

  // direction btns selected
  if (!(joypad->select & 0x10))
    result &= ~joypad->directions;

  // action btns selected
  if (!(joypad->select & 0x20))
    result &= ~joypad->buttons;

  return result & 0x0F;
}


// init joypad
void Initialize_joypad(Joypad* joypad)
{
  joypad->select = 0x30;
  joypad->buttons = 0;
  joypad->directions = 0;
}


// read JOYP register
uint8_t Read_joypad(Joypad* joypad)
{
  return 0xC0 | joypad->select | get_button_state(joypad);
}


// write JOYP register
void Write_joypad(Joypad* joypad, uint8_t value)
{
  joypad->select = value & 0x30;
}


// set btn state
void Set_joypad_button(Joypad* joypad, uint8_t button, bool pressed, Interrupt* interrupt)
{
  if (button > BUTTON_START)
    return;

  uint8_t old_state = get_button_state(joypad);

  // update direction btns
  if (button <= DOWN)
  {
    uint8_t mask = 1 << button;

    if (pressed)
      joypad->directions |= mask;
    else
      joypad->directions &= ~mask;
  }

  // update action btns
  else
  {
    uint8_t mask = 1 << (button - BUTTON_A);

    if (pressed)
      joypad->buttons |= mask;
    else
      joypad->buttons &= ~mask;
  }

  uint8_t new_state = get_button_state(joypad);

  // request joypad interrupt on a high to low transition
  if (old_state & ~new_state)
    Request_interrupt(interrupt, 4);
}