#include "lcd_menu.h"
#include "FreeRTOS.h"
#include "cmsis_os2.h"
#include "queue.h"

#include "ff.h"
#include <string.h>
#include <stdio.h>
#include "lcd_color_rgb565.h"
#include "Speaker-1_80x74.h"
#include "m2_80x74.h"
#include "lcd_widget_progress_bar.h"
#include "lcd_widget_volume_indicator.h"
#include "lcd_widget_volume.h"
#include "lcd_widget_amp_param.h"
#include "lcd_widget_drv_param.h"
#include "lcd_widget_date_time.h"
#include "lcd_widget_faults_indicator.h"
#include "lcd_widget_batteries_indicator.h"
#include "lcd_widget_test_drivers_indicator.h"
#include "lcd_widget_test_ampl_indicator.h"
#include "lcd_widget_report_indicator.h"
#include "lcd_widget_motorola.h"
#include "lcd_widget_dtmf.h"
#include "lcd_widget_volume.h"
#include "lcd_widget_driver.h"
#include "lcd_widget_logging.h"
#include "app_freertos.h"
#include "audio.h"
#include "rtc.h"
#include "sdfs.h"
#include "analog.h"
#include "system_status.h"
#include "metadata.h"
#include "lcd_widget_password.h"
#include "tester.h"

//bool isResetPasswordAfterIdle = false;

static bool isBacklightOn = false;
static bool is_motorola = false;
static bool is_dtmf = false;
static bool is_tests_motorola_run = false;
static bool is_tests_dtmf_run = false;
static bool is_tests_manual_run = false;
volatile static bool is_double_cancel = false;

#define MAX_MENU_POOL 40

static Menu menuPool[MAX_MENU_POOL];
static uint8_t menuPoolIndex = 0;

static char listFilenames[MAX_MENU_ITEMS][FF_MAX_LFN] __attribute__((section(".extram")));
//const char *selectedFile = NULL;

Menu *currentMenu = NULL;
Menu *idleMenu = NULL;
Menu *rootMenu = NULL;
Menu *messagesMenu = NULL;
Menu *sirenMenu = NULL;
Menu *announcementMenu = NULL;
Menu *testMenu = NULL;
Menu *reportMenu = NULL;
Menu *messagePlayMenu = NULL;
Menu *batteriesTestMenu = NULL;
Menu *apmplifiresTestMunu = NULL;
Menu *driversTestMenu = NULL;
Menu *alarm_info_menu = NULL;
Menu *maintenanceMenu = NULL;
Menu *clockMenu = NULL;
Menu *languageMenu = NULL;
Menu *softwareMenu = NULL;
Menu *sinusMenu = NULL;
Menu *sinusInfoMenu = NULL;
Menu *motorolaInfoMenu = NULL;
Menu *dtmfInfoMenu = NULL;
Menu* passwordMenu = NULL;
Menu* volumeMenu = NULL;
Menu* ampParamMenu = NULL;
Menu* drvParamMenu = NULL;
Menu* driverMenu = NULL;
Menu* confirmMenu = NULL;
Menu* loggingMenu = NULL;
//static uint8_t volumeValue = 10;

////////////////////////////////////////////////////////////////////////////////////////////////////////////
MenuImage menu_speaker_img = {
    .image = speaker_img,
    .x = ((HX8357_TFTWIDTH / 2) - (SPEAKER_IMG_WIDTH / 2)),
    .y = 160,
    .w = SPEAKER_IMG_WIDTH,
    .h = SPEAKER_IMG_HEIGHT };
//////////////////////////////////////////////////////////////////////////////////////////////////////////

MenuImage menu_microfon_img = {
    .image = microfon_img,
    .x = ((HX8357_TFTWIDTH / 2) - (MICROFON_IMG_WIDTH / 2)),
    .y = 120,
    .w = MICROFON_IMG_WIDTH,
    .h = MICROFON_IMG_HEIGHT };
//////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_VISIBLE_ITEMS 8

#define TIME_HEIGHT 9

#define MENU_ITEM_HEIGHT 26

#define DEBUG_INFO_Y 290
#define STATUS_BAR_HEIGHT 24  
#define LOGO_X_POS 10
#define LOGO_Y_POS 12

#define SERIAL_X_POS 340     
#define SERIAL_Y_POS 28

#define STATUS_BAR_LINE_Y_POS  51
#define TITLE_MENU_Y_POS  (STATUS_BAR_LINE_Y_POS + 15)

#define TEXT_Y_POS  (TITLE_MENU_Y_POS + 45)
#define IDLE_Y_POS  (TITLE_MENU_Y_POS + 35)
#define BAT_Y_POS  (TITLE_MENU_Y_POS + 35)
#define AMP_Y_POS  (TITLE_MENU_Y_POS + 50)
#define DRV_Y_POS  (TITLE_MENU_Y_POS + 50)
#define REPORT_Y_POS  (TITLE_MENU_Y_POS + 50)

#define MENU_BASE_X 20
#define MENU_BASE_Y (TITLE_MENU_Y_POS + 35)

#define DIR_IS_EMPTY_Y_POS  147

#define SERIAL_NUMBER "123456"

///////////////////////////////////////////////////////////////////
void updatedStatusFaults (void);

void RunSilentTest_lcd (void);
void RunBatteriesTest_lcd (void);
void RunAmplifiresTest_lcd (void);
void RunDriversTest_lcd (void);

static void lcd_audio_notify(AudioEvent_t event, AudioType_t type);
static void lcd_notify_start_task_low (AudioType_t type,
				  SinTask_t task,
				  const char *name);
static void lcd_notify_arming (bool arming);
static void lcd_notify_volume (AudioType_t type, uint16_t volume);
static void menu_init_language (void);
static void menu_init_driver (void);

static bool hot_key_handle_button (KeyEvent_t event);
static void dtmfMenu_handle_button_press (KeyEvent_t event);
static void passwordMenu_handle_button_press(KeyEvent_t event);
static void handle_button_press (KeyEvent_t event);
static void clockMenu_handle_button_press (KeyEvent_t event);
static void languageMenu_handle_button_press (KeyEvent_t event);
//static void sinus_info_menu_handler(KeyEvent_t event);
static void alarm_info_menu_handler (KeyEvent_t event);
static void message_info_menu_handler (KeyEvent_t event);
static void sinus_info_menu_handler (KeyEvent_t event);
static void idle_menu_handler (KeyEvent_t event);
static void volume_control_handler (KeyEvent_t event);
static void maintenance_handle_button_press (KeyEvent_t event);
static void volumeMenu_handle_button_press (KeyEvent_t event);
static void ampParamMenu_handle_button_press (KeyEvent_t event);
static void drvParamMenu_handle_button_press (KeyEvent_t event);
static void driverMenu_handle_button_press (KeyEvent_t event);
static void confirmMenu_handle_button_press (KeyEvent_t event);
static void loggingMenu_handle_button_press (KeyEvent_t event);
///////////////////////////////////////////////////////////////////

static void clear_position (Menu *menu);
static void clear_menu (Menu *menu);
static void basic_init_menu (Menu *menu);

static void button_up_handler (void);
static void button_down_handler (void);
static void button_enter_handler (void);
static void button_esc_handler (void);

static void draw_status_bar (void);
static void draw_menuScreen (bool forceFullRedraw);
static void display_menu_item (uint8_t visualIndex,
			       uint8_t index,
			       const MenuItem *item,
			       bool selected,
			       bool dummy);
static void menu_draw_image (Menu *m);
static void MenuLoadSDCardMessages (void);
static void MenuLoadSDCardSirens (void);
static void MenuLoadSDCardSoftWare (void);
static void prepare_announcement (void);
static void prepare_sinuse_items (void);
static void draw_menu_motorola (void);
static void draw_menu_dtmf (void);
static void lcd_inactivity_timeout ();

static void siren_info_prepare_action (void);
static void sinus_info_prepare_action (void);
static void sinus_info_post_action (void);
static void draw_textFilename (void);
static void check_playing_and_stop ();

static void software_prepareAction (void);
typedef void (*confirm_handler_t) (void);
confirm_handler_t confirm_handler = NULL;
static bool (*lcd_get_arming)(void) = NULL;

static volume_indicator lcd_volume_indicator_handler = NULL;

static void BLK_ON ()
{
  HAL_GPIO_WritePin(LCD_PWM_GPIO_Port, LCD_PWM_Pin, GPIO_PIN_SET);
}
static void BLK_OFF ()
{
  HAL_GPIO_WritePin(LCD_PWM_GPIO_Port, LCD_PWM_Pin, GPIO_PIN_RESET);
}

static void clear_position (Menu *menu)
{
  menu->scrollOffset = 0;
  menu->currentSelection = 0;
  menu->oldSelection = 0;
  menu->oldOffset = 0;
}

static void clear_menu (Menu *menu)
{
  if (!menu)
    return;
  if (menu->type != MENU_TYPE_LIST)
    return;

  clear_position(menu);
  menu->itemCount = 0;

  for (int i = 0; i < MAX_MENU_ITEMS; ++i)
  {
    for (int lang = 0; lang < LANG_COUNT; ++lang)
    {
      menu->items[i].name[lang] = NULL;
    }

    menu->items[i].prepareAction = NULL;
    menu->items[i].postAction = NULL;
    menu->items[i].submenu = NULL;
  }
}

static void basic_init_menu (Menu *menu)
{
  if (!menu)
    return;

  menu->parent = NULL;
  menu->type = MENU_TYPE_UNK;
  menu->scrollOffset = 0;
  menu->itemCount = 0;
  menu->currentSelection = 0;
  menu->oldSelection = 0;
  menu->oldOffset = 0;

  for (int i = 0; i < MAX_MENU_ITEMS; ++i)
  {
    for (int lang = 0; lang < LANG_COUNT; ++lang)
    {
      menu->items[i].name[lang] = NULL;
    }
    menu->items[i].prepareAction = NULL;
    menu->items[i].postAction = NULL;
    menu->items[i].submenu = NULL;
  }

  for (int lang = 0; lang < LANG_COUNT; ++lang)
  {
    menu->screenText[lang] = NULL;
  }

  menu->textFilename = NULL;
  menu->imageData = NULL;
  menu->buttonHandler = NULL;
}

void InitMenuPool (void)
{
  for (int i = 0; i < MAX_MENU_POOL; ++i)
  {
    basic_init_menu(&menuPool[i]);
  }
  menuPoolIndex = 0;
}

void menu_init (void)
{
  InitMenuPool();

  idleMenu = &menuPool[menuPoolIndex++];
  rootMenu = &menuPool[menuPoolIndex++];
  sirenMenu = &menuPool[menuPoolIndex++];
  alarm_info_menu = &menuPool[menuPoolIndex++];
  messagesMenu = &menuPool[menuPoolIndex++];
  messagePlayMenu = &menuPool[menuPoolIndex++];
  announcementMenu = &menuPool[menuPoolIndex++];
  testMenu = &menuPool[menuPoolIndex++];
  batteriesTestMenu = &menuPool[menuPoolIndex++];
  apmplifiresTestMunu = &menuPool[menuPoolIndex++];
  driversTestMenu = &menuPool[menuPoolIndex++];
  reportMenu = &menuPool[menuPoolIndex++];
  maintenanceMenu = &menuPool[menuPoolIndex++];
  clockMenu = &menuPool[menuPoolIndex++];
  languageMenu = &menuPool[menuPoolIndex++];
  softwareMenu = &menuPool[menuPoolIndex++];
  sinusMenu = &menuPool[menuPoolIndex++];
  sinusInfoMenu = &menuPool[menuPoolIndex++];
  motorolaInfoMenu = &menuPool[menuPoolIndex++];
  dtmfInfoMenu = &menuPool[menuPoolIndex++];
  passwordMenu = &menuPool[menuPoolIndex++];
  volumeMenu = &menuPool[menuPoolIndex++];
  ampParamMenu = &menuPool[menuPoolIndex++];
  drvParamMenu = &menuPool[menuPoolIndex++];
  driverMenu = &menuPool[menuPoolIndex++];
  confirmMenu = &menuPool[menuPoolIndex++];
  loggingMenu = &menuPool[menuPoolIndex++];

  idleMenu->parent = idleMenu;
  idleMenu->type = MENU_TYPE_IDLE;
  idleMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_FAULT_IND, LANG_EN);
  idleMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_FAULT_IND, LANG_HE);
  idleMenu->buttonHandler = idle_menu_handler;

