"""Prepares opening a version on the server: the entry for VERSIONS, with exactly the time that is built into that version. It never goes online.

Usage: python -I server/test-reports/open_version.py                      shows what would change (nothing is written)
       python -I server/test-reports/open_version.py --write              ... and writes it into wrangler.jsonc beside this script
       ... --close 1.0.0-preview-alpha [--write]     closes a version early, for good
       ... --switch on|off [--write]                 the master switch: off stops everything

wrangler.jsonc is your copy of wrangler.example.jsonc. Afterwards it has to be put online (OPERATING.md), then ask with check_server.py.
A version that is there with another time, or closed, is not opened again: no version has more than its 7 days.
"""
import argparse
import importlib.util
import json
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent


def release_time(root):
    spec = importlib.util.spec_from_file_location("release_time", root / "tools" / "release_time.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def value(text, name):
    """The text of "NAME": "..." in the settings, and where it stands."""
    found = list(re.finditer(rf'"{name}"\s*:\s*("(?:[^"\\\n]|\\.)*")', text))
    if len(found) != 1:
        sys.exit(f'the settings need "{name}": "..." exactly once')
    return json.loads(found[0][1]), found[0].span(1)


def put(text, name, new):
    a, b = value(text, name)[1]
    return text[:a] + json.dumps(new) + text[b:]


def main():
    sys.dont_write_bytecode = True
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--write", action="store_true")
    what = ap.add_mutually_exclusive_group()
    what.add_argument("--close", metavar="VERSION")
    what.add_argument("--switch", choices=("on", "off"))
    ap.add_argument("--settings", type=pathlib.Path, default=HERE / "wrangler.jsonc")
    ap.add_argument("--root", type=pathlib.Path, default=HERE.parent.parent)
    args = ap.parse_args()
    there = args.settings.exists()
    if args.write and not there:
        sys.exit(f"{args.settings.name} is missing: copy wrangler.example.jsonc to it first")
    text = (args.settings if there else HERE / "wrangler.example.jsonc").read_text(encoding="utf-8")
    if args.switch:  # works with broken VERSIONS, too: stopping must always be possible
        text = put(text, "SWITCH", args.switch)
    else:
        try:
            versions = json.loads(value(text, "VERSIONS")[0])
            if not isinstance(versions, dict) or not all(isinstance(v, dict) for v in versions.values()):
                raise ValueError
        except ValueError:
            sys.exit("VERSIONS in the settings is broken: the server keeps everything closed. Repair it first")
        if args.close:
            if args.close not in versions:
                sys.exit(f"{args.close} is not in VERSIONS: it is closed already")
            versions[args.close]["closed"] = True
        else:
            rt = release_time(args.root)
            if not rt.address(args.root):
                sys.exit("this source has no address for test reports: there is nothing to open")
            if wrong := rt.problems(args.root):
                sys.exit("not opened: " + "; ".join(wrong))
            name, at = rt.version_id(args.root), rt.said(args.root)[0]
            old = versions.get(name)
            if old is not None and old != {"opened": at}:
                sys.exit(f"not opened: {name} is there already as {json.dumps(old)}. A version is opened once. Another time needs another version number")
            versions[name] = {"opened": at}
        text = put(text, "VERSIONS", json.dumps(versions))
    print(f'SWITCH    {value(text, "SWITCH")[0]}\nVERSIONS  {value(text, "VERSIONS")[0]}')
    if value(text, "SWITCH")[0] != "on":
        print("note: the master switch is not on, so no version is open")
    if re.search(r'^\s*"kv_namespaces"', text, re.M):
        print("note: these settings are from before the fault reports. Take the line with kv_namespaces out, the server has no use for it any more (OPERATING.md)")
    if args.write:
        args.settings.write_text(text, encoding="utf-8", newline="\n")
        print(f"written into {args.settings.name}. Not online yet: OPERATING.md says how")
    else:
        print("only shown, nothing was written (--write)")


if __name__ == "__main__":
    main()
