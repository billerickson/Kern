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
