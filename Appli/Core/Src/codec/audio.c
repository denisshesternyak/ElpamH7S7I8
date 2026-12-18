#include "audio.h"
#include "lcd_types.h"
#include "math.h"
#include "FreeRTOS.h"
#include "task.h"
#include "cmsis_os2.h"
#include "queue.h"
#include "string.h"
#include "audio_cmd.h"
#include "audio_regs.h"
#include "audio_generate_sin.h"
#include "sdfs.h"
//#include "lcd_menu.h"
#include "system_status.h"
#include "logger.h"
#include "i2s.h"
#include "app_freertos.h"
#include "dtmf_types.h"
#include "test_types.h"
#include <math.h>
#include "metadata.h"

#define CODEC_I2S_HANDLER	&hi2s6

#define COUNT_PROGRESS  		10U
//#define CNVR_VOL(vol) 			((MIN_VOLUME_CODEC + ((vol) - MIN_VOLUME) * 55 / 42))
#define CNVR_VOL(vol) 			((MAX_VOLUME - (vol)) * 40 / 42)

static Audio_Player_t player;

static uint8_t dma_buffer_tx[AUDIO_BUFFER_SIZE] __attribute__((section(".extram")));
static int16_t dma_buffer_rx[DTMF_BUFFER_RX_SIZE] __attribute__((section(".extram")));

static uint16_t dtmf_buffer_tx[DTMF_BUFFER_RX_SIZE] __attribute__((section(".extram")));
static Audio_Player_t dtmf_tone;
static volatile bool dtmf_draining;
static volatile bool dtmf_drain_notified;
static volatile unsigned dtmf_silent_halves;
static volatile SinTask_t dtmf_next_signal = SINUS_NONE;
static _Atomic uint32_t dtmf_test_id;
static volatile enum { DTMF_OUT_OFF, DTMF_OUT_HPL, DTMF_OUT_LINE, DTMF_OUT_VOICE } dtmf_output;
static int16_t dtmf_blocks[2][DTMF_BUFFER_RX_SIZE] __attribute__((section(".extram")));
static volatile uint8_t dtmf_in_use[2];
static unsigned dtmf_block;
static bool dtmf_copying;

_Static_assert(DTMF_BUFFER_RX_SIZE % 4 == 0, "Each DMA half must contain complete stereo frames");

// List of acceptable levels
const uint8_t valid_volume_levels[] = {
    80,
    83,
    86,
    89,
    92,
    95,
    98,
    101,
    104,
    107,
    110,
    113,
    116,
    119,
    122 };

static void audio_event (AudioNotify_t *audio_notify);

// PROCESS
static void audio_start (AudioNotify_t *audio_notify);
static void audio_play (AudioNotify_t *audio_notify);
static void audio_stop (AudioNotify_t *audio_notify);
static void audio_prepare_stop (AudioNotify_t *audio_notify, uint32_t fade, uint32_t fade_step);
static void audio_pause (void);
static void audio_timer (void);
static void audio_volume (AudioVolume_t *volume);
static void audio_arming (bool val);

// SINUS
static void audio_start_sinus (AudioNotify_t *audio_notify);
static void audio_play_sinus (void);
static void audio_stop_sinus (void);
static void audio_prepare_stop_sinus (uint32_t fade, uint32_t fade_step);

// SD
static void audio_start_sd (AudioNotify_t *audio_notify);
static void audio_play_sd (void);
static void audio_stop_sd (void);
static void audio_prepare_stop_sd ();

// MIC
static void audio_start_mic (void);
static void audio_play_mic (void);
static void audio_stop_mic (void);
static void audio_prepare_stop_mic (void);

// MOTOROLA
static void audio_start_motorola (void);
static void audio_play_motorola (void);
static void audio_stop_motorola (void);
static void audio_prepare_stop_motorola (void);

// DTMF
static void dtmf_set_signal (SinTask_t task);
static void dtmf_release_output (void);
static void audio_start_dtmf (SinTask_t task);
static void audio_play_dtmf (void);
static void audio_stop_dtmf (void);
static void audio_start_dtmf_voice (void);
static void audio_prepare_stop_dtmf (uint32_t fade, uint32_t fade_step);

// QUIET
static void audio_start_quiet (AudioNotify_t *audio_notify);
static void audio_play_quiet (void);
static void audio_stop_quiet (void);

// TEST
static void audio_start_test (AudioNotify_t *audio_notify);
static void audio_play_test (void);
static void audio_stop_test (void);

static void start_playback (void);
static void stop_playback (bool is_return);
static void check_progress (void);
static void send_audio_notify_playing (BufferState_t buff_state);
static osStatus_t send_audio_notify (AudioNotify_t *audio_notify,
				     AudioEvent_t event,
				     AudioType_t type,
				     AudioPriority_t priority,
				     uint32_t timeout);

static void send_screen_notify (MenuType screen);
static void audio_notify (AudioEvent_t event, AudioType_t type);

