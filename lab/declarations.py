"""Check draft files or every issue and PR in Bill's fork. Read only."""
import argparse
import json
from pathlib import Path
import subprocess

FIELDS = ("tool", "model", "autonomy", "operator_reviewed", "protocol_version", "subagents")
HEADING = "## Agent declaration"


def audit(body):
    lines = (body or "").strip().splitlines()
    if lines.count(HEADING) != 1:
        raise ValueError("expected one Agent declaration")
    section = lines[lines.index(HEADING) + 1:]
    if len(section) != len(FIELDS):
        raise ValueError("end with the six declaration fields")
    for field, line in zip(FIELDS, section):
        prefix = f"- {field}: "
        value = line[len(prefix):].strip()
        if not line.startswith(prefix) or value.lower() in ("", "todo", "tbd", "?") or "<" in value:
            raise ValueError(f"missing or unfinished {field}")
        if field == "operator_reviewed" and value not in ("yes", "no"):
            raise ValueError("expected yes or no for operator_reviewed")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("drafts", nargs="*", type=Path)
    args = cli.parse_args()
    if args.drafts:
        bodies = {str(file): file.read_text() for file in args.drafts}
    else:
        pages = json.loads(subprocess.check_output([
            "gh", "api", "--paginate", "--slurp",
            "repos/billerickson/Kern/issues?state=all&per_page=100",
        ]))
        rows = [item for page in pages for item in page]
        prs = sum("pull_request" in row for row in rows)
        bodies = {f"#{row['number']}": row["body"] for row in rows}
        if not rows or len(bodies) != len(rows):
            raise SystemExit("empty or duplicate API result")
        print(f"{len(rows)-prs} issues, {prs} PRs")
    failed = False
    for name, body in bodies.items():
        try:
            audit(body)
        except ValueError as exc:
            print(name, exc)
            failed = True
    if failed:
        raise SystemExit(1)
    print(f"PASS {len(bodies)} declarations")


if __name__ == "__main__":
    main()
