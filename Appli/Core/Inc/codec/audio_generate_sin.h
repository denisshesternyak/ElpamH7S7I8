#ifndef INC_CODEC_AUDIO_GENERATE_SIN_H_
#define INC_CODEC_AUDIO_GENERATE_SIN_H_

#include "stdint.h"
#include "audio_types.h"

#define WAVE_TABLE_SIZE 	1024
#define SAMPLE_RATE     	47831U // not 48 kHz due to a clocking error 0.35%

#define FADE_IN_SAMPLE          ((2700ULL * SAMPLE_RATE) / 1000ULL)
#define FADE_IN_STEP            ((uint32_t)((32767ULL * 1024) / FADE_IN_SAMPLE))
#define FADE_IN_SAMPLE_TEST     ((5ULL * SAMPLE_RATE) / 1000ULL)
#define FADE_IN_STEP_TEST       ((uint32_t)((32767ULL * 1024) / FADE_IN_SAMPLE_TEST))
#define FADE_OUT_SAMPLE     	((2700ULL * SAMPLE_RATE) / 1000ULL)
#define FADE_OUT_STEP     	((uint32_t)((32767ULL * 1024) / FADE_OUT_SAMPLE))
#define FADE_OUT_IMM     	((200ULL * SAMPLE_RATE) / 1000ULL)
#define FADE_OUT_STEP_IMM     	((uint32_t)((32767ULL * 1024) / FADE_OUT_IMM))

//(1U << 32) / (SAMPLE_RATE / FREQ)
#define PHASE_INC_100		((uint32_t)((100ULL << 32) / SAMPLE_RATE))
#define PHASE_INC_250		((uint32_t)((250ULL << 32) / SAMPLE_RATE))
#define PHASE_INC_300		((uint32_t)((300ULL << 32) / SAMPLE_RATE))
#define PHASE_INC_400		((uint32_t)((400ULL << 32) / SAMPLE_RATE))
#define PHASE_INC_420		((uint32_t)((420ULL << 32) / SAMPLE_RATE))
#define PHASE_INC_425		((uint32_t)((425ULL << 32) / SAMPLE_RATE))

#define PHASE_INC_480		((uint32_t)((480ULL << 32) / SAMPLE_RATE))
#define PHASE_INC_1022		((uint32_t)((1022ULL << 32) / SAMPLE_RATE))
#define PHASE_INC_560		((uint32_t)((560ULL << 32) / SAMPLE_RATE))
#define PHASE_INC_580		((uint32_t)((580ULL << 32) / SAMPLE_RATE))

#define PHASE_INC_500		((uint32_t)((500ULL << 32) / SAMPLE_RATE))
#define PHASE_INC_800		((uint32_t)((800ULL << 32) / SAMPLE_RATE))
#define PHASE_INC_836		((uint32_t)((836ULL << 32) / SAMPLE_RATE))
#define PHASE_INC_856		((uint32_t)((856ULL << 32) / SAMPLE_RATE))
#define PHASE_INC_1000          ((uint32_t)((1000ULL << 32) / SAMPLE_RATE))
#define PHASE_INC_1020		((uint32_t)((1020ULL << 32) / SAMPLE_RATE))
#define PHASE_INC_20000		1759223108U

typedef struct
{
  uint32_t intervals[3];
  uint8_t interval_count;
  uint8_t current_step;
  uint32_t step_start_tick;
} interval_timer_t;

typedef enum {
    STEP_RAMP_UP = 0,
    STEP_CYCLE,
    STEP_RAMP_DOWN,
    STEP_FINISHED
} ToneStep_t;

typedef enum {
    TONE_MODE_CONSTANT = 0,
    TONE_MODE_CYCLE,
    TONE_MODE_CYCLE_NORAMP
} ToneMode_t;

typedef struct
{
  uint64_t samples_per_phase[3];
  uint64_t ramp_counter;
  uint64_t total_samples_generated;
  uint64_t total_samples_fade;
  uint64_t duration;
  uint32_t target_phase[3];
  uint32_t current_inc;
  uint32_t target_inc;
  uint32_t add_inc[2];
  uint8_t current_step;
  bool stable_middle;
  bool fade_stop;
} inc_data_t;

void audio_init_sin_table (void);
void audio_set_volume(uint8_t value);
void audio_generate_sine (Audio_Player_t *player, uint8_t *buffer, uint32_t samples_per_channel);
void init_generation (SinTask_t sinus);
void set_increment (uint32_t value_ch1, uint32_t value_ch2);
void set_fade_stop (uint32_t fade, uint32_t fade_step);

#endif /* INC_CODEC_AUDIO_GENERATE_SIN_H_ */