void audio_init (void)
{
  memset(&player, 0, sizeof(player));

  HAL_GPIO_WritePin(CODEC_RESET_GPIO_Port, CODEC_RESET_Pin, GPIO_PIN_RESET);
  osDelay(10);
  HAL_GPIO_WritePin(CODEC_RESET_GPIO_Port, CODEC_RESET_Pin, GPIO_PIN_SET);
  osDelay(10);

  //  memcpy(player.valid_volume_levels, valid_volume_levels, NUM_VALID_LEVELS);

  player.volume_level = 15;
  if (player.volume_level < 1)
    player.volume_level = 1;
  player.volume_value = valid_volume_levels[player.volume_level - 1];
//    player.volume_value = DEF_VALUE_VOLUME;

  audio_init_sin_table();

  osDelay(10);
  audio_cmd_reset();
  osDelay(50);

  audio_cmd_init_power();
  audio_cmd_init_playback();
  audio_cmd_init_record();
}

uint8_t audio_read_volume (void)
{
  uint8_t volume;
  if (!eeprom_read_object(EEPROM_SLOT_VOLUME, &volume, sizeof(volume)))
  {
    LOG_ERROR("Failure to read volume from EEPROM");
    volume = CUR_VOLUME_PLAYBACK;
    eeprom_write_object(EEPROM_SLOT_VOLUME, &volume, sizeof(volume));
    LOG_INFO("Wrote VOLUME to EEPROM: %d", volume);
  }
  else {
    LOG_INFO("Read volume from EEPROM: %d", volume);
  }

  player.volume_task = volume;
  player.volume_current = volume;
  audio_set_volume_playback(volume);
  return volume;
}

void audio_write_volume (uint8_t volume)
{
  if (eeprom_write_object(EEPROM_SLOT_VOLUME, &volume, sizeof(volume)))
  {
    LOG_INFO("Save volume to EEPROM: %d", volume);
    player.volume_task = volume;
  }
  else
    LOG_ERROR("Failure to save volume to EEPROM");
}

void audio_process (AudioNotify_t *audio_notify)
{
  switch (audio_notify->event)
  {
    case AUDIO_IDLE:
      break;
    case AUDIO_DTMF_DRAINED:
      if (player.type == AUDIO_DTMF && player.is_recording && dtmf_drain_notified)
      {
        if (dtmf_next_signal != SINUS_NONE)
          dtmf_set_signal(dtmf_next_signal);
        else if (dtmf_draining)
          audio_stop(audio_notify);
        else
        {
          /* A finished tone releases only the output. Keep IN3R and DMA running. */
          if (dtmf_output == DTMF_OUT_LINE)
            audio_cmd_playback_disable();
          else if (dtmf_output == DTMF_OUT_HPL)
          {
            audio_cmd_dtmf_disable();
            audio_set_volume_playback(player.volume_current);
          }
          dtmf_release_output();
        }
      }
      break;
    case AUDIO_ARMIG:
      audio_arming(audio_notify->arming);
      break;
    case AUDIO_TIMER:
      audio_timer();
      break;
    case AUDIO_VOLUME:
      audio_volume(&audio_notify->volume);
      break;
    case AUDIO_VOLUME_DAC:
      player.volume_task = audio_notify->value;
      player.volume_current = audio_notify->value;
      audio_set_volume_playback(audio_notify->value);
      break;
    case AUDIO_VOLUME_CURRENT:
      player.volume_current = audio_notify->value;
      audio_set_volume_playback(player.volume_current);
      break;
    case AUDIO_VOLUME_PREV_TASK:
      player.volume_current = player.volume_task;
      audio_set_volume_playback(player.volume_current);
      break;
    default:
      audio_event(audio_notify);
      break;
  }

  player.event = AUDIO_IDLE;
}

static void audio_event (AudioNotify_t *audio_notify)
{
  if (audio_notify->priority < player.priority)
  {
    if (audio_notify->event == AUDIO_START && audio_notify->sample.type == AUDIO_DTMF)
    {
      LOG_WARN("DTMF start rejected: audio priority=%u", (unsigned)player.priority);
      DTMFMessage_t msg = { .event = DTMF_STOP };
      osMessageQueuePut(xDTMFQueueHandle, &msg, 0, 0);
    }
    return;
  }
  /* A late hangup must not change the type of an unrelated playback. */
  if (audio_notify->sample.type == AUDIO_DTMF && audio_notify->event != AUDIO_START &&
      player.type != AUDIO_DTMF)
    return;
  player.priority = audio_notify->priority;
  if(audio_notify->sample.type != AUDIO_CURRENT_TYPE)
    player.type = audio_notify->sample.type;

  switch (audio_notify->event)
  {
    case AUDIO_START:
      audio_start(audio_notify);
      break;
    case AUDIO_PLAY:
      audio_play(audio_notify);
      break;
    case AUDIO_STOP:
      audio_stop(audio_notify);
      break;
    case AUDIO_DTMF_VOICE:
      audio_start_dtmf_voice();
      break;
    case AUDIO_DTMF_END_SESSION:
      /* Finish a selected siren even if it is still waiting for the prompt. */
      if (audio_dtmf_siren_active())
        dtmf_draining = true;
      else
        audio_stop(audio_notify);
      break;
    case AUDIO_PREPARE_STOP:
      audio_prepare_stop(audio_notify, FADE_OUT_SAMPLE, FADE_OUT_STEP);
      break;
    case AUDIO_PREPARE_IMMEDIATE_STOP:
      audio_prepare_stop(audio_notify, FADE_OUT_IMM, FADE_OUT_STEP_IMM);
      break;
    case AUDIO_PAUSE:
      audio_pause();
      break;
    default:
      break;
  }
}

