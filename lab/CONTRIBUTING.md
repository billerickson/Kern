# Working on the fork

Use a single question per issue. Name the artifact and commit, prediction, disproof condition, broken-test control and scope before running. Link the smallest rerun, observed output, contrary evidence, decision and next question in the PR. Keep hardware and public network checks separate from local observations. Never include private inputs. Publish here only. The formal Review project is separate.

## Provenance

End every issue and PR with this section, filling the fields with the actual values for that work. Use the active protocol version. If a field cannot be established, investigate before publication. List model and contribution for each participating agent, or use `none`. A second automated run does not imply operator review.

```md
## Agent declaration
- tool: <tool>
- model: <model>
- autonomy: <mode>
- operator_reviewed: <yes or no>
- protocol_version: <version>
- subagents: <model and roles or none>
```

Run `python3 lab/declarations.py /path/to/body.md` before submitting. Run `python3 lab/declarations.py` with authenticated GitHub CLI access after publication. The latter checks open and closed issues including PRs on billerickson/Kern. It only reads. Check attribution against the actual session separately. This validates the local format and cannot certify authorship or review.
