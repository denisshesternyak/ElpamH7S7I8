#include "dtmf.h"
#include <math.h>
#include "main.h"
#include "gpio.h"
#include "logger.h"
#include "app_freertos.h"
#include "events.h"
#include "audio.h"
#include "lcd_types.h"
#include "defines.h"

#define DTMF_TEST_NUMBER 	0

#define FS 			48000.0f
#define PASS_COUNT 		3
#define DTMF_PASSWORD_TIMEOUT_SEC 3U
#define TRASH 			50000000000LL
#define GOERTZEL_SHIFT  	14

static int16_t samples[DTMF_HALF_BUFFER_RX_SIZE];
static int64_t power_all[DTMF_COUNT_NUM];
static int32_t coeff[DTMF_COUNT_NUM];
static const uint16_t f_tone[DTMF_COUNT_NUM] = {
    697,
    770,
    852,
    941,
    1209,
    1336,
    1477,
    1633 };
static const char row_col[DTMF_HALF_COUNT_NUM][DTMF_HALF_COUNT_NUM] = {
    { '1', '2', '3', 'A' },
    { '4', '5', '6', 'B' },
    { '7', '8', '9', 'C' },
    { '*', '0', '#', 'D' } };

static bool is_pass_confirm;
static char passwordBuffer[PASS_COUNT] = { 0 };
static uint8_t passwordIndex = 0;
static uint32_t last_activity_tick;
static bool waiting_for_siren;
static const char correctPassword[] = DTMF_PASSWORD;
static bool release_btn = false;
static bool is_dtmf_running = false;
static bool cancel_pending;
static uint32_t cancel_tick;
static bool ready_beep_pending;
static uint32_t first_beep_tick;
static DTMFLine_t active_line = DTMF_LINE_NONE;

static void dtmf_clear_pass ();
static int64_t goertzel (const int16_t *sample, int32_t coeff);
static void post_test (void);
static void digit_handler (char digit);

static void dtmf_start (DTMFLine_t line);
static void dtmf_check (DTMFMessage_t *msg);
static void dtmf_stop (void);
static void notify_audio (AudioEvent_t event, AudioType_t type);
static void notify_arming (bool arming);
static bool notify_audio_start_task_medium (AudioType_t type, SinTask_t task);

#if DTMF_TEST_NUMBER
#define DTMF_AMP 		15000
static void sin_data(int f_row, int f_col)
{
    for (int i = 0; i < DTMF_HALF_BUFFER_RX_SIZE; i++)
    {
        double t = (double)i / FS;

        double s1 = sin(2.0 * M_PI * f_row * t);
        double s2 = sin(2.0 * M_PI * f_col * t);

        int32_t value = (int32_t)round(
            (s1 + s2) * DTMF_AMP
        );

        samples[i] = (int16_t)value;
    }

    for (uint8_t i = 0; i < 8; i++)
    {
        power_all[i] = goertzel(samples, coeff[i]);
    }

    post_test();
    release_btn = true;
}

static void set_number(char n)
{
  switch(n)
  {
    case '1': sin_data(697, 1209); break;
    case '2': sin_data(697, 1336); break;
    case '3': sin_data(697, 1477); break;
    case '4': sin_data(770, 1209); break;
    case '5': sin_data(770, 1336); break;
    case '6': sin_data(770, 1477); break;
    case '7': sin_data(852, 1209); break;
    case '8': sin_data(852, 1336); break;
    case '9': sin_data(852, 1477); break;
    case '*': sin_data(941, 1209); break;
    case '0': sin_data(941, 1336); break;
    case '#': sin_data(941, 1477); break;
    case 'A': sin_data(697, 1633); break;
    case 'B': sin_data(770, 1633); break;
    case 'C': sin_data(852, 1633); break;
    case 'D': sin_data(941, 1633); break;
  }
}
#endif

static bool dtmf_line_low (DTMFLine_t line)
{
  if (line == DTMF_LINE_LOCAL)
    return HAL_GPIO_ReadPin(LOCAL_OH_GPIO_Port, LOCAL_OH_Pin) == GPIO_PIN_RESET;
  if (line == DTMF_LINE_RING)
    return HAL_GPIO_ReadPin(RING_GPIO_Port, RING_Pin) == GPIO_PIN_RESET;
  return false;
}

