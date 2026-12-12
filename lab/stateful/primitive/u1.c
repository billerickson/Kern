// SPDX-License-Identifier: MIT
// Public test fixture for R1 unbalanced depth one. No production key handling.
#include "u1.h"
#include "../../../main/utils/secure_mem.h"
#include "../../crypto/lab_crypto.h"
#include "../../crypto/slh_dsa/sha2_api.h"

#include <string.h>

enum {
  N = 16,
  HEIGHT = 254,
  SK_PRF = 16,
  PK_SEED = 32,
  SL_ROOT = 48,
  SF_ROOT = 66,
  WOTS_HASH = 16,
  WOTS_PK = 17,
  WOTS_PRF = 21,
  WOTS_GRIND = 22,
  SIG_BYTES = 548,
};

// SK.seed and PK.seed identify the WOTS keys. Do not let a change of PRF
// move the fixed fixture into the dynamic integration namespace.
static int accepts_fixture(const uint8_t *sk, const uint8_t *msg,
                           unsigned counter) {
  int fixed = 1, dynamic = 1;
  for (unsigned i = 0; i < N; ++i) {
    fixed &= sk[i] == 0xa0 + i && sk[PK_SEED + i] == 0xc0 + i;
    dynamic &= sk[SK_PRF + i] == 0xd0 + i;
  }
  if (!fixed)
    return dynamic;
  for (unsigned i = 0; i < N; ++i)
    if (sk[SK_PRF + i] != 0xb0 + i)
      return 0;
  for (unsigned i = 0; i < 32; ++i)
    if (msg[i] != 32 * counter + i)
      return 0;
  return 1;
}

// R1 PRF_msg_sf uses a full 64-byte HMAC key, padded with ff after SK.prf.
static void randomizer(const uint8_t *sk, const uint8_t leaf[9],
                       const uint8_t bound[50], uint8_t r[N]) {
  uint8_t pad[64], inner[32];
  memcpy(pad, sk + SK_PRF, N);
  memset(pad + N, 0xff, sizeof(pad) - N);
  for (size_t i = 0; i < sizeof(pad); ++i)
    pad[i] ^= 0x36;
  sha2_256_t h;
  sha2_256_init(&h);
  sha2_256_update(&h, pad, sizeof(pad));
  sha2_256_update(&h, sk + PK_SEED, N);
  sha2_256_update(&h, leaf, 9);
  sha2_256_update(&h, bound, 50);
  sha2_256_final(&h, inner);
  for (size_t i = 0; i < sizeof(pad); ++i)
    pad[i] ^= 0x36 ^ 0x5c;
  sha2_256_init(&h);
  sha2_256_update(&h, pad, sizeof(pad));
  sha2_256_update(&h, inner, sizeof(inner));
  sha2_256_final_len(&h, r, N);
  secure_memzero(&h, sizeof(h));
  secure_memzero(pad, sizeof(pad));
  secure_memzero(inner, sizeof(inner));
}

// Empty-context domain bytes precede the stateless root and message. Both
// hashes include the nine-byte leaf position, even though the wire index is 1 B.
static void message_hash(const uint8_t *sk, const uint8_t *msg, uint8_t index,
                         uint8_t r[N], uint8_t out[32]) {
  const uint8_t leaf[9] = {[0] = HEIGHT, [8] = index};
  uint8_t bound[50] = {0}, inner[32];
  memcpy(bound + 2, sk + SL_ROOT, N);
  memcpy(bound + 2 + N, msg, 32);
  randomizer(sk, leaf, bound, r);
  sha2_256_t h;
  sha2_256_init(&h);
  sha2_256_update(&h, r, N);
  sha2_256_update(&h, sk + PK_SEED, N);
  sha2_256_update(&h, sk + SF_ROOT, N);
  sha2_256_update(&h, leaf, sizeof(leaf));
  sha2_256_update(&h, bound, sizeof(bound));
  sha2_256_final(&h, inner);
  sha2_256_init(&h);
  sha2_256_update(&h, r, N);
  sha2_256_update(&h, sk + PK_SEED, N);
  sha2_256_update(&h, inner, sizeof(inner));
  sha2_256_update(&h, leaf, sizeof(leaf));
  sha2_256_final(&h, out);
}

