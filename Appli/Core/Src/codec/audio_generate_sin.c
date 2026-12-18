#include "audio_generate_sin.h"
#include "string.h"
#include <math.h>
#include "logger.h"

static uint32_t phase_inc_ch1;
static uint32_t phase_inc_ch2;

static int16_t sin_table_base[WAVE_TABLE_SIZE];
static int16_t sin_table[WAVE_TABLE_SIZE];
static uint32_t phase_acc_ch1 = 0;
static uint32_t phase_acc_ch2 = 0;
static uint32_t fade_in_sample;
static uint32_t fade_in_step;
static uint32_t fade_out_sample;
static uint32_t fade_out_step;
static uint32_t fade_stop_step;
//interval_timer_t interval_timer;
inc_data_t inc_data;

static inline int32_t fade_gain (uint64_t sample_idx, uint32_t step);
static void apply_fade (int16_t *left, int16_t *right, int32_t gain);
static void generate_sample (uint8_t *buffer,
			     uint32_t idx,
			     int16_t left,
			     int16_t right);
static void update_phase_and_increment (void);
static bool handle_ramp_transition (uint8_t *buffer,
				    Audio_Player_t *player,
				    uint32_t samples_per_channel,
				    uint32_t current_sample_in_buffer);
static void init_tone (ToneMode_t mode,
		       uint32_t inc1,
		       uint32_t inc2,
		       uint32_t inc3,
		       uint32_t param1,
		       uint32_t param2);

void audio_init_sin_table(void)
{
  for (int i = 0; i < WAVE_TABLE_SIZE; i++)
  {
    sin_table_base[i] = (int16_t)(sinf(M_TWOPI * i / WAVE_TABLE_SIZE) * 32767.0f);
  }
  memcpy(sin_table, sin_table_base, sizeof(sin_table));
}

void audio_set_volume(uint8_t value)
{
  static uint8_t v = 0;
  if (value > MAX_VOLUME_PLAYBACK) value = MAX_VOLUME_PLAYBACK;
  if (v == value) return;
  v = value;

  for (int i = 0; i < WAVE_TABLE_SIZE; i++)
  {
    sin_table[i] = (int16_t)(((int32_t)sin_table_base[i] * value) / 150);
  }
}

void audio_generate_sine (Audio_Player_t *player,
                          uint8_t *buffer,
                          uint32_t samples_per_channel)
{
  for (uint32_t i = 0; i < samples_per_channel; i++)
  {
    uint32_t buffer_idx = i * 4;

    uint32_t index_ch1 = (phase_acc_ch1 >> 22) & (WAVE_TABLE_SIZE - 1);
    uint32_t index_ch2 = (phase_acc_ch2 >> 22) & (WAVE_TABLE_SIZE - 1);

    int16_t sample_left  = sin_table[index_ch1];
    int16_t sample_right = sin_table[index_ch2];

    inc_data.total_samples_generated++;

    int32_t gain = 32767;

    if (inc_data.total_samples_generated < fade_in_sample)
    {
      gain = fade_gain(inc_data.total_samples_generated, fade_in_step);
    }
    else if (inc_data.total_samples_generated > inc_data.duration - fade_out_sample)
    {
      if (inc_data.total_samples_generated >= inc_data.duration)
      {
        uint32_t bytes_to_clear = (samples_per_channel - i) * 4;
        if (bytes_to_clear > 0)
          memset(buffer + buffer_idx, 0, bytes_to_clear);
        player->duration = 100;
        player->is_prepare_stoped = true;
        player->is_fade_stoped = true;
        return;
      }
      gain = fade_gain(inc_data.duration - inc_data.total_samples_generated,
                       fade_out_step);
    }

    if (inc_data.fade_stop)
    {
      if (inc_data.total_samples_generated >= inc_data.total_samples_fade)
      {
        uint32_t bytes_to_clear = (samples_per_channel - i) * 4;
        if (bytes_to_clear > 0)
          memset(buffer + buffer_idx, 0, bytes_to_clear);
        player->duration = 100;
        player->is_prepare_stoped = true;
        player->is_fade_stoped = true;
        return;
      }

      int32_t fg = fade_gain(inc_data.total_samples_fade - inc_data.total_samples_generated,
			     fade_stop_step);
      gain = (int32_t)(((int64_t)gain * fg) >> 15);
    }

    apply_fade(&sample_left, &sample_right, gain);

    generate_sample(buffer, buffer_idx, sample_left, sample_right);

    update_phase_and_increment();

    if (handle_ramp_transition(buffer, player, samples_per_channel, i))
      return;
  }

  player->duration = (inc_data.total_samples_generated * 100ULL) / inc_data.duration;
}

