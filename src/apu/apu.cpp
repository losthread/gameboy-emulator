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
    0xFF, 0xFF, 0x00, 0x00, 0xBF, // NR41-44 and 0xFF1F unused
    0x00, 0x00 // NR50-51
  };

  uint8_t index = address - 0xFF10; // 0xFF10 is 0 and 0xFF3F is 0x2F

  // wave RAM
  if(address >= 0xFF30)
  {
    // while channel 3 is on: CGB returns the byte being played and DMG returns 0xFF
    if (apu->ch3.enabled)
    {
      if (apu->cgb)
        return apu->registers[0x20 + (apu->ch3.pos >> 1)];

      return 0xFF;
    }

    return apu->registers[index];
  }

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

  // unused registers 0xFF27-0xFF2F always read as 1
  if (address >= 0xFF27)
    return 0xFF;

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
  if (!(apu->registers[0x16] & 0x80))
  {
    if (address >= 0xFF30)
      apu->registers[index] = value;
    return;
  }

  // ignore unused registers 0xFF27-0xFF2F
  if (address >= 0xFF27 && address < 0xFF30)
    return;

  // while channel 3 is on, wave RAM writes go to the byte being played
  if (address >= 0xFF30 && apu->ch3.enabled)
  {
    apu->registers[0x20 + (apu->ch3.pos >> 1)] = value;
    return;
  }

  uint8_t old_value = apu->registers[index];
  apu->registers[index] = value;

  switch (address)
  {
    // NR10: bits 4-6 sweep period, bit 3 negate, bits 0-2 shift
    case 0xFF10:
      // exiting negate mode after a negate calculation disables channel 1
      if ((old_value & 0x08) && !(value & 0x08) && apu->ch1.sweep_negate_used)
        apu->ch1.enabled = false;
      break;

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

    // NR13: frequency low 8 bits, takes effect at next timer reload
    case 0xFF13:
      apu->ch1.freq = ((apu->registers[0x04] & 7) << 8) | value;
      break;

    // NR14: bit 7 trigger, bit 6 length enable, bits 0-2 freq high
    case 0xFF14:
    {
      SquareChannel *channel = &apu->ch1;
      channel->freq = ((value & 7) << 8) | apu->registers[0x03];
      bool old_length_enable = channel->length_enable;
      bool reloaded = false;
      channel->length_enable = value & 0x40; // NR14 bit 6
      // enabling length in the first half of a length period clocks it once
      if (!old_length_enable && channel->length_enable && (apu->fs_step & 1) && channel->length > 0)
      {
        if (--channel->length == 0)
          channel->enabled = false;
      }

      if (value & 0x80)
      {
        channel->dac = (apu->registers[0x02] & 0xF8) != 0; // NR12 bits 3-7 zero means dac off
        channel->enabled = channel->dac;
        channel->duty = apu->registers[0x01] >> 6; // NR11 bits 6-7
        channel->freq = ((apu->registers[0x04] & 7) << 8) | apu->registers[0x03]; // 11-bit frequency
        channel->freq_timer = (2048 - channel->freq) * 4;
        if (channel->length == 0)
        {
          channel->length = 64;
          reloaded = true;
        }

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
        channel->sweep_negate_used = false;

        // overflow check on trigger when shift is not 0
        uint16_t delta = channel->sweep_shadow >> channel->sweep_shift;
        uint16_t sweep_calculation = channel->sweep_negate ? channel->sweep_shadow - delta : channel->sweep_shadow + delta;

        if (channel->sweep_shift != 0)
        {
          if (channel->sweep_negate)
            channel->sweep_negate_used = true;

          if (sweep_calculation > 2047)
            channel->enabled = false;
        }
      }

      // trigger that unfreezes an enabled length clocks it once
      if ((value & 0x80) && reloaded && channel->length_enable && (apu->fs_step & 1) && channel->length > 0)
      {
        if (--channel->length == 0)
          channel->enabled = false;
      }
      break;
    }
  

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

    // NR23: frequency low 8 bits
    case 0xFF18:
      apu->ch2.freq = ((apu->registers[0x09] & 7) << 8) | value;
      break;

    // NR24: trigger, length enable and freq high
    case 0xFF19:
    {
      SquareChannel *channel = &apu->ch2;
      channel->freq = ((value & 7) << 8) | apu->registers[0x08];
      bool old_length_enable = channel->length_enable;
      bool reloaded = false;
      channel->length_enable = value & 0x40;
      // enabling length in the first half of a length period clocks it once
      if (!old_length_enable && channel->length_enable && (apu->fs_step & 1) && channel->length > 0)
      {
        if (--channel->length == 0)
          channel->enabled = false;
      }

      if (value & 0x80)
      {
        channel->dac = (apu->registers[0x07] & 0xF8) != 0;
        channel->enabled = channel->dac;
        channel->duty = apu->registers[0x06] >> 6; // NR21 bits 6-7
        channel->freq = ((apu->registers[0x09] & 7) << 8) | apu->registers[0x08];
        channel->freq_timer = (2048 - channel->freq) * 4;
        if (channel->length == 0)
        {
          channel->length = 64;
          reloaded = true;
        }

        channel->envelope.volume = apu->registers[0x07] >> 4;
        channel->envelope.dir_up = apu->registers[0x07] & 0x08;
        channel->envelope.period = apu->registers[0x07] & 7;
        channel->envelope.timer = channel->envelope.period ? channel->envelope.period : 8;
      }

      // trigger that unfreezes an enabled length clocks it once
      if ((value & 0x80) && reloaded && channel->length_enable && (apu->fs_step & 1) && channel->length > 0)
      {
        if (--channel->length == 0)
          channel->enabled = false;
      }
      break;
    }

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

    // NR33: frequency low 8 bits
    case 0xFF1D:
      apu->ch3.freq = ((apu->registers[0x0E] & 7) << 8) | value;
      break;

    // NR34: trigger, length enable and freq high
    case 0xFF1E:
    {
      WaveChannel *channel = &apu->ch3;
      channel->freq = ((value & 7) << 8) | apu->registers[0x0D];
      bool old_length_enable = channel->length_enable;
      bool reloaded = false;
      channel->length_enable = value & 0x40;
      // enabling length in the first half of a length period clocks it once
      if (!old_length_enable && channel->length_enable && (apu->fs_step & 1) && channel->length > 0)
      {
        if (--channel->length == 0)
          channel->enabled = false;
      }

      if (value & 0x80)
      {
        channel->dac = apu->registers[0x0A] & 0x80; // NR30 bit 7
        channel->enabled = channel->dac;
        channel->freq = ((apu->registers[0x0E] & 7) << 8) | apu->registers[0x0D];
        // 32 nibbles per period
        channel->freq_timer = (2048 - channel->freq) * 2 + 6;
        channel->volume_code = (apu->registers[0x0C] >> 5) & 3; // NR32 bits 5-6
        if (channel->length == 0)
        {
          channel->length = 256;
          reloaded = true;
        }
        channel->pos = 0;
      }

      // trigger that unfreezes an enabled length clocks it once
      if ((value & 0x80) && reloaded && channel->length_enable && (apu->fs_step & 1) && channel->length > 0)
      {
        if (--channel->length == 0)
          channel->enabled = false;
      }
      break;
    }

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
    {
      NoiseChannel *channel = &apu->ch4;
      bool old_length_enable = channel->length_enable;
      bool reloaded = false;
      channel->length_enable = value & 0x40;
      // enabling length in the first half of a length period clocks it once
      if (!old_length_enable && channel->length_enable && (apu->fs_step & 1) && channel->length > 0)
      {
        if (--channel->length == 0)
          channel->enabled = false;
      }

      if (value & 0x80)
      {
        channel->dac = (apu->registers[0x11] & 0xF8) != 0; // NR42 bits 3-7
        channel->enabled = channel->dac;
        if (channel->length == 0)
        {
          channel->length = 64;
          reloaded = true;
        }

        channel->envelope.volume = apu->registers[0x11] >> 4;
        channel->envelope.dir_up = apu->registers[0x11] & 0x08;
        channel->envelope.period = apu->registers[0x11] & 7;
        channel->envelope.timer = channel->envelope.period ? channel->envelope.period : 8;

        channel->lfsr = 0x7FFF; // 15 bit LFSR all ones on trigger
        // NR43: bits 4-7 clock shift, bit 3 width, bits 0-2 divisor code
        channel->clock_shift = (apu->registers[0x12] >> 4) & 0x0F;
        channel->width_mode = apu->registers[0x12] & 0x08;
        channel->divisor_code = apu->registers[0x12] & 7;

        // divisor codes 1-7 = 16 * r and 0 = 8
        uint32_t div = channel->divisor_code == 0 ? 8 : channel->divisor_code * 16;
        channel->freq_timer = div << channel->clock_shift;
      }

      // trigger that un-freezes an enabled length clocks it once
      if ((value & 0x80) && reloaded && channel->length_enable && (apu->fs_step & 1) && channel->length > 0)
      {
        if (--channel->length == 0)
          channel->enabled = false;
      }
      break;
    }
  }
}