static void audio_start (AudioNotify_t *audio_notify)
{
//	LOG_DEBUG("AUDIO_START");

  switch (player.type)
  {
    case AUDIO_SIN:
      audio_start_sinus(audio_notify);
      break;
    case AUDIO_SD:
      audio_start_sd(audio_notify);
      break;
    case AUDIO_MIC:
      audio_start_mic();
      break;
    case AUDIO_MOTOROLA:
      audio_start_motorola();
      break;
    case AUDIO_DTMF:
      audio_start_dtmf(audio_notify->sample.sin_task);
      break;
    case AUDIO_QUIET:
      audio_start_quiet(audio_notify);
      break;
    case AUDIO_TEST:
      audio_start_test(audio_notify);
      break;
    default:
      break;
  }
}

static void audio_play (AudioNotify_t *audio_notify)
{
//	LOG_DEBUG("AUDIO_PLAY");

  switch (player.type)
  {
    case AUDIO_SIN:
      audio_play_sinus();
      break;
    case AUDIO_SD:
      audio_play_sd();
      break;
    case AUDIO_MIC:
      audio_play_mic();
      break;
    case AUDIO_MOTOROLA:
      audio_play_motorola();
      break;
    case AUDIO_QUIET:
      audio_play_quiet();
      break;
    case AUDIO_TEST:
      audio_play_test();
      break;
    default:
      break;
  }
}

static void audio_stop (AudioNotify_t *audio_notify)
{
//	LOG_DEBUG("AUDIO_STOP");

  switch (player.type)
  {
    case AUDIO_SIN:
      audio_stop_sinus();
      break;
    case AUDIO_SD:
      audio_stop_sd();
      break;
    case AUDIO_MIC:
      audio_stop_mic();
      break;
    case AUDIO_MOTOROLA:
      audio_stop_motorola();
      break;
    case AUDIO_DTMF:
      audio_stop_dtmf();
      break;
    case AUDIO_QUIET:
      audio_stop_quiet();
      break;
    case AUDIO_TEST:
      audio_stop_test();
      break;
    default:
      break;
  }
  player.type = AUDIO_NONE;
  player.priority = AUDIO_PRIORITY_IDLE;
}

static void audio_prepare_stop (AudioNotify_t *audio_notify, uint32_t fade, uint32_t fade_step)
{
//	LOG_DEBUG("AUDIO_PREPARE_STOP");

  switch (player.type)
  {
    case AUDIO_SIN:
      audio_prepare_stop_sinus(fade, fade_step);
      break;
    case AUDIO_SD:
      audio_prepare_stop_sd();
      break;
    case AUDIO_MIC:
      audio_prepare_stop_mic();
      break;
    case AUDIO_MOTOROLA:
      audio_prepare_stop_motorola();
      break;
    case AUDIO_DTMF:
      audio_prepare_stop_dtmf(fade, fade_step);
      break;
    default:
      break;
  }
}

static void audio_pause (void)
{

}

static void audio_arming (bool arming)
{
  player.is_arming = arming;

  if(player.is_arming)
  {
    osTimerStart(ArmTimerHandle, ARMING_TIME);
  }
  else
  {
    osTimerStop(ArmTimerHandle);
  }
}

static void audio_timer (void)
{
  if (player.is_announcement || player.is_playing || player.is_recording)
  {
    osTimerStart(BacklightTimerHandle, INACTIVITY_TIMEOUT_MS);
  }
}

static void audio_volume (AudioVolume_t *volume)
{
  if (player.is_playing || !player.is_announcement)
    return;

  switch(volume->event)
  {
    case VOLUME_INCREASE:
      if(player.volume_level >= NUM_VALID_LEVELS)
	return;
      player.volume_level++;
      break;
    case VOLUME_DECREASE:
      if(player.volume_level == 1)
	return;
      player.volume_level--;
      break;
    default:
      break;
  }

  player.volume_value = valid_volume_levels[player.volume_level - 1];
  audio_set_volume(player.volume_value);
  volume->handler(player.volume_level, player.volume_value);
}

static int audio_find_closest_valid_volume (uint8_t target)
{
  if (target <= MIN_VOLUME)
    return MIN_VOLUME;
  if (target >= MAX_VOLUME)
    return MAX_VOLUME;

  for (int i = 0; i < NUM_VOLUME_BARS; i++)
  {
    if (valid_volume_levels[i] >= target)
    {
      player.volume_level = i + 1;
      return valid_volume_levels[i];
    }
  }
  return MAX_VOLUME;
}

void audio_set_volume (uint8_t value)
{
  uint8_t corrected_vol = audio_find_closest_valid_volume(value);

  player.volume_value = corrected_vol;

  uint8_t vol;
  if (corrected_vol >= MAX_VOLUME)
    vol = MAX_VOLUME_CODEC;
  else if (corrected_vol <= MIN_VOLUME)
    vol = MIN_VOLUME_CODEC;
  else
    vol = CNVR_VOL(corrected_vol);

  audio_cmd_send_volume_announc(vol);

  system_status.max_volume = (corrected_vol == MAX_VOLUME);

  //uint8_t bar_index = find_volume_index(corrected) + 1;
  //VolumeIndicator_SetLevelSilent(&volumeIndicator, bar_index);
}

