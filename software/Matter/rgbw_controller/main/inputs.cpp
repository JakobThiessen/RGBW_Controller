#include "inputs.h"
#include "board_pins.h"

#include <algorithm>
#include <esp_log.h>
#include <esp_matter.h>
#include <app/clusters/boolean-state-server/boolean-state-cluster.h>
#include <data_model_provider/esp_matter_data_model_provider.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

using namespace esp_matter;
using namespace chip::app::Clusters;

static const char *TAG = "inputs";

namespace {
struct Input {
    gpio_num_t pin;
    uint16_t endpoint;
    bool stable;      /* debounced "active" state */
    bool candidate;
    int count;
};
Input in[2];

bool read_active(gpio_num_t pin)
{
    return gpio_get_level(pin) == CONFIG_RGBW_INPUT_ACTIVE_LEVEL;
}

void report(Input &i)
{
    /* StateValue is managed internally (read-only) in esp-matter 1.5: use the cluster's own setter,
     * which also emits the StateChange event. Needs the CHIP stack lock. */
    lock::ScopedChipStackLock lock(portMAX_DELAY);
    auto *srv = static_cast<chip::app::Clusters::BooleanStateCluster *>(
        data_model::provider::get_instance().registry().Get(
            chip::app::ConcreteClusterPath(i.endpoint, BooleanState::Id)));
    if (!srv) {
        ESP_LOGE(TAG, "BooleanState cluster not found on endpoint %u", i.endpoint);
        return;
    }
    srv->SetStateValue(i.stable);
}

void task(void *)
{
    const int poll_ms = 10;
    const int need = std::max(1, CONFIG_RGBW_INPUT_DEBOUNCE_MS / poll_ms);
    while (true) {
        for (auto &i : in) {
            bool now = read_active(i.pin);
            if (now == i.stable) {
                i.candidate = now;
                i.count = 0;
            } else if (now == i.candidate) {
                if (++i.count >= need) {
                    i.stable = now;
                    i.count = 0;
                    ESP_LOGI(TAG, "GPIO%d (endpoint %u) -> %s", (int)i.pin, i.endpoint, now ? "active" : "inactive");
                    report(i);
                }
            } else {
                i.candidate = now;
                i.count = 1;
            }
        }
        /* FreeRTOS tick may be 10 ms: never delay 0 ticks or the task starves IDLE */
        vTaskDelay(std::max<TickType_t>(1, pdMS_TO_TICKS(poll_ms)));
    }
}
} // namespace

void inputs_start(uint16_t ep1, uint16_t ep2)
{
    const gpio_num_t pins[2] = {PIN_IN_1, PIN_IN_2};
    const uint16_t eps[2] = {ep1, ep2};
    for (int n = 0; n < 2; n++) {
        gpio_config_t cfg = {};
        cfg.pin_bit_mask = 1ULL << pins[n];
        cfg.mode = GPIO_MODE_INPUT;
#if CONFIG_RGBW_INPUT_PULL_UP
        cfg.pull_up_en = GPIO_PULLUP_ENABLE;
#endif
#if CONFIG_RGBW_INPUT_PULL_DOWN
        cfg.pull_down_en = GPIO_PULLDOWN_ENABLE;
#endif
        gpio_config(&cfg);
        in[n].pin = pins[n];
        in[n].endpoint = eps[n];
        in[n].stable = in[n].candidate = read_active(pins[n]);
        in[n].count = 0;
        report(in[n]);
    }
    xTaskCreate(task, "inputs", 3072, nullptr, 4, nullptr);
}