// update APU for elapsed T cycles
void Update_APU(APU *apu, uint32_t cycles)
{
  // 8-step duty waveforms
  // index is position in the 1/8 period
  static const uint8_t DUTY_TABLE[4][8] = {
    {0, 0, 0, 0, 0, 0, 0, 1}, // 12.5%
    {1, 0, 0, 0, 0, 0, 0, 1}, // 25%
    {1, 0, 0, 0, 0, 1, 1, 1}, // 50%
    {0, 1, 1, 1, 1, 1, 1, 0}, // 75%
  };

  // NR52 bit 7 is master power
  if (!(apu->registers[0x16] & 0x80))
    return;

  // one iteration per t cycle
  while (cycles--)
  {
    // 512Hz frame sequencer
    if (++apu->fs_cycles >= 8192)
    {
      apu->fs_cycles = 0;

      switch (apu->fs_step)
      {
        case 0:
        case 2:
        case 4:
        case 6:
          if (apu->ch1.length_enable && apu->ch1.length > 0 && --apu->ch1.length == 0)
            apu->ch1.enabled = false;
          if (apu->ch2.length_enable && apu->ch2.length > 0 && --apu->ch2.length == 0)
            apu->ch2.enabled = false;
          if (apu->ch3.length_enable && apu->ch3.length > 0 && --apu->ch3.length == 0)
            apu->ch3.enabled = false;
          if (apu->ch4.length_enable && apu->ch4.length > 0 && --apu->ch4.length == 0)
            apu->ch4.enabled = false;

          // sweep clocks NR10
          if (apu->fs_step == 2 || apu->fs_step == 6)
          {
            SquareChannel *channel = &apu->ch1;

            // sweep enabled state is latched at trigger but NR10 values are live
            if (channel->sweep_enabled && --channel->sweep_timer == 0)
            {
              uint8_t sweep_period = (apu->registers[0x00] >> 4) & 7;
              uint8_t sweep_shift = apu->registers[0x00] & 7;
              bool sweep_negate = apu->registers[0x00] & 0x08;

              // period 0 ticks at 8 but no sweep
              channel->sweep_timer = sweep_period ? sweep_period : 8;

              if (sweep_period != 0)
              {
                uint16_t delta = channel->sweep_shadow >> sweep_shift;
                uint16_t freq = sweep_negate ? channel->sweep_shadow - delta : channel->sweep_shadow + delta;

                if (sweep_negate)
                  channel->sweep_negate_used = true;

                if (freq > 2047)
                  channel->enabled = false;
                else if (sweep_shift != 0)
                {
                  channel->sweep_shadow = freq;
                  channel->freq = freq;

                  // write the new frequency back into NR13/NR14
                  apu->registers[0x03] = freq & 0xFF;
                  apu->registers[0x04] = (apu->registers[0x04] & 0xF8) | ((freq >> 8) & 7);

                  // second overflow check with the new frequency
                  uint16_t next_delta = channel->sweep_shadow >> sweep_shift;
                  uint16_t next = sweep_negate ? channel->sweep_shadow - next_delta : channel->sweep_shadow + next_delta;

                  if (next > 2047)
                    channel->enabled = false;
                }
              }
            }
          }
          break;

        case 7:
        {
          Envelope *envelopes[3] = {&apu->ch1.envelope, &apu->ch2.envelope, &apu->ch4.envelope};

          for (Envelope *e : envelopes)
          {
            if (e->period == 0)
              continue;

            if (--e->timer == 0)
            {
              e->timer = e->period;

              if (e->dir_up)
              {
                if (e->volume < 15)
                  e->volume++;
              }
              else if (e->volume > 0)
                e->volume--;
            }
          }
          break;
        }
      }
      apu->fs_step = (apu->fs_step + 1) & 7;
    }

    // channel timers
    // square: one duty step is 1/8th of a period
    if (apu->ch1.enabled && --apu->ch1.freq_timer == 0)
    {
      apu->ch1.freq_timer = (2048 - apu->ch1.freq) * 4;
      apu->ch1.duty_pos = (apu->ch1.duty_pos + 1) & 7;
    }

    if (apu->ch2.enabled && --apu->ch2.freq_timer == 0)
    {
      apu->ch2.freq_timer = (2048 - apu->ch2.freq) * 4;
      apu->ch2.duty_pos = (apu->ch2.duty_pos + 1) & 7;
    }

    // wave: 32 nibbles per period
    if (apu->ch3.enabled && --apu->ch3.freq_timer == 0)
    {
      apu->ch3.freq_timer = (2048 - apu->ch3.freq) * 2;
      apu->ch3.pos = (apu->ch3.pos + 1) & 31;
    }

    // noise: period = divisor << clock_shift
    if (apu->ch4.enabled && --apu->ch4.freq_timer == 0)
    {
      uint32_t div = apu->ch4.divisor_code == 0 ? 8 : apu->ch4.divisor_code * 16;
      apu->ch4.freq_timer = div << apu->ch4.clock_shift;

      uint16_t x = (apu->ch4.lfsr ^ (apu->ch4.lfsr >> 1)) & 1;
      apu->ch4.lfsr = (apu->ch4.lfsr >> 1) | (x << 14);

      if (apu->ch4.width_mode)
        apu->ch4.lfsr = (apu->ch4.lfsr & ~(1 << 6)) | (x << 6);
    }

    // ticks back to 44100Hz
    apu->sample_accumulator += APU_SAMPLE_RATE;

    if (apu->sample_accumulator < CPU_FREQUENCY)
      continue;
    
    apu->sample_accumulator -= CPU_FREQUENCY;

    if (apu->sample_count >= APU_MAX_SAMPLES)
      continue;

    float ch[4] = {0.0f, 0.0f, 0.0f, 0.0f};

    if (apu->ch1.enabled && apu->ch1.dac)
      ch[0] = (DUTY_TABLE[apu->ch1.duty][apu->ch1.duty_pos] ? apu->ch1.envelope.volume : 0) / 7.5f - 1.0f;

    if (apu->ch2.enabled && apu->ch2.dac)
      ch[1] = (DUTY_TABLE[apu->ch2.duty][apu->ch2.duty_pos] ? apu->ch2.envelope.volume : 0) / 7.5f - 1.0f;

    // volume_code 0 means mute
    if (apu->ch3.enabled && apu->ch3.dac && apu->ch3.volume_code != 0)
    {
      // wave RAM = registers[0x20 to 0x2F] 
      // even pos = high nibble
      uint8_t byte = apu->registers[0x20 + (apu->ch3.pos >> 1)];
      uint8_t sample = (apu->ch3.pos & 1) ? (byte & 0x0F) : (byte >> 4);

      // NR32: 2 = 50%, 3 = 25%, 1 = 100%
      if (apu->ch3.volume_code == 2)
        sample >>= 1;
      else if (apu->ch3.volume_code == 3)
        sample >>= 2;

      ch[2] = sample / 7.5f - 1.0f;
    }

    if (apu->ch4.enabled && apu->ch4.dac)
      ch[3] = ((apu->ch4.lfsr & 1) ? 0 : apu->ch4.envelope.volume) / 7.5f - 1.0f; // output is inverted bit 0

    uint8_t pan = apu->registers[0x15]; // NR51: bits 4-7 left ch1-4, bits 0-3 right ch1-4
    uint8_t vol = apu->registers[0x14]; // NR50: bits 4-6 left vol, bits 0-3 right vol

    float left = 0.0f;
    float right = 0.0f;

    for (uint8_t i = 0; i < 4; i++)
    {
      if (pan & (0x10 << i))
        left += ch[i];
      if (pan & (0x01 << i))
        right += ch[i];
    }

    // NR50 volume 0-7 -> (vol+1)/8
    left *= (((vol >> 4) & 7) + 1) / 64.0f;
    right *= ((vol & 7) + 1) / 64.0f;

    apu->buffer[apu->sample_count * 2] = left;
    apu->buffer[apu->sample_count * 2 + 1] = right;
    apu->sample_count++;
  }
}