// Go Plus GATT services + certificate handshake, ported from shortcuts/pgpemu (AGPL-3.0) for a
// single connection. UUIDs, attribute layout and handshake byte sequences match pgpemu exactly.
#include "gatt_goplus.h"

#include "catch_engine.h"
#include "esp_gap_ble_api.h"
#include "esp_gatt_common_api.h"
#include "esp_log.h"
#include "events.h"
#include "keystore.h"
#include "log_tags.h"
#include "pgp_crypto.h"

#include <string.h>

#define MAX_VALUE_LENGTH 500
#define CHAR_DECL_SIZE 1

// ---- service / characteristic UUIDs (reversed byte order, as Bluedroid stores them) ----
static const uint16_t UUID_PRIMARY = ESP_GATT_UUID_PRI_SERVICE;
static const uint16_t UUID_CHAR_DECL = ESP_GATT_UUID_CHAR_DECLARE;
static const uint16_t UUID_CCCD = ESP_GATT_UUID_CHAR_CLIENT_CONFIG;
static const uint8_t PROP_READ = ESP_GATT_CHAR_PROP_BIT_READ;
static const uint8_t PROP_WRITE = ESP_GATT_CHAR_PROP_BIT_WRITE;
static const uint8_t PROP_READ_NOTIFY = ESP_GATT_CHAR_PROP_BIT_READ | ESP_GATT_CHAR_PROP_BIT_NOTIFY;
static const uint8_t PROP_NOTIFY = ESP_GATT_CHAR_PROP_BIT_NOTIFY;
static const uint8_t dummy_cccd[2] = { 0, 0 };

enum { IDX_BATTERY_SVC, IDX_CHAR_BATT, IDX_CHAR_BATT_VAL, IDX_CHAR_BATT_CFG, BATTERY_LAST_IDX };
enum {
    IDX_LED_BUTTON_SVC,
    IDX_CHAR_LED,
    IDX_CHAR_LED_VAL,
    IDX_CHAR_BUTTON,
    IDX_CHAR_BUTTON_VAL,
    IDX_CHAR_BUTTON_CFG,
    IDX_CHAR_UNKNOWN,
    IDX_CHAR_UNKNOWN_VAL,
    IDX_CHAR_UPDATE_REQUEST,
    IDX_CHAR_UPDATE_REQUEST_VAL,
    IDX_CHAR_FW_VERSION,
    IDX_CHAR_FW_VERSION_VAL,
    LED_BUTTON_LAST_IDX
};
enum {
    IDX_CERT_SVC,
    IDX_CHAR_CENTRAL_TO_SFIDA,
    IDX_CHAR_CENTRAL_TO_SFIDA_VAL,
    IDX_CHAR_SFIDA_COMMANDS,
    IDX_CHAR_SFIDA_COMMANDS_VAL,
    IDX_CHAR_SFIDA_COMMANDS_CFG,
    IDX_CHAR_SFIDA_TO_CENTRAL,
    IDX_CHAR_SFIDA_TO_CENTRAL_VAL,
    CERT_LAST_IDX
};

static const uint16_t SVC_BATTERY = 0x180f;
static const uint16_t CHAR_BATTERY_LEVEL = 0x2a19;
static const uint8_t battery_char_value[1] = { 0x60 };

static uint8_t UUID_LED_SVC[16]
    = { 0xeb, 0x9a, 0x93, 0xb9, 0xb5, 0x82, 0x4c, 0x5c, 0xa3, 0x63, 0xcb, 0x67, 0x62, 0x4, 0xc5, 0x21 };
static uint8_t UUID_LED[16]
    = { 0xec, 0x9a, 0x93, 0xb9, 0xb5, 0x82, 0x4c, 0x5c, 0xa3, 0x63, 0xcb, 0x67, 0x62, 0x4, 0xc5, 0x21 };
static uint8_t UUID_BUTTON[16]
    = { 0xed, 0x9a, 0x93, 0xb9, 0xb5, 0x82, 0x4c, 0x5c, 0xa3, 0x63, 0xcb, 0x67, 0x62, 0x4, 0xc5, 0x21 };