void dtmf_init (void)
{
  for (uint8_t i = 0; i < DTMF_COUNT_NUM; i++)
  {
    coeff[i] = (int32_t) (2.0 * cos(2.0 * M_PI * f_tone[i] / FS) * (1 << GOERTZEL_SHIFT));
  }
  release_btn = true;

#if !DTMF_TEST_NUMBER
  if (dtmf_line_low(DTMF_LINE_LOCAL))
    dtmf_start(DTMF_LINE_LOCAL);
  else if (dtmf_line_low(DTMF_LINE_RING))
    dtmf_start(DTMF_LINE_RING);
#else
  osDelay(5000);
  dtmf_start(DTMF_LINE_LOCAL);
  osDelay(1000);

  set_number('1');
  set_number('2');
  set_number('3');
  osDelay(1000);

  set_number('8');
  set_number('3');
  osDelay(3000);

  set_number('5');
  osDelay(100);
  set_number('5');
  osDelay(2000);

  set_number('8');
  set_number('2');
#endif
}

static void restart_recording_timer (void)
{
  last_activity_tick = osKernelGetTickCount();
  osTimerStart(RecordingTimerHandle, RECORDING_TIME);
}

static void return_to_previous_screen (void)
{
  LCDTaskEvent_t lcd_event = { .event = LCD_EVENT_SCREEN, .screen = MENU_TYPE_PREVIOUS };
  if (osMessageQueuePut(xLCDQueueHandle, &lcd_event, 0, 10) != osOK)
    LOG_ERROR("DTMF screen return queue full");
}

void dtmf_process (DTMFMessage_t *msg)
{
  switch (msg->event)
  {
    case DTMF_IDLE:
      break;
    case DTMF_START:
      if (dtmf_line_low(msg->line))
        dtmf_start(msg->line);
      break;
    case DTMF_HANGUP:
      if (msg->line != DTMF_LINE_NONE && msg->line == active_line && !dtmf_line_low(msg->line))
        dtmf_stop();
      break;
    case DTMF_CHECK:
      dtmf_check(msg);
      break;
    case DTMF_TIMEOUT:
      /* The timer callback may already have queued a timeout before a key press. */
      if (!waiting_for_siren && osKernelGetTickCount() - last_activity_tick >= RECORDING_TIME)
        dtmf_stop();
      break;
    case DTMF_SIREN_FINISHED:
      if (waiting_for_siren && !audio_dtmf_siren_active())
      {
        waiting_for_siren = false;
        if (is_dtmf_running)
          dtmf_stop();
        else
          return_to_previous_screen();
      }
      break;
    case DTMF_STOP:
      dtmf_stop();
      break;
    default:
      break;
  }
}

static void dtmf_start (DTMFLine_t line)
{
  /* A new off-hook edge must not interrupt a siren left playing after hangup. */
  if (is_dtmf_running || line == DTMF_LINE_NONE || waiting_for_siren || audio_dtmf_siren_active()) return;

  cancel_pending = false;
  active_line = line;
  if (line == DTMF_LINE_RING)
    HAL_GPIO_WritePin(GEN_OFFHOOK_GPIO_Port, GEN_OFFHOOK_Pin, GPIO_PIN_SET);
  release_btn = true;
  is_dtmf_running = true;
  restart_recording_timer();

  LCDTaskEvent_t lcd_event = { .event = LCD_EVENT_SCREEN, .screen = MENU_TYPE_DTMF };
  osMessageQueuePut(xLCDQueueHandle, &lcd_event, 0, 0);

  notify_audio(AUDIO_STOP, AUDIO_CURRENT_TYPE);
  osDelay(2000);

  #if !DTMF_TEST_NUMBER
  if (!dtmf_line_low(line))
  {
    dtmf_stop();
    return;
  }
#endif
  if (!notify_audio_start_task_medium(AUDIO_DTMF, SINUS_420HZ_100mS))
  {
    dtmf_stop();
    return;
  }
  first_beep_tick = osKernelGetTickCount();
  ready_beep_pending = true;
}

