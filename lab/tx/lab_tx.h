#ifndef KERN_LAB_TX_H
#define KERN_LAB_TX_H

#include <stddef.h>
#include <stdint.h>

// Platform adapter. Hash the complete input or abort the operation on error.
void lab_sha256(const uint8_t *data, size_t len, uint8_t out[32]);

// Experimental SHRINCSnet Delving policy. Output is the witness v2 program.
void lab_root(const uint8_t pk[48], uint8_t root[32]);

#endif
