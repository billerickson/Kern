# What was already in Kern?

On 12 December 2026 we found **one relevant implementation** across [Kern’s public branches](https://github.com/odudex/Kern/branches) and [direct forks](https://github.com/odudex/Kern/forks). It measures SLH-DSA-SHA2-128s. No matching SHRINCS transaction signer surfaced.

## One experiment in four repositories

The [quantum-benchmark branch](https://github.com/odudex/Kern/tree/7190889a2f5c7f1e4a4e08dd350402179bc06242) and branches in kkdao/Kern, Jdelg718/Kern and FractalEncrypt/Kern all point to the same commit. Counting copies as independent implementations would overstate the evidence.

[The benchmark notes](https://github.com/odudex/Kern/blob/7190889a2f5c7f1e4a4e08dd350402179bc06242/docs/pq-benchmark.md) describe a 4B board, a fixed message and a software SHA-256 path. The harness checks known answers before reporting timing. That separation is useful. The parameter set, signature size, board and display workload differ from this experiment. Its seconds cannot predict our wall time.

| Observation | Decision for this lab | Remaining check |
| --- | --- | --- |
| A 32-bit cycle count can wrap multiple times during a long signature. | Use elapsed microseconds from a 64-bit timer and display milliseconds. | Compare a cold run with repeated runs while the display is active. |
| Internal stack allocation failed in a benchmark run. | Keep large signatures off the UI stack, request a 24 KiB worker and report unused stack. Abort cleanly on allocation failure. | Measure actual internal RAM on the 4.3. The benchmark's PSRAM fallback needs separate review for keys. |
| The SHA implementation copies midstates and manipulates blocks directly. | Start from a portable single-core path with known answers. | Measure the effect of a hardware backend on latency, memory and shared peripheral contention. |

## Reproduce the survey

The [branch inventory](branches.json) captures 190 branches across upstream and 38 accessible forks, or 175 distinct heads, excluding this fork. One other listed fork, orbisai0security/Kern, returned HTTP 404 on branch enumeration. The upstream pull request list included 220 open and closed entries. No matching PR title or description surfaced.

1. Page through GitHub REST endpoints for the upstream forks and each repository’s branches. Page through upstream pulls with `state=all`. Record the date and all head IDs.
2. Fetch missing objects from the public fork network into a separate bare repository. Search the nonbinary tracked files at each head with `git grep -IilE` and reachable commit messages with `git log -i --extended-regexp --grep`.
3. Use the expression below. Check relevant paths and shared commit IDs manually. Repeat against new heads before assuming the result is current.

```text
shrincs|p2mr|post.quantum|slh.dsa|slhdsa|sphincs|hash.based sign|wots\+|hashcover
```

Private repositories, deleted branches, unindexed forks of forks, unlabelled code and unexpanded submodule contents remain outside this result. The [SeedSigner prototype](seed.html) supplies a working SHRINCS starting point. [Issue 5](https://github.com/billerickson/Kern/issues/5) tracks whether the port fits real hardware.
