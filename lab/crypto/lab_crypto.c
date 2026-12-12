/*
 * Adapted from kdmukAI-bot/seedsigner-p2mr-prototype,
 * native/shrincs_stateless.c Copyright (c) 2026 kdmukai. MIT. See NOTICE.txt
 * and PROVENANCE.md.
 */
#include "lab_crypto.h"
#include "../../main/utils/secure_mem.h"
#include "slh_dsa/sha2_api.h"
#include "slh_dsa/slh_dsa.h"
#include "slh_dsa/slh_param.h"

#include <string.h>

enum {
  N = 16,
  SK_PK_SEED = 32,
  SK_STRUCTURE = 64,
  SK_SF_ROOT = 66,
  SIG_LEN = 5777,
  STATELESS = 0xff,
  SF_WOTS_C_HASH = 16,
  SF_WOTS_C_PK = 17,
  SF_FXMSS_TREE = 18,
  SF_WOTS_C_PRF = 21,
#if defined(LAB_TEST_F6EC72B_U0) && !defined(ESP_PLATFORM)
  TREE_DEPTH = 0, // Host-only legacy regression. R1 disallows signing with U0.
#else
  TREE_DEPTH = 1,
#endif
};

static slh_param_t params(void) {
  slh_param_t p = slh_dsa_sha2_128s;
  p.alg_id = "SHRINCS-stateless";
  p.h = 45;
  p.d = 5;
  p.hp = 9;
  p.a = 13;
  p.k = 10;
  p.lg_w = 4;
  p.m = 24;
  return p;
}

// Fixed unbalanced FXMSS. At depth one only indices 0 and 1 are used.
// Depth belongs to the PRF address, never the chain or parent address.
static void tweak(const sha2_256_t *prefix, uint8_t height, uint8_t index,
                  uint8_t type, uint8_t chain, uint8_t step,
                  const uint8_t *data, size_t len, uint8_t out[N]) {
  uint8_t adrs[22] = {
      [0] = height, [8] = index, [9] = type, [17] = chain, [21] = step};
  if (type == SF_WOTS_C_PRF)
    adrs[11] = TREE_DEPTH;
  sha2_256_t sha;
  sha2_256_copy(&sha, prefix);
  sha2_256_update(&sha, adrs, sizeof(adrs));
  sha2_256_update(&sha, data, len);
  sha2_256_final_len(&sha, out, N);
  secure_memzero(&sha, sizeof(sha));
}

static void leaf(const sha2_256_t *prefix, const uint8_t seed[48],
                 uint8_t index, uint8_t out[N]) {
  const uint8_t height = 255 - TREE_DEPTH;
  uint8_t tips[32 * N];
  for (uint8_t i = 0; i < 32; ++i) {
    uint8_t *node = tips + i * N;
    tweak(prefix, height, index, SF_WOTS_C_PRF, i, 0, seed, N, node);
    for (uint8_t j = 0; j < 15; ++j)
      tweak(prefix, height, index, SF_WOTS_C_HASH, i, j, node, N, node);
  }
  tweak(prefix, height, index, SF_WOTS_C_PK, 0, 0, tips, sizeof(tips), out);
  secure_memzero(tips, sizeof(tips));
}

static void stateful_root(const uint8_t seed[48], uint8_t root[N]) {
  const uint8_t zeros[48] = {0};
  sha2_256_t prefix;
  sha2_256_init(&prefix);
  sha2_256_update(&prefix, seed + SK_PK_SEED, N);
  sha2_256_update(&prefix, zeros, sizeof(zeros));
  if (TREE_DEPTH == 0) {
    leaf(&prefix, seed, 0, root);
    return;
  }
  uint8_t children[2 * N];
  leaf(&prefix, seed, 0, children);
  leaf(&prefix, seed, 1, children + N);
  tweak(&prefix, 255, 0, SF_FXMSS_TREE, 0, 0, children, sizeof(children), root);
}

int lab_keygen(const uint8_t seed[48], uint8_t sk[82], uint8_t pk[48]) {
  const slh_param_t p = params();
  if (!seed || !sk || !pk ||
      slh_keygen_internal(sk, pk, seed, seed + N, seed + 2 * N, &p, NULL)) {
    secure_memzero(sk, 82);
    secure_memzero(pk, 48);
    return -1;
  }
  sk[SK_STRUCTURE] = 0;
  sk[SK_STRUCTURE + 1] = TREE_DEPTH;
  stateful_root(seed, sk + SK_SF_ROOT);
  memcpy(pk + 2 * N, sk + SK_SF_ROOT, N);
  return 0;
}

int lab_verify(const uint8_t pk[48], const uint8_t msg[32],
               const uint8_t sig[SIG_LEN]) {
  if (!pk || !msg || !sig || sig[0] != STATELESS)
    return -1;
  const slh_param_t p = params();
  uint8_t bound[N + 32];
  memcpy(bound, pk + 2 * N, N);
  memcpy(bound + N, msg, 32);
  return slh_verify(bound, sizeof(bound), sig + 1, SIG_LEN - 1,
                    (const uint8_t *)"", 0, pk, &p)
             ? 0
             : -1;
}

int lab_sign(const uint8_t sk[82], const uint8_t msg[32],
             const uint8_t randomness[N], uint8_t sig[SIG_LEN]) {
  const slh_param_t p = params();
  if (!sk || !msg || !randomness || !sig || sk[SK_STRUCTURE] ||
      sk[SK_STRUCTURE + 1] != TREE_DEPTH || slh_sig_sz(&p) != SIG_LEN - 1) {
    secure_memzero(sig, SIG_LEN);
    return -1;
  }
  // Verifying a stateless signature cannot detect a relabelled U0 key.
  // Independently reconstruct the public stateful root before using it.
  uint8_t expected[N];
  stateful_root(sk, expected);
  if (secure_memcmp(expected, sk + SK_SF_ROOT, N) != 0) {
    secure_memzero(sig, SIG_LEN);
    return -1;
  }
  uint8_t bound[N + 32], pk[48];
  memcpy(bound, sk + SK_SF_ROOT, N);
  memcpy(bound + N, msg, 32);
  memcpy(pk, sk + SK_PK_SEED, 2 * N);
  memcpy(pk + 2 * N, sk + SK_SF_ROOT, N);

  sig[0] = STATELESS;
  size_t len = slh_sign(sig + 1, bound, sizeof(bound), (const uint8_t *)"", 0,
                        sk, randomness, &p, NULL, NULL, NULL);
  if (len != SIG_LEN - 1 || lab_verify(pk, msg, sig)) {
    secure_memzero(sig, SIG_LEN);
    return -1;
  }
  return 0;
}
