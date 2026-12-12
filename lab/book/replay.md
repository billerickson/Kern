# One byte changed the verdict

On 12 December 2026 a [U1](identity.html) signed spend from Kern’s 480 × 800 simulator passed a private SHRINCSnet node’s mempool checks. Flipping one bit at offset 145 (0x18 to 0x19) produced **Invalid SHRINCS signature**. The original transaction was accepted and mined locally. Both versions shared the same txid. The witness IDs differed.

## Why test the failure first?

A positive response could come from rules that skip the signature check. This matters for a [depth-zero Delving leaf](network.html). Testing a corrupted copy before mining avoids confusing an already-spent input with a bad signature. The paired response supports actual enforcement on this specific path.

| Check | Result |
| --- | --- |
| Lab source | [d37edea](https://github.com/billerickson/Kern/tree/d37edea4dbfe1cae211245f48e2c65e5c8d7d6f7), wave_43 Debug simulator on Ubuntu 24.04 |
| Node | [52785a9 distribution](https://shrincsnet.com/downloads/SHA256SUMS), Linux x86-64 archive SHA-256 `26d35b11cc5a2b6c8333292545bf6924bad00995a31043cf3abd8acae359e537` |
| Isolation | Network disabled in the node container, private regtest, P2MR active at height 1. Distribution was unsigned. |
| Input | `e5c7e7ba008947fcd7e569e34f4809579ebbd91a3c4a143b846a01c87a839bd1:0` · 100,000 test sats |
| Output | 98,000 sats back to the test script. Fee 2,000 sats. |
| Serialized size | 5,964 bytes, 6,246 weight units, 1,562 vB |
| Digest | `f9d86ccf536aba2dfa76a289e58dff08eb4ad12b1b39bbbd39a2449f4d917fd2` |
| Both txids | `57e581d683e8e7a0fdac20f72e51edb2e92e790aeb446a41d4ead26bea846b68` |
| Rejected wtxid | `faa60ab65d522ffa9cd568af9f25c998bdb23f051aa3bae73b5beec63ea12fef` |
| Accepted wtxid | `a5ee091b6cf8c049c49dfb8e18015ecab8eabcc59b4ddc90f65590b34ff73c1c` |
| Private block | `252d8c4c0a39cb7088f0c0ab891d04d59eaae3d6ba02991fb8a195573712d9fa` |

The [archived 0.1 experiment](https://github.com/billerickson/Kern/blob/0c804bd67f481f7a88a0f4ab9355d4496db01d60/lab/book/replay.md) reached the same verdicts with a different U0 identity. The 0.2 run also rejected the previous session’s card request before review. This tests session binding. The fixed-entropy comparison separately isolates the structure change.

## Run the simulator

Use Linux, Python 3, CMake, Git, a C compiler, SDL2, mbedTLS, zlib and OpenSSL development headers. These instructions use the [fork’s test branch history](https://github.com/billerickson/Kern/pull/13) including the session regression. Run inside a disposable environment. The simulator is unsafe for real wallet data.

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

Use `scratch/sdcard` as the card in the [walkthrough](start.html). The headless test checks cancellation, changing the request after review, refusing an existing file and retrying without signing twice. It also verifies the entire serialized result. Four runs passed before the change and another passed with U1. This does not exercise the physical SD driver.

## Repeat the node experiment

Use a reviewed build of the [node](https://github.com/shrincsnet/bitcoin-dev/tree/52785a92f5cbfa7af4be66354b151d7717b0b38f) in an isolated environment. Use a fresh regtest data directory and no peer network. Start bitcoind with `-regtest -listen=0 -dnsseed=0 -testactivationheight=p2mr@1 -fallbackfee=0.00002`. Run its matching CLI against that directory.

1. Confirm `getblockchaininfo` says regtest. Create a disposable wallet and mine 101 blocks to its own address. Generate a lab key and save the receive address.
2. Use the Python coordinator’s `decode` to recover the 32-byte program. Form the descriptor `raw(5220<program hex>)`. Run `getdescriptorinfo` and pass the returned descriptor with checksum to `deriveaddresses`. The resulting `bcrt1z` address commits to the identical script. The separate prefixes show why the signer alone cannot identify a chain.
3. Use `sendtoaddress` with 0.001 BTC on that private chain. Mine a block and locate the matching script with verbose `gettransaction`. Supply the actual txid and vout to the coordinator with amount 100000, fee 2000 and the same exported test address. Cancel, assert no output, repeat and sign.
4. Inspect the signed bytes. In Python use `changed = bytearray(raw)` and `changed[145] ^= 1`. Call `testmempoolaccept` first on the changed hex, then on the original. Require the expected rejection reason and acceptance. Only inside the private chain, submit the original, mine one block and assert its txid appears in `getblock`. Fresh keys and funding produce different identifiers.

## What this leaves open

The simulator displayed 161 ms key generation and 815 ms signing including its self-check. A second verification rounded down to 0 ms. Neither the timer resolution nor the CPU supports a device speed claim. [Hardware timing](https://github.com/billerickson/Kern/issues/5), live relay and independent tests of other script families remain separate experiments.
