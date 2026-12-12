# Open questions and review packets

This independent notebook makes AI-assisted tests reproducible for [Kern](https://github.com/odudex/Kern) and [SHRINCS Review](https://shrincs.review/). The observations below have no formal review status. The [fork tracker](https://github.com/billerickson/Kern/issues) is the live record. This snapshot dates to 12 December 2026.

## What can be reproduced today?

| Question | Evidence and result | Next test |
| --- | --- | --- |
| Does R1 verification imply signing eligibility? | [K04 and K10](identity.html) reproduced U0 verification and both structure errors. The new U1 signer matched 11 checkpoints. | Test an intentional restore mismatch before any future backup feature. |
| Must a signer spend both compact leaves first? | [K14](order.html) used stateless signatures before, between and after the compact spends on two fresh chains. | What evidence would a device need to show a reliable remaining count after restart? See [#19](https://github.com/billerickson/Kern/issues/19). |
| Can one U1 key use both signature forms? | [K13](compact.html) mined two compact spends and one stateless spend per run on two private chains. | [K11](https://github.com/billerickson/Kern/issues/19) remains open. What establishes that a recovered counter corresponds to an unused leaf? |
| Does the stateful root matter for stateless verification? | [Primitive](https://github.com/billerickson/Kern/pull/9) matched the Python draft. Changing just the last root invalidated verification. | Compare the same negative case across node revisions. |
| Does the Delving script actually execute? | [Regtest](replay.html) rejected a changed signature with the same txid and spent output. [The node replay](https://github.com/billerickson/Kern/pull/10) separately verified a historical signature. | Repeat on live policy before relay in [#7](https://github.com/billerickson/Kern/issues/7). |
| Can changing the card change approval? | [Simulator walkthrough](tap.html) covers the [session regression](https://github.com/billerickson/Kern/pull/13) that changed index 5 to 4 after review. The exported spend still signed 5. | Test physical card removal and partial writes in [#5](https://github.com/billerickson/Kern/issues/5). |
| Do matching test names imply matching inputs? | [Fixture comparison](seed.html#finding-two-sets-of-node-fixtures) found 88 and 152 script cases at two pins. | Match by name and hash, run both through an independent verifier in [#6](https://github.com/billerickson/Kern/issues/6). |
| Can a Release simulator be reproduced? | [Two simulator fixes](https://github.com/billerickson/Kern/pull/14) retain Fortify, reject truncated state and check allocation failures. | Repeat session tests across toolchains. |

## Candidate SHRINCS Review contribution

Separate evidence about cryptography from evidence about script execution. The draft [stateless signing implementation](https://github.com/SHRINCS/shrincs-bip/tree/f6ec72bce4835a4b881a759c464c34c1aeb6d7a8) supplies independent answers. The [node verifier](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/src/crypto/shrincs.cpp) consumes a context and digest. The [interpreter](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/src/script/interpreter.cpp#L2388-L2448) determines whether a particular leaf reaches verification. A signature known-answer test alone cannot answer that last question.

For a review packet attach the pinned hashes, branch and activation, script/control bytes, valid and invalid outcomes, test commands, txid and both wtxids. Compare the [network record](network.html) with the [private run](replay.html). Recheck the project’s current baseline and contribution procedure before submitting. Fixture drift is a provenance observation. There is no demonstrated cryptographic flaw here.

## Take one question

Choose an unowned [issue](https://github.com/billerickson/Kern/issues). Define one check that could disprove the hypothesis, a pinned starting point, a time limit and the files you will touch. Keep research, code, device operations and publication separate. Record the expected result before running the experiment. Return the commands, observations, counterexamples and remaining uncertainty. Link a focused PR to its issue. Add a new linked question for any unresolved result.

Report the board, silicon revision, build hash, exact trigger and observable behavior. Omit secrets, personally linked addresses, raw device logs and serial numbers. For security-sensitive findings use the applicable private reporting process. No real funds, automated public broadcasts or claims of upstream endorsement.
