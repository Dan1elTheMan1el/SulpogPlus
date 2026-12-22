#include "nvs_store.h"

#include "esp_log.h"
#include "log_tags.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char NS[] = "sulpog";

void kv_init(void) {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

static bool open_ns(nvs_open_mode_t mode, nvs_handle_t* out) {
    esp_err_t err = nvs_open(NS, mode, out);
    if (err != ESP_OK) {
        // READONLY before the namespace exists is normal on first boot; don't shout.
        if (!(mode == NVS_READONLY && err == ESP_ERR_NVS_NOT_FOUND)) {
            ESP_LOGW(TAG_APP, "nvs_open(%s): %s", NS, esp_err_to_name(err));
        }
        return false;
    }
    return true;
}

bool kv_get_blob(const char* key, void* out, size_t expected_len) {
    nvs_handle_t h;
    if (!open_ns(NVS_READONLY, &h)) {
        return false;
    }
    size_t len = 0;
    esp_err_t err = nvs_get_blob(h, key, NULL, &len);
    bool ok = (err == ESP_OK && len == expected_len && nvs_get_blob(h, key, out, &len) == ESP_OK);
    nvs_close(h);
    return ok;
}

bool kv_set_blob(const char* key, const void* in, size_t len) {
    nvs_handle_t h;
    if (!open_ns(NVS_READWRITE, &h)) {
        return false;
    }
    bool ok = nvs_set_blob(h, key, in, len) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

bool kv_get_u8(const char* key, uint8_t* out, uint8_t fallback) {
    nvs_handle_t h;
    *out = fallback;
    if (!open_ns(NVS_READONLY, &h)) {
        return false;
    }
    uint8_t v;
    esp_err_t err = nvs_get_u8(h, key, &v);
    nvs_close(h);
    if (err == ESP_OK) {
        *out = v;
    }
    return err == ESP_OK;
}

bool kv_set_u8(const char* key, uint8_t value) {
    nvs_handle_t h;
    if (!open_ns(NVS_READWRITE, &h)) {
        return false;
    }
    bool ok = nvs_set_u8(h, key, value) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

bool kv_get_u32(const char* key, uint32_t* out, uint32_t fallback) {
    nvs_handle_t h;
    *out = fallback;
    if (!open_ns(NVS_READONLY, &h)) {
        return false;
    }
    uint32_t v;
    esp_err_t err = nvs_get_u32(h, key, &v);
    nvs_close(h);
    if (err == ESP_OK) {
        *out = v;
    }
    return err == ESP_OK;
}

bool kv_set_u32(const char* key, uint32_t value) {
    nvs_handle_t h;
    if (!open_ns(NVS_READWRITE, &h)) {
        return false;
    }
    bool ok = nvs_set_u32(h, key, value) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

bool kv_erase(const char* key) {
    nvs_handle_t h;
    if (!open_ns(NVS_READWRITE, &h)) {
        return false;
    }
    esp_err_t err = nvs_erase_key(h, key);
    bool ok = (err == ESP_OK || err == ESP_ERR_NVS_NOT_FOUND) && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}
