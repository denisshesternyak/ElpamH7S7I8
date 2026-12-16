/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * File Name          : freertos.c
 * Description        : Code for freertos applications
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2026 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "FreeRTOS.h"
#include "cmsis_os2.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <string.h>
#include <stdio.h>
#include "fatfs.h"
#include "usart.h"
#include "adc.h"
#include "app_freertos.h"
#include "events.h"
#include "sdfs.h"
#include "logger.h"
#include "lcd_menu.h"
#include "rs232.h"
#include "command_dispatcher.h"
#include "system_status.h"
#include "audio.h"
#include "keyboard.h"
#include "analog.h"
#include "tests.h"
#include "sdmmc.h"
#include "metadata.h"
#include "iwdg.h"
#include "dtmf.h"
#include "tester.h"
#include "test_types.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */
#define SELFTEST
#ifdef SELFTEST
__IO bool is_selftest = false;
osThreadId_t TestsTaskHandle;
const osThreadAttr_t testsTask_attributes = {
    .name = "testsTask",
    .stack_size = 512 * 4,
    .priority = (osPriority_t) osPriorityNormal1, };

void StartTestsTask (void *argument);
#endif
/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityBelowNormal,
};
/* Definitions for UartTask */
osThreadId_t UartTaskHandle;
const osThreadAttr_t UartTask_attributes = {
  .name = "UartTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal,
};
/* Definitions for AudioTask */
osThreadId_t AudioTaskHandle;
const osThreadAttr_t AudioTask_attributes = {
  .name = "AudioTask",
  .stack_size = 1024 * 4,
  .priority = (osPriority_t) osPriorityHigh,
};
/* Definitions for LcdTask */
osThreadId_t LcdTaskHandle;
const osThreadAttr_t LcdTask_attributes = {
  .name = "LcdTask",
  .stack_size = 1024 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for KeyboardTask */
osThreadId_t KeyboardTaskHandle;
const osThreadAttr_t KeyboardTask_attributes = {
  .name = "KeyboardTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for LoggerTask */
osThreadId_t LoggerTaskHandle;
const osThreadAttr_t LoggerTask_attributes = {
  .name = "LoggerTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for SDTask */
osThreadId_t SDTaskHandle;
const osThreadAttr_t SDTask_attributes = {
  .name = "SDTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityHigh,
};
/* Definitions for DTMFTask */
osThreadId_t DTMFTaskHandle;
const osThreadAttr_t DTMFTask_attributes = {
  .name = "DTMFTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal,
};
/* Definitions for TestADTask */
osThreadId_t TestADTaskHandle;
const osThreadAttr_t TestADTask_attributes = {
  .name = "TestADTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for xLCDQueue */
osMessageQueueId_t xLCDQueueHandle;
const osMessageQueueAttr_t xLCDQueue_attributes = {
  .name = "xLCDQueue"
};
/* Definitions for xAudioQueue */
osMessageQueueId_t xAudioQueueHandle;
const osMessageQueueAttr_t xAudioQueue_attributes = {
  .name = "xAudioQueue"
};
/* Definitions for xUartQueue */
osMessageQueueId_t xUartQueueHandle;
const osMessageQueueAttr_t xUartQueue_attributes = {
  .name = "xUartQueue"
};
/* Definitions for xLoggerQueue */
osMessageQueueId_t xLoggerQueueHandle;
const osMessageQueueAttr_t xLoggerQueue_attributes = {
  .name = "xLoggerQueue"
};
/* Definitions for xDTMFQueue */
osMessageQueueId_t xDTMFQueueHandle;
const osMessageQueueAttr_t xDTMFQueue_attributes = {
  .name = "xDTMFQueue"
};
/* Definitions for xTestADQueue */
osMessageQueueId_t xTestADQueueHandle;
const osMessageQueueAttr_t xTestADQueue_attributes = {
  .name = "xTestADQueue"
};
/* Definitions for BacklightTimer */
osTimerId_t BacklightTimerHandle;
const osTimerAttr_t BacklightTimer_attributes = {
  .name = "BacklightTimer"
};
/* Definitions for ArmTimer */
osTimerId_t ArmTimerHandle;
const osTimerAttr_t ArmTimer_attributes = {
  .name = "ArmTimer"
};
/* Definitions for AnnouncementTimer */
osTimerId_t AnnouncementTimerHandle;
const osTimerAttr_t AnnouncementTimer_attributes = {
  .name = "AnnouncementTimer"
};
/* Definitions for RecordingTimer */
osTimerId_t RecordingTimerHandle;
const osTimerAttr_t RecordingTimer_attributes = {
  .name = "RecordingTimer"
};
/* Definitions for DoubleCancelTimer */
osTimerId_t DoubleCancelTimerHandle;
const osTimerAttr_t DoubleCancelTimer_attributes = {
  .name = "DoubleCancelTimer"
};
/* Definitions for VolumeTimer */
osTimerId_t VolumeTimerHandle;
const osTimerAttr_t VolumeTimer_attributes = {
  .name = "VolumeTimer"
};
/* Definitions for LoggerMutex */
osMutexId_t LoggerMutexHandle;
const osMutexAttr_t LoggerMutex_attributes = {
  .name = "LoggerMutex"
};
/* Definitions for MetaMutex */
osMutexId_t MetaMutexHandle;
const osMutexAttr_t MetaMutex_attributes = {
  .name = "MetaMutex"
};
/* Definitions for LoggerBinarySem */
osSemaphoreId_t LoggerBinarySemHandle;
const osSemaphoreAttr_t LoggerBinarySem_attributes = {
  .name = "LoggerBinarySem"
};
/* Definitions for LcdBinarySem */
osSemaphoreId_t LcdBinarySemHandle;
const osSemaphoreAttr_t LcdBinarySem_attributes = {
  .name = "LcdBinarySem"
};
/* Definitions for KeyboardEvent */
osEventFlagsId_t KeyboardEventHandle;
const osEventFlagsAttr_t KeyboardEvent_attributes = {
  .name = "KeyboardEvent"
};
/* Definitions for SDEvent */
osEventFlagsId_t SDEventHandle;
const osEventFlagsAttr_t SDEvent_attributes = {
  .name = "SDEvent"
};
/* Definitions for DTMFEvent */
osEventFlagsId_t DTMFEventHandle;
const osEventFlagsAttr_t DTMFEvent_attributes = {
  .name = "DTMFEvent"
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
static LCDTaskEvent_t lcd_event = { .event = LCD_EVENT_RTC };
static AudioNotify_t audio_notify = {
    .event = AUDIO_TIMER,
    .sample.type = AUDIO_NONE,
    .priority = AUDIO_PRIORITY_LOW
};

void HAL_RTCEx_WakeUpTimerEventCallback (RTC_HandleTypeDef *hrtc)
{
#ifdef SELFTEST
  if (is_selftest)
    return;
#endif

  osMessageQueuePut(xLCDQueueHandle, &lcd_event, 0, 0);
  osMessageQueuePut(xAudioQueueHandle, &audio_notify, 0, 0);
}

void CreateAppTasks();
/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);
void StartUartTask(void *argument);
void StartAudioTask(void *argument);
void StartLcdTask(void *argument);
void StartKeyboardTask(void *argument);
void StartLoggerTask(void *argument);
void StartSDTask(void *argument);
void StartDTMFTask(void *argument);
void StartTestADTask(void *argument);
void BacklightCallback(void *argument);
void ArmCallback(void *argument);
void AnnouncementCallback(void *argument);
void RecordingCallback(void *argument);
void DoubleCancelCallback(void *argument);
void VolumeCallback(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */
  /* Create the mutex(es) */
  /* creation of LoggerMutex */
  LoggerMutexHandle = osMutexNew(&LoggerMutex_attributes);

  /* creation of MetaMutex */
  MetaMutexHandle = osMutexNew(&MetaMutex_attributes);

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* Create the semaphores(s) */
  /* creation of LoggerBinarySem */
  LoggerBinarySemHandle = osSemaphoreNew(1, 1, &LoggerBinarySem_attributes);

  /* creation of LcdBinarySem */
  LcdBinarySemHandle = osSemaphoreNew(1, 1, &LcdBinarySem_attributes);

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* Create the timer(s) */
  /* creation of BacklightTimer */
  BacklightTimerHandle = osTimerNew(BacklightCallback, osTimerOnce, NULL, &BacklightTimer_attributes);

  /* creation of ArmTimer */
  ArmTimerHandle = osTimerNew(ArmCallback, osTimerOnce, NULL, &ArmTimer_attributes);

  /* creation of AnnouncementTimer */
  AnnouncementTimerHandle = osTimerNew(AnnouncementCallback, osTimerOnce, NULL, &AnnouncementTimer_attributes);

  /* creation of RecordingTimer */
  RecordingTimerHandle = osTimerNew(RecordingCallback, osTimerOnce, NULL, &RecordingTimer_attributes);

  /* creation of DoubleCancelTimer */
  DoubleCancelTimerHandle = osTimerNew(DoubleCancelCallback, osTimerOnce, NULL, &DoubleCancelTimer_attributes);

  /* creation of VolumeTimer */
  VolumeTimerHandle = osTimerNew(VolumeCallback, osTimerOnce, NULL, &VolumeTimer_attributes);

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* Create the queue(s) */
  /* creation of xLCDQueue */
  xLCDQueueHandle = osMessageQueueNew (16, sizeof(LCDTaskEvent_t), &xLCDQueue_attributes);

  /* creation of xAudioQueue */
  xAudioQueueHandle = osMessageQueueNew (16, sizeof(AudioNotify_t), &xAudioQueue_attributes);

  /* creation of xUartQueue */
  xUartQueueHandle = osMessageQueueNew (16, sizeof(UartMessage_t), &xUartQueue_attributes);

  /* creation of xLoggerQueue */
  xLoggerQueueHandle = osMessageQueueNew (16, sizeof(LogMessage_t), &xLoggerQueue_attributes);

  /* creation of xDTMFQueue */
  xDTMFQueueHandle = osMessageQueueNew (16, sizeof(DTMFMessage_t), &xDTMFQueue_attributes);

  /* creation of xTestADQueue */
  xTestADQueueHandle = osMessageQueueNew (16, sizeof(TestADMessage_t), &xTestADQueue_attributes);

  /* USER CODE BEGIN RTOS_QUEUES */
#ifdef SELFTEST
  TestsTaskHandle = osThreadNew(StartTestsTask, NULL, &testsTask_attributes);
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);
#else
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* creation of UartTask */
  UartTaskHandle = osThreadNew(StartUartTask, NULL, &UartTask_attributes);

  /* creation of AudioTask */
  AudioTaskHandle = osThreadNew(StartAudioTask, NULL, &AudioTask_attributes);

  /* creation of LcdTask */
  LcdTaskHandle = osThreadNew(StartLcdTask, NULL, &LcdTask_attributes);

  /* creation of KeyboardTask */
  KeyboardTaskHandle = osThreadNew(StartKeyboardTask, NULL, &KeyboardTask_attributes);

  /* creation of LoggerTask */
  LoggerTaskHandle = osThreadNew(StartLoggerTask, NULL, &LoggerTask_attributes);

  /* creation of SDTask */
  SDTaskHandle = osThreadNew(StartSDTask, NULL, &SDTask_attributes);

  /* creation of DTMFTask */
  DTMFTaskHandle = osThreadNew(StartDTMFTask, NULL, &DTMFTask_attributes);

  /* creation of TestADTask */
  TestADTaskHandle = osThreadNew(StartTestADTask, NULL, &TestADTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
#endif
  /* USER CODE END RTOS_THREADS */

  /* creation of KeyboardEvent */
  KeyboardEventHandle = osEventFlagsNew(&KeyboardEvent_attributes);

  /* creation of SDEvent */
  SDEventHandle = osEventFlagsNew(&SDEvent_attributes);

  /* creation of DTMFEvent */
  DTMFEventHandle = osEventFlagsNew(&DTMFEvent_attributes);

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
void CreateAppTasks()
{
  UartTaskHandle = osThreadNew(StartUartTask, NULL, &UartTask_attributes);
  AudioTaskHandle = osThreadNew(StartAudioTask, NULL, &AudioTask_attributes);
  LcdTaskHandle = osThreadNew(StartLcdTask, NULL, &LcdTask_attributes);
  KeyboardTaskHandle = osThreadNew(StartKeyboardTask, NULL, &KeyboardTask_attributes);
  LoggerTaskHandle = osThreadNew(StartLoggerTask, NULL, &LoggerTask_attributes);
  SDTaskHandle = osThreadNew(StartSDTask, NULL, &SDTask_attributes);
  DTMFTaskHandle = osThreadNew(StartDTMFTask, NULL, &DTMFTask_attributes);
  TestADTaskHandle = osThreadNew(StartTestADTask, NULL, &TestADTask_attributes);
}
/**
 * @brief  Function implementing the defaultTask thread.
 * @param  argument: Not used
 * @retval None
 */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  analog_init();
  system_status_init();
//  eeprom_clear_slot(EEPROM_SLOT_DRV_PARAM, 2);
//  eeprom_clear_slot(EEPROM_SLOT_AMP_PARAM, 2);
//  eeprom_clear_slot(EEPROM_SLOT_DRIVER, 1);
//  eeprom_clear_slot(EEPROM_SLOT_VOLUME, 1);

//  osDelay(1000);
//  LOG_DEBUG("12v %d, 24v %d, cur %d, amp %d, drv %d",
//		  getRData(1, get_adc_value(ADC_12V)),
//		  getRData(1, get_adc_value(ADC_24V)),
//		  getRData(1, get_adc_value(ADC_CURRENT_MEAS)),
//		  getRData(1, get_adc_value(ADC_AMPLIFIER_MEAS)),
//		  getRData(1, get_adc_value(ADC_DRIVER_MEAS)));

  uint8_t check_version = 0;
  const uint32_t last_time = osKernelGetTickCount();
//  uint8_t count = 0;

  /* Infinite loop */
  for (;;)
  {
    if (!check_version && (osKernelGetTickCount() - last_time) > FW_SUCCESS_TIMEOUT)
    {
      if(metadata_status_update(FW_OK))
	LOG_INFO("FW confirmed: v%d.%d", VER_MAJOR, VER_MINOR);
      else
	LOG_INFO("FW v%d.%d", VER_MAJOR, VER_MINOR);

      check_version = 1;

//      LOG_DEBUG("Test DEBUG msg");
//      LOG_INFO("Test INFO msg");
//      LOG_WARN("Test WARN msg");
//      LOG_WARN("Creating a new test message with a long warning for displaying on the screen");
//      LOG_ERROR("Test ERROR msg");
//      LOG_ERROR("Test ERROR msg 2");
//      LOG_FATAL("Test FATAL msg");

//      DTMFMessage_t msg;
//      msg.event = DTMF_START;
//      msg.data = NULL;
//      osMessageQueuePut(xDTMFQueueHandle, &msg, 0, 0);
    }

//    count++;
//    if(count > 10)
//    {
//      LOG_DEBUG("line %d", (HAL_GPIO_ReadPin(LINE_DISCONNECT_GPIO_Port, LINE_DISCONNECT_Pin) == GPIO_PIN_RESET));
//      count = 0;
//    }

    HAL_IWDG_Refresh(&hiwdg);
//    printf("%d, %d, %d, %d, %d\r\n",
//    	  get_adc_value(ADC_12V),
//    	  get_adc_value(ADC_24V),
//    	  get_adc_value(ADC_CURRENT_MEAS),
//    	  get_adc_value(ADC_AMPLIFIER_MEAS),
//    	  get_adc_value(ADC_DRIVER_MEAS));
    if(!is_selftest)
      updatedStatusFaults();

    HAL_GPIO_TogglePin(LED_1_GPIO_Port, LED_1_Pin);
//    LOG_DEBUG("DefaultTask %d", count++);
    osDelay(500);
  }
  /* USER CODE END StartDefaultTask */
}

/* USER CODE BEGIN Header_StartUartTask */
/**
 * @brief Function implementing the UartTask thread.
 * @param argument: Not used
 * @retval None
 */
/* USER CODE END Header_StartUartTask */
void StartUartTask(void *argument)
{
  /* USER CODE BEGIN StartUartTask */
  rs232_init();

  // === Register all handlers from  command_dispatcher ===
  prepare_outputs_on(tester_all_on);
  prepare_outputs_off(tester_all_off);

  rs232_register_arm(handle_arm);
  rs232_register_all_clear_1(handle_all_clear_1);
  rs232_register_all_clear_2(handle_all_clear_2);
  rs232_register_alarm(handle_alarm);
  rs232_register_chemical(handle_chemical);
  rs232_register_disarm(handle_disarm);
  rs232_register_cancel(handle_cancel);
  rs232_register_quiet_test(handle_quiet_test);
  rs232_register_reserve_1(handle_reserve_1);
  rs232_register_reserve_2(handle_reserve_2);
  rs232_register_reserve_3(handle_reserve_3);
  rs232_register_remote_pa(handle_remote_pa);
  rs232_register_reset(handle_reset);
  rs232_register_volume_up(volume_up_handler);
  rs232_register_volume_down(volume_down_handler);
  rs232_register_report(system_fill_report);
  rs232_register_unknown(handle_unknown_command);

  rs232_register_enter(handle_enter_command);
  rs232_register_up(handle_up_command);
  rs232_register_down(handle_down_command);
  rs232_register_esc(handle_esc_command);
  rs232_register_cnlbtn(handle_cancel_command);
  rs232_register_test(handle_test_command);
  rs232_register_announc(handle_announc_command);
  rs232_register_message(handle_message_command);
  rs232_register_almbtn(handle_alarm_command);
  rs232_register_armbtn(handle_arm_command);

  rs232_register_amp_t1(handle_amp_t1_command);
  rs232_register_amp_t2(handle_amp_t2_command);
  rs232_register_amp_t3(handle_amp_t3_command);
  rs232_register_amp_t4(handle_amp_t4_command);
  rs232_register_amp_t5(handle_amp_t5_command);
  rs232_register_amp_t6(handle_amp_t6_command);
  rs232_register_amp_t7(handle_amp_t7_command);
  rs232_register_amp_t8(handle_amp_t8_command);
  rs232_register_amp_t9(handle_amp_t9_command);
  rs232_register_amp_t10(handle_amp_t10_command);
  rs232_register_amp_on(handle_amp_on_command);
  rs232_register_drv_on(handle_drv_on_command);
  rs232_register_amp_st(handle_amp_st_command);
  rs232_register_osc_on(handle_osc_on_command);

  rs232_register_btn_1(handle_btn_1_command);
  rs232_register_btn_8(handle_btn_8_command);
  rs232_register_btn_9(handle_btn_9_command);
  rs232_register_btn_left(handle_btn_left_command);
  rs232_register_btn_right(handle_btn_right_command);
  rs232_register_btn_hot_chem(handle_btn_hot_chem_command);
  rs232_register_btn_hot_abc(handle_btn_hot_abc_command);

  UartMessage_t msg;
  /* Infinite loop */
  for (;;)
  {
    if (osMessageQueueGet(xUartQueueHandle, &msg, NULL, osWaitForever) == osOK)
    {
      rs232_process(&msg);
    }
  }
  /* USER CODE END StartUartTask */
}

/* USER CODE BEGIN Header_StartAudioTask */
/**
 * @brief Function implementing the AudioTask thread.
 * @param argument: Not used
 * @retval None
 */
/* USER CODE END Header_StartAudioTask */
void StartAudioTask(void *argument)
{
  /* USER CODE BEGIN StartAudioTask */
  audio_init();

  AudioNotify_t audio_notify;

  /* Infinite loop */
  for (;;)
  {
    if (osMessageQueueGet(xAudioQueueHandle, &audio_notify, NULL, audio_queue_timeout()) == osOK)
    {
      audio_process(&audio_notify);
    }
  }
  /* USER CODE END StartAudioTask */
}

/* USER CODE BEGIN Header_StartLcdTask */
/**
 * @brief Function implementing the LcdTask thread.
 * @param argument: Not used
 * @retval None
 */
/* USER CODE END Header_StartLcdTask */
void StartLcdTask(void *argument)
{
  /* USER CODE BEGIN StartLcdTask */
#ifndef SELFTEST
  hx8357_init();
#endif

  //  osDelay(1000);
//  audio_notify_start_task_low(AUDIO_SIN, SINUS_1000HZ_120S, NULL);
//  osDelay(5000);
//  audio_notify_low(AUDIO_PREPARE_STOP, AUDIO_SIN);

  lcd_register_arming(audio_get_arming);

  lcd_volume_indicator (audio_get_volume_level);

  menu_init();

  LCDTaskEvent_t lcd_event;
  /* Infinite loop */
  for (;;)
  {
    if (osMessageQueueGet(xLCDQueueHandle, &lcd_event, NULL, osWaitForever) == osOK)
    {
      switch (lcd_event.event)
      {
	case LCD_EVENT_BTN:
	  menu_handle_button(lcd_event.btn);
	  break;
	case LCD_EVENT_PROGRESS:
	  update_progress_bar(lcd_event.value);
	  break;
	case LCD_EVENT_RTC:
	  update_date_time();
	  break;
	case LCD_EVENT_SCREEN:
	  change_screen(lcd_event.screen);
	  break;
	case LCD_EVENT_AMP:
	  change_amp_srtatus(&lcd_event.testMsg);
	  break;
	case LCD_EVENT_DRV:
	  change_drv_srtatus(&lcd_event.testMsg);
	  break;
	case LCD_EVENT_BATT:
	  change_batt_srtatus(&lcd_event.testMsg);
	  break;
      }
    }
  }
  /* USER CODE END StartLcdTask */
}

/* USER CODE BEGIN Header_StartKeyboardTask */
/**
 * @brief Function implementing the KeyboardTask thread.
 * @param argument: Not used
 * @retval None
 */
/* USER CODE END Header_StartKeyboardTask */
void StartKeyboardTask(void *argument)
{
  /* USER CODE BEGIN StartKeyboardTask */
  keyboard_init();
  KeyEvent_t ev;
  /* Infinite loop */
  for (;;)
  {
    osEventFlagsWait(KeyboardEventHandle, KEYBOARD_EVENT, osFlagsWaitAll, osWaitForever);
    keyboard_process(&ev);

    if (ev.pressed)
    {
      LCDTaskEvent_t lcd_event = { .event = LCD_EVENT_BTN, .btn = ev };
      osMessageQueuePut(xLCDQueueHandle, &lcd_event, 0, 100);
    }

    ev.pressed = false;
  }
  /* USER CODE END StartKeyboardTask */
}

/* USER CODE BEGIN Header_StartLoggerTask */
/**
 * @brief Function implementing the LoggerTask thread.
 * @param argument: Not used
 * @retval None
 */
/* USER CODE END Header_StartLoggerTask */
void StartLoggerTask(void *argument)
{
  /* USER CODE BEGIN StartLoggerTask */
#if !USED_SD
  logger_init();
#endif
  LogMessage_t msg;

  /* Infinite loop */
  for (;;)
  {
    if (osMessageQueueGet(xLoggerQueueHandle, &msg, NULL, osWaitForever) == osOK)
    {
      logger_process(&msg);
    }
  }
  /* USER CODE END StartLoggerTask */
}

/* USER CODE BEGIN Header_StartSDTask */
/**
 * @brief Function implementing the SDTask thread.
 * @param argument: Not used
 * @retval None
 */
/* USER CODE END Header_StartSDTask */
void StartSDTask(void *argument)
{
  /* USER CODE BEGIN StartSDTask */
//  osDelay(2000);
  if (sdfs_is_detected())
  {
    osEventFlagsSet(SDEventHandle, SD_EVENT);
  }
  /* Infinite loop */
  for (;;)
  {
    osEventFlagsWait(SDEventHandle, SD_EVENT, osFlagsWaitAll, osWaitForever);
    osDelay(50);

    if (sdfs_is_detected())
    {
      LOG_INFO("uSD connected");

      if (!sdfs_state.is_init)
      {
	MX_FATFS_Init();
	MX_SDMMC1_SD_Init();
	sdfs_state.is_init = true;
	LOG_INFO("uSD initialization");
      }

      if (!sdfs_state.is_mounted)
      {
	if (sdfs_mount_drive())
	{
	  LOG_INFO("uSD mounting");
#if USED_SD
	  logger_init();
#endif
	}
	else
	{
	  LOG_ERROR("uSD mounting failed");
	}
//	sdfs_list_messages(NULL, NULL);
      }
    }
    else
    {
      LOG_INFO("uSD disconnected");

#if USED_SD
      logger_close();
#endif

      if (sdfs_state.is_mounted)
      {
	sdfs_unmount_drive();
	LOG_INFO("uSD unmounting");
      }

      if (sdfs_state.is_init)
      {
	HAL_SD_DeInit(&hsd1);
	sdfs_state.is_init = false;
	LOG_INFO("uSD deinitialization");
      }

      FATFS_UnLinkDriver(SDPath);
    }
  }
  /* USER CODE END StartSDTask */
}

/* USER CODE BEGIN Header_StartDTMFTask */
/**
* @brief Function implementing the DTMFTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartDTMFTask */
void StartDTMFTask(void *argument)
{
  /* USER CODE BEGIN StartDTMFTask */
  HAL_GPIO_WritePin(GEN_OFFHOOK_GPIO_Port, GEN_OFFHOOK_Pin, GPIO_PIN_RESET);

  dtmf_init();
  DTMFMessage_t msg;
  /* Infinite loop */
  for(;;)
  {
    if (osMessageQueueGet(xDTMFQueueHandle, &msg, NULL, osWaitForever) == osOK)
    {
      dtmf_process(&msg);
    }
  }
  /* USER CODE END StartDTMFTask */
}

/* USER CODE BEGIN Header_StartTestADTask */
/**
* @brief Function implementing the TestADTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTestADTask */
void StartTestADTask(void *argument)
{
  /* USER CODE BEGIN StartTestADTask */
  TestADMessage_t msg;
  /* Infinite loop */
  for(;;)
  {
    if (osMessageQueueGet(xTestADQueueHandle, &msg, NULL, osWaitForever) == osOK)
    {
      switch (msg.event)
      {
      case TEST_START_SINUS:
	test_amp_drv();
	break;
      case TEST_START_SILENT:
	RunSilentTest();
      	break;
      case TEST_START_BATT:
	RunBatteriesTest(true);
      	break;
      case TEST_START_AMP:
	RunAmplifiresTest(true);
      	break;
      case TEST_START_DRV:
	RunDriversTest(true);
      	break;

      default:
	break;
      }
    }
  }
  /* USER CODE END StartTestADTask */
}

/* BacklightCallback function */
void BacklightCallback(void *argument)
{
  /* USER CODE BEGIN BacklightCallback */
  LCDTaskEvent_t lcd_event = { .event = LCD_EVENT_SCREEN };
  lcd_event.screen = MENU_TYPE_IDLE;

  if (osMessageQueuePut(xLCDQueueHandle, &lcd_event, 0, 0) != osOK)
  {
    LOG_WARN("The lcd queue is full");
  }
  /* USER CODE END BacklightCallback */
}

/* ArmCallback function */
void ArmCallback(void *argument)
{
  /* USER CODE BEGIN ArmCallback */
  audio_arm_timeout();
  /* USER CODE END ArmCallback */
}

/* AnnouncementCallback function */
void AnnouncementCallback(void *argument)
{
  /* USER CODE BEGIN AnnouncementCallback */
  audio_announcement_timeout ();
  /* USER CODE END AnnouncementCallback */
}

/* RecordingCallback function */
void RecordingCallback(void *argument)
{
  /* USER CODE BEGIN RecordingCallback */
  LOG_DEBUG("DTMF listening time's up");
  audio_recording_timeout();
  change_screen(MENU_TYPE_PREVIOUS);
  /* USER CODE END RecordingCallback */
}

/* DoubleCancelCallback function */
void DoubleCancelCallback(void *argument)
{
  /* USER CODE BEGIN DoubleCancelCallback */
  lcd_double_cancel_timeout();
  motorola_double_cancel_timeout();
  /* USER CODE END DoubleCancelCallback */
}

/* VolumeCallback function */
void VolumeCallback(void *argument)
{
  /* USER CODE BEGIN VolumeCallback */
  audio_volume_timeout();
  /* USER CODE END VolumeCallback */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */
#ifdef SELFTEST
void StartTestsTask (void *argument)
{
  is_selftest = true;

  HAL_GPIO_WritePin(LCD_PWM_GPIO_Port, LCD_PWM_Pin, GPIO_PIN_SET);

  hx8357_init();

  test_board();

  HAL_GPIO_WritePin(LCD_PWM_GPIO_Port, LCD_PWM_Pin, GPIO_PIN_RESET);

  CreateAppTasks();

  is_selftest = false;
  osThreadTerminate(TestsTaskHandle);

  /* Infinite loop */
  for (;;)
  {
  }
}
#endif
/* USER CODE END Application */

