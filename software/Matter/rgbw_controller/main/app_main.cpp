/*
 * RGBW controller - Matter over Thread on ESP32-H2
 *
 * Endpoints:
 *   1  Extended Color Light (R/G/B/W PWM)
 *   2  Contact Sensor  (digital input IN1)
 *   3  Contact Sensor  (digital input IN2)
 *   4  Electrical Sensor (current, supply voltage, power, energy)
 *   5  On/Off Plug-in Unit "Thread role" (on = router, off = full end device)
 *   6  On/Off Plug-in Unit "Reboot"
 */
#include <esp_err.h>
#include <esp_log.h>
#include <nvs_flash.h>

#include <esp_matter.h>
#include <esp_matter_ota.h>
#include <common_macros.h>

#include <app_priv.h>
#include <platform/ESP32/OpenthreadLauncher.h>
#include <app/server/CommissioningWindowManager.h>
#include <app/server/Server.h>

#include "rgbw_driver.h"
#include "inputs.h"
#include "current_sense.h"
#include "system_ctrl.h"

static const char *TAG = "app_main";

using namespace esp_matter;
using namespace esp_matter::attribute;
using namespace esp_matter::endpoint;
using namespace chip::app::Clusters;

static uint16_t s_light_ep, s_in1_ep, s_in2_ep, s_current_ep;

static void app_event_cb(const chip::DeviceLayer::ChipDeviceEvent *event, intptr_t arg)
{
    switch (event->Type) {
    case chip::DeviceLayer::DeviceEventType::kCommissioningComplete:
        ESP_LOGI(TAG, "Commissioning complete");
        break;
    case chip::DeviceLayer::DeviceEventType::kFailSafeTimerExpired:
        ESP_LOGI(TAG, "Commissioning failed, fail safe timer expired");
        break;
    case chip::DeviceLayer::DeviceEventType::kFabricRemoved:
        ESP_LOGI(TAG, "Fabric removed");
        if (chip::Server::GetInstance().GetFabricTable().FabricCount() == 0) {
            chip::CommissioningWindowManager &mgr = chip::Server::GetInstance().GetCommissioningWindowManager();
            if (!mgr.IsCommissioningWindowOpen()) {
                mgr.OpenBasicCommissioningWindow(chip::System::Clock::Seconds16(300));
            }
        }
        break;
    default:
        break;
    }
}

static esp_err_t app_identification_cb(identification::callback_type_t type, uint16_t endpoint_id, uint8_t effect_id,
                                       uint8_t effect_variant, void *priv_data)
{
    ESP_LOGI(TAG, "Identify: type %u effect %u variant %u", type, effect_id, effect_variant);
    return ESP_OK;
}

static esp_err_t app_attribute_update_cb(attribute::callback_type_t type, uint16_t endpoint_id, uint32_t cluster_id,
                                         uint32_t attribute_id, esp_matter_attr_val_t *val, void *priv_data)
{
    if (type == PRE_UPDATE) {
        if (system_ctrl_attribute_update(endpoint_id, cluster_id, attribute_id, val)) {
            return ESP_OK;
        }
        return app_driver_attribute_update(endpoint_id, s_light_ep, cluster_id, attribute_id, val);
    }
    return ESP_OK;
}

