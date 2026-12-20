/**
 * @author: Parth Naik
 * gameboy joypad module
 */

#ifndef JOYPAD_HPP
#define JOYPAD_HPP

#include <cstdint>

struct Interrupt;

enum JoypadButton : uint8_t
{
  RIGHT = 0,
  LEFT,
  UP,
  DOWN,
  BUTTON_A,
  BUTTON_B,
  BUTTON_SELECT,
  BUTTON_START
};

struct Joypad
{
  uint8_t select;
  uint8_t buttons;
  uint8_t directions;
};

// init joypad
void Initialize_joypad(Joypad *joypad);

// read JOYP register
uint8_t Read_joypad(Joypad *joypad);

// write JOYP register
void Write_joypad(Joypad *joypad, uint8_t value);

// set button state
void Set_joypad_button(Joypad *joypad, uint8_t button, bool pressed, Interrupt *interrupt);

#endif