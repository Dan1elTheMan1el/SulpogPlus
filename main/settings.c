#include "settings.h"

#include "esp_log.h"
#include "log_tags.h"
#include "nvs_store.h"

#define THEME_COUNT 9

static const char KEY_SETTINGS[] = "settings";

static const settings_t DEFAULTS = {
    .catch_mode = CATCH_ALL_BUT_NEW,
    .screen_timeout_s = 10,
    .sleep_min = 5,
    .theme = 0,
    .new_alert = true,
};

static settings_t g;

// On-flash layout, fixed so the app and firmware agree (SETTINGS_BLOB_LEN, in the header).
static void encode(const settings_t* s, uint8_t out[SETTINGS_BLOB_LEN]) {
    out[0] = s->catch_mode;
    out[1] = s->screen_timeout_s;
    out[2] = (uint8_t)(s->sleep_min & 0xFF);
    out[3] = (uint8_t)(s->sleep_min >> 8);
    out[4] = s->theme;
    out[5] = s->new_alert ? 1 : 0;
}

static void decode(const uint8_t in[SETTINGS_BLOB_LEN], settings_t* s) {
    s->catch_mode = in[0];
    s->screen_timeout_s = in[1];
    s->sleep_min = (uint16_t)in[2] | ((uint16_t)in[3] << 8);
    s->theme = in[4];
    s->new_alert = in[5] != 0;
}

static bool valid(const settings_t* s) {
    return s->catch_mode <= CATCH_MODE_MAX && s->screen_timeout_s >= 1 && s->theme < THEME_COUNT;
}

void settings_load(void) {
    uint8_t blob[SETTINGS_BLOB_LEN];
    settings_t loaded;
    if (kv_get_blob(KEY_SETTINGS, blob, sizeof(blob)) && (decode(blob, &loaded), valid(&loaded))) {
        g = loaded;
    } else {
        g = DEFAULTS;
    }
    ESP_LOGI(TAG_SET, "catch_mode=%u screen=%us sleep=%umin alert=%d", g.catch_mode, g.screen_timeout_s,
        g.sleep_min, g.new_alert);
}

settings_t settings_get(void) {
    return g;
}

bool settings_set(const settings_t* s) {
    if (!valid(s)) {
        return false;
    }
    uint8_t blob[SETTINGS_BLOB_LEN];
    encode(s, blob);
    if (!kv_set_blob(KEY_SETTINGS, blob, sizeof(blob))) {
        return false;
    }
    g = *s;
    return true;
}

void settings_encode(uint8_t out[SETTINGS_BLOB_LEN]) {
    encode(&g, out);
}

bool settings_set_from_blob(const uint8_t in[SETTINGS_BLOB_LEN]) {
    settings_t s;
    decode(in, &s);
    return settings_set(&s);
}
