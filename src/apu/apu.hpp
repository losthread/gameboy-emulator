/**
 * @author: Parth Naik
 * gameboy APU module
 */

#ifndef APU_HPP
#define APU_HPP

#include <cstdint>

#define APU_SAMPLE_RATE 44100
#define APU_MAX_SAMPLES 4096

struct Envelope
{
  uint8_t volume;
  uint8_t period; // NRx2 bits 0-2
  uint8_t timer;
  bool dir_up; // NRx2 bit 3
};

struct SquareChannel
{
  bool enabled;
  bool dac; // NRx2 bits 3-7
  uint8_t duty; // NRx1 bits 6-7
  uint8_t duty_pos;
  uint16_t freq; // NRx3 + NRx4 bits 0-2, 11 bit value
  uint32_t freq_timer;
  uint16_t length;
  bool length_enable; // NRx4 bit 6
  Envelope envelope;

  // sweep (only for channel 1)
  uint8_t sweep_period; // NR10 bits 4-6
  uint8_t sweep_shift; // NR10 bits 0-2
  uint8_t sweep_timer;
  bool sweep_negate; // NR10 bit 3
  bool sweep_enabled; // period or shift nonzero at trigger
  bool sweep_negate_used; // a negate calculation happened since trigger
  uint16_t sweep_shadow; // freq before last sweep step
};

struct WaveChannel
{
  bool enabled; // NR30 bit 7
  bool dac;
  uint8_t pos; // 0-31 nibble index in wave RAM
  uint8_t volume_code; // NR32 bits 5-6 (0 = mute, 1 = 100%, 2 = 50%, 3 = 25%)
  uint16_t freq;
  uint32_t freq_timer;
  uint16_t length;
  bool length_enable;
};

struct NoiseChannel
{
  bool enabled;
  bool dac; // NR42 bits 3-7
  uint16_t lfsr; // 15 bit shift register
  uint8_t clock_shift; // NR43 bits 4-7
  uint8_t divisor_code; // NR43 bits 0-2
  bool width_mode; // NR43 bit 3
  uint32_t freq_timer;
  uint16_t length;
  bool length_enable;
  Envelope envelope;
};

struct APU
{
  // 0xFF10-0xFF3F block, wave RAM is at registers[0x20 to 0x2F]
  uint8_t registers[0x30];

  SquareChannel ch1;
  SquareChannel ch2;
  WaveChannel ch3;
  NoiseChannel ch4;

  uint16_t fs_cycles; // counts to 8192
  uint16_t fs_step; // 0-7
  uint32_t sample_accumulator; // fractional cycle accumulator for sampling
  bool cgb; // CGB mode

  // interleaved stereo float frames since last drian
  float buffer[APU_MAX_SAMPLES * 2];
  uint32_t sample_count;
};

// initalize APU
void Initialize_APU(APU *apu);

// read APU register and wave RAM
uint8_t Read_APU(APU *apu, uint16_t address);

// write APU register and wave RAM
void Write_APU(APU *apu, uint16_t address, uint8_t value);

// update APU for elapsed T cycles
void Update_APU(APU *apu, uint32_t cycles);

#endif