static uint8_t convert_level(uint8_t level)
{
  if(level >= 150) return 150;
  else if(level >= 140) return 149;
  else if(level >= 130) return 148;
  else if(level >= 120) return 147;
  else if(level >= 110) return 145;
  else if(level >= 100) return 143;
  else if(level >= 90) return 141;
  else if(level >= 80) return 139;
  else if(level >= 70) return 136;
  else if(level >= 60) return 133;
  else if(level >= 50) return 130;
  else if(level >= 40) return 126;
  else if(level >= 30) return 121;
  else if(level >= 20) return 114;
  else if(level >= 10) return 101;
  else if(level >= 9) return 95;
  else if(level >= 8) return 93;
  else if(level >= 7) return 90;
  else if(level >= 6) return 88;
  else if(level >= 5) return 84;
  else if(level >= 4) return 81;
  else return 0;
}

void audio_set_volume_playback (uint8_t level)
{
  level = convert_level(level);

  uint8_t vol = 0;
  if (level == 0) vol = MAX_VOLUME_PLAYBACK;
  else if (level >= MAX_VOLUME_PLAYBACK) vol = MIN_VOLUME_PLAYBACK;
  else vol = (uint8_t)(129 + (level * 127 / MAX_VOLUME_PLAYBACK));

  audio_cmd_send_volume_dac(vol);
}

void audio_get_volume_level(uint8_t *level, uint8_t *value)
{
  *level = player.volume_level;
  *value = player.volume_value;
}

uint8_t audio_get_volume_task()
{
  return player.volume_task;
}

void audio_arm_timeout (void)
{
  system_status_set_mode(SYSTEM_MODE_CANCEL_DELAYED);
  player.is_arming = false;
  LOG_DEBUG("ARM time's up");
}

void audio_announcement_timeout (void)
{
  player.is_announcement = false;
  LOG_DEBUG("ANNOUNCEMENT time's up");

  LCDTaskEvent_t lcd_event = { .event = LCD_EVENT_BTN, .btn = {
    .button = BTN_ESC,
    .pressed = true } };
  xQueueSend(xLCDQueueHandle, &lcd_event, portMAX_DELAY);
  audio_notify(AUDIO_STOP, AUDIO_MIC);
}

void audio_recording_timeout (void)
{
  if(!player.is_recording) return;
  DTMFMessage_t msg = { .event = DTMF_TIMEOUT };
  osMessageQueuePut(xDTMFQueueHandle, &msg, 0, 0);
}

static void audio_start_amp_drv ()
{
  HAL_GPIO_WritePin(AMP_ON_ACT_GPIO_Port, AMP_ON_ACT_Pin, GPIO_PIN_SET);
  osDelay(50);
  HAL_GPIO_WritePin(DRV_ON_ACT_GPIO_Port, DRV_ON_ACT_Pin, GPIO_PIN_SET);
  osDelay(50);
}

