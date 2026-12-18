#pragma once
#include <esp_err.h>
#include <stdint.h>

/* Creates the Electrical Sensor endpoint (ElectricalPowerMeasurement: DC, ActiveCurrent)
 * BEFORE esp_matter::start(). Returns the endpoint id (0 on failure). */
uint16_t current_sense_create_endpoint(void *node);

/* Sets up the ADC and measures the zero-current offset. Call at boot while all PWM
 * outputs are still off (right after rgbw_init(), before the light state is applied). */
esp_err_t current_sense_calibrate_offset(void);

/* Starts ADC sampling. Call AFTER esp_matter::start(). */
esp_err_t current_sense_start(uint16_t endpoint_id);
