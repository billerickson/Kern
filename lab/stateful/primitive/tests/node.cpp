// SPDX-License-Identifier: MIT
// Accept one public key, 32-byte message and raw U1 signature from the fixture.
#include <crypto/shrincs.h>

#include <cstdio>
#include <span>

int main() {
  unsigned char pk[48], msg[32], sig[548];
  if (std::fread(pk, 1, sizeof(pk), stdin) != sizeof(pk) ||
      std::fread(msg, 1, sizeof(msg), stdin) != sizeof(msg) ||
      std::fread(sig, 1, sizeof(sig), stdin) != sizeof(sig) ||
      std::fgetc(stdin) != EOF || std::ferror(stdin))
    return 1;
  if (shrincs::SignatureSize(sig[0]) != sizeof(sig) ||
      !shrincs::Verify(msg, sig, {}, pk))
    return 2;

  const unsigned char context[] = {0};
  if (shrincs::Verify(msg, sig, context, pk) ||
      shrincs::Verify(msg, std::span(sig).first(547), {}, pk))
    return 3;
  msg[0] ^= 1;
  if (shrincs::Verify(msg, sig, {}, pk))
    return 4;
  msg[0] ^= 1;
  for (unsigned offset : {0, 16, 32}) {
    pk[offset] ^= 1;
    if (shrincs::Verify(msg, sig, {}, pk))
      return 5;
    pk[offset] ^= 1;
  }
  // Height, R, index, grind bytes, chain endpoints and authentication path.
  for (unsigned offset : {0, 1, 17, 18, 19, 20, 531, 532, 547}) {
    sig[offset] ^= 1;
    if (shrincs::Verify(msg, sig, {}, pk))
      return 6;
    sig[offset] ^= 1;
  }
  if (!shrincs::Verify(msg, sig, {}, pk))
    return 7;
  std::puts("PASS node accepted original and restored signature, rejected 15 mutations");
  return 0;
}
