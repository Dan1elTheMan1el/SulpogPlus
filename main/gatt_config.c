#include "gatt_config.h"

#include "app_state.h"
#include "esp_gatt_common_api.h"
#include "esp_log.h"
#include "keystore.h"
#include "log_tags.h"

#include <string.h>

// 128-bit UUID base; the low id byte distinguishes service/characteristics. Stored
// little-endian (the order Bluedroid wants), so the id byte is at index 12.
#define CFG_UUID128(id)                                                                                        \
    {                                                                                                          \
        0xf6, 0xe5, 0xd4, 0xc3, 0xb2, 0xa1, 0x10, 0x8f, 0x1d, 0x4b, 0x2a, 0x9e, (id), 0x00, 0x09, 0x5b         \
    }

static const uint8_t UUID_SVC[16] = CFG_UUID128(0x01);
static const uint8_t UUID_PROVISION[16] = CFG_UUID128(0x02);
static const uint8_t UUID_STATUS[16] = CFG_UUID128(0x03);

enum {
    IDX_SVC,
    IDX_PROVISION_CHAR,
    IDX_PROVISION_VAL,
    IDX_STATUS_CHAR,
    IDX_STATUS_VAL,
    IDX_STATUS_CCCD,
    IDX_NB,
};

static uint16_t handles[IDX_NB];
static esp_gatt_if_t cfg_if = ESP_GATT_IF_NONE;
static uint16_t cfg_conn_id;
static bool status_subscribed;

static uint8_t provision_buf[KEY_PROVISION_LEN];
static uint8_t status_buf[4] = { 0 };
static uint8_t status_cccd[2] = { 0, 0 };

static const uint16_t UUID_PRIMARY = ESP_GATT_UUID_PRI_SERVICE;
static const uint16_t UUID_CHAR_DECL = ESP_GATT_UUID_CHAR_DECLARE;
static const uint16_t UUID_CCCD = ESP_GATT_UUID_CHAR_CLIENT_CONFIG;
static const uint8_t PROP_WRITE = ESP_GATT_CHAR_PROP_BIT_WRITE;
static const uint8_t PROP_READ_NOTIFY = ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY;

static const esp_gatts_attr_db_t CONFIG_DB[IDX_NB] = {
    [IDX_SVC] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_PRIMARY, ESP_GATT_PERM_READ, sizeof(UUID_SVC), sizeof(UUID_SVC),
            (uint8_t*)UUID_SVC } },

    [IDX_PROVISION_CHAR] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CHAR_DECL, ESP_GATT_PERM_READ, 1, 1, (uint8_t*)&PROP_WRITE } },
    [IDX_PROVISION_VAL] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_128, (uint8_t*)UUID_PROVISION, ESP_GATT_PERM_WRITE, KEY_PROVISION_LEN, 0, provision_buf } },

    [IDX_STATUS_CHAR] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CHAR_DECL, ESP_GATT_PERM_READ, 1, 1, (uint8_t*)&PROP_READ_NOTIFY } },
    [IDX_STATUS_VAL] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_128, (uint8_t*)UUID_STATUS, ESP_GATT_PERM_READ, sizeof(status_buf), sizeof(status_buf),
            status_buf } },
    [IDX_STATUS_CCCD] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CCCD, ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, sizeof(status_cccd),
            sizeof(status_cccd), status_cccd } },
};

static void refresh_status(void) {
    status_buf[0] = (uint8_t)app_mode();
    status_buf[1] = keystore_is_provisioned() ? 1 : 0;
    status_buf[2] = 2;  // firmware version major
    status_buf[3] = 0;  // minor
}

void gatt_config_create_table(esp_gatt_if_t gatts_if) {
    cfg_if = gatts_if;
    refresh_status();
    esp_ble_gatts_create_attr_tab(CONFIG_DB, gatts_if, IDX_NB, 0);
}

bool gatt_config_on_attr_tab(esp_ble_gatts_cb_param_t* param) {
    if (param->add_attr_tab.svc_uuid.len != ESP_UUID_LEN_128
        || memcmp(param->add_attr_tab.svc_uuid.uuid.uuid128, UUID_SVC, 16) != 0) {
        return false;
    }
    if (param->add_attr_tab.status != ESP_GATT_OK || param->add_attr_tab.num_handle != IDX_NB) {
        ESP_LOGE(TAG_CFG, "config attr tab failed: status 0x%x n=%d", param->add_attr_tab.status,
            param->add_attr_tab.num_handle);
        return true;
    }
    memcpy(handles, param->add_attr_tab.handles, sizeof(handles));
    esp_ble_gatts_start_service(handles[IDX_SVC]);
    ESP_LOGI(TAG_CFG, "config service started");
    return true;
}

bool gatt_config_on_write(esp_ble_gatts_cb_param_t* param) {
    uint16_t h = param->write.handle;
    if (h == handles[IDX_PROVISION_VAL]) {
        key_prov_result_t r = keystore_provision(param->write.value, param->write.len);
        if (r == KEY_PROV_OK) {
            ESP_LOGI(TAG_CFG, "provisioned over BLE; rebooting to apply MAC");
            app_reboot("provisioned");
        } else {
            ESP_LOGW(TAG_CFG, "provision rejected: %d", r);
        }
        return true;
    }
    if (h == handles[IDX_STATUS_CCCD]) {
        status_subscribed = (param->write.len >= 1 && (param->write.value[0] & 0x01));
        return true;
    }
    return false;
}

void gatt_config_on_connect(uint16_t conn_id) {
    cfg_conn_id = conn_id;
}

void gatt_config_on_disconnect(void) {
    status_subscribed = false;
}

void gatt_config_notify_status(void) {
    refresh_status();
    if (cfg_if != ESP_GATT_IF_NONE && status_subscribed) {
        esp_ble_gatts_send_indicate(cfg_if, cfg_conn_id, handles[IDX_STATUS_VAL], sizeof(status_buf), status_buf, false);
    }
}
