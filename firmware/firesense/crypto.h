// AES-128-CCM encryption and authentication for the 12-byte messages.
#pragma once
#include <mbedtls/ccm.h>
#include <string.h>
#include "protocol.h"

namespace fs {

class Crypto {
 public:
  bool begin(const uint8_t key[16]) {
    mbedtls_ccm_init(&ctx);
    return mbedtls_ccm_setkey(&ctx, MBEDTLS_CIPHER_ID_AES, key, 128) == 0;
  }
  bool seal(uint8_t src, uint8_t dst, uint32_t counter, const uint8_t plain[PAYLOAD_LEN], uint8_t f[FRAME_LEN]) {
    f[0] = (uint8_t)(src << 4 | (dst & 0x0F));
    f[1] = counter >> 8;
    f[2] = counter;
    uint8_t n[13];
    nonce(src, counter, n);
    return mbedtls_ccm_encrypt_and_tag(&ctx, PAYLOAD_LEN, n, 13, f, HEADER_LEN, plain, f + HEADER_LEN, f + HEADER_LEN + PAYLOAD_LEN, TAG_LEN) == 0;
  }
  bool open(const uint8_t f[FRAME_LEN], uint32_t counter, uint8_t plain[PAYLOAD_LEN]) {
    uint8_t n[13];
    nonce(f[0] >> 4, counter, n);
    return mbedtls_ccm_auth_decrypt(&ctx, PAYLOAD_LEN, n, 13, f, HEADER_LEN, f + HEADER_LEN, plain, f + HEADER_LEN + PAYLOAD_LEN, TAG_LEN) == 0;
  }
  // Compares against a message made by a different library (see tests/test_tools.py).
  static bool selfTest() {
    const uint8_t expect[FRAME_LEN] = {0x10, 0x00, 0x02, 0x0a, 0x93, 0xb5, 0x5d, 0x21, 0xe6, 0xe5, 0x51, 0x5f};
    const uint8_t plain[PAYLOAD_LEN] = {0x21, 0x40, 0x80, 0x32, 0x97};
    uint8_t key[16], f[FRAME_LEN], back[PAYLOAD_LEN];
    for (int i = 0; i < 16; i++) key[i] = i;
    Crypto c;
    bool ok = c.begin(key) && c.seal(1, 0, 0x00010002, plain, f) && !memcmp(f, expect, FRAME_LEN) &&
              c.open(f, 0x00010002, back) && !memcmp(back, plain, PAYLOAD_LEN) && !c.open(f, 0x00020002, back);
    mbedtls_ccm_free(&c.ctx);
    return ok;
  }

 private:
  static void nonce(uint8_t src, uint32_t c, uint8_t n[13]) {
    memset(n, 0, 13);
    n[0] = 'F'; n[1] = 'S'; n[2] = 1; n[3] = src;
    n[4] = c >> 24; n[5] = c >> 16; n[6] = c >> 8; n[7] = c;
  }
  mbedtls_ccm_context ctx;
};

}  // namespace fs