static uint8_t UUID_UNKNOWN[16]
    = { 0xee, 0x9a, 0x93, 0xb9, 0xb5, 0x82, 0x4c, 0x5c, 0xa3, 0x63, 0xcb, 0x67, 0x62, 0x4, 0xc5, 0x21 };
static uint8_t UUID_UPDATE_REQUEST[16]
    = { 0xef, 0x9a, 0x93, 0xb9, 0xb5, 0x82, 0x4c, 0x5c, 0xa3, 0x63, 0xcb, 0x67, 0x62, 0x4, 0xc5, 0x21 };
static uint8_t UUID_FW_VERSION[16]
    = { 0xf0, 0x9a, 0x93, 0xb9, 0xb5, 0x82, 0x4c, 0x5c, 0xa3, 0x63, 0xcb, 0x67, 0x62, 0x4, 0xc5, 0x21 };

static uint8_t UUID_CERT_SVC[16]
    = { 0x37, 0x8e, 0xd, 0xef, 0x8e, 0x8b, 0x7f, 0xab, 0x33, 0x44, 0x89, 0x5b, 0x9, 0x77, 0xe8, 0xbb };
static uint8_t UUID_CENTRAL_TO_SFIDA[16]
    = { 0x38, 0x8e, 0xd, 0xef, 0x8e, 0x8b, 0x7f, 0xab, 0x33, 0x44, 0x89, 0x5b, 0x9, 0x77, 0xe8, 0xbb };
static uint8_t UUID_SFIDA_COMMANDS[16]
    = { 0x39, 0x8e, 0xd, 0xef, 0x8e, 0x8b, 0x7f, 0xab, 0x33, 0x44, 0x89, 0x5b, 0x9, 0x77, 0xe8, 0xbb };
static uint8_t UUID_SFIDA_TO_CENTRAL[16]
    = { 0x3a, 0x8e, 0xd, 0xef, 0x8e, 0x8b, 0x7f, 0xab, 0x33, 0x44, 0x89, 0x5b, 0x9, 0x77, 0xe8, 0xbb };

static const uint8_t led_char_value[100] = { 0 };
static const uint8_t button_value[2] = { 0 };
static uint8_t cert_buffer_attr[378] = { 0 };

static uint16_t battery_handles[BATTERY_LAST_IDX];
static uint16_t led_handles[LED_BUTTON_LAST_IDX];
static uint16_t cert_handles[CERT_LAST_IDX];

// ---- the single active session ----
static struct {
    esp_gatt_if_t gatts_if;
    uint16_t conn_id;
    uint16_t mtu;
    bool notify;
    bool linked;
    pgp_cert_state_t cert_state;
    bool has_reconnect_key;
    uint8_t cert_buffer[378];
    uint16_t cert_len;
    uint8_t the_challenge[16], main_nonce[16], outer_nonce[16], session_key[16], state_0_nonce[16];
    uint8_t reconnect_challenge[32];
} s;

static const esp_gatts_attr_db_t DB_BATTERY[BATTERY_LAST_IDX] = {
    [IDX_BATTERY_SVC] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_PRIMARY, ESP_GATT_PERM_READ, sizeof(uint16_t), sizeof(SVC_BATTERY),
            (uint8_t*)&SVC_BATTERY } },
    [IDX_CHAR_BATT] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CHAR_DECL, ESP_GATT_PERM_READ, CHAR_DECL_SIZE, CHAR_DECL_SIZE,
            (uint8_t*)&PROP_READ_NOTIFY } },
    [IDX_CHAR_BATT_VAL] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&CHAR_BATTERY_LEVEL, ESP_GATT_PERM_READ, MAX_VALUE_LENGTH,
            sizeof(battery_char_value), (uint8_t*)battery_char_value } },
    [IDX_CHAR_BATT_CFG] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CCCD, ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, sizeof(uint16_t),
            sizeof(dummy_cccd), (uint8_t*)dummy_cccd } },
};

