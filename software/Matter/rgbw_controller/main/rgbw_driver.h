#pragma once
#include <esp_err.h>
#include <stdint.h>

/* 4-channel PWM driver (R, G, B, W) with colour conversion.
 * Matter value ranges: level 0..254, hue/sat 0..254, x/y 0..65535, mireds. */

esp_err_t rgbw_init(void);

void rgbw_set_power(bool on);
void rgbw_set_level(uint8_t level);
void rgbw_set_hue_sat(uint8_t hue, uint8_t sat);
void rgbw_set_hue(uint8_t hue);
void rgbw_set_sat(uint8_t sat);
void rgbw_set_xy(uint16_t x, uint16_t y);
void rgbw_set_x(uint16_t x);
void rgbw_set_y(uint16_t y);
void rgbw_set_color_temp(uint16_t mireds);
/* Select the active colour mode (0 = HS, 1 = XY, 2 = CT, values of ColorControl::ColorMode map below). */
typedef enum { RGBW_MODE_HS = 0, RGBW_MODE_XY = 1, RGBW_MODE_CT = 2 } rgbw_mode_t;
void rgbw_set_mode(rgbw_mode_t mode);