void init_generation (SinTask_t sinus)
{
//	memset(&interval_timer, 0, sizeof(interval_timer));
//	interval_timer.current_step = 0;
//	interval_timer.step_start_tick = osKernelGetTickCount();
  fade_in_sample = FADE_IN_SAMPLE;
  fade_in_step = FADE_IN_STEP;
  fade_out_sample = FADE_OUT_SAMPLE;
  fade_out_step = FADE_OUT_STEP;
  fade_stop_step = FADE_OUT_STEP;

  switch (sinus)
  {
    case SINUS_420HZ_120S:
      init_tone(TONE_MODE_CONSTANT, PHASE_INC_420, PHASE_INC_420, 0, 120000, 0);
      break;
    case SINUS_1000HZ_120S:
      init_tone(TONE_MODE_CONSTANT, PHASE_INC_1000, PHASE_INC_1000, 0, 120000, 0);
      break;
    case SINUS_1020HZ_120S:
      init_tone(TONE_MODE_CONSTANT, PHASE_INC_1020, PHASE_INC_1020, 0, 120000, 0);
      break;
    case SINUS_20000HZ_120S:
      init_tone(TONE_MODE_CONSTANT, PHASE_INC_20000, PHASE_INC_20000, 0, 120000, 0);
      break;
    case SINUS_856HZ_60S:
      init_tone(TONE_MODE_CONSTANT, PHASE_INC_856, PHASE_INC_856, 0, 60000, 0);
      break;
    case SINUS_836HZ_856HZ_60S:
      init_tone(TONE_MODE_CYCLE, PHASE_INC_836, PHASE_INC_856, PHASE_INC_836, 3000, 54000);
      break;

    case SINUS_CHEMICAL_90S:
      init_tone(TONE_MODE_CYCLE, PHASE_INC_480, PHASE_INC_1022, PHASE_INC_560, 1000, 88000);
      break;
    case SINUS_ALL_CLEAR_60S:
      init_tone(TONE_MODE_CYCLE, PHASE_INC_480, PHASE_INC_836, 0, 2700, 54600);
      break;
    case SINUS_ALL_CLEAR_120S:
      init_tone(TONE_MODE_CYCLE, PHASE_INC_480, PHASE_INC_836, 0, 2700, 114600);
      break;
    case SINUS_REGULAR_120S:
      init_tone(TONE_MODE_CYCLE, PHASE_INC_480, PHASE_INC_1022, PHASE_INC_580, 5400, 84600);
      break;

    case SINUS_400HZ_800HZ_1_5S_60S:
      init_tone(TONE_MODE_CYCLE_NORAMP, PHASE_INC_400, PHASE_INC_800, 0, 1500, 56000);
      break;
    case SINUS_400HZ_800HZ_3S_60S:
      init_tone(TONE_MODE_CYCLE_NORAMP, PHASE_INC_400, PHASE_INC_800, 0, 3000, 54000);
      break;
    case SINUS_420HZ_100mS:
    case SINUS_420HZ_1S:
      init_tone(TONE_MODE_CONSTANT, PHASE_INC_420, PHASE_INC_420, 0,
                sinus == SINUS_420HZ_100mS ? 100 : 1000, 0);
      fade_in_sample = FADE_IN_SAMPLE_TEST;
      fade_in_step = FADE_IN_STEP_TEST;
      fade_out_sample = FADE_IN_SAMPLE_TEST; // the same value
      fade_out_step = FADE_IN_STEP_TEST; // the same value
      break;
    default:
      set_increment(PHASE_INC_100, PHASE_INC_100);
      break;
  }

  inc_data.total_samples_generated = 0;
  inc_data.total_samples_fade = 0;
  inc_data.ramp_counter = 0;
  inc_data.fade_stop = false;

  phase_acc_ch1 = 0;
  phase_acc_ch2 = 0;
}