static void audio_stop_amp_drv ()
{
  HAL_GPIO_WritePin(AMP_ON_ACT_GPIO_Port, AMP_ON_ACT_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(DRV_ON_ACT_GPIO_Port, DRV_ON_ACT_Pin, GPIO_PIN_RESET);
}

// SINUS
static void audio_start_sinus (AudioNotify_t *audio_notify)
{
  if(player.is_playing || !player.is_arming)
    return;

  audio_start_amp_drv();
  system_status.main_tone = true;

  LOG_INFO("Start playback sinus %s", audio_notify->sample.filename);

  init_generation(audio_notify->sample.sin_task);
  audio_generate_sine(&player, dma_buffer_tx, AUDIO_STEREO_PAIRS_FULL);

  audio_cmd_playback_enable();
  osDelay(1);

  start_playback();
//  osDelay(50);
}

static void audio_play_sinus (void)
{
  check_progress();

  if (player.is_prepare_stoped)
  {
    player.is_stoped = true;
    return;
  }

  uint32_t offset =
      (player.buff_state == BUFFER_HALF) ? 0 : AUDIO_HALF_BUFFER_SIZE;
  uint8_t *buf_ptr = dma_buffer_tx + offset;

  audio_generate_sine(&player, buf_ptr, AUDIO_STEREO_PAIRS_HALF);

  player.buff_state = BUFFER_IDLE;
  player.event = AUDIO_PLAY;
}

static void audio_stop_sinus (void)
{
  if (!player.is_playing)
    return;

  system_status.main_tone = false;
  stop_playback(true);
  audio_cmd_playback_disable();
  audio_stop_amp_drv();

  LOG_INFO("Stop playback sinus");
}

static void audio_prepare_stop_sinus (uint32_t fade, uint32_t fade_step)
{
  if (player.is_playing && !player.is_stoped)
  {
    player.event = AUDIO_PLAY;
    set_fade_stop(fade, fade_step);
  }
}

// SD
static void audio_start_sd (AudioNotify_t *audio_notify)
{
  if (!audio_notify->sample.filename || !player.is_arming)
    return;

  system_status.main_tone = true;

  audio_start_amp_drv();

  player.file_info.filename = audio_notify->sample.filename;

  LOG_INFO("Start playback from uSD: %s", player.file_info.filename);

  bool res = sdfs_read_file_info(&player.file_info);
  if (!res)
  {
    LOG_ERROR("Failure load info: %s", player.file_info.filename);
    return;
  }

  res = sdfs_read_file(&player.file_info, dma_buffer_tx, AUDIO_BUFFER_SIZE);
  if (!res)
  {
    LOG_ERROR("Failure load data: %s", player.file_info.filename);
    return;
  }

  audio_cmd_playback_enable();
  osDelay(1);

  start_playback();
}

static void audio_play_sd (void)
{
  check_progress();

  uint32_t offset =
      (player.buff_state == BUFFER_HALF) ? 0 : AUDIO_HALF_BUFFER_SIZE;
  uint8_t *buf_ptr = dma_buffer_tx + offset;

  bool res = sdfs_read_file(&player.file_info, buf_ptr, AUDIO_HALF_BUFFER_SIZE);
  if (player.file_info.isEnd || !res)
  {
    player.is_stoped = true;
    player.duration = 100;
    check_progress();
  }

  player.buff_state = BUFFER_IDLE;
  player.event = AUDIO_PLAY;

  player.duration = (player.file_info.position * 100) / player.file_info.file_size;
}

static void audio_stop_sd (void)
{
  if (!player.is_playing)
    return;

  system_status.main_tone = false;

  stop_playback(true);
  audio_cmd_playback_disable();

  sdfs_close_audiofile(&player.file_info);
  memset(&player.file_info, 0, sizeof(player.file_info));

  audio_stop_amp_drv();

  player.volume_current = player.volume_task;
  audio_set_volume_playback(player.volume_current);

  LOG_INFO("Stop playback from uSD");
}

static void audio_prepare_stop_sd (void)
{
  if (player.is_playing && !player.is_stoped)
  {
    player.event = AUDIO_PLAY;
    osTimerStart(VolumeTimerHandle, VOLUME_TIMER);

//    player.is_fade_stoped = true;
  }
}

// MIC
static void audio_start_mic (void)
{
  LOG_INFO("Start playback announcement");
  system_status.main_tone = true;

  audio_start_amp_drv();

//	audio_cmd_playback_enable();
  player.is_announcement = true;
  audio_cmd_IN1R_enable();
  osDelay(1);
  osTimerStart(AnnouncementTimerHandle, ANNOUNCEMENT_TIME);
}

static void audio_play_mic (void)
{

}

static void audio_stop_mic (void)
{
  if (!player.is_announcement)
    return;

  system_status.main_tone = false;

//	audio_cmd_playback_disable();
  player.is_announcement = false;
  audio_cmd_IN1R_disable();
  osTimerStop(AnnouncementTimerHandle);
  audio_stop_amp_drv();

  LOG_INFO("Stop playback announcement");
}

static void audio_prepare_stop_mic (void)
{

}

// MOTOROLA
static void audio_start_motorola (void)
{
  if(player.is_motorola || !player.is_arming)
    return;

//  system_status.main_tone = true;

//  audio_start_amp_drv();

  player.volume_current = player.volume_task;
  audio_set_volume_playback(player.volume_current);

  player.is_motorola = true;
//  audio_cmd_IN2R_enable();
//  osDelay(1);

  LOG_INFO("Start playback motorola");

  send_screen_notify(MENU_TYPE_MOTOROLA);
}

static void audio_play_motorola (void)
{

}

static void audio_stop_motorola (void)
{
//  system_status.main_tone = false;

  player.is_motorola = false;

//  audio_cmd_IN2R_disable();
//  osDelay(1);
//  audio_stop_amp_drv();

  LOG_INFO("Stop playback motorola");
}

static void audio_prepare_stop_motorola (void)
{

}

// DTMF

static void dtmf_fill_tx_half (unsigned offset)
{
  uint8_t *dst = (uint8_t *)&dtmf_buffer_tx[offset];
  if (dtmf_tone.is_prepare_stoped)
  {
    memset(dst, 0, sizeof(dtmf_buffer_tx) / 2);
    if (dtmf_silent_halves < 2)
      dtmf_silent_halves++;
  }
  else
    audio_generate_sine(&dtmf_tone, dst, DTMF_BUFFER_RX_SIZE / 4);
}

static void audio_start_dtmf_voice (void)
{
  if (!player.is_recording || dtmf_draining || dtmf_output == DTMF_OUT_VOICE)
    return;

  audio_cmd_playback_disable();
  audio_cmd_dtmf_disable();
  audio_cmd_quiet_disable();

  /* Voice bypasses the DAC. Keep full-duplex DMA running for keypad input. */
  taskENTER_CRITICAL();
  dtmf_tone.is_prepare_stoped = true;
  dtmf_next_signal = SINUS_NONE;
  dtmf_drain_notified = false;
  dtmf_output = DTMF_OUT_VOICE;
  taskEXIT_CRITICAL();

  audio_cmd_dtmf_voice_enable();
}

static void audio_stop_dtmf_voice (void)
{
  if (dtmf_output != DTMF_OUT_VOICE) return;
  audio_cmd_dtmf_voice_disable();
  dtmf_output = DTMF_OUT_OFF;
}

static void start_dtmf_amp_test (void)
{
  /* A cancelled request may still be in the queue when the next siren starts. */
  static uint32_t next_id;
  if (++next_id == 0) ++next_id;
  dtmf_test_id = next_id;
  TestADMessage_t msg = { .event = TEST_START_SINUS, .dtmf_test_id = next_id };
  if (osMessageQueuePut(xTestADQueueHandle, &msg, 0, 0) != osOK)
    LOG_WARN("DTMF amplifier test queue full");
}

/* AudioTask owns the codec SPI bus. Never change analog routes from a DMA IRQ. */
static void dtmf_set_signal (SinTask_t task)
{
  audio_stop_dtmf_voice();
  const bool prompt = task == SINUS_420HZ_100mS;
  const bool change = dtmf_output != (prompt ? DTMF_OUT_HPL : DTMF_OUT_LINE);

  if (player.is_recording && change && dtmf_silent_halves < 2)
  {
    /* Drain the old route before enabling the new output. */
    taskENTER_CRITICAL();
    dtmf_next_signal = task;
    if (dtmf_output == DTMF_OUT_LINE)
      dtmf_tone.is_prepare_stoped = true;
    taskEXIT_CRITICAL();
    return;
  }

  if (change)
  {
    audio_cmd_quiet_disable();  // HPR stays muted throughout the DTMF session
    if (prompt)
    {
      audio_cmd_playback_disable();
      audio_cmd_dtmf_enable();
      dtmf_output = DTMF_OUT_HPL;
    }
    else
    {
      audio_cmd_dtmf_disable();
      audio_cmd_playback_enable();
      dtmf_output = DTMF_OUT_LINE;
    }
  }

  taskENTER_CRITICAL();
  dtmf_next_signal = SINUS_NONE;
  dtmf_drain_notified = false;
  dtmf_tone = (Audio_Player_t){0};
  dtmf_silent_halves = 0;
  if (task == SINUS_NONE)
    dtmf_tone.is_prepare_stoped = true;
  else
    init_generation(task);
  taskEXIT_CRITICAL();

  if (!player.is_recording)
  {
    dtmf_fill_tx_half(0);
    dtmf_fill_tx_half(DTMF_HALF_BUFFER_RX_SIZE);
  }
  if (!prompt && task != SINUS_NONE)
    start_dtmf_amp_test();
}

static void audio_start_dtmf (SinTask_t task)
{
  dtmf_draining = false;
  if (player.is_recording)
  {
    dtmf_set_signal(task);
    return;
  }

  audio_cmd_IN3R_enable();
  dtmf_copying = false;
  osDelay(1);
  audio_cmd_I2S_to_DAC();
  dtmf_set_signal(task);
  player.is_recording = true;
  audio_play_dtmf();
}

static void audio_play_dtmf (void)
{
  hi2s6.Init.MCLKOutput = I2S_MCLKOUTPUT_ENABLE;
  hi2s6.Init.Mode = I2S_MODE_MASTER_FULLDUPLEX;
  hi2s6.Init.AudioFreq = I2S_AUDIOFREQ_48K;
  /* Full duplex uses RX interrupts. Drop callbacks left by TX-only playback. */
  hi2s6.hdmatx->XferHalfCpltCallback = NULL;
  hi2s6.hdmatx->XferCpltCallback = NULL;
  HAL_StatusTypeDef init = HAL_I2S_Init(CODEC_I2S_HANDLER);
  int dma = -1;
  if (init == HAL_OK)
    dma = HAL_I2SEx_TransmitReceive_DMA(CODEC_I2S_HANDLER, dtmf_buffer_tx,
                                       (uint16_t *)dma_buffer_rx, DTMF_BUFFER_RX_SIZE);
  if (init != HAL_OK || dma != HAL_OK)
  {
    LOG_ERROR("DTMF start failed init=%d DMA=%d I2Serr=%lx", init, dma, (unsigned long)hi2s6.ErrorCode);
    audio_stop_dtmf();
    DTMFMessage_t msg = { .event = DTMF_STOP };
    osMessageQueuePut(xDTMFQueueHandle, &msg, 0, 0);
  }
}

static void dtmf_release_output (void)
{
  const bool siren = dtmf_output == DTMF_OUT_LINE;
  dtmf_output = DTMF_OUT_OFF;
  dtmf_drain_notified = false;
  if (siren)
  {
    DTMFMessage_t msg = { .event = DTMF_SIREN_FINISHED };
    if (osMessageQueuePut(xDTMFQueueHandle, &msg, 0, 10) != osOK)
      LOG_ERROR("DTMF siren completion queue full");
  }
}

static void audio_stop_dtmf (void)
{
  if (!player.is_recording) return;

  player.is_recording = false;
  audio_stop_dtmf_voice();

  HAL_I2S_DMAStop(CODEC_I2S_HANDLER);
  hi2s6.Init.MCLKOutput = I2S_MCLKOUTPUT_DISABLE;
  HAL_I2S_Init(CODEC_I2S_HANDLER);

  audio_cmd_playback_disable();
  audio_cmd_dtmf_disable();
  audio_cmd_IN3R_disable();
  dtmf_next_signal = SINUS_NONE;
  dtmf_release_output();
}

bool audio_dtmf_line_active (void)
{
  return player.is_recording && dtmf_output == DTMF_OUT_LINE && !dtmf_tone.is_prepare_stoped;
}

bool audio_dtmf_siren_active (void)
{
  /* Include a queued siren and the final DMA halves of a fading tone. */
  return player.is_recording &&
         (dtmf_output == DTMF_OUT_LINE ||
          (dtmf_next_signal != SINUS_NONE && dtmf_next_signal != SINUS_420HZ_100mS));
}

bool audio_dtmf_commands_locked (void)
{
  return audio_dtmf_siren_active() || (player.is_recording && dtmf_output == DTMF_OUT_VOICE);
}

bool audio_dtmf_test_active (uint32_t id)
{
  return id != 0 && id == dtmf_test_id && audio_dtmf_line_active();
}

static void audio_prepare_stop_dtmf (uint32_t fade, uint32_t fade_step)
{
  dtmf_test_id = 0;
  audio_stop_dtmf_voice();
  /* The DMA ISR advances the generator's 64-bit sample counters. */
  taskENTER_CRITICAL();
  dtmf_next_signal = SINUS_NONE;
  if (audio_dtmf_line_active())
    set_fade_stop(fade, fade_step);
  taskEXIT_CRITICAL();
}

// QUIET
static void audio_start_quiet (AudioNotify_t *audio_notify)
{
  LOG_INFO("Start playback quiet");

  system_status.secondary_tone = true;
//  audio_set_volume_playback(VOLUME_75mV);

  init_generation(audio_notify->sample.sin_task);
  audio_generate_sine(&player, dma_buffer_tx, AUDIO_STEREO_PAIRS_FULL);

  audio_cmd_quiet_enable();
  osDelay(1);

  start_playback();
}

static void audio_play_quiet (void)
{
  if (player.is_prepare_stoped)
  {
    player.is_stoped = true;
    return;
  }

  uint32_t offset =
      (player.buff_state == BUFFER_HALF) ? 0 : AUDIO_HALF_BUFFER_SIZE;
  uint8_t *buf_ptr = dma_buffer_tx + offset;

  audio_generate_sine(&player, buf_ptr, AUDIO_STEREO_PAIRS_HALF);

  player.buff_state = BUFFER_IDLE;
  player.event = AUDIO_PLAY;
}

static void audio_stop_quiet (void)
{
  if (!player.is_playing)
    return;

  system_status.secondary_tone = false;
  audio_cmd_quiet_disable();
  stop_playback(false);
//  audio_set_volume_playback(player.volume_task);

  LOG_INFO("Stop playback quiet");
}

// TEST
static void audio_start_test (AudioNotify_t *audio_notify)
{
  if(player.is_playing)
    return;

  LOG_INFO("Start playback sinus %s", audio_notify->sample.filename);
//  audio_set_volume_playback(VOLUME_75mV);

  system_status.main_tone = true;

  init_generation(audio_notify->sample.sin_task);
  audio_generate_sine(&player, dma_buffer_tx, AUDIO_STEREO_PAIRS_FULL);

  audio_cmd_playback_enable();
  osDelay(1);

  start_playback();
}

static void audio_play_test (void)
{
  if (player.is_prepare_stoped)
  {
    player.is_stoped = true;
    return;
  }

  uint32_t offset =
      (player.buff_state == BUFFER_HALF) ? 0 : AUDIO_HALF_BUFFER_SIZE;
  uint8_t *buf_ptr = dma_buffer_tx + offset;

  audio_generate_sine(&player, buf_ptr, AUDIO_STEREO_PAIRS_HALF);

  player.buff_state = BUFFER_IDLE;
  player.event = AUDIO_PLAY;
}

static void audio_stop_test (void)
{
  if (!player.is_playing)
    return;

  stop_playback(false);
  audio_cmd_playback_disable();
//  audio_set_volume_playback(player.volume_task);
  audio_stop_amp_drv();
  LOG_INFO("Stop playback test");
}

////
static void start_playback (void)
{
//	if (player.priority > player.current_priority && player.is_playing)
//	{
//		HAL_I2S_DMAStop(CODEC_I2S_HANDLER);
//	}

  audio_cmd_I2S_to_DAC();

  player.is_playing = true;
  player.is_stoped = false;
  player.is_prepare_stoped = false;
  player.is_fade_stoped = false;
  player.event = AUDIO_PLAY;

  hi2s6.Init.MCLKOutput = I2S_MCLKOUTPUT_ENABLE;
  hi2s6.Init.Mode = I2S_MODE_MASTER_TX;
  hi2s6.Init.AudioFreq = I2S_AUDIOFREQ_48K;
  HAL_I2S_Init(CODEC_I2S_HANDLER);
  HAL_I2S_Transmit_DMA(CODEC_I2S_HANDLER, (uint16_t*) dma_buffer_tx, AUDIO_HALF_BUFFER_SIZE);
//	audio_set_volume(player.volume);
}

static void stop_playback (bool is_return)
{
  player.is_playing = false;
  player.is_stoped = true;
  player.duration = 0;
  player.buff_state = BUFFER_IDLE;

//  LOG_DEBUG("STOP");

  HAL_I2S_DMAStop(CODEC_I2S_HANDLER);
  hi2s6.Init.MCLKOutput = I2S_MCLKOUTPUT_DISABLE;
  HAL_I2S_Init(CODEC_I2S_HANDLER);

  if (player.is_motorola)
  {
    player.is_motorola = false;
    player.priority = AUDIO_PRIORITY_IDLE;
    LCDTaskEvent_t lcd_event = { .event = LCD_EVENT_SCREEN, .screen = MENU_TYPE_PREVIOUS };
    xQueueSend(xLCDQueueHandle, &lcd_event, portMAX_DELAY);
    return;
  }
  if (is_return)
  {
    LCDTaskEvent_t lcd_event = { .event = LCD_EVENT_BTN, .btn = {
      .button = BTN_RETURN_MENU,
      .pressed = true } };
    xQueueSend(xLCDQueueHandle, &lcd_event, portMAX_DELAY);
  }
}

static void check_progress (void)
{
  static uint8_t update_progree = 0;
  if ((update_progree++ > COUNT_PROGRESS) || player.is_prepare_stoped)
  {
    update_progree = 0;
    LCDTaskEvent_t lcd_event = {
	.event = LCD_EVENT_PROGRESS,
	.value = player.duration };
    xQueueSend(xLCDQueueHandle, &lcd_event, portMAX_DELAY);
  }
}

bool audio_get_arming(void)
{
    return player.is_arming;
}

bool audio_get_motorola(void)
{
    return player.is_motorola;
}

bool audio_get_playing(void)
{
    return player.is_playing;
}

void audio_volume_timeout (void)
{
  if(VOLUME_FADE_STEP > player.volume_current)
  {
    player.volume_current = 0;
    player.is_stoped = true;
    goto end;
  }
  else
  {
    player.volume_current -= VOLUME_FADE_STEP;
  }

  audio_set_volume_playback(player.volume_current);
  osTimerStart(VolumeTimerHandle, VOLUME_TIMER);
  return;

end:
  audio_set_volume_playback(player.volume_current);
  osTimerStop(VolumeTimerHandle);
}

void HAL_I2S_TxHalfCpltCallback (I2S_HandleTypeDef *hi2s)
{
  if (hi2s->Instance != SPI6)
    return;
  send_audio_notify_playing(BUFFER_HALF);
}

void HAL_I2S_TxCpltCallback (I2S_HandleTypeDef *hi2s)
{
  if (hi2s->Instance != SPI6)
    return;
  send_audio_notify_playing(BUFFER_FULL);
}

/* Keep the detector's full stereo window stable while DMA wraps around. */
static void dtmf_process_half (unsigned offset)
{
  /* Drop a whole window if the decoder still owns both blocks. */
  if (offset == 0)
    dtmf_copying = !dtmf_in_use[dtmf_block];

  if (dtmf_copying)
    memcpy(&dtmf_blocks[dtmf_block][offset], &dma_buffer_rx[offset], sizeof(dma_buffer_rx) / 2);

  dtmf_fill_tx_half(offset);

  /* Silent TX halves are normal while IN3R feeds the line outputs directly. */
  if ((dtmf_draining || dtmf_next_signal != SINUS_NONE ||
       dtmf_output == DTMF_OUT_HPL || dtmf_output == DTMF_OUT_LINE) &&
      dtmf_silent_halves == 2 && !dtmf_drain_notified)
  {
    AudioNotify_t notify = {0};
    if (send_audio_notify(&notify, AUDIO_DTMF_DRAINED, AUDIO_DTMF, player.priority, 0) == osOK)
      dtmf_drain_notified = true;
  }
  if (dtmf_draining) return;

  if (offset != 0 && dtmf_copying)
  {
    DTMFMessage_t msg = { .event = DTMF_CHECK, .data = dtmf_blocks[dtmf_block],
                          .in_use = &dtmf_in_use[dtmf_block] };
    *msg.in_use = 1;
    if (osMessageQueuePut(xDTMFQueueHandle, &msg, 0, 0) == osOK)
      dtmf_block ^= 1U;
    else
      *msg.in_use = 0;
  }
}

void HAL_I2SEx_TxRxHalfCpltCallback (I2S_HandleTypeDef *hi2s)
{
  if (hi2s->Instance == SPI6 && player.is_recording)
    dtmf_process_half(0);
}

void HAL_I2SEx_TxRxCpltCallback (I2S_HandleTypeDef *hi2s)
{
  if (hi2s->Instance == SPI6 && player.is_recording)
    dtmf_process_half(DTMF_HALF_BUFFER_RX_SIZE);
}

static osStatus_t send_audio_notify (AudioNotify_t *audio_notify,
				     AudioEvent_t event,
				     AudioType_t type,
				     AudioPriority_t priority,
				     uint32_t timeout)
{
  audio_notify->event = event;
  audio_notify->sample.type = type;
  audio_notify->priority = priority;
  return osMessageQueuePut(xAudioQueueHandle, audio_notify, 0, timeout);
}

static void send_audio_notify_playing (BufferState_t buff_state)
{
  if (!player.is_playing || player.event == AUDIO_STOP)
    return;

  player.buff_state = buff_state;

  AudioNotify_t audio_notify;
  AudioEvent_t event = player.is_stoped ? AUDIO_STOP : AUDIO_PLAY;

  send_audio_notify(&audio_notify, event, player.type, player.priority, 0);
}

static void audio_notify (AudioEvent_t event, AudioType_t type)
{
  AudioNotify_t audio_notify;

  if (send_audio_notify(&audio_notify, event, type, AUDIO_PRIORITY_LOW, 10) != osOK)
  {
    LOG_WARN("The event from KEYBOARD cannot be handled. The audio queue is full");
  }
}

static void send_screen_notify (MenuType screen)
{
  LCDTaskEvent_t lcd_event = { .event = LCD_EVENT_SCREEN };
  lcd_event.screen = screen;

  if (osMessageQueuePut(xLCDQueueHandle, &lcd_event, 0, 0) != osOK)
  {
    LOG_WARN("The lcd queue is full");
  }
}
