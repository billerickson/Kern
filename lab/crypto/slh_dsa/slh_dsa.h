/*
 * Copyright (c) The slhdsa-c project authors
 * SPDX-License-Identifier: Apache-2.0 OR ISC OR MIT
 */

/* === FIPS 205 Stateless Hash-Based Digital Signature Standard. */

#ifndef _SLH_DSA_H_
#define _SLH_DSA_H_

#ifdef __cplusplus
extern "C"
{
#endif

#include <stddef.h>
#include <stdint.h>
#include "plat_local.h"

#ifndef _SLH_PARAM_H_
  typedef struct slh_param_s slh_param_t;
#endif

  /* === SLH-DSA parameter sets */
  extern const slh_param_t slh_dsa_sha2_128s;
  /* Return signature size in bytes for parameter set *prm. */
  size_t slh_sig_sz(const slh_param_t *prm);

  /* top_leaves_out: optional buffer of (1 << prm->hp) * prm->n bytes; if not
   * NULL, receives the top-layer tree leaves for use as a signing cache. */
  int slh_keygen_internal(uint8_t *sk, uint8_t *pk, const uint8_t *sk_seed,
                          const uint8_t *sk_prf, const uint8_t *pk_seed,
                          const slh_param_t *prm, uint8_t *top_leaves_out);

  /* top_leaves: optional cached top-layer tree leaves from keygen (or NULL) */
  size_t slh_sign(uint8_t *sig, const uint8_t *m, size_t m_sz,
                  const uint8_t *ctx, size_t ctx_sz, const uint8_t *sk,
                  const uint8_t *addrnd, const slh_param_t *prm, slh_progress_cb cb, void *ud,
                  const uint8_t *top_leaves);

  /* Verify an SLH-DSA signature. */
  /* return 0 on verification failure, 1 on success */
  int slh_verify(const uint8_t *m, size_t m_sz, const uint8_t *sig,
                 size_t sig_sz, const uint8_t *ctx, size_t ctx_sz,
                 const uint8_t *pk, const slh_param_t *prm);

#ifdef __cplusplus
}
#endif

/* _SLH_DSA_H_ */
#endif
