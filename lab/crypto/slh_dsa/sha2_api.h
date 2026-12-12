/*
 * Copyright (c) The slhdsa-c project authors
 * SPDX-License-Identifier: Apache-2.0 OR ISC OR MIT
 */

/* === FIPS 180-4 (SHA-2) -- traditional "MD" type hash API interface. */

#ifndef _SHA2_API_H_
#define _SHA2_API_H_

#ifdef __cplusplus
extern "C"
{
#endif

#include <stddef.h>
#include <stdint.h>
#include "cbmc.h"

  /* === Single-call hash wrappers === */

  /* SHA2-256: Compute 32-byte hash to "md" from "m" which has "m_sz" bytes. */
  void sha2_256(uint8_t *md, const void *m, size_t m_sz);

  /* === incremental interface === */

  typedef struct
  {
    uint32_t s[8 + 24];
    size_t i, len;
  } sha2_256_t;

  /* shaNNN_init(var): Initialize context for hashing. */
  void sha2_256_init(sha2_256_t *sha)
  __contract__(
    requires(memory_no_alias(sha, sizeof(sha2_256_t)))
    assigns(object_whole(sha))
  );
  /* shaNNN_update(var, m, m_sz): Include "m" of "m_sz" bytes in hash. */
  void sha2_256_update(sha2_256_t *sha, const uint8_t *m, size_t m_sz);
  /* shaNNN_final(var, h): Finalize hash to "h", and clear the state. */
  void sha2_256_final_len(sha2_256_t *sha, uint8_t *h, size_t hlen);
#define sha2_256_final(sha, h) sha2_256_final_len(sha, h, 32)

  /* final padding */
  void sha2_256_final_pad(sha2_256_t *sha);

  /* copy state */
  void sha2_256_copy(sha2_256_t *dst, const sha2_256_t *src);

  /* compression functions */
  void sha2_256_compress(void *v);

#ifdef __cplusplus
}
#endif

#endif /* _SHA2_API_H_ */
