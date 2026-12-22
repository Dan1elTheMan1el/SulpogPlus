// Host test for the ported Go Plus handshake crypto (pgp_crypto.c on the PC target).
// Round-trips the challenge so a transcription error in the AES-CTR / AES-hash / encrypt_block
// chain is caught without hardware.
#include "../main/pgp_crypto.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static int nonzero(const uint8_t* p, int n) {
    for (int i = 0; i < n; i++) {
        if (p[i]) {
            return 1;
        }
    }
    return 0;
}

static void test_next_chal_roundtrip(void) {
    uint8_t key[16], nonce[16], data[16];
    for (int i = 0; i < 16; i++) {
        key[i] = i + 1;
        nonce[i] = 0x40 + i;
        data[i] = 0x90 + i;
    }
    struct next_challenge chal;
    memset(&chal, 0, sizeof(chal));
    generate_next_chal(data, key, nonce, &chal);

    // decrypt_next verifies the embedded hash and recovers the plaintext challenge.
    uint8_t out[16];
    int ok = decrypt_next((const uint8_t*)&chal, key, out);
    assert(ok == 1);
    assert(memcmp(out, data, 16) == 0);

    // A tampered ciphertext must fail the hash check.
    struct next_challenge bad = chal;
    bad.encrypted_challenge[0] ^= 0xff;
    assert(decrypt_next((const uint8_t*)&bad, key, out) == 0);
    printf("  next_chal round-trip + tamper: ok\n");
}

static void test_reconnect_response(void) {
    // output = AES(key, challenge[0:16]) XOR challenge[16:32]; deterministic and reversible check.
    uint8_t key[16], challenge[32];
    for (int i = 0; i < 16; i++) {
        key[i] = 0x10 + i;
    }
    for (int i = 0; i < 32; i++) {
        challenge[i] = i;
    }
    uint8_t out[16];
    generate_reconnect_response(key, challenge, out);

    // Recompute independently: AES-ECB(key, challenge[0:16]) then XOR the second half.
    struct AES_ctx ctx;
    uint8_t block[16];
    memcpy(block, challenge, 16);
    AES_init_ctx(&ctx, key);
    AES_ECB_encrypt(&ctx, block);
    for (int i = 0; i < 16; i++) {
        block[i] ^= challenge[16 + i];
    }
    assert(memcmp(out, block, 16) == 0);
    printf("  reconnect response: ok\n");
}

static void test_chal_0_fields(void) {
    uint8_t mac[6] = { 0x98, 0xB6, 0xE9, 0x11, 0x22, 0x33 };
    uint8_t device_key[16], main_key[16], the_challenge[16], main_nonce[16], outer_nonce[16];
    uint8_t blob[256];
    for (int i = 0; i < 16; i++) {
        device_key[i] = 0x20 + i;
        main_key[i] = 0x50 + i;
        the_challenge[i] = 0x41;
        main_nonce[i] = 0x42;
        outer_nonce[i] = 0x44;
    }
    for (int i = 0; i < 256; i++) {
        blob[i] = i & 0xff;
    }
    struct challenge_data out;
    memset(&out, 0, sizeof(out));
    generate_chal_0(mac, device_key, blob, the_challenge, main_nonce, main_key, outer_nonce, &out);

    // The outer nonce and blob are carried through verbatim; bt_addr is the MAC reversed.
    assert(memcmp(out.nonce, outer_nonce, 16) == 0);
    assert(memcmp(out.blob, blob, 256) == 0);
    for (int i = 0; i < 6; i++) {
        assert(out.bt_addr[i] == mac[5 - i]);
    }
    // The encrypted sections must actually be filled in.
    assert(nonzero(out.encrypted_main_challenge, 80));
    assert(nonzero(out.encrypted_hash, 16));
    assert(sizeof(struct challenge_data) == 378);
    printf("  chal_0 structure (378 bytes): ok\n");
}

int main(void) {
    printf("test_crypto:\n");
    test_next_chal_roundtrip();
    test_reconnect_response();
    test_chal_0_fields();
    printf("test_crypto: all passed\n");
    return 0;
}