extern "C" void app_main()
{
    nvs_flash_init();

    ABORT_APP_ON_FAILURE(rgbw_init() == ESP_OK, ESP_LOGE(TAG, "PWM init failed"));
    /* all PWM outputs are still off here: measure the zero-current offset (~0.4 s) */
    current_sense_calibrate_offset();

    node::config_t node_config;
    node_t *node = node::create(&node_config, app_attribute_update_cb, app_identification_cb);
    ABORT_APP_ON_FAILURE(node != nullptr, ESP_LOGE(TAG, "Failed to create Matter node"));

    /* --- Endpoint 1: RGBW light --- */
    extended_color_light::config_t light_config;
    light_config.on_off.on_off = CONFIG_RGBW_DEFAULT_ON;
    light_config.on_off_lighting.start_up_on_off = nullptr;
    light_config.level_control.current_level = DEFAULT_BRIGHTNESS;
    light_config.level_control.on_level = DEFAULT_BRIGHTNESS;
    light_config.level_control_lighting.start_up_current_level = DEFAULT_BRIGHTNESS;
    light_config.color_control.color_mode = (uint8_t)ColorControl::ColorModeEnum::kColorTemperatureMireds;
    light_config.color_control.enhanced_color_mode = (uint8_t)ColorControl::ColorModeEnum::kColorTemperatureMireds;
    light_config.color_control_color_temperature.start_up_color_temperature_mireds = nullptr;
    /* white LED range 2000 K .. 6500 K (500 .. 154 mireds) so controllers show a sensible slider */
    light_config.color_control_color_temperature.color_temp_physical_min_mireds = 154;
    light_config.color_control_color_temperature.color_temp_physical_max_mireds = 500;
    light_config.color_control_color_temperature.couple_color_temp_to_level_min_mireds = 154;
    light_config.color_control_color_temperature.color_temperature_mireds = 370;
    endpoint_t *ep = extended_color_light::create(node, &light_config, ENDPOINT_FLAG_NONE, nullptr);
    ABORT_APP_ON_FAILURE(ep != nullptr, ESP_LOGE(TAG, "Failed to create light endpoint"));
    s_light_ep = endpoint::get_id(ep);

    /* values that change quickly are not persisted on every change */
    attribute::set_deferred_persistence(attribute::get(s_light_ep, LevelControl::Id, LevelControl::Attributes::CurrentLevel::Id));
    attribute::set_deferred_persistence(attribute::get(s_light_ep, ColorControl::Id, ColorControl::Attributes::CurrentX::Id));
    attribute::set_deferred_persistence(attribute::get(s_light_ep, ColorControl::Id, ColorControl::Attributes::CurrentY::Id));
    attribute::set_deferred_persistence(attribute::get(s_light_ep, ColorControl::Id, ColorControl::Attributes::ColorTemperatureMireds::Id));

    /* --- Endpoints 2/3: digital inputs as contact sensors --- */
    contact_sensor::config_t cs_config;
    ep = contact_sensor::create(node, &cs_config, ENDPOINT_FLAG_NONE, nullptr);
    ABORT_APP_ON_FAILURE(ep != nullptr, ESP_LOGE(TAG, "Failed to create IN1 endpoint"));
    s_in1_ep = endpoint::get_id(ep);
    ep = contact_sensor::create(node, &cs_config, ENDPOINT_FLAG_NONE, nullptr);
    ABORT_APP_ON_FAILURE(ep != nullptr, ESP_LOGE(TAG, "Failed to create IN2 endpoint"));
    s_in2_ep = endpoint::get_id(ep);

    /* --- Endpoint 4: current measurement --- */
    s_current_ep = current_sense_create_endpoint(node);
    ABORT_APP_ON_FAILURE(s_current_ep != 0, ESP_LOGE(TAG, "Failed to create electrical sensor endpoint"));

    /* --- Endpoints 5/6: Thread role switch and reboot switch --- */
    ABORT_APP_ON_FAILURE(system_ctrl_create_endpoints(node) == ESP_OK, ESP_LOGE(TAG, "Failed to create system control endpoints"));

    ESP_LOGI(TAG, "Endpoints: light=%u in1=%u in2=%u current=%u", s_light_ep, s_in1_ep, s_in2_ep, s_current_ep);

#if CHIP_DEVICE_CONFIG_ENABLE_THREAD
    esp_openthread_platform_config_t ot_config = {
        .radio_config = ESP_OPENTHREAD_DEFAULT_RADIO_CONFIG(),
        .host_config = ESP_OPENTHREAD_DEFAULT_HOST_CONFIG(),
        .port_config = ESP_OPENTHREAD_DEFAULT_PORT_CONFIG(),
    };
    set_openthread_platform_config(&ot_config);
#endif

    esp_err_t err = esp_matter::start(app_event_cb);
    ABORT_APP_ON_FAILURE(err == ESP_OK, ESP_LOGE(TAG, "Failed to start Matter, err:%d", err));

    system_ctrl_start();
    app_driver_light_set_defaults(s_light_ep);
    app_driver_button_init(s_light_ep);
    inputs_start(s_in1_ep, s_in2_ep);
    current_sense_start(s_current_ep);
}
