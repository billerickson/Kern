# What happens when you tap Sign?

The most revealing word on Kern's review screen is **unverified**. It sits beside the input amount. The signer can check the arithmetic, construct a transaction and verify its own signature. It still needs someone with a view of the chain to check that the coins are there.

These screens follow one disposable spend in the Lab 0.2 simulator. The 815 ms signing time was measured on the host computer. We still need a measurement from the ESP32-P4.

<div class="screens pair walkthrough"><img alt="Review test spend showing 100,000 sats in, a 2,000 sat fee and 98,000 sats sent" src="screens/review.png"><img alt="Saved SIGNED.TX showing a locally verified signature and a 5,964-byte transaction" src="screens/signed.png"></div>

## What crossed the air gap?

Kern had already created a temporary key and displayed a receive address. The host put a small file called <code>REQUEST.BIN</code> on the microSD card. It occupied just 120 bytes.

Those bytes identify an earlier transaction and one of its outputs, state the amount and fee, and specify where the spend comes from and where it goes. Kern checks that the source matches the current session. The [file layout](port.html#the-120-byte-request) gives the host no field for a precomputed message to sign. Kern computes that message itself.

The screen shows output index 0 and an input of 100,000 test sats. Subtract the 2,000-sat fee and the recipient gets 98,000. That accounts for everything. This experiment has one recipient and no change output. The signer can do that subtraction even if the host supplied the wrong input amount. That is why we also [check the original output on a node](start.html#2-check-the-network-and-fund-once).

## Which request gets signed?

There is a gap between reading the card and tapping the button. What if the contents change during that gap?

In a separate simulator test, the screen showed **output 5**. We changed the request on the simulated card to **output 4** while the review screen was open. Kern signed the copy it had already shown. The test verified the signature for output 5 and reconstructed the entire exported transaction. All 5,964 bytes matched.

We also tapped **Cancel** before signing in that test. The signer had been called zero times and there was no signed file. These checks ran twice in a fresh Debug simulator build. The [session test](https://github.com/billerickson/Kern/blob/19ea6736c54466acab5b4d2df6d5f99606d1a72e/lab/ui/test/session.c) uses a synthetic input, separate from the transaction pictured above.

## Why did 120 bytes turn into 5,964?

The request is a set of instructions. The return file is a complete transaction. After approval, [Kern's worker](https://github.com/billerickson/Kern/blob/19ea6736c54466acab5b4d2df6d5f99606d1a72e/lab/ui/lab_page.c#L238-L276) computes the digest, signs it, verifies the signature locally and assembles the transaction.

The signature alone takes **5,777 bytes**. The other 187 bytes cover the transaction, script, proof of the chosen script path and the fields needed to parse them. That large signature explains why we were interested in a [548-byte alternative](order.html).

## Does Retry save sign again?

We put an existing file in the way of the export. Kern left it intact. Once the test removed that file and tapped **Retry save**, the transaction appeared. We counted calls to the signing function across both attempts. The total stayed at **one**.

That distinction matters when designing a signer with one-time signing leaves. A second attempt to save a file should have no reason to consume another signing opportunity. This particular test used the stateless signer and kept the session alive throughout.

## What does “Saved” prove?

It means the local verification and file write with immediate readback succeeded. The host still needs to check the transaction against the original request, and the node needs to evaluate it against its own chain.

For the pictured spend, the [private node](replay.html) rejected a copy with one signature bit changed, accepted the original and mined it locally. Physical card removal, ESP32-P4 signing time and public network relay remain open. The [hands-on guide](start.html) separates those checks so a board tester can tell us exactly how far they got.
