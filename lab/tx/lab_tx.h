#ifndef KERN_LAB_TX_H
#define KERN_LAB_TX_H

#include <stddef.h>
#include <stdint.h>

// Platform adapter. Hash the complete input or abort the operation on error.
void lab_sha256(const uint8_t *data, size_t len, uint8_t out[32]);

// Experimental SHRINCSnet Delving policy. Output is the witness v2 program.
void lab_root(const uint8_t pk[48], uint8_t root[32]);

// Host representation only. Never copy this struct to or from the wire.
typedef struct {
  uint8_t txid[32]; // Display order
  uint32_t vout;
  uint64_t amount;         // Input value in satoshis
  uint64_t fee;            // Absolute fee in satoshis
  uint8_t destination[32]; // Output witness v2 program
} lab_request;

// Return 0 for a valid request, negative on failure. The digest is the entire
// SHRINCS message. Use the empty context for Delving key type 0x01.
int lab_digest(const uint8_t pk[48], const lab_request *req,
               uint8_t digest[32]);

// Return 5964 bytes on success, negative on failure. The caller supplies a
// verified stateless signature and a separate, writable 6000-byte buffer.
// Serialization checks the signature indicator only.
int lab_serialize(const uint8_t pk[48], const lab_request *req,
                  const uint8_t sig[5777], uint8_t raw[6000]);

#endif
