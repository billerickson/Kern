// Host-only harness. Keep the production API restricted to the fixed policy.
#include "../lab_tx.c"
#include <openssl/sha.h>
#include <stdlib.h>

void lab_sha256(const uint8_t *data, size_t len, uint8_t out[32]) {
  if (!SHA256(data, len, out))
    abort();
}
