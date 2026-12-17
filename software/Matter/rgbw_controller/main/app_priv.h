#pragma once
#include <esp_err.h>
#include <esp_matter.h>

#if CHIP_DEVICE_CONFIG_ENABLE_THREAD
#include "esp_openthread_types.h"
#define ESP_OPENTHREAD_DEFAULT_RADIO_CONFIG() { .radio_mode = RADIO_MODE_NATIVE, }
#define ESP_OPENTHREAD_DEFAULT_HOST_CONFIG()  { .host_connection_mode = HOST_CONNECTION_MODE_NONE, }
#define ESP_OPENTHREAD_DEFAULT_PORT_CONFIG()  { .storage_partition_name = "nvs", .netif_queue_size = 10, .task_queue_size = 10, }
#endif

#define DEFAULT_BRIGHTNESS 128

/* Applies a Matter attribute change to the PWM outputs. */
esp_err_t app_driver_attribute_update(uint16_t endpoint_id, uint16_t light_endpoint_id, uint32_t cluster_id,
                                      uint32_t attribute_id, esp_matter_attr_val_t *val);
/* Pushes the stored Matter attribute values to the PWM outputs after boot. */
esp_err_t app_driver_light_set_defaults(uint16_t endpoint_id);
/* Boot button (factory reset by long press, toggle by short press). */
void app_driver_button_init(uint16_t light_endpoint_id);
