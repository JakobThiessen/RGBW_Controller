#include "rgbw_driver.h"
#include "board_pins.h"

#include <algorithm>
#include <math.h>
#include <esp_log.h>
#include <driver/ledc.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

static const char *TAG = "rgbw";

#define PWM_RES      LEDC_TIMER_12_BIT
#define PWM_MAX_DUTY ((1u << 12) - 1)

namespace {
struct State {
    bool on = false;
    uint8_t level = 254;
    uint8_t hue = 0, sat = 0;
    uint16_t x = 0, y = 0;
    uint16_t mireds = 370;
    rgbw_mode_t mode = RGBW_MODE_CT;
};
State s;
SemaphoreHandle_t lock;

const gpio_num_t kPins[4] = {PIN_PWM_R, PIN_PWM_G, PIN_PWM_B, PIN_PWM_W};
const ledc_channel_t kCh[4] = {LEDC_CHANNEL_0, LEDC_CHANNEL_1, LEDC_CHANNEL_2, LEDC_CHANNEL_3};

struct Rgb { float r, g, b; };

Rgb hs_to_rgb(uint8_t hue254, uint8_t sat254)
{
    float h = hue254 / 254.0f * 6.0f; /* 0..6 */
    float sat = sat254 / 254.0f;
    float c = sat;                    /* V = 1 */
    float xx = c * (1.0f - fabsf(fmodf(h, 2.0f) - 1.0f));
    float m = 1.0f - c;
    float r = 0, g = 0, b = 0;
    int sector = (int)h % 6;
    switch (sector) {
    case 0: r = c; g = xx; break;
    case 1: r = xx; g = c; break;
    case 2: g = c; b = xx; break;
    case 3: g = xx; b = c; break;
    case 4: r = xx; b = c; break;
    default: r = c; b = xx; break;
    }
    return {r + m, g + m, b + m};
}

Rgb xy_to_rgb(uint16_t x16, uint16_t y16)
{
    float x = x16 / 65536.0f, y = y16 / 65536.0f;
    if (y < 0.0001f) {
        return {0, 0, 0};
    }
    float X = x / y, Y = 1.0f, Z = (1.0f - x - y) / y;
    float r = 3.2406f * X - 1.5372f * Y - 0.4986f * Z;
    float g = -0.9689f * X + 1.8758f * Y + 0.0415f * Z;
    float b = 0.0557f * X - 0.2040f * Y + 1.0570f * Z;
    r = std::max(r, 0.0f);
    g = std::max(g, 0.0f);
    b = std::max(b, 0.0f);
    float mx = std::max(r, std::max(g, b));
    if (mx <= 0.0f) {
        return {0, 0, 0};
    }
    return {r / mx, g / mx, b / mx};
}

uint32_t to_duty(float v)
{
    v = std::min(std::max(v, 0.0f), 1.0f);
    v = powf(v, CONFIG_RGBW_GAMMA_X100 / 100.0f);
    uint32_t d = (uint32_t)lroundf(v * PWM_MAX_DUTY);
#if CONFIG_RGBW_PWM_INVERTED
    d = PWM_MAX_DUTY - d;
#endif
    return d;
}

/* caller holds lock */
void apply()
{
    float out[4] = {0, 0, 0, 0};
    if (s.on) {
        float k = s.level / 254.0f;
        if (s.mode == RGBW_MODE_CT) {
            /* pure white channel */
            out[3] = k;
        } else {
            Rgb c = (s.mode == RGBW_MODE_HS) ? hs_to_rgb(s.hue, s.sat) : xy_to_rgb(s.x, s.y);
            /* white extraction: the common part of R, G, B goes to the white LED */
            float w = std::min(c.r, std::min(c.g, c.b));
            out[0] = (c.r - w) * k;
            out[1] = (c.g - w) * k;
            out[2] = (c.b - w) * k;
            out[3] = w * k;
        }
    }
    for (int i = 0; i < 4; i++) {
        ledc_set_duty(LEDC_LOW_SPEED_MODE, kCh[i], to_duty(out[i]));
        ledc_update_duty(LEDC_LOW_SPEED_MODE, kCh[i]);
    }
}

template <typename F> void with_state(F f)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    f();
    apply();
    xSemaphoreGive(lock);
}
} // namespace

esp_err_t rgbw_init(void)
{
    lock = xSemaphoreCreateMutex();
    ledc_timer_config_t t = {};
    t.speed_mode = LEDC_LOW_SPEED_MODE;
    t.duty_resolution = PWM_RES;
    t.timer_num = LEDC_TIMER_0;
    t.freq_hz = CONFIG_RGBW_PWM_FREQ_HZ;
    t.clk_cfg = LEDC_AUTO_CLK;
    esp_err_t err = ledc_timer_config(&t);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "ledc timer: %s", esp_err_to_name(err));
        return err;
    }
    for (int i = 0; i < 4; i++) {
        ledc_channel_config_t c = {};
        c.gpio_num = kPins[i];
        c.speed_mode = LEDC_LOW_SPEED_MODE;
        c.channel = kCh[i];
        c.timer_sel = LEDC_TIMER_0;
        c.duty = to_duty(0);
        c.hpoint = 0;
        err = ledc_channel_config(&c);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "ledc channel %d: %s", i, esp_err_to_name(err));
            return err;
        }
    }
    return ESP_OK;
}

void rgbw_set_power(bool on)        { with_state([&] { s.on = on; }); }
void rgbw_set_level(uint8_t level)  { with_state([&] { s.level = level; }); }
void rgbw_set_hue_sat(uint8_t h, uint8_t sa) { with_state([&] { s.hue = h; s.sat = sa; s.mode = RGBW_MODE_HS; }); }
void rgbw_set_hue(uint8_t h)        { with_state([&] { s.hue = h; s.mode = RGBW_MODE_HS; }); }
void rgbw_set_sat(uint8_t sa)       { with_state([&] { s.sat = sa; s.mode = RGBW_MODE_HS; }); }
void rgbw_set_xy(uint16_t x, uint16_t y) { with_state([&] { s.x = x; s.y = y; s.mode = RGBW_MODE_XY; }); }
void rgbw_set_x(uint16_t x)         { with_state([&] { s.x = x; s.mode = RGBW_MODE_XY; }); }
void rgbw_set_y(uint16_t y)         { with_state([&] { s.y = y; s.mode = RGBW_MODE_XY; }); }
void rgbw_set_color_temp(uint16_t m){ with_state([&] { s.mireds = m; s.mode = RGBW_MODE_CT; }); }
void rgbw_set_mode(rgbw_mode_t m)   { with_state([&] { s.mode = m; }); }
