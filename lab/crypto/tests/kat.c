// Public inputs only. Expected outputs generated with the SHRINCS Python
// specification, independent of the C signer. See ../README.md.
#include "lab_crypto.h"
#include "slh_dsa/sha2_api.h"

#include <stdio.h>
#include <string.h>

#define CHECK(expr)                                                            \
  do {                                                                         \
    if (!(expr)) {                                                             \
      fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr);                 \
      return 1;                                                                \
    }                                                                          \
  } while (0)

static int matches_hex(const uint8_t *data, size_t len, const char *expected) {
  static const char digits[] = "0123456789abcdef";
  if (strlen(expected) != len * 2)
    return 0;
  for (size_t i = 0; i < len; i++)
    if (digits[data[i] >> 4] != expected[2 * i] ||
        digits[data[i] & 15] != expected[2 * i + 1])
      return 0;
  return 1;
}

int main(void) {
  uint8_t seed[48], pk[48], sk[82], digest[32], sig[5777], hash[32];
  static const uint8_t zeros[5777] = {0};
  for (size_t i = 0; i < sizeof(seed); i++)
    seed[i] = (uint8_t)i;
  memcpy(digest, seed, sizeof(digest));
  uint8_t rand16[16];
  memcpy(rand16, seed, sizeof(rand16));

  CHECK(lab_keygen(seed, sk, pk) == 0);
  CHECK(matches_hex(pk, sizeof(pk),
                    "202122232425262728292a2b2c2d2e2f"
                    "017bd5a63a0ec4689a6e7ab02a58182b"
                    "5e9f327b1a1f0911749bd72e9c504663"));
  CHECK(memcmp(sk, seed, sizeof(seed)) == 0);
  CHECK(memcmp(sk + 48, pk + 16, 16) == 0);
  CHECK(sk[64] == 0 && sk[65] == 0);
  CHECK(memcmp(sk + 66, pk + 32, 16) == 0);
  CHECK(lab_sign(sk, digest, rand16, sig) == 0);
  CHECK(sig[0] == 0xff);
  sha2_256(hash, sig, sizeof(sig));
  CHECK(matches_hex(hash, sizeof(hash),
                    "1cab8bfc6b0448d0822b36029dec8c59"
                    "5e5d2034fb43cd79b28164520ee4df68"));
  CHECK(lab_verify(pk, digest, sig) == 0);
  puts("PASS 82-byte secret key, 48-byte public key, 5777-byte signature and verification");

  digest[0] ^= 1;
  CHECK(lab_verify(pk, digest, sig) != 0);
  digest[0] ^= 1;
  pk[47] ^= 1;
  CHECK(lab_verify(pk, digest, sig) != 0);
  pk[47] ^= 1;
  const size_t positions[] = {0, 1, 17, 2257, 5776};
  for (size_t i = 0; i < sizeof(positions) / sizeof(*positions); ++i) {
    sig[positions[i]] ^= 1;
    CHECK(lab_verify(pk, digest, sig) != 0);
    sig[positions[i]] ^= 1;
  }
  CHECK(lab_verify(pk, digest, sig) == 0);
  puts("PASS changed digest, stateful root, tag, randomizer, FORS and hypertree rejected");

  CHECK(lab_sign(sk, digest, NULL, sig) != 0);
  CHECK(memcmp(sig, zeros, sizeof(sig)) == 0);
  memset(sig, 0xa5, sizeof(sig));
  sk[65] = 1;
  CHECK(lab_sign(sk, digest, rand16, sig) != 0);
  CHECK(memcmp(sig, zeros, sizeof(sig)) == 0);
  sk[65] = 0;
  // Corrupt the cached stateless root. Signing must fail its self-check.
  sk[48] ^= 1;
  CHECK(lab_sign(sk, digest, rand16, sig) != 0);
  CHECK(memcmp(sig, zeros, sizeof(sig)) == 0);
  puts("PASS missing randomness, wrong depth and inconsistent secret key fail with zero output");
  return 0;
}