void set_increment (uint32_t value_ch1, uint32_t value_ch2)
{
  phase_inc_ch1 = value_ch1;
  phase_inc_ch2 = value_ch2;
}

static void init_tone (ToneMode_t mode,
		       uint32_t inc1,
		       uint32_t inc2,
		       uint32_t inc3,
		       uint32_t param1,
		       uint32_t param2)
{
  switch (mode)
  {
    case TONE_MODE_CONSTANT:
      inc_data.samples_per_phase[0] = 0;
      inc_data.samples_per_phase[1] = 0;
      inc_data.samples_per_phase[2] = (uint64_t) SAMPLE_RATE * param1 / 1000;

      inc_data.duration = inc_data.samples_per_phase[2];
      inc_data.current_step = 1;
      inc_data.stable_middle = true;
      inc_data.current_inc = inc1;
      inc_data.target_inc = inc1;

      inc_data.add_inc[0] = 0;
      inc_data.add_inc[1] = 0;

      set_increment(inc1, inc2);
      break;

    case TONE_MODE_CYCLE:
      inc_data.target_phase[0] = inc1;
      inc_data.target_phase[1] = inc2;
      inc_data.target_phase[2] = inc3;

      inc_data.samples_per_phase[0] = (uint64_t) SAMPLE_RATE * param1 / 1000;
      inc_data.samples_per_phase[1] = (uint64_t) SAMPLE_RATE * (param1 / 2) / 1000;
      inc_data.samples_per_phase[2] = (uint64_t) SAMPLE_RATE * param2 / 1000;

      inc_data.duration = (inc_data.samples_per_phase[0] * 2) + inc_data.samples_per_phase[2];
      inc_data.current_step = 0;
      inc_data.stable_middle = (inc3 == 0);
      inc_data.current_inc = inc1;
      inc_data.target_inc = inc2;

      inc_data.add_inc[0] = (inc2 - inc1) / ((SAMPLE_RATE * param1) / 1000);
      inc_data.add_inc[1] = (inc2 - inc3) / ((SAMPLE_RATE * (param1 / 2)) / 1000);

      set_increment(inc1, inc1);
      break;

    case TONE_MODE_CYCLE_NORAMP:
      inc_data.target_phase[0] = inc1;
      inc_data.target_phase[1] = inc2;
      inc_data.target_phase[2] = inc1;

      inc_data.samples_per_phase[0] = 0;
      inc_data.samples_per_phase[1] = (uint64_t) SAMPLE_RATE * (param1 / 2) / 1000;
      inc_data.samples_per_phase[2] = (uint64_t) SAMPLE_RATE * param2 / 1000;

      inc_data.duration = inc_data.samples_per_phase[2];
      inc_data.current_step = 1;
      inc_data.stable_middle = false;
      inc_data.current_inc = inc1;
      inc_data.target_inc = inc2;

      inc_data.add_inc[0] = (inc2 - inc1) / ((SAMPLE_RATE * param1) / 1000);
      inc_data.add_inc[1] = inc_data.add_inc[0];

      set_increment(inc1, inc1);
      break;
  }
}

void set_fade_stop (uint32_t fade, uint32_t fade_step)
{
  if (inc_data.fade_stop)
  {
    uint64_t remaining_old = inc_data.total_samples_fade - inc_data.total_samples_generated;
    if (fade >= remaining_old)
      return;

    int32_t fg_old = fade_gain(remaining_old, fade_stop_step);

    uint32_t new_step = (uint32_t)(((uint64_t)fg_old * 1024) / fade);
    if (new_step == 0) new_step = 1;

    inc_data.total_samples_fade = inc_data.total_samples_generated + fade;
    fade_stop_step = new_step;
    return;
  }

  inc_data.total_samples_fade = inc_data.total_samples_generated + fade;
  fade_stop_step = fade_step;
  inc_data.fade_stop = true;
}

