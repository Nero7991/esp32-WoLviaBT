#include "psu.h"
#include "psu_logic.h"

#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"

static const char *TAG = "psu";

#define MIN_OFF_MS 5000

// The output has to survive our own resets (OTA, settings, a crash): releasing the pin cuts the
// host's power. GPIO4 is an RTC pad, so its hold latch outlives a software reset, and RTC memory
// tells the next boot which state is latched. The hold stays on all the time the supply is on,
// because a panic gives no chance to set it.
#define MAGIC_ON 0x50534F4EU
static RTC_NOINIT_ATTR uint32_t s_saved;

static bool s_enabled;
static volatile bool s_on;
static int64_t s_off_at_ms = -1;

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }

static bool lost_power(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:
    case ESP_RST_EXT:
    case ESP_RST_BROWNOUT:
        return true;
    default:
        return false;
    }
}

esp_err_t psu_init(bool enabled)
{
    bool on = enabled && psu_restore_on(s_saved == MAGIC_ON, lost_power());
    s_saved = on ? MAGIC_ON : 0;
    s_enabled = enabled;
    s_on = on;

    // Set up the output behind the latch, then open it: a held-on supply never sees a gap. The
    // level comes before the direction so that the pin is never driven low by accident.
    // Not gpio_reset_pin(): it enables the internal pull-up.
    ESP_RETURN_ON_ERROR(gpio_set_level(PSU_GPIO, on ? 0 : 1), TAG, "level");
    const gpio_config_t c = {
        .pin_bit_mask = 1ULL << PSU_GPIO,
        .mode = enabled ? GPIO_MODE_INPUT_OUTPUT_OD : GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&c), TAG, "config");
    ESP_RETURN_ON_ERROR(gpio_hold_dis(PSU_GPIO), TAG, "hold off");
    if (on) {
        ESP_RETURN_ON_ERROR(gpio_hold_en(PSU_GPIO), TAG, "hold on");
    }
    if (enabled) {
        ESP_LOGI(TAG, "PS_ON on GPIO%d, supply %s", PSU_GPIO, on ? "kept on" : "off");
    }
    return ESP_OK;
}

bool psu_enabled(void) { return s_enabled; }
bool psu_is_on(void) { return s_on; }
int psu_pin_level(void) { return gpio_get_level(PSU_GPIO); }

esp_err_t psu_set(bool on, const char *why)
{
    if (!s_enabled) {
        return ESP_ERR_INVALID_STATE;
    }
    if (on == s_on) {
        return ESP_OK;
    }
    s_saved = on ? MAGIC_ON : 0;
    ESP_RETURN_ON_ERROR(gpio_hold_dis(PSU_GPIO), TAG, "hold off");
    ESP_RETURN_ON_ERROR(gpio_set_level(PSU_GPIO, on ? 0 : 1), TAG, "level");
    s_on = on;
    if (on) {
        ESP_RETURN_ON_ERROR(gpio_hold_en(PSU_GPIO), TAG, "hold on");
    } else {
        s_off_at_ms = now_ms();
    }
    ESP_LOGI(TAG, "supply %s (%s)", on ? "on" : "off", why);
    return ESP_OK;
}

uint32_t psu_on_wait_ms(void)
{
    if (s_on || s_off_at_ms < 0) {
        return 0;
    }
    int64_t left = s_off_at_ms + MIN_OFF_MS - now_ms();
    return left > 0 ? (uint32_t)left : 0;
}
