#include "system_ctrl.h"
#include "status_led.h"

#include <esp_log.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <esp_matter.h>
#include <esp_matter_endpoint.h>
#include <platform/CHIPDeviceLayer.h>
#include <platform/ConnectivityManager.h>

using namespace esp_matter;
using namespace chip::app::Clusters;

static const char *TAG = "sysctrl";

namespace {
#ifdef CONFIG_RGBW_THREAD_ROUTER
constexpr bool kDefaultRouter = true;
#else
constexpr bool kDefaultRouter = false;
#endif
uint16_t s_role_ep, s_reboot_ep;
esp_timer_handle_t s_reboot_timer;

void apply_role(bool router)
{
    chip::DeviceLayer::ConnectivityManager::ThreadDeviceType t =
        router ? chip::DeviceLayer::ConnectivityManager::kThreadDeviceType_Router
               : chip::DeviceLayer::ConnectivityManager::kThreadDeviceType_FullEndDevice;
    lock::ScopedChipStackLock lock(portMAX_DELAY);
    CHIP_ERROR err = chip::DeviceLayer::ConnectivityMgr().SetThreadDeviceType(t);
    if (err != CHIP_NO_ERROR) {
        ESP_LOGE(TAG, "SetThreadDeviceType failed: %" CHIP_ERROR_FORMAT, err.Format());
    } else {
        ESP_LOGI(TAG, "Thread role: %s", router ? "router" : "full end device");
    }
}

void reboot_cb(void *)
{
    /* switch back to off first so it is not restored as "on" after the restart */
    esp_matter_attr_val_t off = esp_matter_bool(false);
    attribute::update(s_reboot_ep, OnOff::Id, OnOff::Attributes::OnOff::Id, &off);
    vTaskDelay(pdMS_TO_TICKS(500));
    ESP_LOGW(TAG, "restarting on request");
    esp_restart();
}

uint16_t create_plugin(node_t *node, bool initial)
{
    endpoint::on_off_plug_in_unit::config_t cfg;
    cfg.on_off.on_off = initial;
    cfg.on_off_lighting.start_up_on_off = nullptr;
    endpoint_t *ep = endpoint::on_off_plug_in_unit::create(node, &cfg, ENDPOINT_FLAG_NONE, nullptr);
    return ep ? endpoint::get_id(ep) : 0;
}
} // namespace

esp_err_t system_ctrl_create_endpoints(void *node)
{
    s_role_ep = create_plugin((node_t *)node, kDefaultRouter);
    s_reboot_ep = create_plugin((node_t *)node, false);
    if (!s_role_ep || !s_reboot_ep) {
        ESP_LOGE(TAG, "endpoint creation failed");
        return ESP_FAIL;
    }
    esp_timer_create_args_t a = {};
    a.callback = reboot_cb;
    a.name = "reboot";
    esp_timer_create(&a, &s_reboot_timer);
    ESP_LOGI(TAG, "Endpoints: thread-role=%u reboot=%u", s_role_ep, s_reboot_ep);
    return ESP_OK;
}

void system_ctrl_start(void)
{
    attribute_t *a = attribute::get(s_role_ep, OnOff::Id, OnOff::Attributes::OnOff::Id);
    esp_matter_attr_val_t v = esp_matter_invalid(nullptr);
    bool router = kDefaultRouter;
    if (a && attribute::get_val(a, &v) == ESP_OK && v.type == ESP_MATTER_VAL_TYPE_BOOLEAN) {
        router = v.val.b;
    }
    apply_role(router);
    status_led_show_role(router);
}

bool system_ctrl_attribute_update(uint16_t endpoint_id, uint32_t cluster_id, uint32_t attribute_id,
                                  esp_matter_attr_val_t *val)
{
    if ((endpoint_id != s_role_ep && endpoint_id != s_reboot_ep) || endpoint_id == 0) {
        return false;
    }
    if (cluster_id != OnOff::Id || attribute_id != OnOff::Attributes::OnOff::Id) {
        return true; /* other attributes of these endpoints: nothing to do */
    }
    if (endpoint_id == s_role_ep) {
        apply_role(val->val.b);
    } else if (val->val.b) {
        ESP_LOGW(TAG, "reboot requested");
        esp_timer_start_once(s_reboot_timer, 1500 * 1000);
    }
    return true;
}
