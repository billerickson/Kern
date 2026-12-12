#include "lab_tx.h"
#include <string.h>

typedef struct {
  uint8_t script[51]; // <typed SHRINCS key> OP_CHECKSIG
  uint8_t leaf[32];
  uint8_t sibling[32];
  uint8_t root[32];
} lab_tree;

static void tag_prefix(const char *tag, uint8_t prefix[64]) {
  lab_sha256((const uint8_t *)tag, strlen(tag), prefix);
  memcpy(prefix + 32, prefix, 32);
}

// A depth-zero 0xc2 spend skips script execution on this signet. Commit
// to a second, always-failing leaf so the only usable path needs our key.
static void policy_sibling(uint8_t sibling[32]) {
  uint8_t msg[64 + 3] = {[64] = 0xc2, 1, 0x6a}; // TapLeaf(c2, OP_RETURN)
  tag_prefix("TapLeaf", msg);
  lab_sha256(msg, sizeof(msg), sibling);
}

static void build_tree(const uint8_t pk[48], const uint8_t sibling[32],
                       lab_tree *tree) {
  tree->script[0] = 49;
  tree->script[1] = 0x01;
  memcpy(tree->script + 2, pk, 48);
  tree->script[50] = 0xac;
  memcpy(tree->sibling, sibling, 32);

  uint8_t leaf[64 + 2 + sizeof(tree->script)];
  tag_prefix("TapLeaf", leaf);
  leaf[64] = 0xc2;
  leaf[65] = sizeof(tree->script);
  memcpy(leaf + 66, tree->script, sizeof(tree->script));
  lab_sha256(leaf, sizeof(leaf), tree->leaf);

  uint8_t branch[64 + 32 + 32];
  tag_prefix("TapBranch", branch);
  int leaf_first = memcmp(tree->leaf, sibling, 32) < 0;
  memcpy(branch + 64, leaf_first ? tree->leaf : sibling, 32);
  memcpy(branch + 96, leaf_first ? sibling : tree->leaf, 32);
  lab_sha256(branch, sizeof(branch), tree->root);
}

static void policy_tree(const uint8_t pk[48], lab_tree *tree) {
  uint8_t sibling[32];
  policy_sibling(sibling);
  build_tree(pk, sibling, tree);
}

void lab_root(const uint8_t pk[48], uint8_t root[32]) {
  lab_tree tree;
  policy_tree(pk, &tree);
  memcpy(root, tree.root, 32);
}

// Local guard rails for a single P2MR output. The coordinator must check the
// actual UTXO and current relay policy independently.
static int valid_request(const lab_request *req) {
  static const uint8_t zero[32];
  return req && req->vout != UINT32_MAX && memcmp(req->txid, zero, 32) &&
         memcmp(req->destination, zero, 32) &&
         req->amount <= UINT64_C(2100000000000000) && req->fee > 0 &&
         req->fee <= 100000 && req->amount >= req->fee + 330;
}

static void put_le32(uint8_t out[4], uint32_t value) {
  for (size_t i = 0; i < 4; ++i)
    out[i] = (uint8_t)(value >> (8 * i));
}

static void put_le64(uint8_t out[8], uint64_t value) {
  put_le32(out, (uint32_t)value);
  put_le32(out + 4, (uint32_t)(value >> 32));
}

static const uint8_t version[4] = {2};
static const uint8_t sequence[4] = {0xfd, 0xff, 0xff, 0xff};
static const uint8_t locktime[4] = {0};

static void outpoint(const lab_request *req, uint8_t out[36]) {
  for (size_t i = 0; i < 32; ++i)
    out[i] = req->txid[31 - i];
  put_le32(out + 32, req->vout);
}

// CompactSize-prefixed scriptPubKey for witness version 2.
static void program(const uint8_t root[32], uint8_t out[35]) {
  out[0] = 34;
  out[1] = 0x52;
  out[2] = 32;
  memcpy(out + 3, root, 32);
}

