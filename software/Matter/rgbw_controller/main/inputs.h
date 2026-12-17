#pragma once
#include <stdint.h>
/* Starts the polling task for IN1/IN2. Each input is reported on its own
 * Matter endpoint (Contact Sensor, StateValue = input active). */
void inputs_start(uint16_t endpoint_in1, uint16_t endpoint_in2);
