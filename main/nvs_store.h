#ifndef NVS_STORE_H
#define NVS_STORE_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

// Thin key-value wrappers over NVS, all under one namespace ("sulpog").
// Prefixed kv_ so they never clash with the IDF nvs_* API. Return true on success.
void kv_init(void);

bool kv_get_blob(const char* key, void* out, size_t expected_len);
bool kv_set_blob(const char* key, const void* in, size_t len);
bool kv_get_u8(const char* key, uint8_t* out, uint8_t fallback);
bool kv_set_u8(const char* key, uint8_t value);
bool kv_get_u32(const char* key, uint32_t* out, uint32_t fallback);
bool kv_set_u32(const char* key, uint32_t value);
bool kv_erase(const char* key);

#endif /* NVS_STORE_H */