//	///////////////////////////////////////////////
  rootMenu->parent = idleMenu;
  rootMenu->type = MENU_TYPE_LIST;
  rootMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_MENU, LANG_EN);
  rootMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_MENU, LANG_HE);
  rootMenu->buttonHandler = handle_button_press;
  rootMenu->items[0] = (MenuItem ) {
	  .name = {
	      get_root_menu_items_str(STR_ROOT_ITEM_SIREN, LANG_EN),
	      get_root_menu_items_str(STR_ROOT_ITEM_SIREN, LANG_HE) },
	  .prepareAction = &MenuLoadSDCardSirens,
	  .submenu = sirenMenu };
  rootMenu->items[1] = (MenuItem ) {
	  .name = {
	      get_root_menu_items_str(STR_ROOT_ITEM_MESSAGES, LANG_EN),
	      get_root_menu_items_str(STR_ROOT_ITEM_MESSAGES, LANG_HE) },
	  .prepareAction = &MenuLoadSDCardMessages,
	  .submenu = messagesMenu };
  rootMenu->items[2] = (MenuItem ) {
	  .name = {
	      get_root_menu_items_str(STR_ROOT_ITEM_ANNOUNCEMENT, LANG_EN),
	      get_root_menu_items_str(STR_ROOT_ITEM_ANNOUNCEMENT, LANG_HE) },
	  .prepareAction = &prepare_announcement,
	  .submenu = announcementMenu };
  rootMenu->items[3] = (MenuItem ) {
	  .name = {
	      get_root_menu_items_str(STR_ROOT_ITEM_TESTS, LANG_EN),
	      get_root_menu_items_str(STR_ROOT_ITEM_TESTS, LANG_HE) },
	  .submenu = testMenu };
  rootMenu->items[4] = (MenuItem ) {
	  .name = {
	      get_root_menu_items_str(STR_ROOT_ITEM_REPORT, LANG_EN),
	      get_root_menu_items_str(STR_ROOT_ITEM_REPORT, LANG_HE) },
	  .submenu = reportMenu };
  rootMenu->items[5] = (MenuItem ) {
	  .name = {
	      get_root_menu_items_str(STR_ROOT_ITEM_MAINTENANCE, LANG_EN),
	      get_root_menu_items_str(STR_ROOT_ITEM_MAINTENANCE, LANG_HE) },
	  .submenu = passwordMenu };
//	  .submenu = maintenanceMenu };
  rootMenu->itemCount = ROOT_MENU_ITEM_COUNT;

//    /////////////////////////////////////////
  // "Siren"
  sirenMenu->parent = rootMenu;
  sirenMenu->type = MENU_TYPE_LIST;
  sirenMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_SIREN, LANG_EN);
  sirenMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_SIREN, LANG_HE);
  sirenMenu->buttonHandler = handle_button_press;

  alarm_info_menu->parent = sirenMenu;
  alarm_info_menu->type = MENU_TYPE_SIREN_INFO;
  alarm_info_menu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_ALARM_INFO, LANG_EN);
  alarm_info_menu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_ALARM_INFO, LANG_HE);
  alarm_info_menu->buttonHandler = alarm_info_menu_handler;

//    //-----------------------------------------------------------------------------------------------------------
  messagesMenu->parent = rootMenu;
  messagesMenu->type = MENU_TYPE_LIST;
  messagesMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_MESSAGES, LANG_EN);
  messagesMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_MESSAGES, LANG_HE);
  messagesMenu->buttonHandler = handle_button_press;

  // play message
  messagePlayMenu->parent = messagesMenu;
  messagePlayMenu->type = MENU_TYPE_MESSAGE_PLAY;
  messagePlayMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_PLAY_MESSAGES, LANG_EN);
  messagePlayMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_PLAY_MESSAGES, LANG_HE);
  messagePlayMenu->imageData = &menu_speaker_img;
  messagePlayMenu->buttonHandler = message_info_menu_handler;

//    //-----------------------------------------------------------------------------------------------------------
  announcementMenu->parent = rootMenu;
  announcementMenu->currentSelection = 0;
  announcementMenu->itemCount = 0;
  announcementMenu->scrollOffset = 0;
  announcementMenu->type = MENU_TYPE_ANNOUNCEMENT;
  announcementMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_ANNOUNCEMENT, LANG_EN);
  announcementMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_ANNOUNCEMENT, LANG_HE);
  announcementMenu->imageData = &menu_microfon_img;
  announcementMenu->buttonHandler = volume_control_handler;

  testMenu->parent = rootMenu;
  testMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_TEST, LANG_EN);
  testMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_TEST, LANG_HE);
  testMenu->type = MENU_TYPE_LIST;
  testMenu->buttonHandler = handle_button_press;
  testMenu->items[0] = (MenuItem ) {
	  .name = {
	      get_test_menu_items_str(STR_TEST_ITEM_SILENT_TEST, LANG_EN),
	      get_test_menu_items_str(STR_TEST_ITEM_SILENT_TEST, LANG_HE) },
	  .postAction = &RunSilentTest_lcd };
  testMenu->items[1] = (MenuItem ) {
	  .name = {
	      get_test_menu_items_str(STR_TEST_ITEM_BATTERIES_TEST, LANG_EN),
	      get_test_menu_items_str(STR_TEST_ITEM_BATTERIES_TEST, LANG_HE) },
	  .postAction = &RunBatteriesTest_lcd,
	  .submenu = batteriesTestMenu };
  testMenu->items[2] = (MenuItem ) {
	  .name = {
	      get_test_menu_items_str(STR_TEST_ITEM_APLIFIERS_TEST, LANG_EN),
	      get_test_menu_items_str(STR_TEST_ITEM_APLIFIERS_TEST, LANG_HE) },
	  .postAction = &RunAmplifiresTest_lcd,
	  .submenu = apmplifiresTestMunu };
  testMenu->items[3] = (MenuItem ) {
	  .name = {
	      get_test_menu_items_str(STR_TEST_ITEM_DRIVERS_TEST, LANG_EN),
	      get_test_menu_items_str(STR_TEST_ITEM_DRIVERS_TEST, LANG_HE) },
	  .postAction = &RunDriversTest_lcd,
	  .submenu = driversTestMenu };
  testMenu->items[4] = (MenuItem ) {
	  .name = {
	      get_test_menu_items_str(STR_TEST_ITEM_SINUS_TEST, LANG_EN),
	      get_test_menu_items_str(STR_TEST_ITEM_SINUS_TEST, LANG_HE) },
	  .prepareAction = &prepare_sinuse_items,
	  .submenu = sinusMenu };
  testMenu->itemCount = TEST_MENU_ITEM_COUNT;

//	//---------------------------------------------------------------
  batteriesTestMenu->parent = testMenu;
  batteriesTestMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_BATTERIES_TEST, LANG_EN);
  batteriesTestMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_BATTERIES_TEST, LANG_HE);
  batteriesTestMenu->type = MENU_TYPE_TEST_BAT;
  batteriesTestMenu->buttonHandler = handle_button_press;

//
//	//--------------------------------------------------------
  apmplifiresTestMunu->parent = testMenu;
  apmplifiresTestMunu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_APLIFIERS_TEST, LANG_EN);
  apmplifiresTestMunu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_APLIFIERS_TEST, LANG_HE);
  apmplifiresTestMunu->type = MENU_TYPE_TEST_AMP;
  apmplifiresTestMunu->buttonHandler = handle_button_press;

//
//	//-----------------------------------
  driversTestMenu->parent = testMenu;
  driversTestMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_DRIVERS_TEST, LANG_EN);
  driversTestMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_DRIVERS_TEST, LANG_HE);
  driversTestMenu->type = MENU_TYPE_TEST_DRIV;
  driversTestMenu->buttonHandler = handle_button_press;

  sinusMenu->parent = testMenu;
  sinusMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_GENERATE_SINUS, LANG_EN);
  sinusMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_GENERATE_SINUS, LANG_HE);
  sinusMenu->type = MENU_TYPE_LIST;
  sinusMenu->buttonHandler = handle_button_press;

  sinusInfoMenu->parent = sinusMenu;
  sinusInfoMenu->type = MENU_TYPE_SIREN_INFO;
  sinusInfoMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_SINUS_INFO, LANG_EN);
  sinusInfoMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_SINUS_INFO, LANG_HE);
//	sinusInfoMenu->buttonHandler = sinus_info_menu_handler;
  sinusInfoMenu->buttonHandler = sinus_info_menu_handler;

