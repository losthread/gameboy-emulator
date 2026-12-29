/**
 * @author: Parth Naik
 * Game Boy audio processing unit (DMG 4 channels)
 *
 * Registers
 * NR10-NR14  0xFF10-0xFF14  channel 1 (square and sweep)
 * NR21-NR24  0xFF16-0xFF19  channel 2 (square)
 * NR30-NR34  0xFF1A-0xFF1E  channel 3 (wave)
 * NR41-NR44  0xFF20-0xFF23  channel 4 (noise)
 * NR50-NR52  0xFF24-0xFF26  master volume, panning, power
 * Wave RAM   0xFF30-0xFF3F  channel 3 pattern
 */

#include "apu.hpp"

#define CPU_FREQUENCY 4194304

// initalize APU
void Initialize_APU(APU *apu)
{
  *apu = {};

  // in NR52, 0x80 is APU master power on
  // upper bits reads as 1 and lower nibble are 4 channel status flags
  apu->registers[0x16] = 0x80;
}


// read APU register and wave RAM
uint8_t Read_APU(APU *apu, uint16_t address)
{
  static const uint8_t OR_MASK[0x16] = {
    0x80, 0x3F, 0x00, 0xFF, 0xBF, // NR10-14
    0xFF, 0x3F, 0x00, 0xFF, 0xBF, // NR21-24 and 0xFF15 unused
    0x7F, 0xFF, 0x9F, 0xFF, 0xBF, // NR30-34
    0xFF, 0xFF, 0x00, 0xFF, 0xBF, // NR41-44 and 0xFF1F unused
    0x00, 0x00 // NR50-51
  };

  uint8_t index = address - 0xFF10; // 0xFF10 is 0 and 0xFF3F is 0x2F

  // wave RAM
  if(address >= 0xFF30)
    return apu->registers[index];

  // NR52
  if (address == 0xFF26)
  {
    // bit 7 is power and 4-6 are always 1
    uint8_t status = (apu->registers[0x16] & 0x80 | 0x70);

    // bits 0-3 are channels 1 to 4 enabled
    if (apu->ch1.enabled)
      status |= 0x01;
    if (apu->ch2.enabled)
      status |= 0x02;
    if (apu->ch3.enabled)
      status |= 0x04;
    if (apu->ch4.enabled)
      status |= 0x08;

    return status;
  }

  return apu->registers[index] | OR_MASK[index];
}