static void dtmf_check (DTMFMessage_t *msg)
{
  if (!msg->data) return;

  if (is_dtmf_running)
  {
    for (size_t i = 0; i < DTMF_HALF_BUFFER_RX_SIZE; i++)
      samples[i] = msg->data[2 * i + 1]; // IN3R
  }
  if (msg->in_use)
    *msg->in_use = 0;
  if (!is_dtmf_running) return;

  uint32_t now = osKernelGetTickCount();
  if (passwordIndex && now - last_activity_tick >= DTMF_PASSWORD_TIMEOUT_SEC * osKernelGetTickFreq())
    dtmf_clear_pass();

  if (ready_beep_pending && now - first_beep_tick >= osKernelGetTickFreq())
  {
    ready_beep_pending = false;
    notify_audio_start_task_medium(AUDIO_DTMF, SINUS_420HZ_100mS);
  }

  for (uint8_t i = 0; i < DTMF_COUNT_NUM; i++)
  {
    power_all[i] = goertzel(samples, coeff[i]);
  }

  post_test();
}

static void dtmf_stop (void)
{
  if (!is_dtmf_running) return;
  if (active_line == DTMF_LINE_RING)
    HAL_GPIO_WritePin(GEN_OFFHOOK_GPIO_Port, GEN_OFFHOOK_Pin, GPIO_PIN_RESET);

  /* Hangup releases the line immediately, even while the siren is fading. */
  waiting_for_siren = audio_dtmf_siren_active();
  if (!waiting_for_siren)
    return_to_previous_screen();

  active_line = DTMF_LINE_NONE;
  is_dtmf_running = false;
  ready_beep_pending = false;
  cancel_pending = false;
  osTimerStop(RecordingTimerHandle);
  dtmf_clear_pass();
  notify_audio(AUDIO_DTMF_END_SESSION, AUDIO_DTMF);
}

static void dtmf_clear_pass ()
{
  is_pass_confirm = false;
  passwordIndex = 0;
  memset(passwordBuffer, 0, sizeof(passwordBuffer));
}

static int64_t goertzel (const int16_t *sample, int32_t coefficient)
{
  int64_t q0 = 0;
  int64_t q1 = 0;
  int64_t q2 = 0;

  for (int32_t i = 0; i < DTMF_HALF_BUFFER_RX_SIZE; i++)
  {
    q0 = (int64_t) sample[i] + (((int64_t) coefficient * q1) >> GOERTZEL_SHIFT) - q2;

    q2 = q1;
    q1 = q0;
  }

  int64_t p1 = q1 * q1;
  int64_t p2 = q2 * q2;

  int64_t p3 = (((int64_t) coefficient * q1) >> GOERTZEL_SHIFT) * q2;

  int64_t power = p1 + p2 - p3;

  if (power < 0)
    power = 0;

  return power;
}

static void post_test (void)
{
  int32_t row = -1, col = -1;
  int64_t max_row = 0, max_col = 0;

  for (int i = 0; i < 4; i++)
    if (power_all[i] > max_row)
    {
      max_row = power_all[i];
      row = i;
    }
  for (int i = 4; i < 8; i++)
    if (power_all[i] > max_col)
    {
      max_col = power_all[i];
      col = i - 4;
    }

  if (row < 0 || col < 0 || max_row < TRASH || max_col < TRASH)
  {
    release_btn = true;
    return;
  }

  int64_t second_row = 0, second_col = 0;
  for (int i = 0; i < 4; i++)
    if (i != row && power_all[i] > second_row)
      second_row = power_all[i];
  for (int i = 4; i < 8; i++)
    if (i - 4 != col && power_all[i] > second_col)
      second_col = power_all[i];

  if (max_row < 3 * second_row || max_col < 3 * second_col)
  {
    release_btn = true;
    return;
  }

  if (!release_btn)
    return;
  release_btn = false;

  char digit = row_col[row][col];
  digit_handler(digit);
}