//	////////////////////////////////////////////////////////
  reportMenu->parent = rootMenu;
  reportMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_REPORT, LANG_EN);
  reportMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_REPORT, LANG_HE);
  reportMenu->type = MENU_TYPE_REPORT;
  reportMenu->buttonHandler = handle_button_press;

  maintenanceMenu->parent = rootMenu;
  maintenanceMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_MAINTENANCE, LANG_EN);
  maintenanceMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_MAINTENANCE, LANG_HE);
  maintenanceMenu->type = MENU_TYPE_LIST;
  maintenanceMenu->buttonHandler = maintenance_handle_button_press;
  maintenanceMenu->items[0] = (MenuItem ) {
	  .name = {
	      get_maintenance_menu_items_str(STR_TIME_AND_DATE, LANG_EN),
	      get_maintenance_menu_items_str(STR_TIME_AND_DATE, LANG_HE) },
	  .prepareAction = &DateTime_Prepare,
	  .submenu = clockMenu};
  maintenanceMenu->items[1] = (MenuItem ) {
	  .name = {
	      get_maintenance_menu_items_str(STR_LANGUAGES, LANG_EN),
	      get_maintenance_menu_items_str(STR_LANGUAGES, LANG_HE) },
	  .prepareAction = &menu_init_language,
	  .submenu = languageMenu };
  maintenanceMenu->items[2] = (MenuItem ) {
	  .name = {
	      get_maintenance_menu_items_str(STR_SOFTWARE_UPDATE, LANG_EN),
	      get_maintenance_menu_items_str(STR_SOFTWARE_UPDATE, LANG_HE) },
	  .prepareAction = &MenuLoadSDCardSoftWare,
	  .submenu = softwareMenu };
  maintenanceMenu->items[3] = (MenuItem ) {
	  .name = {
	      get_maintenance_menu_items_str(STR_VOLUME_UPDATE, LANG_EN),
	      get_maintenance_menu_items_str(STR_VOLUME_UPDATE, LANG_HE) },
	  .submenu = volumeMenu };
  maintenanceMenu->items[4] = (MenuItem ) {
	  .name = {
	      get_maintenance_menu_items_str(STR_AMP_PARAM_UPDATE, LANG_EN),
	      get_maintenance_menu_items_str(STR_AMP_PARAM_UPDATE, LANG_HE) },
	  .submenu = ampParamMenu };
  maintenanceMenu->items[5] = (MenuItem ) {
	  .name = {
	      get_maintenance_menu_items_str(STR_DRV_PARAM_UPDATE, LANG_EN),
	      get_maintenance_menu_items_str(STR_DRV_PARAM_UPDATE, LANG_HE) },
	  .submenu = drvParamMenu };
  maintenanceMenu->items[6] = (MenuItem ) {
	  .name = {
	      get_maintenance_menu_items_str(STR_DRIVER_UPDATE, LANG_EN),
	      get_maintenance_menu_items_str(STR_DRIVER_UPDATE, LANG_HE) },
	  .prepareAction = &menu_init_driver,
	  .submenu = driverMenu };
  maintenanceMenu->items[7] = (MenuItem ) {
	  .name = {
	      get_maintenance_menu_items_str(STR_LOGGING, LANG_EN),
	      get_maintenance_menu_items_str(STR_LOGGING, LANG_HE) },
	  .prepareAction = &Logging_Init,
	  .submenu = loggingMenu };
  maintenanceMenu->itemCount = MAINTENCE_MENU_ITEM_COUNT;

  clockMenu->parent = maintenanceMenu;
  clockMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_TIME_AND_DATE, LANG_EN);
  clockMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_TIME_AND_DATE, LANG_HE);
  clockMenu->type = MENU_TYPE_CLOCK;
  clockMenu->buttonHandler = clockMenu_handle_button_press;

  languageMenu->parent = maintenanceMenu;
  languageMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_LANGUAGES, LANG_EN);
  languageMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_LANGUAGES, LANG_HE);
  languageMenu->type = MENU_TYPE_LIST;
  languageMenu->buttonHandler = languageMenu_handle_button_press;

  softwareMenu->parent = maintenanceMenu;
  softwareMenu->type = MENU_TYPE_LIST;
  softwareMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_SOFTWARE, LANG_EN);
  softwareMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_SOFTWARE, LANG_HE);
  softwareMenu->buttonHandler = handle_button_press;

  motorolaInfoMenu->parent = rootMenu;
  motorolaInfoMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_MOTOROLA, LANG_EN);
  motorolaInfoMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_MOTOROLA, LANG_HE);
  motorolaInfoMenu->type = MENU_TYPE_MOTOROLA;

  dtmfInfoMenu->parent = rootMenu;
  dtmfInfoMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_DTMF, LANG_EN);
  dtmfInfoMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_DTMF, LANG_HE);
  dtmfInfoMenu->type = MENU_TYPE_DTMF;
  dtmfInfoMenu->buttonHandler = dtmfMenu_handle_button_press;

  passwordMenu->parent = rootMenu;
  passwordMenu->type = MENU_TYPE_PASSWORD;
  passwordMenu->buttonHandler = passwordMenu_handle_button_press;

  volumeMenu->parent = maintenanceMenu;
  volumeMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_VOLUME, LANG_EN);
  volumeMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_VOLUME, LANG_HE);
  volumeMenu->type = MENU_TYPE_VOLUME;
  volumeMenu->buttonHandler = volumeMenu_handle_button_press;

  ampParamMenu->parent = maintenanceMenu;
  ampParamMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_AMP_PARAM, LANG_EN);
  ampParamMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_AMP_PARAM, LANG_HE);
  ampParamMenu->type = MENU_TYPE_AMP_PARAM;
  ampParamMenu->buttonHandler = ampParamMenu_handle_button_press;

  drvParamMenu->parent = maintenanceMenu;
  drvParamMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_DRV_PARAM, LANG_EN);
  drvParamMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_DRV_PARAM, LANG_HE);
  drvParamMenu->type = MENU_TYPE_DRV_PARAM;
  drvParamMenu->buttonHandler = drvParamMenu_handle_button_press;

  driverMenu->parent = maintenanceMenu;
  driverMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_DRIVER, LANG_EN);
  driverMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_DRIVER, LANG_HE);
  driverMenu->type = MENU_TYPE_LIST;
  driverMenu->buttonHandler = driverMenu_handle_button_press;

  loggingMenu->parent = maintenanceMenu;
  loggingMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_LOG, LANG_EN);
  loggingMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_LOG, LANG_HE);
  loggingMenu->type = MENU_TYPE_LOG;
  loggingMenu->buttonHandler = loggingMenu_handle_button_press;

  confirmMenu->parent = rootMenu;
  confirmMenu->type = MENU_TYPE_LIST;
  confirmMenu->screenText[LANG_EN] = get_menu_header_str(STR_HEADER_CONFIRM, LANG_EN);
  confirmMenu->screenText[LANG_HE] = get_menu_header_str(STR_HEADER_CONFIRM, LANG_HE);
  confirmMenu->buttonHandler = confirmMenu_handle_button_press;
  confirmMenu->items[0] = (MenuItem ) {
  	  .name = {
  	      get_sel_confirm_str(STR_SEL_CONFIRM_YES, LANG_EN),
	      get_sel_confirm_str(STR_SEL_CONFIRM_YES, LANG_HE) } };
  confirmMenu->items[1] = (MenuItem ) {
  	  .name = {
  	      get_sel_confirm_str(STR_SEL_CONFIRM_NO, LANG_EN),
	      get_sel_confirm_str(STR_SEL_CONFIRM_NO, LANG_HE) } };
  confirmMenu->itemCount = SEL_CONFIRM_COUNT;

  BLK_ON();
  isBacklightOn = true;
  osTimerStart(BacklightTimerHandle, INACTIVITY_TIMEOUT_MS);

  currentMenu = rootMenu;

  tester_all_off();
  Volume_Init();
  AmpParam_Init();
  DrvParam_Init();
  draw_status_bar();
  update_date_time();
  draw_menuScreen(true);

  Read_Current_Driver();
}

static void menu_draw_image (Menu *menu)
{
  if (!menu->imageData)
    return;

  hx8357_draw_image(menu->imageData->x, menu->imageData->y, menu->imageData->w, menu->imageData->h, (const uint16_t*) menu->imageData->image);
}

//void MenuActionSystemReset(void)
//{
//
//    NVIC_SystemReset();
//}

void updatedStatusFaults (void)
{
  system_status.ac_voltage = IS_POW_DET;
  system_status.battery_voltage = IS_UNDER_VO;
  system_status.charger_unit = IS_OVER_VO;
  system_status.door_sensor = IS_PPF_PD0_DOOR;
  system_status.flood_sensor = IS_PPF_PD1_FLOOD;

  if(currentMenu == reportMenu) {
    ReportIndicator_DrawOne(REPORT_LIST_AC, IS_POW_DET);
    ReportIndicator_DrawOne(REPORT_LIST_BATT, IS_UNDER_VO);
    ReportIndicator_DrawOne(REPORT_LIST_CHARG, IS_OVER_VO);
    ReportIndicator_DrawOne(REPORT_LIST_DOOR, IS_PPF_PD0_DOOR);
    ReportIndicator_DrawOne(REPORT_LIST_FLOOD, IS_PPF_PD1_FLOOD);
  } else {
    Report_SetStatus(REPORT_LIST_AC, IS_POW_DET);
    Report_SetStatus(REPORT_LIST_BATT, IS_UNDER_VO);
    Report_SetStatus(REPORT_LIST_CHARG, IS_OVER_VO);
    Report_SetStatus(REPORT_LIST_DOOR, IS_PPF_PD0_DOOR);
    Report_SetStatus(REPORT_LIST_FLOOD, IS_PPF_PD1_FLOOD);
  }

  if(currentMenu == idleMenu) {
    FaultsDisplay_DrawOne(STATUS_LIST_AC_VOLTAGE, IS_POW_DET);
    FaultsDisplay_DrawOne(STATUS_LIST_BATTERY, IS_UNDER_VO);
    FaultsDisplay_DrawOne(STATUS_LIST_CHARGER, IS_OVER_VO);
    FaultsDisplay_DrawOne(STATUS_LIST_DOOR, IS_PPF_PD0_DOOR);
    FaultsDisplay_DrawOne(STATUS_LIST_FLOOD, IS_PPF_PD1_FLOOD);
  } else {
    FaultsDisplay_SetStatus(STATUS_LIST_AC_VOLTAGE, IS_POW_DET);
    FaultsDisplay_SetStatus(STATUS_LIST_BATTERY, IS_UNDER_VO);
    FaultsDisplay_SetStatus(STATUS_LIST_CHARGER, IS_OVER_VO);
    FaultsDisplay_SetStatus(STATUS_LIST_DOOR, IS_PPF_PD0_DOOR);
    FaultsDisplay_SetStatus(STATUS_LIST_FLOOD, IS_PPF_PD1_FLOOD);
  }
}

void RunSilentTest_lcd (void)
{
  TestADMessage_t test_msg = { .event = TEST_START_SILENT, .data = NULL };
  xQueueSend(xTestADQueueHandle, &test_msg, portMAX_DELAY);
}

void RunBatteriesTest_lcd (void)
{
  TestADMessage_t test_msg = { .event = TEST_START_BATT, .data = NULL };
  xQueueSend(xTestADQueueHandle, &test_msg, portMAX_DELAY);
}

void RunAmplifiresTest_lcd (void)
{
  TestADMessage_t test_msg = { .event = TEST_START_AMP, .data = NULL };
  xQueueSend(xTestADQueueHandle, &test_msg, portMAX_DELAY);
}

void RunDriversTest_lcd (void)
{
  TestADMessage_t test_msg = { .event = TEST_START_DRV, .data = NULL };
  xQueueSend(xTestADQueueHandle, &test_msg, portMAX_DELAY);
}

static void test_mark_started(void)
{
  if (is_motorola)
    is_tests_motorola_run = true;
  else
    is_tests_manual_run  = true;
}

static void test_mark_finished(void)
{
  if (is_motorola)
    is_tests_motorola_run = false;
  else
    is_tests_manual_run  = false;
}

static void ui_return_to_test_menu(void)
{
  if (is_motorola) return;
  if (currentMenu == testMenu) return;
  currentMenu = testMenu;
  clear_position(currentMenu);
  draw_menuScreen(true);
}

static void ui_switch_to_menu(Menu* menu)
{
  if (is_motorola) return;
  if (currentMenu == menu) return;
  currentMenu = menu;
  clear_position(currentMenu);
  draw_menuScreen(true);
}

static bool test_should_abort(Menu* expected_menu)
{
  if (is_tests_motorola_run)
  {
    if (currentMenu != motorolaInfoMenu || !is_motorola) {
      is_tests_motorola_run = false;
      return true;
    }
  }

  if (is_tests_dtmf_run)
  {
    if (currentMenu != dtmfInfoMenu || !is_dtmf) {
      is_tests_dtmf_run = false;
      return true;
    }
  }

  if (is_tests_manual_run)
  {
    if (currentMenu != expected_menu) {
      is_tests_manual_run = false;
      return true;
    }
  }
  return false;
}

static bool test_cleanup_and_check_abort(Menu* expected_menu, bool prev_menu)
{
  if (test_should_abort(expected_menu)) return true;

  if (prev_menu) {
    ui_return_to_test_menu();
    test_mark_finished();
  }
  return false;
}

static void send_batt_lcd_event(system_in_signals_t ind, bool ok)
{
  if (is_motorola) return;
  LCDTaskEvent_t msg = { .event = LCD_EVENT_BATT,
                         .testMsg = { .status = ok ? STATUS_LIST_OK : STATUS_LIST_BAD,
                                      .ind = ind } };
  xQueueSend(xLCDQueueHandle, &msg, portMAX_DELAY);
}

void RunSilentTest(void)
{
  osDelay(10);
  test_mark_started();

  const struct {
    Menu* menu;
    void (*run)(bool);
    uint32_t delay_ms;
  } steps[] = {
    { apmplifiresTestMunu, RunAmplifiresTest, TIME_BETWEEN_SILENT_TEST },
    { driversTestMenu,     RunDriversTest,     TIME_BETWEEN_SILENT_TEST },
    { batteriesTestMenu,   RunBatteriesTest,   TIME_BETWEEN_SILENT_TEST },
  };

  for (size_t i = 0; i < ARRAY_SIZE(steps); i++) {
    ui_switch_to_menu(steps[i].menu);
    steps[i].run(false);
    if (!is_tests_manual_run && !is_motorola) return;
    osDelay(steps[i].delay_ms);
    if (test_should_abort(steps[i].menu)) return;
  }

  ui_return_to_test_menu();
  test_mark_finished();
}