// write APU register and wave RAM
void Write_APU(APU *apu, uint16_t address, uint8_t value)
{
  uint8_t index = address - 0xFF10;

  // NR52 (0xFF26) is power, bit 7 on/off, and bits 0-3 are read only
  if (address == 0xFF26)
  {
    bool was_on = apu->registers[0x16] & 0x80;
    bool on = value & 0x80;

    if (was_on && !on)
    {
      // power off clears NR10-NR51
      for (uint8_t i = 0; i < 0x16; i++)
        apu->registers[i] = 0;

      apu->ch1 = {};
      apu->ch2 = {};
      apu->ch3 = {};
      apu->ch4 = {};
    }

    else if (!was_on && on)
    {
      // power on restarts the frame sequencer
      apu->fs_step = 0;
      apu->fs_cycles = 0;
    }

    apu->registers[0x16] = value & 0x80;
    return;
  }

  // while powered off only wave RAM is writeable
  if (!apu->registers[0x16] & 0x80)
  {
    if (address >= 0xFF30)
      apu->registers[index] = value;
    return;
  }

  apu->registers[index] = value;

  switch (address)
  {
    // NR11: bits 6-7 duty and 0-5 length load
    case 0xFF11:
      apu->ch1.duty = value >> 6;
      apu->ch1.length = 64 - (value & 0x3F);
      break;

    // NR12: bits 3-7 dac, all zero means dac off
    case 0xFF12:
      apu->ch1.dac = (value & 0xF8) != 0;
      if (!apu->ch1.dac)
        apu->ch1.enabled = false;
      break;

    // NR14: bit 7 trigger, bit 6 length enable, bits 0-2 freq high
    case 0xFF14:
      if (value & 0x80)
      {
        SquareChannel *channel = &apu->ch1;

        channel->dac = (apu->registers[0x02] & 0xF8) != 0; // NR12 bits 3-7 zero means dac off
        channel->enabled = channel->dac;
        channel->duty = apu->registers[0x01] >> 6; // NR11 bits 6-7
        channel->freq = ((apu->registers[0x04] & 7) << 8) | apu->registers[0x03]; // 11-bit frequency
        channel->freq_timer = (2048 - channel->freq) * 4;
        channel->length_enable = apu->registers[0x04] & 0x40; // NR14 bit 6
        if (channel->length == 0)
          channel->length = 64;

        channel->envelope.volume = apu->registers[0x02] >> 4; // NR12 bits 4-7 initial volume
        channel->envelope.dir_up = apu->registers[0x02] & 0x08; // NR12 bit 3
        channel->envelope.period = apu->registers[0x02] & 7; // NR12 bits 0-2
        channel->envelope.timer = channel->envelope.period ? channel->envelope.period : 8; // 0 counts as 8

        // NR10: bits 4-6 sweep period, bit 3 negate, bits 0-2 shift
        channel->sweep_period = (apu->registers[0x00] >> 4) & 7;
        channel->sweep_negate = apu->registers[0x00] & 0x08;
        channel->sweep_shift = apu->registers[0x00] & 7;
        channel->sweep_timer = channel->sweep_period ? channel->sweep_period : 8;
        channel->sweep_shadow = channel->freq;
        channel->sweep_enabled = channel->sweep_period != 0 || channel->sweep_shift != 0;

        // overflow check on trigger when shift is not 0
        uint16_t delta = channel->sweep_shadow >> channel->sweep_shift;
        uint16_t sweep_calculation = channel->sweep_negate ? channel->sweep_shadow - delta : channel->sweep_shadow + delta;

        if (channel->sweep_shift != 0 && sweep_calculation > 2047)
          channel->enabled = false;
      }
      break;
  

    // NR21 duty and length
    case 0xFF16:
      apu->ch2.duty = value >> 6;
      apu->ch2.length = 64 - (value & 0x3F);
      break;

    // NR22: DAC and envelope
    case 0xFF17:
      apu->ch2.dac = (value & 0xF8) != 0;
      if (!apu->ch2.dac)
        apu->ch2.enabled = false;
      break;

    // NR24: trigger, length enable and freq high
    case 0xFF19:
      if (value & 0x80)
      {
        SquareChannel *channel = &apu->ch2;

        channel->dac = (apu->registers[0x07] & 0xF8) != 0;
        channel->enabled = channel->dac;
        channel->duty = apu->registers[0x06] >> 6; // NR21 bits 6-7
        channel->freq = ((apu->registers[0x09] & 7) << 8) | apu->registers[0x08];
        channel->freq_timer = (2048 - channel->freq) * 4;
        channel->length_enable = apu->registers[0x09] & 0x40;
        if (channel->length == 0)
          channel->length = 64;

        channel->envelope.volume = apu->registers[0x07] >> 4;
        channel->envelope.dir_up = apu->registers[0x07] & 0x08;
        channel->envelope.period = apu->registers[0x07] & 7;
        channel->envelope.timer = channel->envelope.period ? channel->envelope.period : 8;
      }
      break;

    // NR30: bit 7 dac enable and no volume
    case 0xFF1A:
      apu->ch3.dac = value & 0x80;
      if (!apu->ch3.dac)
        apu->ch3.enabled = false;
      break;

    // NR31: full 8 bit length load
    case 0xFF1B:
      apu->ch3.length = 256 - value;
      break;

    // NR34: trigger, length enable and freq high
    case 0xFF1E:
      if (value & 0x80)
      {
        WaveChannel *channel = &apu->ch3;

        channel->dac = apu->registers[0x0A] & 0x80; // NR30 bit 7
        channel->enabled = channel->dac;
        channel->freq = ((apu->registers[0x0E] & 7) << 8) | apu->registers[0x0D];
        channel->freq_timer = (2048 - channel->freq);
        channel->volume_code = (apu->registers[0x0C] >> 5) & 3; // NR32 bits 5-6
        channel->length_enable = apu->registers[0x0E] & 0x40;
        if (channel->length == 0)
          channel->length = 256;
        channel->pos = 0;
      }
      break;

    // NR41: only bits 0-5 length load
    case 0xFF20:
      apu->ch4.length = 64 - (value & 0x3F);
      break;

    // NR42: DAC + envelope
    case 0xFF21:
      apu->ch4.dac = (value & 0xF8) != 0;
      if (!apu->ch4.dac)
        apu->ch4.enabled = false;
      break;

    // NR44: trigger, length enable
    case 0xFF23:
      if (value & 0x80)
      {
        NoiseChannel *channel = &apu->ch4;

        channel->dac = (apu->registers[0x12] & 0xF8) != 0; // NR42 bits 3-7
        channel->enabled = channel->dac;
        channel->length_enable = apu->registers[0x14] & 0x40;
        if (channel->length == 0)
          channel->length = 64;

        channel->envelope.volume = apu->registers[0x12] >> 4;
        channel->envelope.dir_up = apu->registers[0x12] & 0x08;
        channel->envelope.period = apu->registers[0x12] & 7;
        channel->envelope.timer = channel->envelope.period ? channel->envelope.period : 8;

        channel->lfsr = 0x7FFF; // 15 bit LFSR all ones on trigger
        // NR43: bits 4-7 clock shift, bit 3 width, bits 0-2 divisor code
        channel->clock_shift = (apu->registers[0x13] >> 4) & 0x0F;
        channel->width_mode = apu->registers[0x13] & 0x08;
        channel->divisor_code = apu->registers[0x13] & 7;

        // divisor codes 1-7 = 16 * r and 0 = 8
        uint32_t div = channel->divisor_code == 0 ? 8 : channel->divisor_code * 16;
        channel->freq_timer = div << channel->clock_shift;
      }
      break;
  }
}