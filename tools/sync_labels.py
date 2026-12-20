"""Create or update the issue labels listed in .github/labels.yml on GitHub (needs the GitHub CLI, gh, signed in).

Usage: python -I tools/sync_labels.py --repo OWNER/NAME [--dry-run]
Labels that are not in the file are left alone.
"""
import argparse
import pathlib
import re
import subprocess

ROOT = pathlib.Path(__file__).resolve().parent.parent


def labels():
    out = []
    for line in (ROOT / ".github" / "labels.yml").read_text(encoding="utf-8").splitlines():
        m = re.match(r'- \{name: "?([^",]+)"?, color: (\w+), description: (.+)\}$', line.strip())
        if m:
            out.append((m.group(1), m.group(2), m.group(3)))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--repo", required=True)
    ap.add_argument("--dry-run", action="store_true")
    args = ap.parse_args()
    for name, color, desc in labels():
        cmd = ["gh", "label", "create", name, "--repo", args.repo, "--color", color, "--description", desc, "--force"]
        print(" ".join(cmd) if args.dry_run else f"label: {name}")
        if not args.dry_run:
            subprocess.run(cmd, check=True)


if __name__ == "__main__":
    main()