void RunBatteriesTest(bool prev_menu)
{
  test_mark_started();
  if (test_should_abort(batteriesTestMenu)) return;

  LOG_INFO("Start batteries test");

  lcd_notify_volume(AUDIO_VOLUME_CURRENT, VOLUME_TEST);
  HAL_GPIO_WritePin(DRV_ON_ACT_GPIO_Port, DRV_ON_ACT_Pin, GPIO_PIN_RESET);
  osDelay(50);
  HAL_GPIO_WritePin(AMP_ON_ACT_GPIO_Port, AMP_ON_ACT_Pin, GPIO_PIN_SET);
  osDelay(50);

  lcd_notify_start_task_low(AUDIO_TEST, SINUS_420HZ_120S,
                            get_sinus_menu_items_str((uint8_t)SINUS_420HZ_120S, LANG_EN));

  bool pow_det, under_vo, over_vo;

  do {
    bool aborted = false;

    for (uint16_t n = 0; n < 5000; n+=10) {
      osDelay(10);
      if (test_should_abort(batteriesTestMenu)) { aborted = true; break; }
    }
    if (aborted) break;

    pow_det = IS_POW_DET;
    send_batt_lcd_event(SYSTEM_MAINS, pow_det);
    FaultsDisplay_SetStatus(STATUS_LIST_AC_VOLTAGE, pow_det);
    Report_SetStatus(REPORT_LIST_AC, pow_det);
    system_status.ac_voltage = pow_det;
    LOG_INFO("POW_DET %d", pow_det);

    for (uint16_t n = 0; n < 5000; n+=10) {
      osDelay(10);
      if (test_should_abort(batteriesTestMenu)) { aborted = true; break; }
    }
    if (aborted) break;

    under_vo = IS_UNDER_VO;
    send_batt_lcd_event(SYSTEM_UNDER_VO, under_vo);
    FaultsDisplay_SetStatus(STATUS_LIST_BATTERY, under_vo);
    Report_SetStatus(REPORT_LIST_BATT, under_vo);
    system_status.battery_voltage = under_vo;
    LOG_INFO("UNDER_VO %d", under_vo);

    for (uint16_t n = 0; n < 5000; n+=10) {
      osDelay(10);
      if (test_should_abort(batteriesTestMenu)) { aborted = true; break; }
    }
    if (aborted) break;

    over_vo = IS_OVER_VO;
    send_batt_lcd_event(SYSTEM_OVER_VO, over_vo);
    FaultsDisplay_SetStatus(STATUS_LIST_CHARGER, over_vo);
    Report_SetStatus(REPORT_LIST_CHARG, over_vo);
    system_status.charger_unit = over_vo;
    LOG_INFO("OVER_VO %d", over_vo);

    uint16_t val_adc = get_adc_value_average(ADC_24V);
    uint16_t val_mv  = getRDataD(ADC_24V_DIV, val_adc);
    cmp_with_delta(ADC_TASK_24V, val_mv, 1000);
    LOG_INFO("Battery voltage: ADC %d, %dmV", val_adc, val_mv);

    osDelay(50);
  } while (0);

  lcd_audio_notify(AUDIO_STOP, AUDIO_TEST);
  osDelay(100);
  HAL_GPIO_WritePin(AMP_ON_ACT_GPIO_Port, AMP_ON_ACT_Pin, GPIO_PIN_RESET);
  lcd_notify_volume(AUDIO_VOLUME_PREV_TASK, 0);
  LOG_INFO("Stop batteries test");

  test_cleanup_and_check_abort(batteriesTestMenu, prev_menu);
}

void RunAmplifiresTest(bool prev_menu)
{
  test_mark_started();
  if (test_should_abort(apmplifiresTestMunu)) return;

  LOG_INFO("Start amplifiers test");

  lcd_notify_volume(AUDIO_VOLUME_CURRENT, VOLUME_TEST);
  HAL_GPIO_WritePin(DRV_ON_ACT_GPIO_Port, DRV_ON_ACT_Pin, GPIO_PIN_RESET);
  osDelay(50);
  HAL_GPIO_WritePin(AMP_ON_ACT_GPIO_Port, AMP_ON_ACT_Pin, GPIO_PIN_SET);
  osDelay(50);

  lcd_notify_start_task_low(AUDIO_TEST, SINUS_420HZ_120S,
                            get_sinus_menu_items_str((uint8_t)SINUS_420HZ_120S, LANG_EN));
  osDelay(50);
  FaultsDisplay_SetStatus(STATUS_LIST_AMP, STATUS_LIST_OK);

  for (uint8_t i = 0; i < AMP_COUNT; i++) {
    tester_amp_turn_on(i);
  }
  osDelay(40);
  for (uint8_t i = 0; i < AMP_COUNT; i++) {
    tester_amp_turn_off(i);
  }
  osDelay(40);

  for (uint8_t i = 0; i < AMP_COUNT; i++) {
    if (test_should_abort(apmplifiresTestMunu)) break;

    tester_amp_turn_on(i);
    osDelay(425);
    uint16_t amp_adc = 0;
    uint16_t cur_adc = 0;
    uint32_t amp_adc_accum = 0;
    uint32_t cur_adc_accum = 0;
    const uint16_t count = 1000;

    for (uint16_t j = 0; j<count; j++) {
      amp_adc_accum += get_adc_value(ADC_AMPLIFIER_MEAS);
      cur_adc_accum += get_adc_value(ADC_CURRENT_MEAS);

      osDelay(1);
    }

    amp_adc = amp_adc_accum/count;
    cur_adc = cur_adc_accum/count;

    uint16_t val_mv = amp_adc * 179 / 4096;
    bool res = cmp_with_delta(ADC_TASK_AMP, val_mv, 40);

    StatusTest_t status = res ? STATUS_OK : STATUS_BAD_M;
    if (!res) FaultsDisplay_SetStatus(STATUS_LIST_AMP, STATUS_LIST_BAD);
    Report_SetStatus(REPORT_LIST_AMP_DRV_1 + i, res);

    LOG_INFO("Amp %d: ADC %d, %dmV %s", i + 1, amp_adc, val_mv, StatusToString(status));
    LOG_INFO("Cur %d: ADC %d", i + 1, cur_adc);

    tester_amp_turn_off(i);
    system_status.amplifier_driver[i] = res;

    if (!is_motorola) {
      LCDTaskEvent_t lcd_msg = { .event = LCD_EVENT_AMP,
                                 .testMsg = { .status = status, .ind = i } };
      xQueueSend(xLCDQueueHandle, &lcd_msg, portMAX_DELAY);
    }
    osDelay(50);
  }

  lcd_audio_notify(AUDIO_STOP, AUDIO_TEST);
  osDelay(50);
  HAL_GPIO_WritePin(AMP_ON_ACT_GPIO_Port, AMP_ON_ACT_Pin, GPIO_PIN_RESET);
  lcd_notify_volume(AUDIO_VOLUME_PREV_TASK, 0);
  LOG_INFO("Stop amplifiers test");

  test_cleanup_and_check_abort(apmplifiresTestMunu, prev_menu);
}

void RunDriversTest(bool prev_menu)
{
  test_mark_started();
  if (test_should_abort(driversTestMenu)) return;

  LOG_INFO("Start drivers test");
  system_status_set_mode(SYSTEM_MODE_QUIET_TEST);

  HAL_GPIO_WritePin(AMP_ON_ACT_GPIO_Port, AMP_ON_ACT_Pin, GPIO_PIN_RESET);
  osDelay(50);
  HAL_GPIO_WritePin(DRV_ON_ACT_GPIO_Port, DRV_ON_ACT_Pin, GPIO_PIN_SET);
  osDelay(50);
  FaultsDisplay_SetStatus(STATUS_LIST_DRV, STATUS_LIST_BAD);

  lcd_notify_start_task_low(AUDIO_QUIET, SINUS_420HZ_120S, NULL);
  osDelay(50);

  for (uint8_t i = 0; i < DRV_COUNT; i++) {
    if (test_should_abort(driversTestMenu)) break;

    tester_amp_turn_on(i);
    osDelay(50);
    OSC_ON;
    osDelay(325);

    uint16_t drv_adc = 0;
    uint16_t cur_adc = 0;
    uint32_t drv_adc_accum = 0;
    uint32_t cur_adc_accum = 0;
    const uint16_t count = 1000;

    for (uint16_t j = 0; j<count; j++) {
      drv_adc_accum += get_adc_value(ADC_DRIVER_MEAS);
      cur_adc_accum += get_adc_value(ADC_CURRENT_MEAS);

      osDelay(1);
    }

    drv_adc = drv_adc_accum/count;
    cur_adc = cur_adc_accum/count;

    LOG_INFO("Drv %d: ADC %d", i + 1, drv_adc);
    LOG_INFO("Cur %d: ADC %d", i + 1, cur_adc);

    bool res = false;
    StatusTest_t status = STATUS_BAD_M;

    if (cur_adc == 0) {
      LOG_INFO("Name: %s, Ohm: N/A (Cur=0)", get_name_drivers());
    } else {
      uint32_t ohm_milli = ((uint32_t)drv_adc * 1000) / cur_adc;
      uint16_t min = 0, max = 0;

      if (ohm_milli <= get_min_ohm()) {
        status = STATUS_BAD_M;
        max = get_min_ohm();
      } else if (ohm_milli <= get_mid_ohm()) {
        status = STATUS_OK;
        min = get_min_ohm();
        max = get_mid_ohm();
        res = true;
        FaultsDisplay_SetStatus(STATUS_LIST_DRV, STATUS_LIST_OK);
      } else if (ohm_milli <= get_max_ohm()) {
        status = STATUS_BAD_P;
        min = get_mid_ohm();
        max = get_max_ohm();
      } else {
        status = STATUS_BAD_1;
        min = get_max_ohm();
        max = 65535;
      }

      Report_SetStatus(REPORT_LIST_AMP_DRV_1 + i, res);
      LOG_INFO("'%s' %u<%lu<%u(mOhm) %s", get_name_drivers(),
               min, (unsigned long)ohm_milli, max, StatusToString(status));
    }

    OSC_OFF;
    osDelay(50);
    tester_amp_turn_off(i);
    system_status.amplifier_driver[i] = res;

    if (!is_motorola) {
      LCDTaskEvent_t lcd_msg = { .event = LCD_EVENT_DRV,
                                 .testMsg = { .status = status, .ind = i } };
      xQueueSend(xLCDQueueHandle, &lcd_msg, portMAX_DELAY);
    }
    osDelay(50);
  }

  lcd_audio_notify(AUDIO_STOP, AUDIO_QUIET);
  osDelay(50);
  HAL_GPIO_WritePin(DRV_ON_ACT_GPIO_Port, DRV_ON_ACT_Pin, GPIO_PIN_RESET);
  LOG_INFO("Stop drivers test");

  test_cleanup_and_check_abort(driversTestMenu, prev_menu);
}

void MenuLoadSDCardSirens (void)
{
  if (!sirenMenu)
    return;

  clear_menu(sirenMenu);

  uint8_t count = 0;
  sdfs_list_alarms(listFilenames, &count);

  for (uint8_t i = 0; i < count && i < MAX_MENU_ITEMS; ++i)
  {
//    strncpy(listFilenames[i], list[i], FF_MAX_LFN);

    MenuItem *item = &sirenMenu->items[i];
    for (uint8_t j = 0; j < LANG_COUNT; j++)
    {
      item->name[j] = listFilenames[i];
    }
    item->submenu = alarm_info_menu;
    item->prepareAction = &siren_info_prepare_action;
  }

  sirenMenu->itemCount = count;
}

