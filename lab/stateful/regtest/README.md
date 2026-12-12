# K13 · Private chain reproduction

[Question #21](https://github.com/billerickson/Kern/issues/21) · [Predictions and stop conditions](PLAN.md) · [Reservation model](../model/) · [Compact fixture](../primitive/) · [Analysis](../../book/compact.md)

This host-only integration test joins the Python session, C primitive, C transaction digest and independent Python serializer. The fixture uses a public test namespace and freshly generated disposable inputs. It accepts no wallet, external RPC or seed. Never use these keys for funds. The firmware and SD coordinator have no compact path.

## Repeat from the repository root

Use Linux x86-64 and Docker with a local, reviewed Ubuntu 24.04 image containing Bash, GNU coreutils, tar, gzip, Python 3.12, GCC, libc headers, libssl-dev and the runtime libraries for both node executables. Supply its local tag or ID as the second argument. The original local image ID was `sha256:a21d08891248d1df345a2c1bf9d5c8006d9882df883f13216c1f3830fdff6665` (Ubuntu 24.04.5, GCC 13.3.0, Python 3.12.3). This is a provenance identifier, not a published image. Example to provision an equivalent environment before going offline, with packages from your configured distribution mirrors:

```bash
docker build -t kern-k13:local - <<'DOCKER'
FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends build-essential python3 libssl-dev gzip tar
DOCKER
```

Use the [52785a9 distribution](https://shrincsnet.com/downloads/SHA256SUMS) only if its provenance is acceptable. The tested archive was unsigned. The runner checks SHA-256 `26d35b11cc5a2b6c8333292545bf6924bad00995a31043cf3abd8acae359e537` before extraction. This pins bytes and cannot authenticate the publisher.

```bash
set -euo pipefail
archive=/path/to/shrincsnet-bitcoin-52785a9-x86_64-linux-gnu.tar.gz
dir=lab/stateful/regtest
out=$(mktemp -d)
"$dir/run.sh" "$archive" kern-k13:local > "$out/first.json"
"$dir/run.sh" "$archive" kern-k13:local > "$out/second.json"
python3 -BS "$dir/compare.py" "$out/first.json" "$out/second.json"
python3 -BS "$dir/compare.py" "$dir/results/first.json" "$dir/results/second.json"
```

The runner mounts the lab source and header read-only. It uses a temporary filesystem, no external network and a new regtest chain with P2MR active at height 1. The node starts at height zero. The runner times out after 120 seconds of Python execution. A failed run is discarded. Never resume one. A summary appears only after the final output check and clean daemon exit. Generated identifiers change. The JSON comparison checks the chain of spends and independently recomputes amounts, lengths and fees. Only a live rerun exercises signing and node acceptance.

## Observations on 12 December 2026

Both runs at [51b4bd0](https://github.com/billerickson/Kern/tree/51b4bd038e8d8a18b3becbfe5d912cffe3dc71a4) exited 0. The second used a fresh export of the committed lab and header. [First](results/first.json) and [second](results/second.json) have distinct programs. Each spent 100,000 → 99,490 → 98,980 → 95,856 test sats. Every changed witness was rejected for an invalid SHRINCS signature before testing the original. All six originals were mined. See check.py for the exact RPC, callback and refusal assertions. JSON retains public observations only. It does not contain the private chain, complete transaction bytes or signer inputs.

A wrong archive returned 1 at the checksum gate with no JSON. Passing the same summary twice failed the comparison. Thirteen model tests, five transaction tests, two stateless CTests (including the legacy U0 regression) and the compact R1/node cross-check passed separately. No evidence here establishes durable state, safe recovery, hardware behavior or public relay policy.