static const esp_gatts_attr_db_t DB_LED[LED_BUTTON_LAST_IDX] = {
    [IDX_LED_BUTTON_SVC] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_PRIMARY, ESP_GATT_PERM_READ, ESP_UUID_LEN_128, ESP_UUID_LEN_128,
            (uint8_t*)UUID_LED_SVC } },
    [IDX_CHAR_LED] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CHAR_DECL, ESP_GATT_PERM_READ, CHAR_DECL_SIZE, CHAR_DECL_SIZE,
            (uint8_t*)&PROP_WRITE } },
    [IDX_CHAR_LED_VAL] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_128, (uint8_t*)UUID_LED, ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, MAX_VALUE_LENGTH,
            sizeof(led_char_value), (uint8_t*)led_char_value } },
    [IDX_CHAR_BUTTON] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CHAR_DECL, ESP_GATT_PERM_READ, CHAR_DECL_SIZE, CHAR_DECL_SIZE,
            (uint8_t*)&PROP_NOTIFY } },
    [IDX_CHAR_BUTTON_VAL] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_128, (uint8_t*)UUID_BUTTON, ESP_GATT_PERM_READ, MAX_VALUE_LENGTH, sizeof(button_value),
            (uint8_t*)button_value } },
    [IDX_CHAR_BUTTON_CFG] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CCCD, ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, sizeof(uint16_t),
            sizeof(dummy_cccd), (uint8_t*)dummy_cccd } },
    [IDX_CHAR_UNKNOWN] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CHAR_DECL, ESP_GATT_PERM_READ, CHAR_DECL_SIZE, CHAR_DECL_SIZE,
            (uint8_t*)&PROP_WRITE } },
    [IDX_CHAR_UNKNOWN_VAL] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_128, (uint8_t*)UUID_UNKNOWN, ESP_GATT_PERM_READ, MAX_VALUE_LENGTH, sizeof(led_char_value),
            (uint8_t*)led_char_value } },
    [IDX_CHAR_UPDATE_REQUEST] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CHAR_DECL, ESP_GATT_PERM_READ, CHAR_DECL_SIZE, CHAR_DECL_SIZE,
            (uint8_t*)&PROP_WRITE } },
    [IDX_CHAR_UPDATE_REQUEST_VAL] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_128, (uint8_t*)UUID_UPDATE_REQUEST, ESP_GATT_PERM_READ, MAX_VALUE_LENGTH,
            sizeof(led_char_value), (uint8_t*)led_char_value } },
    [IDX_CHAR_FW_VERSION] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CHAR_DECL, ESP_GATT_PERM_READ, CHAR_DECL_SIZE, CHAR_DECL_SIZE,
            (uint8_t*)&PROP_READ } },
    [IDX_CHAR_FW_VERSION_VAL] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_128, (uint8_t*)UUID_FW_VERSION, ESP_GATT_PERM_READ, MAX_VALUE_LENGTH, sizeof(led_char_value),
            (uint8_t*)led_char_value } },
};

static const esp_gatts_attr_db_t DB_CERT[CERT_LAST_IDX] = {
    [IDX_CERT_SVC] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_PRIMARY, ESP_GATT_PERM_READ, ESP_UUID_LEN_128, ESP_UUID_LEN_128,
            (uint8_t*)UUID_CERT_SVC } },
    [IDX_CHAR_CENTRAL_TO_SFIDA] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CHAR_DECL, ESP_GATT_PERM_READ, CHAR_DECL_SIZE, CHAR_DECL_SIZE,
            (uint8_t*)&PROP_WRITE } },
    [IDX_CHAR_CENTRAL_TO_SFIDA_VAL] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_128, (uint8_t*)UUID_CENTRAL_TO_SFIDA, ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE,
            MAX_VALUE_LENGTH, sizeof(led_char_value), (uint8_t*)led_char_value } },
    [IDX_CHAR_SFIDA_COMMANDS] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CHAR_DECL, ESP_GATT_PERM_READ, CHAR_DECL_SIZE, CHAR_DECL_SIZE,
            (uint8_t*)&PROP_NOTIFY } },
    [IDX_CHAR_SFIDA_COMMANDS_VAL] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_128, (uint8_t*)UUID_SFIDA_COMMANDS, ESP_GATT_PERM_READ, MAX_VALUE_LENGTH,
            sizeof(led_char_value), (uint8_t*)led_char_value } },
    [IDX_CHAR_SFIDA_COMMANDS_CFG] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CCCD, ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, sizeof(uint16_t),
            sizeof(dummy_cccd), (uint8_t*)dummy_cccd } },
    [IDX_CHAR_SFIDA_TO_CENTRAL] = { { ESP_GATT_AUTO_RSP },
        { ESP_UUID_LEN_16, (uint8_t*)&UUID_CHAR_DECL, ESP_GATT_PERM_READ, CHAR_DECL_SIZE, CHAR_DECL_SIZE,
            (uint8_t*)&PROP_READ } },
    // BY_APP: we serve read slices of the per-session cert buffer ourselves.
    [IDX_CHAR_SFIDA_TO_CENTRAL_VAL] = { { ESP_GATT_RSP_BY_APP },
        { ESP_UUID_LEN_128, (uint8_t*)UUID_SFIDA_TO_CENTRAL, ESP_GATT_PERM_READ, MAX_VALUE_LENGTH,
            sizeof(cert_buffer_attr), (uint8_t*)cert_buffer_attr } },
};

