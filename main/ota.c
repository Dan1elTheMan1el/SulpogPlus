#include "ota.h"

#include "app_state.h"
#include "log_tags.h"

#include "esp_app_format.h"
#include "esp_log.h"
#include "esp_ota_ops.h"

static ota_state_t s_state;
static esp_ota_handle_t s_handle;
static const esp_partition_t* s_part;
static uint32_t s_received;

// Confirm the running image so the bootloader won't roll it back, and reset OTA state.
void ota_init(void) {
    s_state = OTA_IDLE;
    s_handle = 0;
    s_part = NULL;
    s_received = 0;

    const esp_partition_t* running = esp_ota_get_running_partition();
    esp_ota_img_states_t img_state;
    if (esp_ota_get_state_partition(running, &img_state) == ESP_OK
        && img_state == ESP_OTA_IMG_PENDING_VERIFY) {
        esp_ota_mark_app_valid_cancel_rollback();
        ESP_LOGI(TAG_OTA, "new image confirmed (rollback cancelled)");
    }
}

void ota_request_arm(void) {
    if (s_state == OTA_RECEIVING) {
        return;  // already mid-update
    }
    s_state = OTA_ARMED;
    ESP_LOGW(TAG_OTA, "OTA armed by button; awaiting app push");
}

bool ota_is_armed(void) {
    return s_state == OTA_ARMED;
}

ota_state_t ota_state(void) {
    return s_state;
}

int ota_begin(void) {
    if (s_state != OTA_ARMED) {
        ESP_LOGW(TAG_OTA, "begin refused: not armed (state %d)", s_state);
        return -1;
    }
    s_part = esp_ota_get_next_update_partition(NULL);
    if (!s_part) {
        s_state = OTA_ERROR;
        ESP_LOGE(TAG_OTA, "no OTA partition");
        return -2;
    }
    esp_err_t err = esp_ota_begin(s_part, OTA_SIZE_UNKNOWN, &s_handle);
    if (err != ESP_OK) {
        s_state = OTA_ERROR;
        ESP_LOGE(TAG_OTA, "esp_ota_begin: %s", esp_err_to_name(err));
        return -3;
    }
    s_received = 0;
    s_state = OTA_RECEIVING;
    ESP_LOGI(TAG_OTA, "OTA begin -> %s", s_part->label);
    return 0;
}

int ota_write(const uint8_t* data, int len) {
    if (s_state != OTA_RECEIVING) {
        return -1;
    }
    esp_err_t err = esp_ota_write(s_handle, data, len);
    if (err != ESP_OK) {
        s_state = OTA_ERROR;
        esp_ota_abort(s_handle);
        ESP_LOGE(TAG_OTA, "esp_ota_write: %s", esp_err_to_name(err));
        return -2;
    }
    s_received += len;
    return 0;
}

int ota_end_and_reboot(void) {
    if (s_state != OTA_RECEIVING) {
        return -1;
    }
    esp_err_t err = esp_ota_end(s_handle);
    if (err != ESP_OK) {
        s_state = OTA_ERROR;
        ESP_LOGE(TAG_OTA, "esp_ota_end: %s (%lu bytes)", esp_err_to_name(err), (unsigned long)s_received);
        return -2;
    }
    err = esp_ota_set_boot_partition(s_part);
    if (err != ESP_OK) {
        s_state = OTA_ERROR;
        ESP_LOGE(TAG_OTA, "set_boot_partition: %s", esp_err_to_name(err));
        return -3;
    }
    s_state = OTA_DONE;
    ESP_LOGI(TAG_OTA, "OTA complete (%lu bytes); rebooting", (unsigned long)s_received);
    app_reboot("ota");
    return 0;
}

void ota_abort(void) {
    if (s_state == OTA_RECEIVING) {
        esp_ota_abort(s_handle);
    }
    s_state = OTA_IDLE;
    s_received = 0;
    ESP_LOGW(TAG_OTA, "OTA aborted");
}
