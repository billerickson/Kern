#include "lab_io.h"
#include "core/crypto_utils.h"
#include <stdlib.h>
#include <string.h>
#include <wally_address.h>

void lab_sha256(const uint8_t *data, size_t len, uint8_t out[32]) {
  // A failed platform hash must never contribute to a displayed address
  // or signature. This terminates the disposable session on hardware fault.
  if (crypto_sha256(data, len, out) != CRYPTO_OK)
    abort();
}

void lab_address(const uint8_t root[32], char address[64]) {
  uint8_t script[34] = {0x52, 32};
  memcpy(script + 2, root, 32);
  char *text = NULL;
  address[0] = 0;
  if (wally_addr_segwit_from_bytes(script, sizeof(script), "tb", 0, &text) ==
      WALLY_OK) {
    if (strlen(text) == 62 && !strncmp(text, "tb1z", 4))
      memcpy(address, text, 63);
    wally_free_string(text);
  }
}

static uint64_t little_endian(const uint8_t *p, size_t size) {
  uint64_t n = 0;
  while (size)
    n = (n << 8) | p[--size];
  return n;
}

int lab_parse(const uint8_t *data, size_t len, const uint8_t pk[48],
              lab_request *req) {
  if (!req)
    return -1;
  memset(req, 0, sizeof(*req));
  if (!pk || !data || len != 120 || memcmp(data, "KSN1", 4))
    return -1;
  uint8_t root[32];
  lab_root(pk, root);
  if (memcmp(root, data + 56, 32))
    return -1;

  lab_request candidate = {.vout = (uint32_t)little_endian(data + 36, 4),
                           .amount = little_endian(data + 40, 8),
                           .fee = little_endian(data + 48, 8)};
  memcpy(candidate.txid, data + 4, 32);
  memcpy(candidate.destination, data + 88, 32);
  // Apply the same value and policy checks before review and before signing.
  uint8_t digest[32];
  if (lab_digest(pk, &candidate, digest) != 0)
    return -1;
  *req = candidate;
  return 0;
}
