# One byte changed the verdict

On 12 December 2026 a signed spend from Kern’s 480 × 800 simulator passed a private SHRINCSnet node’s mempool checks. Flipping one bit at offset 145 (0x2a to 0x2b) produced **Invalid SHRINCS signature**. The original transaction was accepted and mined locally. Both versions shared the same txid. The witness IDs differed.

## Why test the failure first?

A positive response could come from rules that skip the signature check. This matters for a [depth-zero Delving leaf](network.html). Testing a corrupted copy before mining avoids confusing an already-spent input with a bad signature. The paired response supports actual enforcement on this specific path.

| Check | Result |
| --- | --- |
| Lab source | [e95173e](https://github.com/billerickson/Kern/tree/e95173eedaf44c02d679c92482e4601e491c6f62), wave_43 Debug simulator on Ubuntu 24.04 |
| Node | [52785a9 distribution](https://shrincsnet.com/downloads/SHA256SUMS), Linux x86-64 archive SHA-256 `26d35b11cc5a2b6c8333292545bf6924bad00995a31043cf3abd8acae359e537` |
| Isolation | Network disabled in the node container, private regtest, P2MR active at height 1. Distribution was unsigned. |
| Input | `334685de9f6828b037e6619112ded94525e078d3a28cf824a8f4fd79028e9d75:0` · 100,000 test sats |
| Output | 98,000 sats back to the test script. Fee 2,000 sats. |
| Serialized size | 5,964 bytes, 6,246 weight units, 1,562 vB |
| Digest | `8601f63c2640d7a79398b0056522898d0c515c18ae0057fcc1d00ca1d5d54267` |
| Both txids | `4bfcc75ae9e276208b113dc12a2e9f237f12218c69cf542f0ec9cdcb801872bf` |
| Rejected wtxid | `845d32859dc2435456d41add458b50b49d94cb353a7bdfea0531b96b41765655` |
| Accepted wtxid | `e0815b8519ef7ab5931405772150e88630960596618aad50aec7439d0f1f0514` |
| Private block | `0a76b6cd151a2ecccbbb5d025868fd3edabc5cb15f6a4933de19a0903a25ae63` |

## Run the simulator

Use Linux, Python 3, CMake, Git, a C compiler, SDL2, mbedTLS, zlib and OpenSSL development headers. These instructions use the [fork’s test branch history](https://github.com/billerickson/Kern/pull/13) including the later session regression. Run inside a disposable environment. The simulator is unsafe for real wallet data.

```bash
git clone --recursive https://github.com/billerickson/Kern.git kern-sim
cd kern-sim
cmake -S simulator -B simulator/build_lab -DSIM_BOARD=wave_43 \
  -DKERN_SHRINCS_LAB=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build simulator/build_lab --target kern_simulator kern_sim_shrincs_session -j 3
ctest --test-dir simulator/build_lab -R '^shrincs_session$' --no-tests=error --output-on-failure
mkdir -p scratch/{sdcard,nvs,flash}
simulator/build_lab/kern_simulator --data-dir "$PWD/scratch"
```

Use `scratch/sdcard` as the card in the [walkthrough](start.html). The headless test checks cancellation, changing the request after review, refusing an existing file and retrying without signing twice. It also verifies the entire serialized result. Four runs passed. This does not exercise the physical SD driver.

## Repeat the node experiment

Use a reviewed build of the [node](https://github.com/shrincsnet/bitcoin-dev/tree/52785a92f5cbfa7af4be66354b151d7717b0b38f) in an isolated environment. Use a fresh regtest data directory and no peer network. Start bitcoind with `-regtest -listen=0 -dnsseed=0 -testactivationheight=p2mr@1 -fallbackfee=0.00002`. Run its matching CLI against that directory.

1. Confirm `getblockchaininfo` says regtest. Create a disposable wallet and mine 101 blocks to its own address. Generate a lab key and save the receive address.
2. Use the Python coordinator’s `decode` to recover the 32-byte program. Form the descriptor `raw(5220<program hex>)`. Run `getdescriptorinfo` and pass the returned descriptor with checksum to `deriveaddresses`. The resulting `bcrt1z` address commits to the identical script. The separate prefixes show why the signer alone cannot identify a chain.
3. Use `sendtoaddress` with 0.001 BTC on that private chain. Mine a block and locate the matching script with verbose `gettransaction`. Supply the actual txid and vout to the coordinator with amount 100000, fee 2000 and the same exported test address. Cancel, assert no output, repeat and sign.
4. Inspect the signed bytes. In Python use `changed = bytearray(raw)` and `changed[145] ^= 1`. Call `testmempoolaccept` first on the changed hex, then on the original. Require the expected rejection reason and acceptance. Only inside the private chain, submit the original, mine one block and assert its txid appears in `getblock`. Fresh keys and funding produce different identifiers.

## What this leaves open

The simulator displayed 278 ms key generation and 833 ms signing including its self-check. A second verification rounded down to 0 ms. Neither the timer resolution nor the CPU supports a device speed claim. [Hardware timing](https://github.com/billerickson/Kern/issues/5), live relay and independent tests of other script families remain separate experiments.