// H_grind uses only the first 10 address bytes, then the message hash,
// eight zero bytes and the big-endian grinding counter.
static int grind(const sha2_256_t *prefix, uint8_t index, const uint8_t hash[32],
                 uint8_t encoded[2], uint8_t digits[32]) {
  uint8_t data[52] = {[0] = HEIGHT, [8] = index, [9] = WOTS_GRIND};
  memcpy(data + 10, hash, 32);
  for (uint32_t attempt = 0; attempt <= UINT16_MAX; ++attempt) {
    data[50] = (uint8_t)(attempt >> 8);
    data[51] = (uint8_t)attempt;
    sha2_256_t h;
    uint8_t value[N];
    sha2_256_copy(&h, prefix);
    sha2_256_update(&h, data, sizeof(data));
    sha2_256_final_len(&h, value, N);
    unsigned sum = 0;
    for (unsigned i = 0; i < N; ++i) {
      digits[2 * i] = value[i] >> 4;
      digits[2 * i + 1] = value[i] & 15;
      sum += digits[2 * i] + digits[2 * i + 1];
    }
    if (sum == 240) {
      memcpy(encoded, data + 50, 2);
      return 0;
    }
  }
  return -1;
}

static void tweak(const sha2_256_t *prefix, uint8_t index, uint8_t type,
                  uint8_t chain, uint8_t step, const uint8_t *input,
                  size_t len, uint8_t out[N]) {
  uint8_t address[22] = {[0] = HEIGHT, [8] = index, [9] = type,
                         [11] = type == WOTS_PRF, [17] = chain, [21] = step};
  sha2_256_t h;
  sha2_256_copy(&h, prefix);
  sha2_256_update(&h, address, sizeof(address));
  sha2_256_update(&h, input, len);
  sha2_256_final_len(&h, out, N);
  secure_memzero(&h, sizeof(h));
}

// A signature reveals one intermediate value of each chain. The sibling instead needs
// every chain tip, compressed together under the sibling's WOTS_PK address.
static void chains(const sha2_256_t *prefix, const uint8_t *sk, uint8_t index,
                   const uint8_t *digits, uint8_t out[512]) {
  for (uint8_t i = 0; i < 32; ++i) {
    uint8_t *node = out + i * N;
    tweak(prefix, index, WOTS_PRF, i, 0, sk, N, node);
    const uint8_t steps = digits ? digits[i] : 15;
    for (uint8_t j = 0; j < steps; ++j)
      tweak(prefix, index, WOTS_HASH, i, j, node, N, node);
  }
}

int u1_sign_fixture(const uint8_t sk[82], const uint8_t digest[32],
                    unsigned counter, uint8_t sig[SIG_BYTES]) {
  secure_memzero(sig, SIG_BYTES);
  if (!sk || !digest || !sig || counter > 1 || sk[64] || sk[65] != 1 ||
      !accepts_fixture(sk, digest, counter))
    return -1;

  // Regenerate both roots before exposing any part of this one-time key.
  uint8_t expected[82], pk[48];
  int bad = lab_keygen(sk, expected, pk) || secure_memcmp(expected, sk, 82);
  secure_memzero(expected, sizeof(expected));
  if (bad)
    return -1;

  const uint8_t index = (uint8_t)(1 - counter);
  const uint8_t sibling = index ^ 1;
  uint8_t hash[32], digits[32], r[N], encoded[2];
  message_hash(sk, digest, index, r, hash);
  sha2_256_t prefix;
  const uint8_t zeros[48] = {0};
  sha2_256_init(&prefix);
  sha2_256_update(&prefix, sk + PK_SEED, N);
  sha2_256_update(&prefix, zeros, sizeof(zeros));
  if (grind(&prefix, index, hash, encoded, digits))
    return -1;

  sig[0] = HEIGHT;
  memcpy(sig + 1, r, N);
  sig[17] = index;
  memcpy(sig + 18, encoded, 2);
  chains(&prefix, sk, index, digits, sig + 20);
  uint8_t tips[512];
  chains(&prefix, sk, sibling, NULL, tips);
  tweak(&prefix, sibling, WOTS_PK, 0, 0, tips, sizeof(tips), sig + 532);
  secure_memzero(tips, sizeof(tips));
  return 0;
}