void MenuLoadSDCardSoftWare (void)
{
  if (!softwareMenu)
    return;

  clear_menu(softwareMenu);

  uint8_t count = 0;
  sdfs_list_firmware(listFilenames, &count);

  for (uint8_t i = 0; i < count && i < MAX_MENU_ITEMS; ++i)
  {
    MenuItem *item = &softwareMenu->items[i];
    for (uint8_t j = 0; j < LANG_COUNT; j++)
    {
      item->name[j] = listFilenames[i];
    }
    item->submenu = confirmMenu;
  }

  confirm_handler = software_prepareAction;
  confirmMenu->parent = softwareMenu;
  softwareMenu->itemCount = count;
}


void MenuLoadSDCardMessages (void)
{
  if (!messagesMenu || !messagePlayMenu)
    return;

  clear_menu(messagesMenu);

  uint8_t count = 0;
  sdfs_list_messages(listFilenames, &count);

  for (uint8_t i = 0; i < count && i < MAX_MENU_ITEMS; ++i)
  {
//    strncpy(listFilenames[i], dummyFilenames[i], FF_MAX_LFN);

    MenuItem *item = &messagesMenu->items[i];
    for (uint8_t j = 0; j < LANG_COUNT; j++)
    {
      item->name[j] = listFilenames[i];
    }
    item->submenu = messagePlayMenu;
    item->prepareAction = &siren_info_prepare_action;
  }

  messagesMenu->itemCount = count;
}

static void software_prepareAction (void)
{
  if (!softwareMenu)
    return;

  MenuItem *item = &softwareMenu->items[softwareMenu->currentSelection];
  if (!item)
    return;

  const char *fw_src = item->name[GetLanguage()];

  char fw_path[32];

  if(!sdfs_prepare_to_update(fw_src, UPDATE_FILE, fw_path, sizeof(fw_path)))
  {
    LOG_ERROR("Copy FW failed with error");
    return;
  }

  if(!metadata_path_update(fw_path, sizeof(fw_path)))
  {
    LOG_ERROR("Write metadata status failed");
    return;
  }

  LOG_INFO("FW is ready to update: %s", fw_src);
  LOG_INFO("System restart");
  osDelay(10);

  HAL_NVIC_SystemReset();
}

static void prepare_sinuse_items (void)
{
  if (!sinusMenu)
    return;

  clear_menu(sinusMenu);

  for (uint8_t i = 0; i < SINUS_ITEM_COUNT; i++)
  {
    MenuItem *item = &sinusMenu->items[i];
    for (uint8_t j = 0; j < LANG_COUNT; j++)
    {
      item->name[j] = get_sinus_menu_items_str(i, j);
    }

    item->submenu = sinusInfoMenu;
    item->prepareAction = &sinus_info_prepare_action;
    item->postAction = &sinus_info_post_action;
  }

  sinusMenu->itemCount = SINUS_ITEM_COUNT;
}

void menu_init_language (void)
{
  if (!languageMenu)
    return;

  clear_menu(languageMenu);

  for (uint8_t i = 0; i < LANG_COUNT && i < MAX_MENU_ITEMS; ++i)
  {
    char langSel = (GetLanguage() == i) ? '*' : ' ';
    sprintf(listFilenames[i], "%s %c", LanguageToString(i), langSel);

    for (uint8_t j = 0; j < LANG_COUNT; j++)
    {
     languageMenu->items[i].name[j] = listFilenames[i];
    }
  }

  languageMenu->itemCount = LANG_COUNT;
}

void menu_init_driver (void)
{
  if (!driverMenu)
    return;

  clear_menu(driverMenu);

  for (uint8_t i = 0; i < SEL_DRIVER_COUNT && i < MAX_MENU_ITEMS; ++i)
  {
    char langSel = (Get_Current_Driver() == i) ? '*' : ' ';
    sprintf(listFilenames[i], "%s %c", get_sel_driver_str(i, GetLanguage()), langSel);

    for (uint8_t j = 0; j < LANG_COUNT; j++)
    {
      driverMenu->items[i].name[j] = listFilenames[i];
    }
  }

  driverMenu->itemCount = SEL_DRIVER_COUNT;
}

static void siren_info_prepare_action (void)
{
  if (!currentMenu || currentMenu->currentSelection >= currentMenu->itemCount)
    return;

  MenuItem *item = &currentMenu->items[currentMenu->currentSelection];
  if (!item || !item->submenu)
    return;

  item->submenu->textFilename = item->name[GetLanguage()];

  lcd_notify_start_task_low(AUDIO_SD, SINUS_NONE, item->name[GetLanguage()]);

  MenuResetProgressBar();
}

static void sinus_info_prepare_action (void)
{
  if (!currentMenu || currentMenu->currentSelection >= currentMenu->itemCount)
    return;

  MenuItem *item = &currentMenu->items[currentMenu->currentSelection];
  if (!item || !item->submenu)
    return;

  item->submenu->textFilename = item->name[GetLanguage()];

  MenuResetProgressBar();

  lcd_notify_volume(AUDIO_VOLUME_CURRENT, VOLUME_TEST);
  lcd_notify_start_task_low(AUDIO_SIN, (SinTask_t) currentMenu->currentSelection, item->name[GetLanguage()]);
}

static void sinus_info_post_action (void)
{
  TestADMessage_t test_msg = { .event = TEST_START_SINUS, .data = NULL };
  xQueueSend(xTestADQueueHandle, &test_msg, portMAX_DELAY);
}

static void prepare_announcement (void)
{
  lcd_audio_notify(AUDIO_START, AUDIO_MIC);
}

void Draw_MENU_TYPE_IDLE ()
{
  FaultsDisplay_DrawAll(MENU_BASE_X, IDLE_Y_POS);

//  bool is_12v = check_voltage(ADC_12V, ADC_12V_DIV, ADC_TASK_12V, 500);
//  bool is_24v = check_voltage(ADC_24V, ADC_24V_DIV, ADC_TASK_24V, 1000);
//
//  BatteriesDisplay_SetStatus(SYSTEM_MAINS, is_12v && is_24v);
//  FaultsDisplay_SetStatus(SYSTEM_MAINS, is_12v && is_24v);
//
//
//  FaultsDisplay_SetStatus(SYSTEM_POW_DET, IS_POW_DET);
//  FaultsDisplay_SetStatus(SYSTEM_SOL_DET, IS_SOL_DET);
//
//  FaultsDisplay_SetStatus(SYSTEM_PPF_PD0_DOOR, IS_PPF_PD0_DOOR);
//  FaultsDisplay_SetStatus(SYSTEM_PPF_PD1_FLOOD, IS_PPF_PD1_FLOOD);
}

void Draw_MENU_TYPE_ANNOUNCEMENT (void)
{
  menu_draw_image(currentMenu);
  uint8_t level, value;
  lcd_volume_indicator_handler(&level, &value);
  volume_indicator_set_level_silent(level, value);
  volume_indicators_draw();
}

void Draw_MENU_TYPE_SIREN_INFO (void)
{
  draw_textFilename();

  menu_draw_image(currentMenu);

  MenuDrawProgress(0);

  osDelay(3);
}

void Draw_MENU_TYPE_REPORT (void)
{
  ReportIndicator_DrawAll(MENU_BASE_X, REPORT_Y_POS);
}

void Draw_MENU_TYPE_TEST_BAT (void)
{
  BatteriesDisplay_DrawAll(MENU_BASE_X, BAT_Y_POS);
}

void Draw_MENU_TYPE_TEST_DRIV (void)
{
  TestDrvDisplay_DrawAll(MENU_BASE_X, DRV_Y_POS);
}

void Draw_MENU_TYPE_TEST_AMP (void)
{
  TestAmplDisplay_DrawAll(MENU_BASE_X, AMP_Y_POS);
}

void Draw_MENU_TYPE_MESSAGE_PLAY (void)
{
  draw_textFilename();

  menu_draw_image(currentMenu);

  MenuDrawProgress(0);

  osDelay(3);
}


static void draw_menu_motorola (void)
{
  motorola_draw();

//	osDelay(3);
}

static void draw_menu_dtmf (void)
{
  dtmf_draw();

//	osDelay(3);
}

static void display_menu_item (uint8_t visualIndex,
			       uint8_t index,
			       const MenuItem *item,
			       bool selected,
			       bool dummy)
{
  uint16_t y_pos = MENU_BASE_Y + (visualIndex * MENU_ITEM_HEIGHT);
  uint16_t text_color = selected ? COLOR_WHITE : COLOR_GREEN;
  uint16_t bg_color = selected ? COLOR_BLUE : COLOR_BLACK;

  hx8357_fill_rect(MENU_BASE_X, y_pos, hx8357_get_width() - (MENU_BASE_X * 2), MENU_ITEM_HEIGHT, bg_color);

  char upd_text[FF_MAX_LFN];
  Alignment align;
  Language lang = GetLanguage();
  const char *text = (dummy) ? "..." : item->name[GetLanguage()];

  FontDef *font = &Font_16x26;
  size_t len = (hx8357_get_width() - (MENU_BASE_X * 2)) / font->width;

  if (currentMenu == languageMenu || lang == LANG_EN)
  {
    snprintf(upd_text, len, "%d. %s", index + 1, text);
    align = ALIGN_LEFT;
  }
  else if (lang == LANG_HE)
  {
    char full[FF_MAX_LFN];
    snprintf(full, sizeof(full), "%s .%d", text, index + 1);

    size_t full_len = strlen(full);
    size_t max_chars = len;

    if (full_len <= max_chars)
    {
      strcpy(upd_text, full);
    }
    else
    {
      const char *start = full + full_len - max_chars;
      memcpy(upd_text, start, max_chars);
      upd_text[max_chars] = '\0';
    }

    align = ALIGN_RIGHT;
  }

  hx8357_write_alignedX_string(MENU_BASE_X, y_pos, upd_text, font, text_color, bg_color, align);
}

static void lcd_inactivity_timeout ()
{
  if (is_motorola || is_dtmf)
  {
    BLK_OFF();
    isBacklightOn = false;
  }
  else if (currentMenu != idleMenu)
  {
    currentMenu = idleMenu;
    draw_menuScreen(true);
    osTimerStart(BacklightTimerHandle, BACKLIGHT_TIMEOUT_MS);
  }
  else if (currentMenu == idleMenu && isBacklightOn)
  {
    BLK_OFF();
    isBacklightOn = false;
  }
}

void Draw_MENU_TYPE_LIST ()
{
  if (currentMenu->itemCount == 0)
  {
    const char *text = get_service_str(STR_SERVICE_EMPTY_DIR_STR, GetLanguage());
    hx8357_write_alignedX_string(0, DIR_IS_EMPTY_Y_POS, text, &Font_16x26, COLOR_YELLOW, COLOR_BLACK, ALIGN_CENTER);
    return;
  }

  uint8_t old_selection = currentMenu->oldSelection;
  uint8_t old_offset = currentMenu->oldOffset;

  uint8_t selection = currentMenu->currentSelection;
  uint8_t item_count = currentMenu->itemCount;
  uint8_t offset = currentMenu->scrollOffset;

  uint8_t visible_count =
      (item_count > MAX_VISIBLE_ITEMS) ? MAX_VISIBLE_ITEMS : item_count;
  uint8_t end_index = offset + visible_count;

  bool show_scroll_up = offset > 0;
  bool show_scroll_down = (offset + MAX_VISIBLE_ITEMS) < item_count;

  bool selection_changed = old_selection != selection;
  bool offset_changed = old_offset != offset;

  /*
   if (!selection_changed && !offset_changed)
   {
   return;
   }
   */
  if (selection_changed && !offset_changed)
  {
    if (old_selection >= offset && old_selection < end_index)
    {
      uint8_t visual_index = old_selection - offset;
      display_menu_item(visual_index, old_selection, &currentMenu->items[old_selection], false, false);
    }

    if (selection >= offset && selection < end_index)
    {
      uint8_t visual_index = selection - offset;
      display_menu_item(visual_index, selection, &currentMenu->items[selection], true, false);
    }
  }
  else
  {
    for (uint8_t i = offset; i < end_index; ++i)
    {
      uint8_t visual_index = i - offset;
      bool dummy = (show_scroll_up && visual_index == 0) || (show_scroll_down && visual_index == visible_count - 1);
      display_menu_item(visual_index, i, &currentMenu->items[i], (i == selection), dummy);
      osDelay(3);
    }
  }

  currentMenu->oldSelection = selection;
  currentMenu->oldOffset = offset;
}

