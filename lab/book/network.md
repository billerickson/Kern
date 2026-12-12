# Which SHRINCS spend does the signer authorize?

**Network research · 12 December 2026 · Test coins only**

Two proposals on SHRINCSnet can produce a `tb1z` address and a SHRINCS signature. They assign different meanings to the script, signed message and witness. This note works through a confirmed single-key spend using the Delving proposal. The transaction predates this Kern experiment.

## Identify the chain

Use the [SHRINCSnet node at 52785a9](https://github.com/shrincsnet/bitcoin-dev/tree/52785a92f5cbfa7af4be66354b151d7717b0b38f), from branch `26-12-08-p2mr-shrincs-p521`. The default branch tracks upstream. A dedicated data directory keeps the experiment separate from other signets. Compare the [network parameters](https://github.com/shrincsnet/web/blob/0a430c82470948bc5974f23e49e862ae7a985010/site/llms-full.txt#L7-L27) against [the faucet's network report](https://faucet.shrincsnet.com/api/info).

```ini
signet=1
txindex=1

[signet]
signetchallenge=512103e315631984f5d5cbe7e95fe0cf05e9807e90a951c63fa4c01935e59286fb612551ae
signetblocktime=150
testactivationheight=p2mr@1
addnode=shrincsnet.com:38333
```

The network magic is `2dae4e98`. Both the `tb` address prefix and signet genesis block are shared with other networks. Check the challenge and compare the synced node's `getblockhash 1` to [block 1](https://mempool.shrincsnet.com/api/block-height/1), observed as `000001723d91eb85aab7bf877ed5c62ac000e4791376fb55f299ded4b5c865b2`. Stop on a mismatch and investigate a possible network reset. An explorer cannot establish which rules a local node enforces. The signature message has no chain ID. Use disposable test-only keys.

The [explorer tip](https://mempool.shrincsnet.com/api/blocks/tip/height) returned 2242 and a subsequent faucet check reported 2243. The [recent activity endpoint](https://shrincsnet.com/api/p2mr/recent) already listed HashCover spends. The [live network guide](https://shrincsnet.com/llms-full.txt) matched the [web repository's HashCover branch snapshot](https://github.com/shrincsnet/web/blob/0a430c82470948bc5974f23e49e862ae7a985010/site/llms-full.txt) byte for byte. The [default branch snapshot](https://github.com/shrincsnet/web/blob/32dbf5ad1b456d0f6add1e340012cab132011442/site/llms-full.txt) still described just one proposal.

## Keep the two signing paths separate

| Field | Delving, SHRINCS only | HashCover, SHRINCS only in P2MR |
| --- | --- | --- |
| Activation on this chain | Height 1 | Height 1850 |
| Leaf version and first control byte | `c2` and `c3` | `c0` and `c1` |
| Smallest tree that runs this signature check | Two leaves | One leaf after activation |
| Script in hex, with K a 48-byte public key | `31 01 K ac` | `30 K d2` |
| Signature opcode | `OP_CHECKSIG` | `OP_CHECKSHRINCS` |
| Sighash extension key version | `01` | `03` |
| SHRINCS context | Empty byte string | ASCII `bitcoin/tapscript` |
| Hash type suffix | Required and nonzero | Omit for default, otherwise nonzero |

**Depth matters.** A one-leaf `c2` tree passes consensus without evaluating its script. Relay policy can still refuse it. Also, opcode `d2` in a `c2` leaf remains an `OP_SUCCESSx`. A positive spend alone can therefore give false confidence. Require a negative test with a corrupted signature and the same script commitment. Inspect [leaf dispatch](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/src/script/interpreter.cpp#L2388-L2448), [typed keys](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/doc/p2mr-pqc.md#L84-L118) and [HashCover activation and relay](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/doc/p2mr-pqc.md#L232-L299).

## Reconstruct a spend from block 1100

[Explorer](https://mempool.shrincsnet.com/tx/ef816ad593120fe63e892e59236e964fd4b6401595013e02707ec5826c805a09) · [Decoded transaction and prevout](https://mempool.shrincsnet.com/api/tx/ef816ad593120fe63e892e59236e964fd4b6401595013e02707ec5826c805a09) · [Raw bytes](https://mempool.shrincsnet.com/api/tx/ef816ad593120fe63e892e59236e964fd4b6401595013e02707ec5826c805a09/hex)

One input spends output 0 of `c930776fd1362cbd80c143394241dcdb8bf91824f401c12d43405ee5ff862a0b`. The output returns 4,580,368 of 4,583,293 test sats to the same script. The fee is 2,925 sats. The transaction weighs 6,246 units, which rounds up to 1,562 virtual bytes. The witness consists of a 5,778-byte item (`ff` begins the 5,777-byte stateless signature, `01` selects SIGHASH_ALL), a 51-byte script and a 33-byte control block.

For this one-input, one-output case, `H` means one SHA-256. `T(tag, data)` means `H(H(tag) || H(tag) || data)`, with ASCII tags. All fixed-width integers use little-endian encoding. Hex constants below describe bytes.

1. Hash the script as `L = T("TapLeaf", c2 || 33 || script)`. Here `33` is the hexadecimal CompactSize encoding of 51. Drop the first control byte `c3` to obtain the 32-byte sibling. Lexicographically sort the two hashes and hash their concatenation with `T("TapBranch", ...)`. The spent script must equal `52 20 || root`. An offline signer must also check its own expected sibling policy. The witness reveals only that sibling's hash.
2. Assemble the [signature message](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/src/script/interpreter.cpp#L1701-L1799) as below. Reverse the displayed transaction ID for the outpoint. The input amount is eight bytes. Include CompactSize script lengths in the spent script and output hashes. Each of these hashes excludes the vector count.
3. Verify the raw signature without its final hash type byte against the 32-byte digest, empty context and 48-byte key extracted after `31 01`. The node [checks the suffix and key type](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/src/script/interpreter.cpp#L2016-L2076) before passing the message to the [empty-context verifier](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/src/script/interpreter.cpp#L1973-L1977).

```text
T("TapSighash",
    00 || 01 || 02000000 || 00000000
    || H(outpoint) || H(amount) || H(22 || spent_script)
    || H(fdffffff) || H(output_amount || 22 || output_script)
    || 02 || 00000000 || L || 01 || ffffffff)
```

The final four fields represent script-path spend without annex, input index zero, leaf hash and the extension `01 ffffffff` for key type 1 with no code separator. Calculated checkpoints follow.

```text
TapLeaf       6a59743a52079f06d72436d1a6eb9858554fa535ac0080b19c9b68faa973ccfe
Root          e1a335551e4ae4817d697f0f46c894a87052a6a5308358aaa983d556149ffc9f
TapSighash    b3f99067be8568b1d2a3871cb135bb96c5aef8c2a1c2742504b5b84f4ebfc696
H(signature)  92493b7c00899e9167c3bba59747ee1668bc6e428079f8d45f08319dad12dc86
wtxid         dc891d54b7c6bc1efe2b7bc3c2dda3042a78cc79a90cca6220cebd7ba0d7d897
```

The reconstruction matched the explorer's raw transaction, txid and spent script. The [pinned node verifier](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/src/crypto/shrincs.cpp#L346-L364) accepted the historical signature over the C codec's digest. It rejected three independent changes, substituting the lab policy's digest, replacing the empty context with one zero byte and flipping one signature bit. This exercise used the isolated verification primitive. It did not claim coins, sign, relay or test a board.

### What changes in the lab policy

The observed sibling begins with `0be388f8`. Its preimage is unknown here. The lab commits to a specific failing leaf, `T("TapLeaf", c2 01 6a)`, where `6a` is OP_RETURN. Its sibling hash is `c08ab59be3ec08c5813df127e6171cab5e5b5b7ca033be6df840b5a39ed85909`. Substituting it changes the input program, hence the digest. Only the host test can replay the historical sibling. The firmware derives its own sibling every time.

For a sample 48-byte key with bytes `00` through `2f` in ascending order, the witness v2 program is `70369fe72a75b5b338ffc3bcaed9ae935385268a6403fa0e5a4d086180f8abc9`. Encode version 2 and that program with Bech32m and the `tb` prefix. This byte pattern tests encoding only. Never fund it.

## Coordinator options

- **Dedicated host utility.** Build a single-input, single-output test transaction from a [confirmed UTXO](https://github.com/shrincsnet/web/blob/0a430c82470948bc5974f23e49e862ae7a985010/site/llms-full.txt#L250-L287). Supply the signer with the transaction and prevout data so it can derive the digest and display the amount, destination and fee. Keep the secret off the host. Review the returned witness, then run `testmempoolaccept` on the pinned node before a separate manual broadcast. Record both txid and wtxid. The txid alone omits the witness.
- **BDK interoperability.** The [example wallet](https://github.com/shrincsnet/bdk-dev/blob/6c7e049a3416cc3ff1b635511419d62daefa0aec/examples/p2mr_signet.rs#L267-L336) signs and broadcasts itself. Using it as a watch-only coordinator requires adaptation. Its [proprietary PSBT input fields](https://github.com/shrincsnet/rust-miniscript-dev/blob/5365f5e14b8cd98ed564e226441faf93ed03565c/src/descriptor/mr.rs#L130-L143) use the prefix `p2mr`. Subtype `00` maps a control block to the raw script. Subtype `01` maps the pushed key bytes, including the type, followed by the 32-byte leaf hash to the full signature item. The [BDK signer](https://github.com/shrincsnet/bdk-dev/blob/6c7e049a3416cc3ff1b635511419d62daefa0aec/src/p2mr/mod.rs#L369-L378) maps the default to ALL for PQC leaves. Test the fields through import, signing, export and finalization before claiming compatibility.
- **Independent fixtures.** The [node verifier data](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/src/test/data/shrincs_vectors.json) contains 31 positive and 12 negative records. Of the 12 signatures exactly 5,777 bytes long, five are marked invalid. Length alone cannot validate the result. [BDK's generation tests](https://github.com/shrincsnet/bdk-dev/blob/6c7e049a3416cc3ff1b635511419d62daefa0aec/crates/shrincs/tests/upstream_vectors.rs#L1-L18) target [the SHRINCS draft at 4a01ad5](https://github.com/SHRINCS/shrincs-bip/tree/4a01ad55578d83931ffa4b29f6a8931691725a12/vectors), a separate check on raw key generation and signing.

## Follow-up experiments

1. Mutate the signature, amount, control byte, sibling and hash type separately. Record each rejection layer, including consensus versus relay policy. Repeat a depth-zero case in an isolated test network to demonstrate why a positive test can mislead.
2. Compare end-to-end time and transfer size for a 5,777-byte stateless signature and a compact signature. Keep stateful signing disabled until rollback, duplicate requests and power loss have a tested reserve-before-sign strategy. A lost response gives no evidence that a leaf remains unused.
3. Export one PSBT from the pinned BDK branch and retain its exact serialized fields. Can Kern round-trip the proprietary records without altering the chosen spend or authorizing another path?
