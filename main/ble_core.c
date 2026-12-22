#include "ble_core.h"

#include "app_state.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_gap_ble_api.h"
#include "esp_gatt_common_api.h"
#include "esp_gatts_api.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "gatt_config.h"
#include "gatt_goplus.h"
#include "keystore.h"
#include "log_tags.h"

#include <string.h>

static esp_gatt_if_t config_if = ESP_GATT_IF_NONE;
static bool connected;

static esp_ble_adv_params_t adv_params = {
    .adv_int_min = 0xA0,  // 100 ms
    .adv_int_max = 0xA0,
    .adv_type = ADV_TYPE_IND,
    .own_addr_type = BLE_ADDR_TYPE_PUBLIC,
    .channel_map = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

static esp_ble_adv_data_t adv_data = {
    .set_scan_rsp = false,
    .include_name = true,
    .flag = (ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT),
};

void ble_core_start_advertising(void) {
    esp_ble_gap_start_advertising(&adv_params);
}

bool ble_core_is_connected(void) {
    return connected;
}

static void gap_cb(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t* param) {
    switch (event) {
    case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
        ble_core_start_advertising();
        break;
    case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
        if (param->adv_start_cmpl.status != ESP_BT_STATUS_SUCCESS) {
            ESP_LOGE(TAG_BLE, "adv start failed: %d", param->adv_start_cmpl.status);
        } else {
            ESP_LOGI(TAG_BLE, "advertising");
        }
        break;
    case ESP_GAP_BLE_AUTH_CMPL_EVT:
        ESP_LOGI(TAG_BLE, "pairing %s", param->ble_security.auth_cmpl.success ? "ok" : "failed");
        break;
    case ESP_GAP_BLE_SEC_REQ_EVT:
        esp_ble_gap_security_rsp(param->ble_security.ble_req.bd_addr, true);
        break;
    default:
        break;
    }
}

static void gatts_cb(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t* param) {
    if (event == ESP_GATTS_REG_EVT) {
        if (param->reg.app_id == GATT_CONFIG_APP_ID) {
            config_if = gatts_if;
            gatt_config_handle_event(event, gatts_if, param);
        } else if (param->reg.app_id == GATT_GOPLUS_APP_ID) {
            gatt_goplus_handle_event(event, gatts_if, param);
        }
        return;
    }

    // Global connection bookkeeping (one link at a time).
    if (event == ESP_GATTS_CONNECT_EVT) {
        connected = true;
        app_set_mode(APP_APP_LINKED);
        ESP_LOGI(TAG_BLE, "connected");
    } else if (event == ESP_GATTS_DISCONNECT_EVT) {
        connected = false;
        app_set_mode(keystore_is_provisioned() ? APP_ADVERTISING : APP_UNPROVISIONED);
        ESP_LOGI(TAG_BLE, "disconnected (reason 0x%x), re-advertising", param->disconnect.reason);
        ble_core_start_advertising();
    }

    // Route to the owning profile by interface.
    if (gatts_if == config_if) {
        gatt_config_handle_event(event, gatts_if, param);
    }
}

static void set_security(void) {
    esp_ble_auth_req_t auth = ESP_LE_AUTH_BOND;        // bond so reconnects skip pairing
    esp_ble_io_cap_t iocap = ESP_IO_CAP_NONE;          // Just Works, like a real Go Plus
    uint8_t key_size = 16;
    uint8_t init_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    uint8_t rsp_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE, &auth, sizeof(auth));
    esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE, &iocap, sizeof(iocap));
    esp_ble_gap_set_security_param(ESP_BLE_SM_MAX_KEY_SIZE, &key_size, sizeof(key_size));
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_INIT_KEY, &init_key, sizeof(init_key));
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_RSP_KEY, &rsp_key, sizeof(rsp_key));
}

void ble_core_init(void) {
    // A provisioned board advertises with the real Go Plus public address, set before the
    // controller starts. Unprovisioned, it keeps the factory address and a setup name.
    if (keystore_is_provisioned()) {
        uint8_t mac[KEY_MAC_LEN];
        keystore_get_mac(mac);
        esp_base_mac_addr_set(mac);
    }

    ESP_ERROR_CHECK(esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT));
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_bt_controller_init(&bt_cfg));
    ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BLE));
    ESP_ERROR_CHECK(esp_bluedroid_init());
    ESP_ERROR_CHECK(esp_bluedroid_enable());

    ESP_ERROR_CHECK(esp_ble_gap_register_callback(gap_cb));
    ESP_ERROR_CHECK(esp_ble_gatts_register_callback(gatts_cb));

    const char* name = keystore_is_provisioned() ? "SulpogPlus" : "SulpogPlus-Setup";
    ESP_ERROR_CHECK(esp_ble_gap_set_device_name(name));
    set_security();
    ESP_ERROR_CHECK(esp_ble_gatt_set_local_mtu(517));  // one-shot 279-byte provisioning write fits

    ESP_ERROR_CHECK(esp_ble_gatts_app_register(GATT_CONFIG_APP_ID));
    // Go Plus profile is registered once its GATT is implemented (next milestone).

    ESP_ERROR_CHECK(esp_ble_gap_config_adv_data(&adv_data));
    ESP_LOGI(TAG_BLE, "init done as '%s'", name);
}