void draw_menuScreen (bool forceFullRedraw)
{
  static Menu *prevMenu = NULL;

  if (forceFullRedraw || prevMenu != currentMenu)
  {
    uint16_t bg_color = COLOR_BLACK;

    hx8357_fill_rect(MENU_BASE_X, TITLE_MENU_Y_POS, hx8357_get_width() - (MENU_BASE_X * 2), hx8357_get_height() - TITLE_MENU_Y_POS, bg_color);
    osDelay(1);

    const char *text = currentMenu->screenText[GetLanguage()];
    if (text)
    {
      hx8357_write_alignedX_string(0, TITLE_MENU_Y_POS, text, &Font_16x26, COLOR_WHITE, bg_color, ALIGN_CENTER);
    }
  }

  if (currentMenu->type == MENU_TYPE_IDLE)
  {
    Draw_MENU_TYPE_IDLE();
  }
  else if (currentMenu->type == MENU_TYPE_PASSWORD)
  {
    Draw_MENU_TYPE_PASSWORD();
  }
  else if (currentMenu->type == MENU_TYPE_ANNOUNCEMENT)
  {
    Draw_MENU_TYPE_ANNOUNCEMENT();
  }
  else if (currentMenu->type == MENU_TYPE_SIREN_INFO)
  {
    Draw_MENU_TYPE_SIREN_INFO();
  }
  else if (currentMenu->type == MENU_TYPE_REPORT)
  {
    Draw_MENU_TYPE_REPORT();
  }
  else if (currentMenu->type == MENU_TYPE_TEST_BAT)
  {
    Draw_MENU_TYPE_TEST_BAT();
  }
  else if (currentMenu->type == MENU_TYPE_TEST_DRIV)
  {
    Draw_MENU_TYPE_TEST_DRIV();
  }
  else if (currentMenu->type == MENU_TYPE_TEST_AMP)
  {
    Draw_MENU_TYPE_TEST_AMP();
  }
  else if (currentMenu->type == MENU_TYPE_MESSAGE_PLAY)
  {
    Draw_MENU_TYPE_MESSAGE_PLAY();
  }
  else if (currentMenu->type == MENU_TYPE_LIST)
  {
    Draw_MENU_TYPE_LIST();
  }
  else if (currentMenu->type == MENU_TYPE_CLOCK)
  {
    Draw_MENU_TYPE_CLOCK();
  }
  else if (currentMenu->type == MENU_TYPE_VOLUME)
  {
    Volume_UpdateValue();
  }
  else if (currentMenu->type == MENU_TYPE_AMP_PARAM)
  {
    AmpParam_UpdateValue();
  }
  else if (currentMenu->type == MENU_TYPE_DRV_PARAM)
  {
    DrvParam_UpdateValue();
  }
  else if (currentMenu->type == MENU_TYPE_LOG)
  {
    Logging_Draw();
  }
  else if (currentMenu->type == MENU_TYPE_MOTOROLA)
  {
    draw_menu_motorola();
  }
  else if (currentMenu->type == MENU_TYPE_DTMF)
  {
    draw_menu_dtmf();
  }

  prevMenu = currentMenu;

  osDelay(1);

#ifdef DEBUG_PRINT_BUTTON_STATE_2
   // DrawDebugInfo(&lastButtonEvent);
#endif
}

//static char debugInfo[50];
//
//void DrawDebugInfo(const KeyEvent_t* event)
//{
//return;
//	//LCD_FillRectangle(0, DEBUG_INFO_Y, LCD_GetWidth(), LCD_GetHeight(), debug_bg_color);
//
//
//	sprintf(debugInfo,
//			//sizeof(debugInfo),
//		"Btn:%s %s Level:%d Sel:%d/%d",
//		ButtonToString(event->button),
//		ButtonActionToString(event->action),
//		0,//currentLevel,
//		currentMenu->currentSelection + 1,
//		currentMenu->itemCount);
//
//	LCD_WriteString(10, DEBUG_INFO_Y, debugInfo, &Font_7x10, COLOR_WHITE, COLOR_DARKGRAY);
//}

void draw_serial()
{
  char serialStr[20];
  const char* serial_str = get_service_str(STR_SERVICE_SERIAL_STR, GetLanguage());
  snprintf(serialStr, sizeof(serialStr), "%s: %s", serial_str, SERIAL_NUMBER);
  hx8357_write_alignedX_string(0, SERIAL_Y_POS, serialStr, &Font_11x18, COLOR_YELLOW, COLOR_BLACK, ALIGN_RIGHT);
}

void draw_status_bar ()
{
//	hx8357_fill_rect(0, 0, hx8357_get_width(), STATUS_BAR_LINE_Y_POS, COLOR_BLACK);
  hx8357_write_alignedX_string(0, LOGO_Y_POS, "EES-3000", &Font_16x26, COLOR_WHITE, COLOR_BLACK, ALIGN_LEFT);

  draw_serial();

  hx8357_fill_rect(0, STATUS_BAR_LINE_Y_POS - 1, hx8357_get_width(), 1, COLOR_GRAY);
}

void update_date_time ()
{
  if (!isBacklightOn)
    return;

  if (is_motorola)
    motorola_update();

  if (is_dtmf)
    dtmf_update();

  if (currentMenu == announcementMenu)
    volume_indicator_blink_bar();

  DateTime_HeaderClock();

  return;
}

void update_progress_bar (uint8_t value)
{
  if (currentMenu != sinusInfoMenu && currentMenu != alarm_info_menu && currentMenu != messagePlayMenu)
    return;
  MenuDrawProgress(value);
}

void change_screen (MenuType type)
{
  switch (type)
  {
    case MENU_TYPE_MOTOROLA:
      is_motorola = true;
      currentMenu = motorolaInfoMenu;
      if (isBacklightOn)
	draw_menuScreen(true);
      break;

    case MENU_TYPE_DTMF:
      is_dtmf = true;
      currentMenu = dtmfInfoMenu;
      if (isBacklightOn)
        draw_menuScreen(true);
      break;

    case MENU_TYPE_PREVIOUS:
      if (!currentMenu->parent)	return;
      if (is_dtmf) {
	HAL_GPIO_WritePin(GEN_OFFHOOK_GPIO_Port, GEN_OFFHOOK_Pin, GPIO_PIN_RESET);
        osTimerStart(BacklightTimerHandle, INACTIVITY_TIMEOUT_MS);
      }
      is_motorola = false;
      is_dtmf = false;
      currentMenu = currentMenu->parent;
      draw_menuScreen(true);
      break;

    case MENU_TYPE_IDLE:
      lcd_inactivity_timeout();
    default:
      break;
  }
}

void change_amp_srtatus(TestMsg_t *testMsg)
{
  if (currentMenu != apmplifiresTestMunu) return;
  TestAmplDisplay_DrawOne(testMsg->ind, testMsg->status);
}

void change_drv_srtatus(TestMsg_t *testMsg)
{
  if (currentMenu != driversTestMenu) return;
  TestDrvDisplay_DrawOne(testMsg->ind, testMsg->status);
}

void change_batt_srtatus(TestMsg_t *testMsg)
{
  if (currentMenu != batteriesTestMenu) return;
  BatteriesDisplay_SetStatus(testMsg->ind, (StatusIndTest_t) testMsg->status ? STATUS_LIST_OK : STATUS_LIST_BAD);
}

static bool amp_test_active (uint32_t dtmf_test_id)
{
  if (dtmf_test_id)
    return audio_dtmf_test_active(dtmf_test_id);
  return currentMenu == sinusInfoMenu || is_motorola || is_dtmf;
}

void test_amp_drv (uint32_t dtmf_test_id)
{
  if (!amp_test_active(dtmf_test_id)) return;

  LOG_INFO("Start amp/drv tests");

  for(uint8_t i=0; i < AMP_COUNT; i++)
  {
    if (!amp_test_active(dtmf_test_id)) break;

    tester_amp_turn_on(i);
    if (dtmf_test_id)
    {
      for (unsigned elapsed = 0; elapsed < 425 && audio_dtmf_test_active(dtmf_test_id); elapsed += 5)
        osDelay(5);
    }
    else
      osDelay(425);

    uint16_t amp_adc = 0;
    uint16_t cur_adc = 0;
    uint32_t amp_adc_accum = 0;
    uint32_t cur_adc_accum = 0;
    const uint16_t count = 1000;

    for (uint16_t j = 0; j<count; j++) {
      if (dtmf_test_id && !audio_dtmf_test_active(dtmf_test_id)) break;
      amp_adc_accum += get_adc_value(ADC_AMPLIFIER_MEAS);
      cur_adc_accum += get_adc_value(ADC_CURRENT_MEAS);

      osDelay(1);
    }

    tester_amp_turn_off(i);
    if (dtmf_test_id && !audio_dtmf_test_active(dtmf_test_id)) break;

    amp_adc = amp_adc_accum/count;
    cur_adc = cur_adc_accum/count;

    uint16_t val_mv = getRDataD(ADC_AMP_DIV, amp_adc);
    bool res = cmp_with_delta(ADC_TASK_AMP, val_mv, 20);
    StatusTest_t status;
    const char *status_msg = "";

    FaultsDisplay_SetStatus(STATUS_LIST_AMP, STATUS_LIST_OK);
    if(res)
    {
      status = STATUS_OK;
      status_msg = StatusToString(STATUS_OK);
    } else {
      status = STATUS_BAD_M;
      status_msg = StatusToString(STATUS_BAD_M);
      FaultsDisplay_SetStatus(STATUS_LIST_AMP, STATUS_LIST_BAD);
    }
    Report_SetStatus(REPORT_LIST_AMP_DRV_1+i, res);

    LOG_INFO("Amp %d: ADC %d, %dmV, res %s", i+1, amp_adc, val_mv, status_msg);
    LOG_INFO("Cur %d: ADC %d", i+1, cur_adc);

    system_status.amplifier_driver[i] = res;
    TestAmplDisplay_SetStatus(i, status);

    osDelay(50);
  }

  LOG_INFO("Stop amp/drv tests");
}

//void ShowUartCommand(void)
//{
//	//LCD_FillRectangle(0, 0, LCD_GetWidth(), STATUS_BAR_LINE_Y_POS -1, COLOR_BLACK);
//	LCD_WriteString(LOGO_X_POS, LOGO_Y_POS, "EES-3000", &Font_7x10, COLOR_WHITE, COLOR_BLACK);
//
//}

