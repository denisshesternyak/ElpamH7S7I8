#ifndef INC_CODEC_AUDIO_H_
#define INC_CODEC_AUDIO_H_

#include "stdbool.h"
#include "audio_types.h"
#include "defines.h"
#include "stm32h7rsxx_hal.h"

void audio_init (void);
void audio_process (AudioNotify_t *audio_notify);
void audio_set_volume (uint8_t level);
void audio_set_volume_playback (uint8_t level);
void audio_get_volume_level(uint8_t *level, uint8_t *value);
void audio_arm_timeout (void);
void audio_announcement_timeout (void);
void audio_recording_timeout (void);
bool audio_get_arming (void);
bool audio_get_motorola (void);
bool audio_get_playing(void);
bool audio_dtmf_line_active(void);
bool audio_dtmf_siren_active(void);
bool audio_dtmf_test_active(uint32_t id);
bool audio_dtmf_commands_locked(void);
void audio_volume_timeout (void);
uint8_t audio_read_volume (void);
void audio_write_volume (uint8_t volume);
uint8_t audio_get_volume_task();

#endif /* INC_CODEC_AUDIO_H_ */