// ---- advertising (raw bytes identical to a real Go Plus) ----
static uint8_t raw_adv_data[] = { 0x02, 0x01, 0x06, 0x10, 0x09, 'P', 'o', 'k', 'e', 'm', 'o', 'n', ' ', 'G', 'O', ' ',
    'P', 'l', 'u', 's', 0x06, 0x20, 0x62, 0x04, 0xC5, 0x21, 0x00 };
static uint8_t raw_scan_rsp_data[] = { 0x02, 0x01, 0x06, 0x02, 0x0a, 0xeb, 0x03, 0x03, 0xFF, 0x00 };

void gatt_goplus_configure_adv(void) {
    esp_ble_gap_set_device_name("Pokemon GO Plus");
    esp_ble_gap_config_adv_data_raw(raw_adv_data, sizeof(raw_adv_data));
    esp_ble_gap_config_scan_rsp_data_raw(raw_scan_rsp_data, sizeof(raw_scan_rsp_data));
}

bool gatt_goplus_is_linked(void) {
    return s.linked;
}

void gatt_goplus_create_tables(esp_gatt_if_t gatts_if) {
    s.gatts_if = gatts_if;
    esp_ble_gatts_create_attr_tab(DB_BATTERY, gatts_if, BATTERY_LAST_IDX, 0);
    esp_ble_gatts_create_attr_tab(DB_LED, gatts_if, LED_BUTTON_LAST_IDX, 1);
    esp_ble_gatts_create_attr_tab(DB_CERT, gatts_if, CERT_LAST_IDX, 2);
}

bool gatt_goplus_on_attr_tab(esp_ble_gatts_cb_param_t* param) {
    uint8_t len = param->add_attr_tab.svc_uuid.len;
    const uint8_t* u128 = param->add_attr_tab.svc_uuid.uuid.uuid128;
    if (len == ESP_UUID_LEN_16 && param->add_attr_tab.svc_uuid.uuid.uuid16 == SVC_BATTERY) {
        memcpy(battery_handles, param->add_attr_tab.handles, sizeof(battery_handles));
        esp_ble_gatts_start_service(battery_handles[IDX_BATTERY_SVC]);
        return true;
    }
    if (len == ESP_UUID_LEN_128 && memcmp(u128, UUID_LED_SVC, 16) == 0) {
        memcpy(led_handles, param->add_attr_tab.handles, sizeof(led_handles));
        esp_ble_gatts_start_service(led_handles[IDX_LED_BUTTON_SVC]);
        return true;
    }
    if (len == ESP_UUID_LEN_128 && memcmp(u128, UUID_CERT_SVC, 16) == 0) {
        memcpy(cert_handles, param->add_attr_tab.handles, sizeof(cert_handles));
        esp_ble_gatts_start_service(cert_handles[IDX_CERT_SVC]);
        ESP_LOGI(TAG_GOP, "Go Plus services started");
        return true;
    }
    return false;
}

static void send_sfida(const uint8_t notify_data[4]) {
    esp_ble_gatts_send_indicate(
        s.gatts_if, s.conn_id, cert_handles[IDX_CHAR_SFIDA_COMMANDS_VAL], 4, (uint8_t*)notify_data, false);
}

void gatt_goplus_send_button(const uint8_t pattern[2]) {
    if (!s.linked) {
        return;
    }
    esp_ble_gatts_send_indicate(
        s.gatts_if, s.conn_id, led_handles[IDX_CHAR_BUTTON_VAL], 2, (uint8_t*)pattern, false);
}

