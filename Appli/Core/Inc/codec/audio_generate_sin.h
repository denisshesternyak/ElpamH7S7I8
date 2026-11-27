#ifndef INC_CODEC_AUDIO_GENERATE_SIN_H_
#define INC_CODEC_AUDIO_GENERATE_SIN_H_

#include "stdint.h"
#include "audio_types.h"

#define WAVE_TABLE_SIZE 	1024
#define SAMPLE_RATE     	48000
#define FADE_IN_SAMPLE     	129600	// 2700ms * SAMPLE_RATE / 1000
#define FADE_IN_STEP     	259     // 32767 / FADE_IN_SAMPLE * 1024
#define FADE_OUT_SAMPLE     	129600	// 2700ms * SAMPLE_RATE / 1000
#define FADE_OUT_STEP     	259	// 32767 / FADE_OUT_SAMPLE * 1024
#define FADE_IN_SAMPLE_TEST     220	// 5ms * SAMPLE_RATE / 1000
#define FADE_IN_STEP_TEST     	152516	// 32767 / FADE_IN_SAMPLE_TEST * 1024

#define FREQ_836 		836
#define FREQ_856		856

//(1U << 32) / (SAMPLE_RATE / FREQ)
#define PHASE_INC_100		8947849
#define PHASE_INC_250		22369621U
#define PHASE_INC_300		26843546U
#define PHASE_INC_400		35791394U
#define PHASE_INC_420		37580964U
#define PHASE_INC_425		38028356U

#define PHASE_INC_480		42949673U
#define PHASE_INC_1022		91447012U
#define PHASE_INC_560		50107952U
#define PHASE_INC_580		51897521U

#define PHASE_INC_500		44739243U
#define PHASE_INC_800		71582788U
#define PHASE_INC_836		74804014U
#define PHASE_INC_856		76593583U
#define PHASE_INC_1000		89478485U
#define PHASE_INC_1020		91268055U
#define PHASE_INC_20000		1789569707U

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
void audio_generate_sine (Audio_Player_t *player, uint8_t *buffer, uint32_t samples_per_channel);
void init_generation (SinTask_t sinus);
void set_increment (uint32_t value_ch1, uint32_t value_ch2);
void set_fade_stop ();

#endif /* INC_CODEC_AUDIO_GENERATE_SIN_H_ */
