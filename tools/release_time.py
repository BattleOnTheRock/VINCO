"""The time a version comes out: written into menu/release_time.h before that version is built. The test reports are open for 7 days from then on.
No network in here.

Usage: python -I tools/release_time.py 2026-12-25T18:00:00Z --channel preview    the time in UTC; preview or stable, as the version is meant
       python -I tools/release_time.py --clear                                    back to none: this build sends nothing
       python -I tools/release_time.py --show

The release gate (tools/release_gate.py --version) and tools/make_release.py read it, too, with the functions below. The server gets the same time with
server/test-reports/open_version.py, and server/test-reports/check_server.py asks it.
"""
import argparse
import datetime
import json
import pathlib
import re
import sys

FORM = "%Y-%m-%dT%H:%M:%SZ"
OPEN_FOR = datetime.timedelta(days=7)  # as kOpenFor in menu/test_reports.h and OPEN_FOR in server/test-reports/reports.mjs
PROOF = "package/test-reports-open.json"  # what check_server.py leaves when the server has said yes; package/ is never committed
PROOF_AGE = datetime.timedelta(hours=24)


def utc_now():
    return datetime.datetime.now(datetime.timezone.utc)


def moment(text):
    """The time, or None when it is not written exactly like 2026-12-25T18:00:00Z."""
    try:
        t = datetime.datetime.strptime(text, FORM)
    except (TypeError, ValueError):
        return None
    return t.replace(tzinfo=datetime.timezone.utc) if t.strftime(FORM) == text else None


def constant(root, name, file):
    m = re.search(rf'\b{name}\[\] = "([^"\n]*)";', (root / file).read_text(encoding="utf-8"))
    if not m:
        sys.exit(f"{file} has no {name}")
    return m[1]


def address(root):
    """Where the reports of this source go; "" when it has none: then the feature is off."""
    return constant(root, "kAddress", "menu/test_reports.h") if (root / "menu/test_reports.h").exists() else ""


def stage(root):
    return constant(root, "kReleaseStage", "menu/compat.h")


def channel(root):
    return "preview" if stage(root) else "stable"


def version_id(root):
    """As vhreports::versionId in menu/test_reports.h: "1.0.0-preview-alpha", for a finished release "1.0.0"."""
    number = re.search(r"^project\(VINCO VERSION (\d+\.\d+\.\d+)[ )]", (root / "CMakeLists.txt").read_text(encoding="utf-8"), re.M)[1]
    return number + ("-" + stage(root).lower().replace(" ", "-") if stage(root) else "")


def said(root):
    """(time, version, channel) as they stand in menu/release_time.h."""
    return tuple(constant(root, n, "menu/release_time.h") for n in ("kReleasedAt", "kReleasedFor", "kReleasedChannel"))


def problems(root, now=None):
    """Why a release with test reports must not go out like this; [] when it may, and when the source has no address for them."""
    if not address(root):
        return []
    now = now or utc_now()
    at, version, meant = said(root)
    out = [] if address(root).startswith("https://") else ["the address does not begin with https://"]
    if not at:
        return out + ["the release time is missing: tools/release_time.py writes it, then build again"]
    if not moment(at):
        out.append(f'the release time "{at}" is not written like 2026-12-25T18:00:00Z')
    elif now - moment(at) >= OPEN_FOR:
        out.append(f"the release time {at} is 7 days ago or more: this build would be locked from the start")
    elif moment(at) - now > OPEN_FOR:
        out.append(f"the release time {at} is more than 7 days ahead")
    if version != version_id(root):
        out.append(f'the release time was written for "{version}", but this is "{version_id(root)}"')
    if meant != channel(root):
        out.append(f'the version is meant for the channel "{meant}", but kReleaseStage in menu/compat.h makes it "{channel(root)}"')
    return out


def proof(root, now):
    """What check_server.py writes after a yes of the server."""
    return {"version": version_id(root), "opened": said(root)[0], "address": address(root), "asked": now.strftime(FORM)}


def proof_problems(root, now=None):
    """Has the server said yes to exactly this version, with this address, in the last 24 hours?"""
    now = now or utc_now()
    try:
        there = json.loads((root / PROOF).read_text(encoding="utf-8"))
        asked = moment(there["asked"])
        fits = {**there, "asked": ""} == {**proof(root, now), "asked": ""}
    except (OSError, ValueError, KeyError, TypeError):
        return ["nobody has asked the server yet whether this version is open"]
    if not fits:
        return ["the server was asked about another version, time or address"]
    if not asked or not datetime.timedelta(0) <= now - asked <= PROOF_AGE:
        return ["the server was asked more than 24 hours ago"]
    return []


def write(root, at, version, meant):
    page = root / "menu/release_time.h"
    text = page.read_text(encoding="utf-8")
    for name, value in (("kReleasedAt", at), ("kReleasedFor", version), ("kReleasedChannel", meant)):
        text, n = re.subn(rf'(\b{name}\[\] = ")[^"\n]*(";)', lambda m: m[1] + value + m[2], text)
        if n != 1:
            sys.exit(f"menu/release_time.h has no {name}")
    page.write_text(text, encoding="utf-8", newline="\n")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("time", nargs="?")
    ap.add_argument("--channel", choices=("preview", "stable"))
    ap.add_argument("--clear", action="store_true")
    ap.add_argument("--show", action="store_true")
    ap.add_argument("--root", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parent.parent)
    args = ap.parse_args()
    if args.clear + args.show + bool(args.time) != 1:
        sys.exit("one of: a time, --clear, --show")
    if args.clear:
        write(args.root, "", "", "")
    if args.time:
        when = moment(args.time)
        if not when:
            sys.exit("the time is written like 2026-12-25T18:00:00Z, in UTC")
        if abs(when - utc_now()) >= OPEN_FOR:
            sys.exit("that is 7 days or more from now: is it the right date?")
        if args.channel != channel(args.root):
            sys.exit(f"--channel: kReleaseStage in menu/compat.h makes this version {channel(args.root)}. Say --channel {channel(args.root)}, or change it there first")
        write(args.root, args.time, version_id(args.root), args.channel)
    at, version, meant = said(args.root)
    print(f"{version} ({meant}) comes out at {at}. Build it now" if at else "no release time: this build sends no test reports")


if __name__ == "__main__":
    main()
