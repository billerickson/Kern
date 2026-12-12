# K13 · One program, three private spends

12 December 2026 · [Issue 21](https://github.com/billerickson/Kern/issues/21) · Base 92594f83a061c03fd3c059328842dfd7263e78b9

**Decision.** Can the checked-in reservation model, host fixture and lab codec work together on the pinned private node? Keep all stateful code off the device. Use the committed in-memory model only. This experiment cannot support any assertion about persistence or SDK behavior.

**Prediction.** Starting with a new disposable U1 key, make three successive self-spends to one fixed program. The first two callbacks must enter only after a matching committed successor (01 then X), use counters 0 then 1, and encode leaf indices 1 then 0. The third compact request must refuse callback entry. Only after two acknowledged spends and confirmed exhaustion may the experiment independently request a stateless spend. Expect 548, 548 and 5,777 signature bytes. For one input and one output expect 735, 735 and 5,964 raw bytes and 255, 255 and 1,562 virtual bytes. Compare at an intended 2 test sats per virtual byte.

**Alternative.** A valid primitive might fail under actual script or relay rules. An apparent success could also be a node accepting a spend without checking its signature. Test a changed signature before each original, require a signature-specific rejection and compare txid, wtxid, script, input, amount, fee, weight, vsize and inclusion. Require the C digest to agree with the Python encoder. Stop on any mismatch, timeout or failed acknowledgment. Never repeat a reservation. An ambiguous failure cannot trigger the exhaustion fallback.

**Controls.** Verify the signer's original callback sees a complete model record with nothing pending. Use a separate synthetic identifier for a refusal control and demand zero callback entries and no fallback. A missing node, mismatched artifact hash, different chain, uncontrolled network, unexpected input or reused test identity invalidates the run. Repeat from a new private chain and new generated key. Save only public test observations.
