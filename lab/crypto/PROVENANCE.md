# Sources for the portable SHRINCS experiment

[SeedSigner P2MR prototype, a153e40](https://github.com/kdmukAI-bot/seedsigner-p2mr-prototype/tree/a153e4032cd64093a344a59dd0e264289f344bb2/native/slh_dsa) is the immediate source. The [prototype README](https://github.com/kdmukAI-bot/seedsigner-p2mr-prototype/blob/a153e4032cd64093a344a59dd0e264289f344bb2/README.md#parts) traces these files to slhdsa-c through Blockstream’s jade-hbs. The import uses the MIT option indicated by the SPDX headers. See [notices](NOTICE.txt), the [prototype license](https://github.com/kdmukAI-bot/seedsigner-p2mr-prototype/blob/a153e4032cd64093a344a59dd0e264289f344bb2/LICENSE) and the [slhdsa-c license text](https://github.com/pq-code-package/slhdsa-c/blob/4d41884ab277ad7511fdc54123744a565b79b9a1/LICENSE).

We retained the portable SHA-256 path, the 128s template and the functions needed to customize it for SHRINCS. We omitted other parameter sets, unused APIs, board-specific drivers, parallel workers, profiling, the SDK header and the override of CONFIG_FREERTOS_UNICORE. This makes the same implementation testable on the host without changing Kern’s FreeRTOS configuration. Stateful signing, P-521, MicroPython and the prototype’s wallet are outside this component.

## How to audit the import

For the initial import commit, read each file from the pinned `native/slh_dsa` directory, compare the raw SHA-256, remove the listed inclusive one-based lines, trim trailing whitespace, collapse consecutive empty lines to one and terminate with one newline. Subsequent local edits are separate commits. Never reapply line numbers to a different revision.

| Filename | Upstream SHA-256 | Omitted lines |
| --- | --- | --- |
| `cbmc.h` | `4f90b426dc23e18b36ac8f4b9ef43cecb66c82d70ece15b43f16577b2fde536d` | None |
| `plat_local.h` | `e51e66d30ca239e2dcc18a016bbd5162f006a226395d9576cfda51fc9e2cbe84` | None |
| `slh_sys.h` | `7280d918931f9302c7bd47043f477796102e777fa1d30ff667b479eb0fe9ae94` | None |
| `slh_param.h` | `d848f41c5f5ac2b911d077209da0f9fb313ffcc8865c55b43dd09cdfce009ac7` | None |
| `slh_adrs.h` | `75a5ed6b5636e013471190efa88ccdd3d39fb2e12fe51e8ba22a4d158980a98c` | None |
| `sha2_256.c` | `15597fc9d58cbadf45cabd49a6d2bd7d08d03f9551d2542eb16a75e1339045a6` | 12-14,34-38,40,64-66,174-184,275-282 |
| `sha2_api.h` | `2adc9d44c0859c87350147e7ebee4b9398fb24a3b29ef50b4d4e6d394975f1cf` | 22-24,28-41,50-59,66-71,74-77,81-84,88,92,96-99 |
| `slh_dsa.c` | `721d4578b343e48a300ef0ba881a2f862415749a5893d16fd482070b918aeb50` | 13-30,220-224,226,237-309,318,320,343-348,358,520-524,532-534,544-557,573-619,632-654,671,725-737,758-760,767-791,814-1276,1292-1297,1305-1307,1310-1312,1317-1323,1328-1361,1442-1457 |
| `slh_dsa.h` | `5baf8df175124b56edb05a54b0efe000bef98de9ea31d8de98c29f71ed2044aa` | 7,27-50,54-57,64-68,77-80 |
| `slh_sha2.c` | `8e2f4f61bd5d171883536e75a0dbee6b8bc6f33aa811cca81909c992989c71bc` | 13-45,111-172,182-188,198-206,263-309,319-334,359-369,378-408,438-444,452-455,511-523,527-536,548-563,582-603,627-727 |
| `slh_var.h` | `3bc85fd2d5ef55015880e99fbf045d8df7db90d8a4935bbb5ae97f4c12fe0e1f` | 52,65-71,74-78 |

## SHRINCS wrapper

`lab_crypto.c` adapts [native/shrincs_stateless.c](https://github.com/kdmukAI-bot/seedsigner-p2mr-prototype/blob/a153e4032cd64093a344a59dd0e264289f344bb2/native/shrincs_stateless.c), raw SHA-256 `8b2a3a7d3774e4729034f34c7b9a9339dd7ac83383e4e33b1cc8df41e26a859f`. The [prototype header](https://github.com/kdmukAI-bot/seedsigner-p2mr-prototype/blob/a153e4032cd64093a344a59dd0e264289f344bb2/native/p2mr_signer.h) defines the sizes.

- The original 0.1 port used an unbalanced tree at depth zero. Its root uses a single WOTS+C public key at height 255 and index zero. The original implementation dropped the loop over additional levels. The final 16 bytes of the public key remain part of the signed message.
- Accept only a 32-byte digest. The bound message fits in 48 bytes on the stack, so the wrapper needs no heap. Use a non-null pointer with length zero for the empty context because the portable SHA update path may call memcpy even with a zero length.
- Require a randomizer, omit the leaf cache and progress callback, and remove the SHA hardware lock. Verify each signature before return, wipe failures with Kern’s secure_memzero and use one failure code. Only the outer transaction layer appends the sighash byte.

## Local changes to the imported files

`slh_dsa.c` clears the working copy of the secret key after key generation and signing. `slh_sha2.c` clears the WOTS chain buffers and the PRF and HMAC temporary state. The zero-step WOTS chain skips memcpy when its input and output already coincide. These changes preserve the known answers. The wipes reduce exposure of specific buffers. Register spills, compiler temporaries and the rest of the task stack have no independent erasure guarantee here.


## Unbalanced depth one in lab 0.2

[R1 FXMSS](https://github.com/SHRINCS/shrincs-bip/blob/4a01ad55578d83931ffa4b29f6a8931691725a12/impl/shrincs.py#L1206-L1260) requires two WOTS+C children in the minimal allowed tree. The wrapper now derives both and the parent, and checks the cached root before signing. It preserves the original code path for the host legacy fixture only. [The comparison](../book/identity.md) distinguishes the two source revisions and documents independent inputs.
