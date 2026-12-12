# Sign a disposable test spend

**Test coins only.** The lab creates a fresh key in RAM. It cannot restore funds after power loss, session lock or exit. Only use a clean test board. Do not load a wallet, enter a mnemonic or provision a PIN. No network, USB signing, QR transfer, change or persistent state is involved.

[Boot the matching image](build.html) or [start with the simulator](replay.html). You need a clean FAT32 microSD card, Python 3 on the host, a synced [SHRINCSnet node](network.html#identify-the-chain) and a destination `tb1z` address from a separate test wallet. Keep the device powered and the session active while waiting. The steps below describe the intended hardware run. The completed run used the simulator and private regtest.

## 1 · Create a test key

At the initial Kern disclaimer select **I understand**. From login choose **SHRINCSnet lab**, check for **Lab 0.2 / U1** and tap **Create test key**. Check the complete receive address on screen. Tap **Save address**. Move the card to the host. The device refuses to overwrite an existing file.

<div class="screens"><img alt="Kern login with the experimental lab entry" src="screens/menu.png"><img alt="Disposable key warning with Create test key" src="screens/welcome.png"><img alt="Example test receive address and Save address control" src="screens/receive.png"></div>

*Actual simulator screens. Never fund an address from a screenshot. Timings are host measurements.*

## 2 · Check the network and fund once

Use the [node setup](network.html) and the [network operator's guide](https://shrincsnet.com/llms-full.txt). Use a separate node data directory. Check the challenge, activation and height-one hash. The `tb` prefix and genesis alone cannot identify the signet. Stop on disagreement.

In Bash set CARD to the mounted card and DATADIR to the configured node directory. Use the matching bitcoin-cli. The example assumes both paths are set in your shell. Run the commands in the [release checkout](https://github.com/billerickson/Kern/tree/shrincs-lab-0.2).

```bash
git clone --branch shrincs-lab-0.2 https://github.com/billerickson/Kern.git kern-test
cd kern-test
: "${CARD:?Set CARD to the mounted card}" "${DATADIR:?Set DATADIR to the SHRINCSnet data directory}"
node=(bitcoin-cli -signet -datadir="$DATADIR")
"${node[@]}" getblockchaininfo
"${node[@]}" getblockhash 1
cat "$CARD/RECEIVE.TXT"
```

Compare every character to the screen. Request a small amount at the [faucet](https://faucet.shrincsnet.com/). Wait for confirmation. Find the exact transaction ID, zero-based output index and integer value in sats. The [explorer](https://mempool.shrincsnet.com/) can show these publicly. Querying an address discloses it to the service.

```bash
curl -fsS "https://mempool.shrincsnet.com/api/address/$(cat "$CARD/RECEIVE.TXT")/utxo"
read -rp 'Funding txid: ' TXID
read -rp 'Output index: ' VOUT
"${node[@]}" gettxout "$TXID" "$VOUT"
```

Stop if the output is spent, missing, unconfirmed or belongs to another address. Node RPC values are denominated in BTC. The explorer UTXO endpoint uses sats. One BTC equals 100,000,000 sats. Verify the conversion and script. The offline device cannot authenticate the amount.

## 3 · Prepare one output

Enter the actual prevout amount in sats, an absolute fee, and a separate disposable P2MR destination you control. Use a fee appropriate to current relay policy. At 1,562 vB, a fee of 2,000 sats would be about 1.28 sat/vB. The entire remainder goes to this one output. Sending back to this session leaves the coins inaccessible once the key is gone.

```bash
read -rp 'Input sats: ' AMOUNT
read -rp 'Fee in sats: ' FEE
read -rp 'Destination tb1z address: ' DEST
python3 lab/coordinator.py "$CARD" request "$TXID" "$VOUT" "$AMOUNT" "$FEE" "$DEST"
```

The coordinator validates Bech32m and creates a 120-byte `REQUEST.BIN`. It refuses stale files. Safely eject and return the card to Kern. Never edit binary fields by hand.

## 4 · Cancel, review and sign

Choose **Read request**. Independently check the complete transaction ID, output index, amount, fee, send value and destination. Choose **Cancel** once. No signed file should appear. Read it again and confirm every field before tapping **Sign test spend**. The signer reuses the reviewed copy in RAM. The device should show **Saved SIGNED.TX**. A retry after a failed write reuses the signed bytes. If a partial file exists, archive it outside the card first.

<div class="screens pair"><img alt="Review with full input, destination and Cancel and Sign controls" src="screens/review.png"><img alt="Successful simulated export of a 5964-byte transaction" src="screens/signed.png"></div>

## 5 · Verify before any relay

Move the card to the host. Confirm its mount path. The inspector emits transaction hex on stdout and a summary on stderr. It checks all surrounding fields but cannot validate the signature or determine whether an input is spendable.

```bash
python3 lab/coordinator.py "$CARD" inspect > spend.hex &&
  "${node[@]}" decoderawtransaction "$(cat spend.hex)" &&
  "${node[@]}" testmempoolaccept "[\"$(cat spend.hex)\"]"
```

Compare the transaction to the reviewed destination and amounts. Expect `allowed: true` and 1,562 vB. On failure preserve the rejection, inspect the chain and prevout, and stop. Only if you intend to make this particular test transaction public and the checks passed, run the following separately.

```bash
"${node[@]}" sendrawtransaction "$(cat spend.hex)"
```

Record the txid and wtxid. Check for inclusion on the explorer. Archive the three files privately, clear them from the card and use **Done → Exit and wipe key → Wipe and exit** after the session. [Report the outcome](queue.html) without secrets. Public signet validation remains [open](https://github.com/billerickson/Kern/issues/7).
