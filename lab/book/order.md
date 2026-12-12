# Do the small signatures have to go first?

On the third spend, the signer had one small signature left. We deliberately chose the large one. The interesting moment came on spend four. **Could we still use the last small signature?**

Yes. A private node accepted it and mined it. Then it mined two more large signatures from the same address. We repeated the whole sequence with a fresh key and got the same result.

## Why we tried the expensive option

Our experimental U1 key has two ways to sign. The compact, stateful path uses one of two one-time signing leaves. A leaf is a signing opportunity the device must keep track of. The larger, stateless path needs the secret key but does not draw from that pair. Both paths use the same public key.

Our [first experiment](compact.html) used both small signatures immediately. It showed that the large one worked afterward. That left a practical question open. Can a signer use the stateless path today and still have both compact opportunities later in the same session?

To find out, we sent a single test output back to the same address six times. Each spend paid a fee and created the output for the next one. Each had a different message to sign. Only a private test chain was involved. **Lab 0.2 on the device offers stateless signing only.**

## Follow the six spends

We started with 100,000 test sats. Open a spend to follow the amount, signature size and model state in the [first run](https://github.com/billerickson/Kern/blob/9878ce92dea69b1d9d87ab8207cbee5fde7573c7/lab/stateful/regtest/results/mixed-first.json). The counter names the next reservation. Counter 0 uses leaf 1, then counter 1 uses leaf 0.

<!-- mixed-spends -->

The first and third spends left the counter where they found it. Spends two and four used one leaf each. Before both remaining spends, the model refused a compact request. The experiment then explicitly requested a stateless signature each time.

## What the counter alone cannot tell us

The stateless signing function never receives the model's counter. Seeing the same number afterward would have been easy. The stronger evidence came when the compact signer actually used the remaining leaf and the node checked the result.

For every spend we gave the node a copy with a changed signature first. All twelve changed copies across both runs failed with **Invalid SHRINCS signature**. The node mined all twelve originals. A separate check caught a deliberately swapped pair of leaf labels in a copy of the report, even though the fees still added up.

## When might the choice matter?

At our fixed rate of two test sats per virtual byte, each compact spend cost 510 sats and each stateless spend cost 3,124. Together they cost **13,516 test sats**. Six stateless spends of the same shape would cost 18,744. That second figure is arithmetic. We did not run a third chain for it.

At a constant rate, moving the two discounts around would make no difference to the total. At different rates it could. For example, saving 1,307 virtual bytes would save 1,307 sats at one sat per virtual byte and 6,535 at five. Those are illustrative rates. The experiment makes no prediction about future fees.

## The question a wallet still has to answer

The host kept one session alive throughout. Every spend had a known starting state. A device that restarts with an earlier counter faces a different question. Has the corresponding leaf already been used? A successful transaction cannot settle that from the counter alone.

That is why [recovery remains open](https://github.com/billerickson/Kern/issues/19). These runs support a choice of signing order within one live session. They give us no reason to enable stateful resume on a board.

[Read the original prediction](https://github.com/billerickson/Kern/issues/31), [inspect the second run](https://github.com/billerickson/Kern/blob/9878ce92dea69b1d9d87ab8207cbee5fde7573c7/lab/stateful/regtest/results/mixed-repeat.json) or [repeat the experiment](https://github.com/billerickson/Kern/tree/master/lab/stateful/regtest#k14--change-the-order).
