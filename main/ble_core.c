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

#define APP_ID 0x55

static esp_gatt_if_t app_if = ESP_GATT_IF_NONE;
static bool connected;
static int adv_pending;  // outstanding adv-data/scan-rsp set completions before we start advertising

static esp_ble_adv_params_t adv_params = {
    .adv_int_min = 0xA0,  // 100 ms
    .adv_int_max = 0xA0,
    .adv_type = ADV_TYPE_IND,
    .own_addr_type = BLE_ADDR_TYPE_PUBLIC,
    .channel_map = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

// Setup-mode advertising: flags + "SulpogPlus-Setup". Never looks like an accessory.
static uint8_t setup_adv_data[] = { 0x02, 0x01, 0x06, 0x11, 0x09, 'S', 'u', 'l', 'p', 'o', 'g', 'P', 'l', 'u', 's', '-',
    'S', 'e', 't', 'u', 'p' };

void ble_core_start_advertising(void) {
    esp_ble_gap_start_advertising(&adv_params);
}

bool ble_core_is_connected(void) {
    return connected;
}

static void gap_cb(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t* param) {
    switch (event) {
    case ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT:
    case ESP_GAP_BLE_SCAN_RSP_DATA_RAW_SET_COMPLETE_EVT:
        if (adv_pending > 0 && --adv_pending == 0) {
            ble_core_start_advertising();
        }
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

static void configure_adv(void) {
    if (keystore_is_provisioned()) {
        adv_pending = 2;  // adv data + scan response
        gatt_goplus_configure_adv();
    } else {
        adv_pending = 1;
        esp_ble_gap_set_device_name("SulpogPlus-Setup");
        esp_ble_gap_config_adv_data_raw(setup_adv_data, sizeof(setup_adv_data));
    }
}

static void update_conn_params(esp_bd_addr_t bda) {
    esp_ble_conn_update_params_t p = { 0 };
    memcpy(p.bda, bda, sizeof(esp_bd_addr_t));
    p.min_int = 0x10;  // 20 ms
    p.max_int = 0x20;  // 40 ms
    p.latency = 0;
    p.timeout = 400;  // 4 s
    esp_ble_gap_update_conn_params(&p);
}

static void gatts_cb(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t* param) {
    switch (event) {
    case ESP_GATTS_REG_EVT:
        app_if = gatts_if;
        configure_adv();
        if (keystore_is_provisioned()) {
            gatt_goplus_create_tables(gatts_if);
        }
        gatt_config_create_table(gatts_if);
        break;

    case ESP_GATTS_CREAT_ATTR_TAB_EVT:
        if (!gatt_goplus_on_attr_tab(param)) {
            gatt_config_on_attr_tab(param);
        }
        break;

    case ESP_GATTS_READ_EVT:
        gatt_goplus_on_read(gatts_if, param);  // non-matching reads are AUTO_RSP
        break;

    case ESP_GATTS_WRITE_EVT:
        if (param->write.is_prep) {
            if (param->write.need_rsp) {
                esp_ble_gatts_send_response(
                    gatts_if, param->write.conn_id, param->write.trans_id, ESP_GATT_REQ_NOT_SUPPORTED, NULL);
            }
            break;
        }
        {
            bool suppress = false;
            bool handled = gatt_goplus_on_write(param, &suppress);
            if (!handled) {
                handled = gatt_config_on_write(param);
            }
            if (!handled) {
                ESP_LOGW(TAG_BLE, "write to unknown handle %d", param->write.handle);
            }
            if (param->write.need_rsp && !suppress) {
                esp_ble_gatts_send_response(gatts_if, param->write.conn_id, param->write.trans_id, ESP_GATT_OK, NULL);
            }
        }
        break;

    case ESP_GATTS_MTU_EVT:
        gatt_goplus_set_mtu(param->mtu.mtu);
        break;

    case ESP_GATTS_CONNECT_EVT:
        connected = true;
        app_set_mode(APP_APP_LINKED);
        update_conn_params(param->connect.remote_bda);
        esp_ble_set_encryption(param->connect.remote_bda, ESP_BLE_SEC_ENCRYPT_MITM);
        gatt_goplus_on_connect(gatts_if, param->connect.conn_id);
        gatt_config_on_connect(param->connect.conn_id);
        ESP_LOGI(TAG_BLE, "connected");
        break;

    case ESP_GATTS_DISCONNECT_EVT:
        connected = false;
        app_set_mode(keystore_is_provisioned() ? APP_ADVERTISING : APP_UNPROVISIONED);
        gatt_goplus_on_disconnect();
        gatt_config_on_disconnect();
        ESP_LOGI(TAG_BLE, "disconnected (reason 0x%x), re-advertising", param->disconnect.reason);
        ble_core_start_advertising();
        break;

    default:
        break;
    }
}

static void set_security(void) {
    esp_ble_auth_req_t auth = ESP_LE_AUTH_BOND;
    esp_ble_io_cap_t iocap = ESP_IO_CAP_NONE;  // Just Works, like a real Go Plus
    uint8_t key_size = 16;
    uint8_t init_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    uint8_t rsp_key = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    uint8_t auth_option = ESP_BLE_ONLY_ACCEPT_SPECIFIED_AUTH_DISABLE;
    uint8_t oob = ESP_BLE_OOB_DISABLE;
    esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE, &auth, sizeof(auth));
    esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE, &iocap, sizeof(iocap));
    esp_ble_gap_set_security_param(ESP_BLE_SM_MAX_KEY_SIZE, &key_size, sizeof(key_size));
    esp_ble_gap_set_security_param(ESP_BLE_SM_ONLY_ACCEPT_SPECIFIED_SEC_AUTH, &auth_option, sizeof(auth_option));
    esp_ble_gap_set_security_param(ESP_BLE_SM_OOB_SUPPORT, &oob, sizeof(oob));
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_INIT_KEY, &init_key, sizeof(init_key));
    esp_ble_gap_set_security_param(ESP_BLE_SM_SET_RSP_KEY, &rsp_key, sizeof(rsp_key));
}

void ble_core_init(void) {
    // Advertise with the Go Plus public address. On ESP32 the BLE address is base MAC + 2, so
    // the base is set to MAC with the last byte minus 2.
    if (keystore_is_provisioned()) {
        uint8_t mac[KEY_MAC_LEN];
        keystore_get_mac(mac);
        mac[5] -= 2;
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

    set_security();
    ESP_ERROR_CHECK(esp_ble_gatt_set_local_mtu(500));
    ESP_ERROR_CHECK(esp_ble_gatts_app_register(APP_ID));

    ESP_LOGI(TAG_BLE, "init done (%s)", keystore_is_provisioned() ? "Go Plus" : "setup");
}
