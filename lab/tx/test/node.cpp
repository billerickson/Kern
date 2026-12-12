// Optional cross-check against SHRINCSnet's unmodified C++ primitive.
#include <crypto/shrincs.h>
#include <cstdio>

int main() {
  unsigned char pk[48], digest[32], sig[5777], wrong_policy[32];
  if (std::fread(pk, 1, sizeof(pk), stdin) != sizeof(pk) ||
      std::fread(digest, 1, sizeof(digest), stdin) != sizeof(digest) ||
      std::fread(sig, 1, sizeof(sig), stdin) != sizeof(sig) ||
      std::fread(wrong_policy, 1, sizeof(wrong_policy), stdin) !=
          sizeof(wrong_policy) ||
      std::fgetc(stdin) != EOF)
    return 1;

  if (!shrincs::Verify(digest, sig, {}, pk))
    return 2;
  if (shrincs::Verify(wrong_policy, sig, {}, pk))
    return 3;
  const unsigned char wrong_context[] = {0};
  if (shrincs::Verify(digest, sig, wrong_context, pk))
    return 4;
  sig[42] ^= 1;
  if (shrincs::Verify(digest, sig, {}, pk))
    return 5;

  std::puts("Node verifier accepted block 1100 and rejected changed policy, "
            "context and signature.");
  return 0;
}
