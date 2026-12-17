#include <esp_log.h>
#include <esp_matter.h>
#include <app_priv.h>
#include <app_reset.h>
#include <device.h>
#include <button_gpio.h>
#include <iot_button.h>

#include "rgbw_driver.h"

using namespace chip::app::Clusters;
using namespace esp_matter;

static const char *TAG = "app_driver";
static uint16_t s_light_ep;

esp_err_t app_driver_attribute_update(uint16_t endpoint_id, uint16_t light_endpoint_id, uint32_t cluster_id,
                                      uint32_t attribute_id, esp_matter_attr_val_t *val)
{
    if (endpoint_id != light_endpoint_id) {
        return ESP_OK;
    }
    if (cluster_id == OnOff::Id && attribute_id == OnOff::Attributes::OnOff::Id) {
        rgbw_set_power(val->val.b);
    } else if (cluster_id == LevelControl::Id && attribute_id == LevelControl::Attributes::CurrentLevel::Id) {
        rgbw_set_level(val->val.u8);
    } else if (cluster_id == ColorControl::Id) {
        switch (attribute_id) {
        case ColorControl::Attributes::CurrentHue::Id:            rgbw_set_hue(val->val.u8); break;
        case ColorControl::Attributes::CurrentSaturation::Id:     rgbw_set_sat(val->val.u8); break;
        case ColorControl::Attributes::CurrentX::Id:              rgbw_set_x(val->val.u16); break;
        case ColorControl::Attributes::CurrentY::Id:              rgbw_set_y(val->val.u16); break;
        case ColorControl::Attributes::ColorTemperatureMireds::Id: rgbw_set_color_temp(val->val.u16); break;
        default: break;
        }
    }
    return ESP_OK;
}

static esp_matter_attr_val_t get(uint16_t ep, uint32_t cl, uint32_t at)
{
    esp_matter_attr_val_t v = esp_matter_invalid(NULL);
    attribute::get_val(attribute::get(ep, cl, at), &v);
    return v;
}

esp_err_t app_driver_light_set_defaults(uint16_t ep)
{
    rgbw_set_level(get(ep, LevelControl::Id, LevelControl::Attributes::CurrentLevel::Id).val.u8);
    uint8_t mode = get(ep, ColorControl::Id, ColorControl::Attributes::ColorMode::Id).val.u8;
    if (mode == (uint8_t)ColorControl::ColorModeEnum::kCurrentHueAndCurrentSaturation) {
        rgbw_set_hue_sat(get(ep, ColorControl::Id, ColorControl::Attributes::CurrentHue::Id).val.u8,
                         get(ep, ColorControl::Id, ColorControl::Attributes::CurrentSaturation::Id).val.u8);
    } else if (mode == (uint8_t)ColorControl::ColorModeEnum::kCurrentXAndCurrentY) {
        rgbw_set_xy(get(ep, ColorControl::Id, ColorControl::Attributes::CurrentX::Id).val.u16,
                    get(ep, ColorControl::Id, ColorControl::Attributes::CurrentY::Id).val.u16);
    } else {
        rgbw_set_color_temp(get(ep, ColorControl::Id, ColorControl::Attributes::ColorTemperatureMireds::Id).val.u16);
    }
    rgbw_set_power(get(ep, OnOff::Id, OnOff::Attributes::OnOff::Id).val.b);
    return ESP_OK;
}

static void toggle_cb(void *, void *)
{
    esp_matter_attr_val_t v = get(s_light_ep, OnOff::Id, OnOff::Attributes::OnOff::Id);
    v.val.b = !v.val.b;
    attribute::update(s_light_ep, OnOff::Id, OnOff::Attributes::OnOff::Id, &v);
}

void app_driver_button_init(uint16_t light_endpoint_id)
{
    s_light_ep = light_endpoint_id;
    button_handle_t handle = NULL;
    const button_config_t btn_cfg = {0};
    const button_gpio_config_t gpio_cfg = button_driver_get_config();
    if (iot_button_new_gpio_device(&btn_cfg, &gpio_cfg, &handle) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create button device");
        return;
    }
    iot_button_register_cb(handle, BUTTON_PRESS_DOWN, NULL, toggle_cb, NULL);
    app_reset_button_register(handle); /* long press = factory reset */
}
