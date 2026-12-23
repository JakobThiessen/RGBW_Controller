#pragma once
#include <esp_err.h>
#include <esp_matter_attribute_utils.h>
#include <stdint.h>

/* Two extra On/Off Plug-in Unit endpoints that Home Assistant shows as switches:
 *   "Thread role"  on = router, off = full end device (stored, applied at every start and live)
 *   "Reboot"       turning it on restarts the device after ~1.5 s (switch falls back to off)
 * Create BEFORE esp_matter::start(). */
esp_err_t system_ctrl_create_endpoints(void *node);

/* Applies the stored Thread role. Call AFTER esp_matter::start(). */
void system_ctrl_start(void);

/* Handles attribute writes of the two endpoints. Returns true if the write was for one of them. */
bool system_ctrl_attribute_update(uint16_t endpoint_id, uint32_t cluster_id, uint32_t attribute_id,
                                  esp_matter_attr_val_t *val);