static inline int32_t fade_gain (uint64_t sample_idx, uint32_t step)
{
  uint32_t c = (uint32_t)((sample_idx * step) >> 10);
  if (c > 32767) c = 32767;
  return (int32_t)c;
}

static void apply_fade (int16_t *left, int16_t *right, int32_t gain)
{
  if (gain < 0)     gain = 0;
  if (gain > 32767) gain = 32767;
  *left  = (int16_t)(((int32_t)(*left)  * gain) >> 15);
  *right = (int16_t)(((int32_t)(*right) * gain) >> 15);
}

static void generate_sample (uint8_t *buffer,
			     uint32_t idx,
			     int16_t left,
			     int16_t right)
{
  buffer[idx] = left & 0xFF;
  buffer[idx + 1] = (left >> 8) & 0xFF;
  buffer[idx + 2] = right & 0xFF;
  buffer[idx + 3] = (right >> 8) & 0xFF;
}

static void update_phase_and_increment (void)
{
  phase_acc_ch1 += phase_inc_ch1;
  phase_acc_ch2 += phase_inc_ch2;

  if (inc_data.current_inc < inc_data.target_inc)
  {
    inc_data.current_inc += inc_data.add_inc[inc_data.current_step == 1 ? 1 : 0];
    if (inc_data.current_inc > inc_data.target_inc)
      inc_data.current_inc = inc_data.target_inc;
  }
  else if (inc_data.current_inc > inc_data.target_inc)
  {
    inc_data.current_inc -= inc_data.add_inc[inc_data.current_step == 1 ? 1 : 0];
    if (inc_data.current_inc < inc_data.target_inc)
      inc_data.current_inc = inc_data.target_inc;
  }

  phase_inc_ch1 = inc_data.current_inc;
  phase_inc_ch2 = inc_data.current_inc;
}

static bool handle_ramp_transition (uint8_t *buffer,
				    Audio_Player_t *player,
				    uint32_t samples_per_channel,
				    uint32_t current_sample_in_buffer)
{
  uint64_t ending_ramp = inc_data.samples_per_phase[0];
  uint64_t cycle_ramp = inc_data.samples_per_phase[1];
  uint64_t middle_ramp = inc_data.samples_per_phase[2];

  uint64_t samples_per_ramp =
      (inc_data.current_step == 1 && !inc_data.stable_middle) ? cycle_ramp : ending_ramp;

  if (++inc_data.ramp_counter < samples_per_ramp)
    return false;

  inc_data.ramp_counter = 0;

  switch (inc_data.current_step)
  {
    case STEP_RAMP_UP:
      inc_data.current_step = STEP_CYCLE;
      inc_data.target_inc =
	  inc_data.stable_middle ? inc_data.target_phase[1] : inc_data.target_phase[2];
      break;

    case STEP_CYCLE:
      if (!inc_data.stable_middle)
      {
	inc_data.target_inc = inc_data.target_phase[
	    (inc_data.target_inc == inc_data.target_phase[2]) ? 1 : 2];
      }

      if (inc_data.total_samples_generated - ending_ramp >= middle_ramp)
      {
	inc_data.current_step = STEP_RAMP_DOWN;
	inc_data.target_inc = inc_data.target_phase[0];
      }
      break;

    case STEP_RAMP_DOWN:
    {
      uint32_t bytes_to_clear = (samples_per_channel - current_sample_in_buffer - 1) * 4;
      if (bytes_to_clear > 0)
      {
	memset(buffer + (current_sample_in_buffer * 4) + 4, 0, bytes_to_clear);
      }
      player->duration = 100;
      player->is_prepare_stoped = true;
      return true;
    }
  }
  return false;
}
