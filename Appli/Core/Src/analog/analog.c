#include "analog.h"
#include "stm32h7rsxx_hal.h"
#include "adc.h"
#include <stdio.h>

//static uint16_t adc_buff[ADC_BUFF_SIZE];
static uint16_t adc_buff[ADC_BUFF_SIZE] __attribute__((section(".noncacheable_buffer"), aligned(32)));
uint16_t amp_param = ADC_AMP_PARAM;
uint16_t drv_param = ADC_DRV_PARAM;

void analog_init (void)
{
  if (HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED) != HAL_OK)
  {
    Error_Handler();
  }

  if (HAL_ADC_Start_DMA(&hadc1, (uint32_t*) adc_buff, ADC_BUFF_SIZE) != HAL_OK)
  {
    Error_Handler();
  }
}

bool cmp_with_delta (uint16_t v1, uint16_t v2, uint16_t delta)
{
  uint16_t dif = (v1 > v2) ? (v1 - v2) : (v2 - v1);
  return (dif < delta);
}

uint16_t get_adc_value (ADC_channel n_ch)
{
  if(n_ch >= ADC_BUFF_SIZE) return 0;
  return adc_buff[n_ch];
}

uint16_t get_adc_value_average (ADC_channel n_ch)
{
  if(n_ch >= ADC_BUFF_SIZE) return 0;

  const uint16_t count = 128;
  uint32_t acc_val = 0;
  for (uint8_t i = 0; i < count; i++)
  {
    acc_val += adc_buff[n_ch];
    for (uint8_t j = 0; j < 100; j++)
      __NOP();
  }
  return acc_val/count;
}

bool test_adc_value (ADC_channel n_ch, uint16_t value_adc)
{
  uint16_t val_adc = get_adc_value(n_ch);
  return cmp_with_delta(val_adc, value_adc, value_adc / 20);
}

bool check_voltage (ADC_channel n_ch, uint16_t vDiv, uint16_t task_mv, uint16_t delta_mv)
{
  uint16_t val_adc = get_adc_value(n_ch);
  uint16_t val_mv = getRDataD(vDiv, val_adc);

//  printf("%d, %d, %d, %d, %d\r\n",
//	    adc_buff[0],
//	    adc_buff[1],
//	    adc_buff[2],
//	    adc_buff[3],
//	    adc_buff[4]);

//  printf("ch %d, adc %d, mv %d\r\n", n_ch, val_adc, val_mv);

  return cmp_with_delta(task_mv, val_mv, delta_mv);
}

uint16_t getRData (uint16_t vDiv, uint16_t rawData)
{
  return vDiv * __LL_ADC_CALC_DATA_TO_VOLTAGE(VDDA_APPLI, rawData, LL_ADC_RESOLUTION_12B);
}

uint16_t getRDataD (uint16_t vDiv, uint16_t rawData)
{
  uint32_t val = __LL_ADC_CALC_DATA_TO_VOLTAGE(VDDA_APPLI, rawData, LL_ADC_RESOLUTION_12B);
  return (uint16_t) ((vDiv * val) / 1024);
}

