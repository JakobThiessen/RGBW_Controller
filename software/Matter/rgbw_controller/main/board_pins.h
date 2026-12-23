#pragma once
/*
 * Pin assignment of the RGBW_MatterThread board (ESP32-H2 SuperMini).
 * Derived from hardware/RGBW_MatterThread/main.kicad_sch (net labels):
 *   R_PIN -> IO10, G_PIN -> IO11, B_PIN -> IO12, W_PIN -> IO14   (gate drivers of Q1..Q4, IRFU3710)
 *   IN_1_PIN -> IO5, IN_2_PIN -> IO4                              (digital inputs)
 *   ADC_CH0  -> IO1 (ADC1_CH0)                                    (INA186A1 current sense, 10 mOhm shunt)
 *   IO9 = BOOT button of the SuperMini (used for factory reset)
 */
#include <driver/gpio.h>
#include <hal/adc_types.h>

#define PIN_PWM_R   GPIO_NUM_10
#define PIN_PWM_G   GPIO_NUM_11
#define PIN_PWM_B   GPIO_NUM_12
#define PIN_PWM_W   GPIO_NUM_14

#define PIN_IN_1    GPIO_NUM_5
#define PIN_IN_2    GPIO_NUM_4

#define PIN_ADC_CURRENT   GPIO_NUM_1
#define ADC_CURRENT_UNIT  ADC_UNIT_1
#define ADC_CURRENT_CH    ADC_CHANNEL_0

/* supply voltage: divider on IO3 = ADC1_CH2 (strapping pin, only sampled at reset) */
#define PIN_ADC_VIN       GPIO_NUM_3
#define ADC_VIN_CH        ADC_CHANNEL_2

/* LEDs on the SuperMini module: WS2812 on IO8, blue LED on IO13 */
#define PIN_LED_RGB       GPIO_NUM_8
#define PIN_LED_BLUE      GPIO_NUM_13