void menu_handle_button (KeyEvent_t event)
{
  if (!currentMenu || (event.button == BTN_NONE))
    return;

  if (!isBacklightOn)
  {
    if (is_motorola)
    {
      currentMenu = motorolaInfoMenu;
      draw_menuScreen(true);
    }

    if (is_dtmf)
    {
      currentMenu = dtmfInfoMenu;
      draw_menuScreen(true);
    }

    BLK_ON();
    isBacklightOn = true;
    osTimerStart(BacklightTimerHandle, BACKLIGHT_TIMEOUT_MS);
    return;
  }

  osTimerStart(BacklightTimerHandle, INACTIVITY_TIMEOUT_MS);

  if (hot_key_handle_button(event))
    return;

  if (currentMenu->buttonHandler)
  {
    currentMenu->buttonHandler(event);
    return;
  }
}

static void run_hot_playback(SinTask_t task)
{
  if (currentMenu == sinusInfoMenu || currentMenu == alarm_info_menu || currentMenu == messagePlayMenu)
    return;

  lcd_notify_start_task_low(AUDIO_SIN, task, get_sinus_menu_items_str(task, 0));
  currentMenu = sinusInfoMenu;
  currentMenu->parent = rootMenu;
  currentMenu->type = MENU_TYPE_SIREN_INFO;
  currentMenu->textFilename = get_sinus_menu_items_str(task, GetLanguage());
  clear_position(currentMenu);
  draw_menuScreen(true);

  TestADMessage_t test_msg = { .event = TEST_START_SINUS, .data = NULL };
  xQueueSend(xTestADQueueHandle, &test_msg, portMAX_DELAY);
}

bool hot_key_handle_button (KeyEvent_t event)
{
  if (is_motorola)
    return false;

  switch (event.button)
  {
    case BTN_TEST:
      if (is_tests_manual_run)
	return true;
      check_playing_and_stop();
      currentMenu = rootMenu;
//      clear_position(currentMenu);
//      draw_menuScreen(true);
      RunSilentTest_lcd();
      return true;

    case BTN_ANNOUNCEMENT:
      if (currentMenu == announcementMenu)
	return true;
      system_status_set_mode(SYSTEM_MODE_VOICE);
//      player.is_fade_stoped = true;
      check_playing_and_stop();
      prepare_announcement();
      currentMenu = announcementMenu;
      clear_position(currentMenu);
      draw_menuScreen(true);
      return true;

    case BTN_MESSAGE:
      if (currentMenu == messagesMenu)
	return true;
      check_playing_and_stop();
      MenuLoadSDCardMessages();
      currentMenu = messagesMenu;
      clear_position(currentMenu);
      draw_menuScreen(true);
      return true;

    case BTN_ALARM:
      if (currentMenu == sirenMenu)
	return true;
      check_playing_and_stop();
      MenuLoadSDCardSirens();
      currentMenu = sirenMenu;
      clear_position(currentMenu);
      draw_menuScreen(true);
      return true;

    case BTN_ARM:
      system_status_set_mode(SYSTEM_MODE_ARMING);
      lcd_notify_arming(true);
//      tester_all_on();
      return true;

//    case BTN_CXL:
//      check_playing_and_stop();
//      lcd_notify_arming(false);
////      tester_all_off();
//      return true;

    case BTN_CHEMICAL:
      if (!lcd_get_arming || !lcd_get_arming()) return true;
      system_status_set_mode(SYSTEM_MODE_CHEMICAL);
      run_hot_playback(SINUS_CHEMICAL_90S);
      return true;

    case BTN_ALL_CLEAR_60:
      if (!lcd_get_arming || !lcd_get_arming()) return true;
      system_status_set_mode(SYSTEM_MODE_ALL_CLEAR_1);
      run_hot_playback(SINUS_ALL_CLEAR_60S);
      return true;

    case BTN_ALL_CLEAR_120:
      if (!lcd_get_arming || !lcd_get_arming()) return true;
      system_status_set_mode(SYSTEM_MODE_ALL_CLEAR_2);
      run_hot_playback(SINUS_ALL_CLEAR_120S);
      return true;

    case BTN_REGULAR:
      if (!lcd_get_arming || !lcd_get_arming()) return true;
      system_status_set_mode(SYSTEM_MODE_ALARM_WAIL);
      run_hot_playback(SINUS_REGULAR_120S);
      return true;

    default:
      return false;
  }
  return false;
}

void handle_button_press (KeyEvent_t event)
{
  if (!currentMenu)
    return;

  switch (event.button)
  {
    case BTN_UP:
      button_up_handler();
      break;
    case BTN_DOWN:
      button_down_handler();
      break;
    case BTN_ENTER:
      button_enter_handler();
      break;
    case BTN_ESC:
      button_esc_handler();
      break;
    default:
      return;
  }
}

static void button_up_handler (void)
{
  if (!currentMenu || currentMenu->itemCount == 0)
    return;

  if (currentMenu->currentSelection == 0)
  {
    currentMenu->currentSelection = currentMenu->itemCount - 1;
    if (currentMenu->itemCount > MAX_VISIBLE_ITEMS)
      currentMenu->scrollOffset = currentMenu->itemCount - MAX_VISIBLE_ITEMS;
  }
  else
  {
    currentMenu->currentSelection--;

    if (currentMenu->currentSelection < currentMenu->itemCount - MAX_VISIBLE_ITEMS + 1 && currentMenu->scrollOffset > 0)
      currentMenu->scrollOffset--;
  }

  draw_menuScreen(false);
}

static void button_down_handler (void)
{
  if (!currentMenu || currentMenu->itemCount == 0)
    return;

  if (currentMenu->currentSelection >= currentMenu->itemCount - 1)
  {
    currentMenu->currentSelection = 0;
    currentMenu->scrollOffset = 0;
  }
  else
  {
    currentMenu->currentSelection++;

    if (currentMenu->currentSelection > MAX_VISIBLE_ITEMS - 2 && currentMenu->scrollOffset < currentMenu->itemCount - MAX_VISIBLE_ITEMS)
      currentMenu->scrollOffset++;
  }

  draw_menuScreen(false);
}

static void button_enter_handler (void)
{
  if (currentMenu->itemCount == 0)
    return;

  if ((currentMenu == sirenMenu ||
       currentMenu == messagesMenu ||
       currentMenu == sinusMenu) &&
      (!lcd_get_arming || !lcd_get_arming()))
      return;

  MenuItem *item = &currentMenu->items[currentMenu->currentSelection];
  if (!item)
    return;

  if (item->prepareAction)
  {
    item->prepareAction();
  }

  if (item->submenu)
  {
    currentMenu = item->submenu;
    clear_position(currentMenu);
    draw_menuScreen(true);
  }

  if (item->postAction)
  {
    item->postAction();
  }
}

static void button_esc_handler (void)
{
  if (!currentMenu->parent)
    return;

  currentMenu = currentMenu->parent;

  draw_menuScreen(true);
}

static void idle_menu_handler (KeyEvent_t event)
{
  if (!rootMenu)
    return;

  switch (event.button)
  {
    case BTN_ENTER:
      currentMenu = rootMenu;
      clear_position(currentMenu);
      draw_menuScreen(true);
      break;
    default:
      break;
  }
}

static void lcd_esc (Menu *menu)
{
  if (menu->parent == NULL)
    return;
  currentMenu = menu->parent;
  draw_menuScreen(true);
}

static void alarm_info_menu_handler (KeyEvent_t event)
{
  if (!alarm_info_menu)
    return;

  switch (event.button)
  {
    case BTN_CXL:
      system_status_set_mode(SYSTEM_MODE_CANCEL_IMMEDIATE);
      lcd_notify_arming(false);
    case BTN_ESC:
      system_status_set_mode(SYSTEM_MODE_CANCEL_IMMEDIATE);
      if (!is_double_cancel)
      {
	is_double_cancel = true;
	osTimerStart(DoubleCancelTimerHandle, DOUBLE_CANCEL);
	lcd_audio_notify(AUDIO_PREPARE_STOP, AUDIO_SD);
	return;
      }
      lcd_audio_notify(AUDIO_STOP, AUDIO_SD);
      lcd_esc(alarm_info_menu);
      break;

    case BTN_RETURN_MENU:
      system_status_set_mode(SYSTEM_MODE_CANCEL_DELAYED);
      lcd_esc(alarm_info_menu);
      break;

    default:
      break;
  }
}

static void message_info_menu_handler (KeyEvent_t event)
{
  if (!messagePlayMenu)
    return;

  switch (event.button)
  {
    case BTN_CXL:
      system_status_set_mode(SYSTEM_MODE_CANCEL_IMMEDIATE);
      lcd_notify_arming(false);
    case BTN_ESC:
      system_status_set_mode(SYSTEM_MODE_CANCEL_IMMEDIATE);
      if (!is_double_cancel)
      {
	is_double_cancel = true;
	osTimerStart(DoubleCancelTimerHandle, DOUBLE_CANCEL);
	lcd_audio_notify(AUDIO_PREPARE_STOP, AUDIO_SD);
	return;
      }
      lcd_audio_notify(AUDIO_STOP, AUDIO_SD);
      lcd_esc(messagePlayMenu);
      break;

    case BTN_RETURN_MENU:
      system_status_set_mode(SYSTEM_MODE_CANCEL_DELAYED);
      lcd_esc(messagePlayMenu);

    default:
      break;
  }
}

static void sinus_info_menu_handler (KeyEvent_t event)
{
  if (!sinusInfoMenu)
    return;

  switch (event.button)
  {
    case BTN_CXL:
      system_status_set_mode(SYSTEM_MODE_CANCEL_IMMEDIATE);
      lcd_notify_arming(false);
    case BTN_ESC:
      system_status_set_mode(SYSTEM_MODE_CANCEL_IMMEDIATE);
      if (!is_double_cancel)
      {
	is_double_cancel = true;
	osTimerStart(DoubleCancelTimerHandle, DOUBLE_CANCEL);
	lcd_audio_notify(AUDIO_PREPARE_STOP, AUDIO_SIN);
	return;
      }
      lcd_audio_notify(AUDIO_PREPARE_IMMEDIATE_STOP, AUDIO_SIN);
      lcd_esc(sinusInfoMenu);
      osDelay(300);
      lcd_notify_volume(AUDIO_VOLUME_PREV_TASK, 0);
      break;

    case BTN_RETURN_MENU:
      system_status_set_mode(SYSTEM_MODE_CANCEL_DELAYED);
      lcd_notify_volume(AUDIO_VOLUME_PREV_TASK, 0);
      lcd_esc(sinusInfoMenu);

    default:
      break;
  }
}

static void maintenance_handle_button_press (KeyEvent_t event)
{
  if (!maintenanceMenu)
    return;

  switch (event.button)
  {
    case BTN_ESC:
      if (maintenanceMenu->parent == NULL)
	return;
      Password_Reset(false);
      currentMenu = maintenanceMenu->parent;
      draw_menuScreen(true);
      return;

    default:
      break;
  }
  handle_button_press(event);
}

static void dtmfMenu_handle_button_press (KeyEvent_t event)
{
  if (!dtmfInfoMenu)
    return;

  switch (event.button)
  {
    case BTN_RETURN_MENU:
      if (dtmfInfoMenu->parent == NULL)
	return;
      change_screen(MENU_TYPE_PREVIOUS);
      return;

    default:
      break;
  }
  handle_button_press(event);
}

void passwordMenu_handle_button_press(KeyEvent_t event)
{
  if ((!passwordMenu) && (currentMenu != passwordMenu)) return;

  switch(event.button)
  {
    case BTN_LEFT:     Password_Backspace();  return;

    case BTN_HASH:     Password_AddChar('#'); return;
    case BTN_ASTERISK: Password_AddChar('*'); return;

    case BTN_1:        Password_AddChar('1'); return;
    case BTN_2:        Password_AddChar('2'); return;
    case BTN_3:        Password_AddChar('3'); return;
    case BTN_4:        Password_AddChar('4'); return;
    case BTN_5:        Password_AddChar('5'); return;
    case BTN_6:        Password_AddChar('6'); return;
    case BTN_7:        Password_AddChar('7'); return;
    case BTN_8:        Password_AddChar('8'); return;
    case BTN_9:        Password_AddChar('9'); return;
    case BTN_0:        Password_AddChar('0'); return;
    case BTN_ENTER:
		      Password_Enter();
		      if (Password_IsCorrect())
		      {
			      Password_Reset(false);
			      currentMenu = maintenanceMenu;
			      clear_position(currentMenu);
			      draw_menuScreen(true);
		      }
		      return;
    case BTN_ESC:
      if (passwordMenu->parent == NULL)
      	return;
      Password_Reset(false);
      currentMenu = passwordMenu->parent;
      draw_menuScreen(true);
      return;
    default:
      break;
  }
}

