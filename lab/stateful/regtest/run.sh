#!/usr/bin/env bash
# Run from a reviewed checkout with the pinned Linux x86-64 archive.
set -euo pipefail
cd "$(dirname "$0")/../../.."
archive=$(realpath -- "${1:?pass the 52785a9 x86_64 Linux .tar.gz}")
test -f "$archive"
image=${2:-kern-lab-sim:local}
sequence=${3:-k13}
if [[ $# -gt 3 || ( $sequence != k13 && $sequence != mixed ) ]]; then
  echo "usage: run.sh ARCHIVE [IMAGE [k13|mixed]]" >&2
  exit 2
fi
exec docker run --rm --pull never --network none --read-only --cap-drop ALL \
  --security-opt no-new-privileges --user 65534:65534 --ulimit core=0 \
  --tmpfs /tmp:rw,exec,nosuid,mode=1777,size=512m -e HOME=/tmp \
  -v "$archive:/node.tar.gz:ro" -v "$PWD/lab:/work/lab:ro" \
  -v "$PWD/main/utils/secure_mem.h:/work/main/utils/secure_mem.h:ro" \
  -w /work --entrypoint /bin/bash "$image" -euo pipefail -c '
  echo "26d35b11cc5a2b6c8333292545bf6924bad00995a31043cf3abd8acae359e537  /node.tar.gz" | sha256sum --check - >&2
  mkdir /tmp/data
  tar -xzf /node.tar.gz --strip-components=2 -C /tmp \
    shrincsnet-bitcoin-52785a9-x86_64-linux-gnu/bin/{bitcoin-cli,bitcoind}
  cc -std=gnu11 -O2 -Wall -Werror -fPIC -shared lab/tx/test/host.c \
    lab/stateful/primitive/u1.c lab/crypto/{lab_crypto,slh_dsa/{sha2_256,slh_dsa,slh_sha2}}.c \
    -lcrypto -o /tmp/lab.so
  exec timeout 120 python3 -BS -m lab.stateful.regtest.check "$1"
' regtest "$sequence"