static uint16_t cert_read_slice(uint16_t offset, uint8_t* out, uint16_t out_cap) {
    if (offset >= s.cert_len) {
        return 0;
    }
    uint16_t mtu = s.mtu ? s.mtu : 23;  // ATT default until MTU negotiated
    uint16_t len = s.cert_len - offset;
    if (len > mtu - 1) {
        len = mtu - 1;
    }
    if (len > out_cap) {
        len = out_cap;
    }
    memcpy(out, s.cert_buffer + offset, len);
    return len;
}

// CCCD write on SFIDA_COMMANDS: the game subscribing kicks off the handshake.
static void handshake_first(const uint8_t* value, uint16_t len) {
    if (len < 2) {
        return;
    }
    uint16_t cccd = value[1] << 8 | value[0];
    if (cccd != 0x0001) {
        s.notify = false;
        return;
    }
    s.notify = true;
    uint8_t notify_data[4] = { 0 };

    if (s.has_reconnect_key) {
        notify_data[0] = 3;
        memset(s.cert_buffer, 0, 36);
        s.cert_buffer[0] = 3;
        memcpy(s.cert_buffer + 4, s.reconnect_challenge, 32);
        s.cert_len = 36;
        s.cert_state = PGP_CERT_RECON_CHALLENGE_SENT;
    } else {
        uint8_t device_key[KEY_DEVKEY_LEN];
        uint8_t mac[KEY_MAC_LEN];
        keystore_get_device_key(device_key);
        keystore_get_mac(mac);
        randomize_buffer(s.the_challenge, 16);
        randomize_buffer(s.main_nonce, 16);
        randomize_buffer(s.session_key, 16);
        randomize_buffer(s.outer_nonce, 16);
        generate_chal_0(mac, device_key, keystore_blob(), s.the_challenge, s.main_nonce, s.session_key, s.outer_nonce,
            (struct challenge_data*)s.cert_buffer);
        s.cert_len = 378;
        s.cert_state = PGP_CERT_FRESH;
    }
    send_sfida(notify_data);
}

// Writes on CENTRAL_TO_SFIDA drive the rest of the handshake.
static void handshake_second(const uint8_t* buf, int datalen) {
    int min_len = 0;
    switch (s.cert_state) {
    case PGP_CERT_FULL_CHALLENGE_SENT:
    case PGP_CERT_FULL_RESPONSE_PENDING:
        min_len = sizeof(struct next_challenge);
        break;
    case PGP_CERT_RECON_RESPONSE_PENDING:
        min_len = 4 + 32;
        break;
    default:
        break;
    }
    if (datalen < min_len) {
        ESP_LOGW(TAG_HS, "state %d write too short: %d", (int)s.cert_state, datalen);
        return;
    }

    switch (s.cert_state) {
    case PGP_CERT_FRESH:
        if (datalen == 20) {
            uint8_t notify_data[4] = { 0x01, 0, 0, 0 };
            randomize_buffer(s.state_0_nonce, 16);
            uint8_t temp[52];
            memset(temp, 0, sizeof(temp));
            generate_next_chal(0, s.session_key, s.state_0_nonce, (struct next_challenge*)temp);
            temp[0] = 0x01;
            memcpy(s.cert_buffer, temp, 52);
            s.cert_len = 52;
            send_sfida(notify_data);
            s.cert_state = PGP_CERT_FULL_CHALLENGE_SENT;
        }
        break;
    case PGP_CERT_FULL_CHALLENGE_SENT: {
        uint8_t temp[20];
        memset(temp, 0, sizeof(temp));
        decrypt_next(buf, s.session_key, temp + 4);
        temp[0] = 0x02;
        uint8_t notify_data[4] = { 0x02, 0, 0, 0 };
        memcpy(s.cert_buffer, temp, 20);
        s.cert_len = 20;
        send_sfida(notify_data);
        s.cert_state = PGP_CERT_FULL_RESPONSE_PENDING;
        break;
    }
    case PGP_CERT_FULL_RESPONSE_PENDING: {
        uint8_t temp[20];
        memset(temp, 0, sizeof(temp));
        decrypt_next(buf, s.session_key, temp + 4);
        s.has_reconnect_key = true;
        randomize_buffer(s.reconnect_challenge, 32);
        uint8_t notify_data[4] = { 0x04, 0x00, 0x23, 0x00 };
        send_sfida(notify_data);
        s.cert_state = PGP_CERT_DONE;
        s.linked = true;
        events_emit(EV_GAME_LINKED, false);
        ESP_LOGI(TAG_HS, "handshake complete — game linked");
        break;
    }
    case PGP_CERT_RECON_CHALLENGE_SENT:
        if (datalen == 20) {
            uint8_t notify_data[4] = { 0x04, 0x00, 0x01, 0x00 };
            send_sfida(notify_data);
            s.cert_state = PGP_CERT_RECON_RESPONSE_PENDING;
        }
        break;
    case PGP_CERT_RECON_RESPONSE_PENDING: {
        memset(s.cert_buffer, 0, 4);
        generate_reconnect_response(s.session_key, buf + 4, s.cert_buffer + 4);
        s.cert_buffer[0] = 5;
        uint8_t notify_data[4] = { 0x05, 0, 0, 0 };
        s.cert_len = 20;
        send_sfida(notify_data);
        s.cert_state = PGP_CERT_RECON_ESTABLISHED_PENDING;
        break;
    }
    case PGP_CERT_RECON_ESTABLISHED_PENDING:
        if (datalen == 5) {
            uint8_t notify_data[4] = { 0x04, 0x00, 0x02, 0x00 };
            send_sfida(notify_data);
            s.cert_state = PGP_CERT_DONE;
            s.linked = true;
            events_emit(EV_GAME_LINKED, false);
            ESP_LOGI(TAG_HS, "reconnect complete — game linked");
        }
        break;
    default:
        break;
    }
}

