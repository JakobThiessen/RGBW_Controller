#include "status_led.h"
#include "board_pins.h"

#include <esp_log.h>
#include <esp_timer.h>
#include <driver/rmt_tx.h>
#include <driver/rmt_encoder.h>

static const char *TAG = "statusled";

namespace {
constexpr int kDurationMs = 5000;
constexpr int kSlowHalfMs = 500;  /* end device: 1 Hz */
constexpr int kFastHalfMs = 100;  /* router: 5 Hz */
constexpr uint8_t kBlue = 32;     /* WS2812 brightness, 0..255 */

rmt_channel_handle_t s_chan;
rmt_encoder_handle_t s_enc;
esp_timer_handle_t s_timer;
int s_toggles_left;
bool s_on;

void ws2812_set(bool on)
{
    static uint8_t grb[3]; /* must stay valid while the RMT peripheral sends it */
    grb[2] = on ? kBlue : 0;
    rmt_transmit_config_t tx = {};
    rmt_transmit(s_chan, s_enc, grb, sizeof(grb), &tx);
}

esp_err_t ws2812_init()
{
    rmt_tx_channel_config_t c = {};
    c.gpio_num = PIN_LED_RGB;
    c.clk_src = RMT_CLK_SRC_DEFAULT;
    c.resolution_hz = 10 * 1000 * 1000; /* 0.1 us per tick */
    c.mem_block_symbols = 48;
    c.trans_queue_depth = 2;
    esp_err_t err = rmt_new_tx_channel(&c, &s_chan);
    if (err != ESP_OK) {
        return err;
    }
    rmt_bytes_encoder_config_t e = {};
    e.bit0.duration0 = 3; e.bit0.level0 = 1; e.bit0.duration1 = 9; e.bit0.level1 = 0;
    e.bit1.duration0 = 9; e.bit1.level0 = 1; e.bit1.duration1 = 3; e.bit1.level1 = 0;
    e.flags.msb_first = 1;
    err = rmt_new_bytes_encoder(&e, &s_enc);
    if (err != ESP_OK) {
        return err;
    }
    return rmt_enable(s_chan);
}

void set_leds(bool on)
{
    gpio_set_level(PIN_LED_BLUE, on);
    if (s_chan) {
        ws2812_set(on);
    }
}

void blink_cb(void *)
{
    if (--s_toggles_left > 0) {
        s_on = !s_on;
        set_leds(s_on);
        return;
    }
    esp_timer_stop(s_timer);
    set_leds(false);
    /* high impedance: the blue LED stays dark whichever way round it is wired */
    gpio_set_direction(PIN_LED_BLUE, GPIO_MODE_DISABLE);
}
} // namespace

void status_led_show_role(bool router)
{
    gpio_reset_pin(PIN_LED_BLUE);
    gpio_set_direction(PIN_LED_BLUE, GPIO_MODE_OUTPUT);
    if (ws2812_init() != ESP_OK) {
        ESP_LOGW(TAG, "RGB LED not available");
        s_chan = nullptr;
    }

    const int half_ms = router ? kFastHalfMs : kSlowHalfMs;
    s_toggles_left = kDurationMs / half_ms;
    s_on = true;
    set_leds(true);

    esp_timer_create_args_t a = {};
    a.callback = blink_cb;
    a.name = "statusled";
    if (esp_timer_create(&a, &s_timer) == ESP_OK) {
        esp_timer_start_periodic(s_timer, half_ms * 1000ULL);
        ESP_LOGI(TAG, "blinking %s (%s)", router ? "fast" : "slow", router ? "router" : "end device");
    }
}
