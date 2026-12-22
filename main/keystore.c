#include "keystore.h"

#include "esp_log.h"
#include "log_tags.h"
#include "nvs_store.h"

#include <string.h>

static const char KEY_MAC[] = "mac";
static const char KEY_DEVKEY[] = "dkey";
static const char KEY_BLOB[] = "blob";

static struct {
    bool provisioned;
    uint8_t mac[KEY_MAC_LEN];
    uint8_t device_key[KEY_DEVKEY_LEN];
    uint8_t blob[KEY_BLOB_LEN];
} g;

bool keystore_load(void) {
    g.provisioned = kv_get_blob(KEY_MAC, g.mac, sizeof(g.mac))
                    && kv_get_blob(KEY_DEVKEY, g.device_key, sizeof(g.device_key))
                    && kv_get_blob(KEY_BLOB, g.blob, sizeof(g.blob));
    ESP_LOGI(TAG_KEY, "keystore %s", g.provisioned ? "loaded" : "empty (needs provisioning)");
    return g.provisioned;
}

bool keystore_is_provisioned(void) {
    return g.provisioned;
}

void keystore_get_mac(uint8_t out[KEY_MAC_LEN]) {
    memcpy(out, g.mac, KEY_MAC_LEN);
}

void keystore_get_device_key(uint8_t out[KEY_DEVKEY_LEN]) {
    memcpy(out, g.device_key, KEY_DEVKEY_LEN);
}

const uint8_t* keystore_blob(void) {
    return g.blob;
}

key_prov_result_t keystore_provision(const uint8_t* payload, size_t len) {
    if (len != KEY_PROVISION_LEN) {
        ESP_LOGW(TAG_KEY, "provision: bad length %u (want %u)", (unsigned)len, (unsigned)KEY_PROVISION_LEN);
        return KEY_PROV_BAD_LEN;
    }
    if (payload[0] != KEY_PROVISION_FMT) {
        ESP_LOGW(TAG_KEY, "provision: bad format 0x%02x", payload[0]);
        return KEY_PROV_BAD_FMT;
    }
    const uint8_t* mac = payload + 1;
    const uint8_t* dkey = mac + KEY_MAC_LEN;
    const uint8_t* blob = dkey + KEY_DEVKEY_LEN;

    // Store the blob last: keystore_load() keys "provisioned" off all three, so a half-written
    // set never looks complete.
    if (!kv_set_blob(KEY_MAC, mac, KEY_MAC_LEN) || !kv_set_blob(KEY_DEVKEY, dkey, KEY_DEVKEY_LEN)
        || !kv_set_blob(KEY_BLOB, blob, KEY_BLOB_LEN)) {
        ESP_LOGE(TAG_KEY, "provision: NVS write failed");
        return KEY_PROV_STORE_FAILED;
    }
    ESP_LOGI(TAG_KEY, "provisioned: MAC %02x:%02x:%02x:%02x:%02x:%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return KEY_PROV_OK;
}

void keystore_clear(void) {
    kv_erase(KEY_MAC);
    kv_erase(KEY_DEVKEY);
    kv_erase(KEY_BLOB);
    g.provisioned = false;
    memset(g.mac, 0, sizeof(g.mac));
    memset(g.device_key, 0, sizeof(g.device_key));
    memset(g.blob, 0, sizeof(g.blob));
}
