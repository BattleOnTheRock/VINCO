"""Asks the server of the test reports whether it does what it should. This is the one step of a release that goes online for them: neither the release
gate nor GitHub's check of a push does. The workflow that makes the package, started by hand, runs this program. It asks the address that is built into this version, and sends nothing but version names.

Usage: python -I server/test-reports/check_server.py             before the release: this version is open, an invented one is refused
       python -I server/test-reports/check_server.py --after     after the 7 days: this version is locked for good

After a yes it leaves package/test-reports-open.json, without which tools/make_release.py makes no package. When READ_SECRET is set in the
environment, it also looks whether the numbers of this version can be read with it, and says how many faults there are. The secret is taken from
nowhere else and is never shown.
"""
import argparse
import http.client
import json
import os
import pathlib
import re
import sys
import urllib.error
import urllib.request

sys.dont_write_bytecode = True
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from open_version import HERE, release_time  # noqa: E402

INVENTED = "0.0.1-invented"


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *_):
        return None


def fetch(address, way, secret="", most=1 << 21):
    """(status, bytes); status 0 when nobody answers. It stops reading after MOST bytes."""
    request = urllib.request.Request(address.rstrip("/") + way, headers={"User-Agent": "VINCO-test-reports"} | ({"Authorization": "Bearer " + secret} if secret else {}))
    try:
        with urllib.request.build_opener(NoRedirect).open(request, timeout=15) as r:
            return r.status, r.read(most)
    except urllib.error.HTTPError as e:
        return e.code, e.read(1 << 21)
    except (OSError, ValueError, http.client.HTTPException):
        return 0, b""


def ask(address, way, secret="", most=1 << 21):
    """(status, answer); an answer that is not one of our server is {}."""
    status, body = fetch(address, way, secret, most)
    try:
        answer = json.loads(body)
        return status, answer if isinstance(answer, dict) else {}
    except (ValueError, RecursionError):  # RecursionError: brackets a thousand deep
        return status, {}


def plain(value, most=80):
    """A word of the server for this window: plain letters only and not long. Whoever answers at that address could send signs that clear the
    screen, move the cursor or rewrite the lines above."""
    return re.sub(r"[^ -~]", "?", value if isinstance(value, str) else "")[:most]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--after", action="store_true")
    ap.add_argument("--root", type=pathlib.Path, default=HERE.parent.parent)
    ap.add_argument("--local", metavar="PORT", type=int, help="a test: ask 127.0.0.1 instead; leaves no proof for a release")
    args = ap.parse_args()
    rt = release_time(args.root)
    if not rt.address(args.root):
        sys.exit("this source has no address for test reports: the feature is off, there is nobody to ask")
    address = f"http://127.0.0.1:{args.local}" if args.local else rt.address(args.root)
    if not args.local and not address.startswith("https://"):
        sys.exit("the address does not begin with https://")
    file, bad = args.root / rt.PROOF, []
    if not args.after:
        file.unlink(missing_ok=True)  # an old yes does not outlive a new no
        bad += rt.problems(args.root)

    def expect(what, ok, got):
        print(f"{'ok  ' if ok else 'FAIL'}  {what}" + ("" if ok else f": the server said {got[0] or 'nothing'} {plain(got[1].get('why'))}"))
        if not ok:
            bad.append(what)

    version = rt.version_id(args.root)
    got = ask(address, "/v1/open/" + version)
    if args.after:
        expect(f"{version} is locked for good", got[0] == 200 and got[1].get("version") == version and got[1].get("open") is False and got[1].get("why") == "over", got)
    else:
        expect(f"{version} is open", got[0] == 200 and got[1].get("ok") is True and got[1].get("version") == version and got[1].get("open") is True, got)
    got = ask(address, "/v1/open/" + INVENTED)
    expect("an invented version is refused", got[0] == 200 and got[1].get("version") == INVENTED and got[1].get("open") is False, got)
    way = "/v1/faults?version=" + version
    got = ask(address, way)
    expect("without the secret nobody can read", got[0] == 401, got)  # 404: the program before the fault reports still runs there
    if secret := os.environ.get("READ_SECRET", ""):
        got = ask(address, way, secret, 48 << 20)
        good = got[0] == 200 and got[1].get("version") == version and isinstance(got[1].get("faults"), list)
        expect("with the secret the numbers can be read", good, got)
        if good:
            print(f"      faults of {version} so far: {len(got[1]['faults'])}")
    else:
        print("      READ_SECRET is not set: not looked whether the numbers can be read")
    if bad:
        sys.exit("check_server: FAIL: " + "; ".join(bad))
    if not args.after and not args.local:
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(json.dumps(rt.proof(args.root, rt.utc_now())) + "\n", encoding="utf-8")
        print(f"      written: {rt.PROOF}, good for 24 hours")
    print("check_server: PASS")


if __name__ == "__main__":
    main()