bool gatt_goplus_on_read(esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t* param) {
    if (param->read.handle != cert_handles[IDX_CHAR_SFIDA_TO_CENTRAL_VAL]) {
        return false;  // battery etc. are AUTO_RSP
    }
    esp_gatt_rsp_t rsp;
    memset(&rsp, 0, sizeof(rsp));
    rsp.attr_value.handle = param->read.handle;
    rsp.attr_value.offset = param->read.offset;
    rsp.attr_value.len = cert_read_slice(param->read.offset, rsp.attr_value.value, sizeof(rsp.attr_value.value));
    esp_ble_gatts_send_response(gatts_if, param->read.conn_id, param->read.trans_id, ESP_GATT_OK, &rsp);
    return true;
}

bool gatt_goplus_on_write(esp_ble_gatts_cb_param_t* param, bool* suppress_rsp) {
    *suppress_rsp = false;
    uint16_t h = param->write.handle;
    if (h == cert_handles[IDX_CHAR_SFIDA_COMMANDS_CFG]) {
        handshake_first(param->write.value, param->write.len);
        return true;
    }
    if (h == cert_handles[IDX_CHAR_CENTRAL_TO_SFIDA_VAL]) {
        handshake_second(param->write.value, param->write.len);
        return true;
    }
    if (h == led_handles[IDX_CHAR_LED_VAL]) {
        // LED pattern from the game — the catch engine classifies it and may press back. No response.
        *suppress_rsp = true;
        catch_engine_on_led(param->write.value, param->write.len);
        return true;
    }
    if (h == led_handles[IDX_CHAR_BUTTON_CFG]) {
        return true;  // game subscribing to button notifications
    }
    return false;
}

void gatt_goplus_on_connect(esp_gatt_if_t gatts_if, uint16_t conn_id) {
    s.gatts_if = gatts_if;
    s.conn_id = conn_id;
    s.mtu = 0;
    s.notify = false;
    s.linked = false;
    s.cert_state = PGP_CERT_FRESH;
    // Keep has_reconnect_key/reconnect_challenge/session_key across a same-boot reconnect.
}

void gatt_goplus_on_disconnect(void) {
    bool was_linked = s.linked;
    s.linked = false;
    s.cert_state = PGP_CERT_FRESH;
    catch_engine_on_unlink();
    if (was_linked) {
        events_emit(EV_GAME_UNLINKED, false);
    }
}

void gatt_goplus_set_mtu(uint16_t mtu) {
    s.mtu = mtu;
}