static void start_siren (SinTask_t task)
{
  if (notify_audio_start_task_medium(AUDIO_DTMF, task))
  {
    waiting_for_siren = true;
    osTimerStop(RecordingTimerHandle);
  }
}

static void digit_handler (char digit)
{
  const bool locked = audio_dtmf_commands_locked();
  if (locked && digit != '5')
    return;

  if (cancel_pending)
  {
    cancel_pending = false;
    if (digit == '5' && osKernelGetTickCount() - cancel_tick < DOUBLE_CANCEL &&
        audio_dtmf_line_active())
    {
      notify_audio(AUDIO_PREPARE_IMMEDIATE_STOP, AUDIO_DTMF);
      restart_recording_timer();
      return;
    }
  }

  if (!is_pass_confirm)
  {
    if (locked) return;
    passwordBuffer[passwordIndex++] = digit;
    if (passwordIndex >= PASS_COUNT)
    {
      bool match = (strncmp(passwordBuffer, correctPassword, PASS_COUNT) == 0);
      dtmf_clear_pass();
      if (match)
      {
        ready_beep_pending = false;
        notify_audio_start_task_medium(AUDIO_DTMF, SINUS_420HZ_100mS);
        is_pass_confirm = true;
        LOG_INFO("DTMF: Password confirmed");
      }
      else
      {
        LOG_WARN("DTMF: Incorrect password");
      }
    }
    restart_recording_timer();
  }
  else
  {
    if (digit == '8')
    {
      LOG_INFO("DTMF '*_ARM__'");
      notify_arming(true);
      restart_recording_timer();
    }
    else if (digit == '5')
    {
      LOG_INFO("DTMF '*DISARM'");
      cancel_pending = audio_dtmf_line_active();
      cancel_tick = osKernelGetTickCount();
      notify_audio(AUDIO_PREPARE_STOP, AUDIO_DTMF);
      /* Manual stop keeps the call open for another command. */
      waiting_for_siren = false;
      restart_recording_timer();
      notify_arming(false);
      /* Keep the session authenticated when stopping playback. */
      if (!locked)
        dtmf_clear_pass();
    }
    else if (digit == '1')
    {
      LOG_INFO("DTMF '*I_WAIL'");
      start_siren(SINUS_REGULAR_120S);
    }
    else if (digit == '2')
    {
      LOG_INFO("DTMF '*CHEM_A'");
      start_siren(SINUS_CHEMICAL_90S);
    }
    else if (digit == '3')
    {
      LOG_INFO("DTMF '*A_CLR1'");
      start_siren(SINUS_ALL_CLEAR_60S);
    }
    else if (digit == '4')
    {
      LOG_INFO("DTMF '*A_CLR2'");
      start_siren(SINUS_ALL_CLEAR_120S);
    }
    else if (digit == '6')
    {
      LOG_INFO("DTMF '*_VOICE'");
      notify_audio(AUDIO_DTMF_VOICE, AUDIO_DTMF);
      restart_recording_timer();
    }
  }
}

static void notify_audio (AudioEvent_t event, AudioType_t type)
{
  AudioNotify_t audio_notify = {
      .event = event,
      .priority = AUDIO_PRIORITY_MEDIUM,
      .sample = { .type = type } };

  osMessageQueuePut(xAudioQueueHandle, &audio_notify, 0, 10);
}

static void notify_arming (bool arming)
{
  AudioNotify_t audio_notify = {
      .event = AUDIO_ARMIG,
      .priority = AUDIO_PRIORITY_MEDIUM,
      .arming = arming };
  osMessageQueuePut(xAudioQueueHandle, &audio_notify, 0, 10);
}

static bool notify_audio_start_task_medium (AudioType_t type, SinTask_t task)
{
  AudioNotify_t audio_notify = {
      .event = AUDIO_START,
      .priority = AUDIO_PRIORITY_MEDIUM,
      .sample = {
	  .type = type,
	  .sin_task = task } };

  if (osMessageQueuePut(xAudioQueueHandle, &audio_notify, 0, 10) == osOK)
    return true;
  LOG_ERROR("DTMF audio start queue full");
  return false;
}
