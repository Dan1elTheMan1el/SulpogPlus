#include "battery.h"

#include "battery_curve.h"
#include "board_pins.h"
#include "log_tags.h"

#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"

// GPIO34 -> ADC1 channel 6 on the ESP32.
#define BAT_ADC_UNIT    ADC_UNIT_1
#define BAT_ADC_CHANNEL ADC_CHANNEL_6
#define BAT_ADC_ATTEN   ADC_ATTEN_DB_12  // ~0..3.1V at the pin; x2 for the divider

// Above this terminal voltage we assume USB power / charging rather than a near-full cell.
#define USB_MV_THRESHOLD 4300

static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t s_cali;
static bool s_cali_ok;

void battery_init(void) {
    adc_oneshot_unit_init_cfg_t unit_cfg = { .unit_id = BAT_ADC_UNIT };
    if (adc_oneshot_new_unit(&unit_cfg, &s_adc) != ESP_OK) {
        ESP_LOGE(TAG_BATT, "adc unit init failed");
        return;
    }
    adc_oneshot_chan_cfg_t chan_cfg = {
        .atten = BAT_ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    adc_oneshot_config_channel(s_adc, BAT_ADC_CHANNEL, &chan_cfg);

    adc_cali_line_fitting_config_t cali_cfg = {
        .unit_id = BAT_ADC_UNIT,
        .atten = BAT_ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    s_cali_ok = (adc_cali_create_scheme_line_fitting(&cali_cfg, &s_cali) == ESP_OK);
    if (!s_cali_ok) {
        ESP_LOGW(TAG_BATT, "adc cali unavailable; using raw scaling");
    }
}

int battery_millivolts(void) {
    if (!s_adc) {
        return 0;
    }
    // Average a few samples to settle noise.
    int acc = 0, n = 0;
    for (int i = 0; i < 8; i++) {
        int raw = 0;
        if (adc_oneshot_read(s_adc, BAT_ADC_CHANNEL, &raw) == ESP_OK) {
            acc += raw;
            n++;
        }
    }
    if (!n) {
        return 0;
    }
    int raw = acc / n;

    int pin_mv;
    if (s_cali_ok && adc_cali_raw_to_voltage(s_cali, raw, &pin_mv) == ESP_OK) {
        // pin_mv is at the divider tap
    } else {
        // Fallback: 12-bit over ~3.1V full scale at this attenuation.
        pin_mv = raw * 3100 / 4095;
    }
    return pin_mv * 2;  // undo the 100k/100k divider
}

int battery_percent(void) {
    return battery_pct_from_mv(battery_millivolts());
}

bool battery_on_usb(void) {
    return battery_millivolts() >= USB_MV_THRESHOLD;
}