static void output(const lab_request *req, uint8_t out[43]) {
  put_le64(out, req->amount - req->fee);
  program(req->destination, out + 8);
}

// BIP 341/342 script path, SIGHASH_ALL, one input with no annex. SHRINCSnet
// binds the typed key by setting the extension's key_version to 0x01.
static void spend_digest(const lab_tree *tree, const lab_request *req,
                         uint8_t digest[32]) {
  struct {
    uint8_t tag[64], epoch, hash_type, tx_version[4], lock[4];
    uint8_t prevouts[32], amounts[32], scripts[32], sequences[32], outputs[32];
    uint8_t spend_type, index[4], leaf[32], key_version, codesep[4];
  } msg = {.hash_type = 1, .spend_type = 2, .key_version = 1};
  _Static_assert(sizeof(msg) == 64 + 212, "unexpected TapSighash padding");
  tag_prefix("TapSighash", msg.tag);
  memcpy(msg.tx_version, version, 4);
  memcpy(msg.lock, locktime, 4);

  uint8_t prev[36], amount[8], script[35], dest[43];
  outpoint(req, prev);
  put_le64(amount, req->amount);
  program(tree->root, script);
  output(req, dest);
  lab_sha256(prev, sizeof(prev), msg.prevouts);
  lab_sha256(amount, sizeof(amount), msg.amounts);
  lab_sha256(script, sizeof(script), msg.scripts);
  lab_sha256(sequence, sizeof(sequence), msg.sequences);
  lab_sha256(dest, sizeof(dest), msg.outputs);
  memcpy(msg.leaf, tree->leaf, 32);
  memset(msg.codesep, 0xff, 4);
  lab_sha256((const uint8_t *)&msg, sizeof(msg), digest);
}

int lab_digest(const uint8_t pk[48], const lab_request *req,
               uint8_t digest[32]) {
  if (!pk || !digest || !valid_request(req))
    return -1;
  lab_tree tree;
  policy_tree(pk, &tree);
  spend_digest(&tree, req, digest);
  return 0;
}

// Emit directly into the caller's buffer to avoid a second signature-sized
// stack allocation. All counts and lengths are fixed by the lab policy.
static int serialize_spend(const lab_tree *tree, const lab_request *req,
                           const uint8_t sig[5777], uint8_t raw[6000]) {
  uint8_t *p = raw;
  memcpy(p, version, 4);
  p += 4;
  *p++ = 0; // Witness marker
  *p++ = 1; // Witness flag
  *p++ = 1; // Input count
  outpoint(req, p);
  p += 36;
  *p++ = 0; // Empty scriptSig
  memcpy(p, sequence, 4);
  p += 4;
  *p++ = 1; // Output count
  output(req, p);
  p += 43;

  *p++ = 3;    // Witness item count
  *p++ = 0xfd; // CompactSize(5777 + 1)
  *p++ = 0x92;
  *p++ = 0x16;
  memcpy(p, sig, 5777);
  p += 5777;
  *p++ = 1; // Mandatory nonzero SIGHASH_ALL suffix
  *p++ = sizeof(tree->script);
  memcpy(p, tree->script, sizeof(tree->script));
  p += sizeof(tree->script);
  *p++ = 33;
  *p++ = 0xc3; // Leaf 0xc2 with the required low bit
  memcpy(p, tree->sibling, 32);
  p += 32;
  memcpy(p, locktime, 4);
  p += 4;
  return (int)(p - raw);
}

int lab_serialize(const uint8_t pk[48], const lab_request *req,
                  const uint8_t sig[5777], uint8_t raw[6000]) {
  if (!pk || !sig || sig[0] != 0xff || !raw || !valid_request(req))
    return -1;
  lab_tree tree;
  policy_tree(pk, &tree);
  return serialize_spend(&tree, req, sig, raw);
}
