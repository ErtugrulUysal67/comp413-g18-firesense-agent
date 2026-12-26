// NOT real encryption: a stand-in with the same interface for the PC simulation.
// The real one is checked by the self-test on the ESP32 and by test_tools.py.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#define MBEDTLS_CIPHER_ID_AES 2
struct mbedtls_ccm_context { uint8_t k[16]; };
inline void mbedtls_ccm_init(mbedtls_ccm_context*) {}
inline void mbedtls_ccm_free(mbedtls_ccm_context*) {}
inline int mbedtls_ccm_setkey(mbedtls_ccm_context* c, int, const uint8_t* k, unsigned) { memcpy(c->k, k, 16); return 0; }
inline uint32_t mix(uint32_t h, const uint8_t* p, size_t n) { while (n--) h = (h ^ *p++) * 16777619u; return h; }
inline int mbedtls_ccm_encrypt_and_tag(mbedtls_ccm_context* c, size_t n, const uint8_t* iv, size_t il, const uint8_t* ad, size_t al, const uint8_t* in, uint8_t* out, uint8_t* tag, size_t tl) {
  uint32_t h = mix(mix(mix(mix(2166136261u, c->k, 16), iv, il), ad, al), in, n), s = mix(mix(7, c->k, 16), iv, il);
  for (size_t i = 0; i < n; i++) out[i] = in[i] ^ (uint8_t)(s >> (i % 4 * 8));
  memcpy(tag, &h, tl); return 0;
}
inline int mbedtls_ccm_auth_decrypt(mbedtls_ccm_context* c, size_t n, const uint8_t* iv, size_t il, const uint8_t* ad, size_t al, const uint8_t* in, uint8_t* out, const uint8_t* tag, size_t tl) {
  uint32_t s = mix(mix(7, c->k, 16), iv, il);
  for (size_t i = 0; i < n; i++) out[i] = in[i] ^ (uint8_t)(s >> (i % 4 * 8));
  uint32_t h = mix(mix(mix(mix(2166136261u, c->k, 16), iv, il), ad, al), out, n);
  return memcmp(tag, &h, tl) ? -15 : 0;
}
