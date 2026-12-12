#pragma once

#include <stdint.h>

// SHRINCSnet experiment. Only disposable test keys, never real funds.
// Buffers must have the exact sizes below and must not overlap. Check lengths
// before passing any wire data. All three functions return 0 on success.
// The caller must securely erase the seed, secret key and randomizer.
int lab_keygen(const uint8_t seed[48], uint8_t sk[82], uint8_t pk[48]);

// Empty context, 32-byte sighash, fresh randomness, no hash-type suffix.
// sk must come from lab_keygen. The output is wiped on failure.
int lab_sign(const uint8_t sk[82], const uint8_t msg[32],
             const uint8_t randomness[16], uint8_t sig[5777]);

int lab_verify(const uint8_t pk[48], const uint8_t msg[32],
               const uint8_t sig[5777]);
