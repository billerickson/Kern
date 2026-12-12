// SPDX-License-Identifier: MIT
#pragma once

#ifdef ESP_PLATFORM
#error "U1 raw-counter fixtures are host-only"
#endif

#include <stdint.h>

// Public host fixtures only. No state management or permission to reuse leaves.
// The caller reserves a counter before use and supplies nonoverlapping buffers.
// Returns 0 on success, -1 on failure and clears any provided output on failure.
int u1_sign_fixture(const uint8_t sk[82], const uint8_t digest[32],
                    unsigned counter, uint8_t sig[548]);
