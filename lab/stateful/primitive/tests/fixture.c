// SPDX-License-Identifier: MIT
// No arbitrary input. Writes the fixed public key and two signatures to stdout.
#include "../u1.h"
#include "lab_crypto.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr)                                                            \
  do {                                                                         \
    if (!(expr)) {                                                             \
      fprintf(stderr, "line %d failed: %s\n", __LINE__, #expr);                \
      return EXIT_FAILURE;                                                     \
    }                                                                          \
  } while (0)

static int rejects(const uint8_t *sk, const uint8_t *msg, unsigned counter) {
  uint8_t sig[548];
  static const uint8_t zeros[548] = {0};
  memset(sig, 0x5a, sizeof(sig));
  return u1_sign_fixture(sk, msg, counter, sig) != 0 &&
         memcmp(sig, zeros, sizeof(sig)) == 0;
}

int main(void) {
  uint8_t seed[48], sk[82], pk[48], msg[32], sig[548];
  for (unsigned i = 0; i < 48; ++i)
    seed[i] = (uint8_t)(0xa0 + i);
  CHECK(!lab_keygen(seed, sk, pk));
  CHECK(fwrite(pk, 1, sizeof(pk), stdout) == sizeof(pk));

  for (unsigned counter = 0; counter < 2; ++counter) {
    for (unsigned i = 0; i < 32; ++i)
      msg[i] = (uint8_t)(32 * counter + i);
    CHECK(!u1_sign_fixture(sk, msg, counter, sig));
    CHECK(sig[0] == 254 && sig[17] == 1 - counter);
    CHECK(fwrite(sig, 1, sizeof(sig), stdout) == sizeof(sig));
    CHECK(rejects(sk, msg, 1 - counter));
  }

  CHECK(rejects(NULL, msg, 1));
  CHECK(rejects(sk, NULL, 1));
  CHECK(u1_sign_fixture(sk, msg, 1, NULL) != 0);
  CHECK(rejects(sk, msg, 2));
  CHECK(rejects(sk, msg, UINT_MAX));
  // SK.prf, stateless root, shape, depth, stateful root.
  const unsigned offsets[] = {16, 48, 64, 65, 66};
  for (size_t i = 0; i < sizeof(offsets) / sizeof(*offsets); ++i) {
    sk[offsets[i]] ^= 1;
    CHECK(rejects(sk, msg, 1));
    sk[offsets[i]] ^= 1;
  }

  // A changed PRF leaves the WOTS keys unchanged. Even a dynamic marker
  // must not authorize the fixed vector's leaf keys under another message.
  for (unsigned i = 0; i < 16; ++i)
    sk[16 + i] = (uint8_t)(0xd0 + i);
  CHECK(rejects(sk, msg, 0));

  // Valid U1 key, outside both fixture patterns.
  seed[0] ^= 1;
  CHECK(!lab_keygen(seed, sk, pk));
  CHECK(rejects(sk, msg, 1));
  return fflush(stdout) ? EXIT_FAILURE : EXIT_SUCCESS;
}
