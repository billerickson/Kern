// Deterministic PUBLIC test pattern only. No key argument or secret output.
#include "lab_crypto.h"
#include <stdio.h>
#include <string.h>

int main(void) {
  uint8_t seed[48], pk[48], sk[82], sig[5777];
  const uint8_t zeros[5777] = {0};
  for (size_t i = 0; i < sizeof(seed); ++i)
    seed[i] = (uint8_t)i;
  if (lab_keygen(seed, sk, pk) || lab_sign(sk, seed, seed, sig) ||
      lab_verify(pk, seed, sig) || sig[0] != 0xff)
    return 1;
  if (fwrite(pk, 1, sizeof(pk), stdout) != sizeof(pk) ||
      fwrite(sig, 1, sizeof(sig), stdout) != sizeof(sig))
    return 2;
#ifndef LAB_TEST_F6EC72B_U0
  // U1 signing must refuse an old key even if only its depth is relabelled.
  static const uint8_t legacy_root[16] = {
      0x5e, 0x9f, 0x32, 0x7b, 0x1a, 0x1f, 0x09, 0x11,
      0x74, 0x9b, 0xd7, 0x2e, 0x9c, 0x50, 0x46, 0x63};
  if (sk[64] || sk[65] != 1 || memcmp(sk, seed, 48) ||
      memcmp(sk + 48, pk + 16, 16) || memcmp(sk + 66, pk + 32, 16))
    return 3;
  memcpy(sk + 66, legacy_root, 16);
  memcpy(pk + 32, legacy_root, 16);
  if (!lab_verify(pk, seed, sig))
    return 4;
  for (uint8_t depth = 0; depth <= 1; ++depth) {
    sk[65] = depth;
    memset(sig, 0xa5, sizeof(sig));
    if (!lab_sign(sk, seed, seed, sig) || memcmp(sig, zeros, sizeof(sig)))
      return 5;
  }
#else
  (void)zeros;
#endif
  return 0;
}
