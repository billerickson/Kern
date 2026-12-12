// Host-only harness. Keep the production API restricted to the fixed policy.
#include "../lab_tx.c"
#include <openssl/sha.h>
#include <stdlib.h>

void lab_sha256(const uint8_t *data, size_t len, uint8_t out[32]) {
  if (!SHA256(data, len, out))
    abort();
}

// Block 1100 used a different sibling. Replay it through the internal codec
// without letting a request override the firmware's OP_RETURN policy.
int replay(const uint8_t pk[48], const uint8_t sibling[32],
           const lab_request *req, const uint8_t sig[5777], uint8_t digest[32],
           uint8_t raw[6000]) {
  lab_tree tree;
  build_tree(pk, sibling, &tree);
  if (!valid_request(req) || memcmp(tree.root, req->destination, 32))
    return -1;
  spend_digest(&tree, req, digest);
  return serialize_spend(&tree, req, sig, raw);
}