static void volumeMenu_handle_button_press (KeyEvent_t event)
{
  if (!volumeMenu)
    return;

  switch (event.button)
  {
    case BTN_LEFT:
      Volume_DecreaseIndex();
      return;
    case BTN_RIGHT:
      Volume_IncreaseIndex();
      return;
    case BTN_1:        Volume_ChangeNumber(1); return;
    case BTN_2:        Volume_ChangeNumber(2); return;
    case BTN_3:        Volume_ChangeNumber(3); return;
    case BTN_4:        Volume_ChangeNumber(4); return;
    case BTN_5:        Volume_ChangeNumber(5); return;
    case BTN_6:        Volume_ChangeNumber(6); return;
    case BTN_7:        Volume_ChangeNumber(7); return;
    case BTN_8:        Volume_ChangeNumber(8); return;
    case BTN_9:        Volume_ChangeNumber(9); return;
    case BTN_0:        Volume_ChangeNumber(0); return;
    case BTN_ENTER:
      Volume_SendVolume();
      return;
    case BTN_ESC:
      if (volumeMenu->parent == NULL)
	return;
//      Password_Reset(false);
      currentMenu = volumeMenu->parent;
      draw_menuScreen(true);
      return;

    default:
      break;
  }
}

static void ampParamMenu_handle_button_press (KeyEvent_t event)
{
  if (!ampParamMenu)
    return;

  switch (event.button)
  {
    case BTN_LEFT:
      AmpParam_DecreaseIndex();
      return;
    case BTN_RIGHT:
      AmpParam_IncreaseIndex();
      return;
    case BTN_1:        AmpParam_ChangeNumber(1); return;
    case BTN_2:        AmpParam_ChangeNumber(2); return;
    case BTN_3:        AmpParam_ChangeNumber(3); return;
    case BTN_4:        AmpParam_ChangeNumber(4); return;
    case BTN_5:        AmpParam_ChangeNumber(5); return;
    case BTN_6:        AmpParam_ChangeNumber(6); return;
    case BTN_7:        AmpParam_ChangeNumber(7); return;
    case BTN_8:        AmpParam_ChangeNumber(8); return;
    case BTN_9:        AmpParam_ChangeNumber(9); return;
    case BTN_0:        AmpParam_ChangeNumber(0); return;
    case BTN_ENTER:
      AmpParam_SendAmpParam();
      return;
    case BTN_ESC:
      if (ampParamMenu->parent == NULL)
	return;
      currentMenu = ampParamMenu->parent;
      draw_menuScreen(true);
      return;

    default:
      break;
  }
}

static void drvParamMenu_handle_button_press (KeyEvent_t event)
{
  if (!drvParamMenu)
      return;

  switch (event.button)
  {
    case BTN_LEFT:
      DrvParam_DecreaseIndex();
      return;
    case BTN_RIGHT:
      DrvParam_IncreaseIndex();
      return;
    case BTN_1:        DrvParam_ChangeNumber(1); return;
    case BTN_2:        DrvParam_ChangeNumber(2); return;
    case BTN_3:        DrvParam_ChangeNumber(3); return;
    case BTN_4:        DrvParam_ChangeNumber(4); return;
    case BTN_5:        DrvParam_ChangeNumber(5); return;
    case BTN_6:        DrvParam_ChangeNumber(6); return;
    case BTN_7:        DrvParam_ChangeNumber(7); return;
    case BTN_8:        DrvParam_ChangeNumber(8); return;
    case BTN_9:        DrvParam_ChangeNumber(9); return;
    case BTN_0:        DrvParam_ChangeNumber(0); return;
    case BTN_ENTER:
      DrvParam_SendDrvParam();
      return;
    case BTN_ESC:
      if (drvParamMenu->parent == NULL)
      return;
      currentMenu = drvParamMenu->parent;
      draw_menuScreen(true);
      return;

    default:
      break;
  }
}

static void driverMenu_handle_button_press (KeyEvent_t event)
{
  if (!driverMenu || driverMenu->itemCount == 0)
    return;

  switch (event.button)
  {
    case BTN_ENTER:
      Set_Current_Driver(driverMenu->currentSelection);
      menu_init_driver();
      draw_menuScreen(false);
      return;
    default:
      break;
  }
  handle_button_press(event);
}

//void sinus_info_menu_handler(KeyEvent_t event)
//{
//	if (!sinusInfoMenu) return;
//
//	switch(event.button)
//	{
//		case BTN_ESC:
//			if (sinusInfoMenu->parent != NULL) {
//				currentMenu = sinusInfoMenu->parent;
//				draw_menuScreen(true);
//			}
//			break;
//		default:
//				return;
//	}
//
//}

static void volume_control_handler (KeyEvent_t event)
{
  if (!currentMenu)
    return;

  AudioNotify_t audio_notify = {
  	  .event = AUDIO_VOLUME,
  	  .volume.handler = &volume_indicator_draw_bar,
  	  .priority = AUDIO_PRIORITY_LOW
  };

  switch (event.button)
  {
    case BTN_UP:
      audio_notify.volume.event = VOLUME_INCREASE;
      osMessageQueuePut(xAudioQueueHandle, &audio_notify, 0, 10);
      break;
    case BTN_DOWN:
      audio_notify.volume.event = VOLUME_DECREASE;
      osMessageQueuePut(xAudioQueueHandle, &audio_notify, 0, 10);
      break;
    case BTN_ESC:
      system_status_set_mode(SYSTEM_MODE_CANCEL_IMMEDIATE);
      lcd_audio_notify(AUDIO_STOP, AUDIO_MIC);
      currentMenu = currentMenu->parent;
      draw_menuScreen(true);
      break;
    default:
      return;
  }
}

static void clockMenu_handle_button_press (KeyEvent_t event)
{
  if (!clockMenu)
    return;

  switch (event.button)
  {
    case BTN_LEFT:
      DateTime_DecreaseIndex();
      return;
    case BTN_RIGHT:
      DateTime_IncreaseIndex();
      return;
    case BTN_1:        DateTime_ChangeNumber(1); return;
    case BTN_2:        DateTime_ChangeNumber(2); return;
    case BTN_3:        DateTime_ChangeNumber(3); return;
    case BTN_4:        DateTime_ChangeNumber(4); return;
    case BTN_5:        DateTime_ChangeNumber(5); return;
    case BTN_6:        DateTime_ChangeNumber(6); return;
    case BTN_7:        DateTime_ChangeNumber(7); return;
    case BTN_8:        DateTime_ChangeNumber(8); return;
    case BTN_9:        DateTime_ChangeNumber(9); return;
    case BTN_0:        DateTime_ChangeNumber(0); return;
    case BTN_ENTER:
      DateTime_Set();
      return;
    case BTN_ESC:
      if (clockMenu->parent == NULL)
	return;
      currentMenu = clockMenu->parent;
      draw_menuScreen(true);
      return;
    default:
      break;
  }
}

static void languageMenu_handle_button_press (KeyEvent_t event)
{
  if (!languageMenu || languageMenu->itemCount == 0)
    return;

  switch (event.button)
  {
    case BTN_ENTER:
      SetLanguage((Language) languageMenu->currentSelection);
      menu_init_language();
      draw_serial();
      draw_menuScreen(false);
      return;
    default:
      break;
  }
  handle_button_press(event);
}

static void confirmMenu_handle_button_press (KeyEvent_t event)
{
  if (!confirmMenu || confirmMenu->itemCount == 0)
     return;

   switch (event.button)
   {
    case BTN_ENTER:
      if(confirmMenu->currentSelection == 0)
      {
	confirm_handler();
      }
      else if(confirmMenu->currentSelection == 1)
      {
	button_esc_handler();
      }
     return;
    default:
      break;
   }
   handle_button_press(event);
}


static void loggingMenu_handle_button_press (KeyEvent_t event)
{
  if (!loggingMenu)
    return;

  switch (event.button)
  {
    case BTN_LEFT:
      Logging_Decrease();
//      Logging_ResetSeek();
      draw_menuScreen(true);
      return;
    case BTN_RIGHT:
      Logging_Increase();
//      Logging_ResetSeek();
      draw_menuScreen(true);
      return;
    case BTN_ESC:
      Logging_Close();
      break;
    default:
      break;
  }
  handle_button_press(event);
}

static void draw_textFilename (void)
{
  if (currentMenu->textFilename && currentMenu->textFilename[0] != '\0')
  {
    const char *src = currentMenu->textFilename;
    FontDef *font = &Font_16x26;
    Language lang = GetLanguage();

    size_t max_chars = (hx8357_get_width() - (MENU_BASE_X * 2)) / font->width;

    char buffer[FF_MAX_LFN];
    size_t src_len = strlen(src);

    if (src_len <= max_chars)
    {
      strcpy(buffer, src);
    }
    else
    {
      if (lang == LANG_EN)
      {
	memcpy(buffer, src, max_chars);
	buffer[max_chars] = '\0';
      }
      else if (lang == LANG_HE)
      {
	const char *start = src + (src_len - max_chars);
	memcpy(buffer, start, max_chars);
	buffer[max_chars] = '\0';
      }
    }

    hx8357_write_alignedX_string(0, TEXT_Y_POS, buffer, font, COLOR_MAGENTA, COLOR_BLACK, ALIGN_CENTER);
  }
}

static void check_playing_and_stop ()
{
  lcd_audio_notify(AUDIO_STOP, AUDIO_CURRENT_TYPE);
}

static void lcd_audio_notify(AudioEvent_t event, AudioType_t type)
{
  AudioNotify_t audio_notify = {
      .event = event,
      .priority = AUDIO_PRIORITY_LOW,
      .sample = { .type = type } };

  osMessageQueuePut(xAudioQueueHandle, &audio_notify, 0, 10);
}

static void lcd_notify_start_task_low (AudioType_t type,
				  SinTask_t task,
				  const char *name)
{
  AudioNotify_t audio_notify = {
      .event = AUDIO_START,
      .priority = AUDIO_PRIORITY_LOW,
      .sample = {
	  .type = type,
	  .sin_task = task,
	  .filename = name } };

  osMessageQueuePut(xAudioQueueHandle, &audio_notify, 0, 10);
}

static void lcd_notify_arming (bool arming)
{
  AudioNotify_t audio_notify = {
        .event = AUDIO_ARMIG,
        .priority = AUDIO_PRIORITY_LOW,
        .arming = arming };
  osMessageQueuePut(xAudioQueueHandle, &audio_notify, 0, 10);
}

static void lcd_notify_volume (AudioType_t type, uint16_t volume)
{
  AudioNotify_t audio_notify = {
        .event = type,
        .priority = AUDIO_PRIORITY_LOW,
        .value = volume };
  osMessageQueuePut(xAudioQueueHandle, &audio_notify, 0, 10);
}

void lcd_volume_indicator (volume_indicator h)
{
  lcd_volume_indicator_handler = h;
}

void lcd_double_cancel_timeout (void)
{
  is_double_cancel = false;
  LOG_DEBUG("DC lcd time's up");
}

void lcd_register_arming(bool (*fn)(void))
{
  lcd_get_arming = fn;
}
