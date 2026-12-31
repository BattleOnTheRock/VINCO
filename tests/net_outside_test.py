#!/usr/bin/env python3
"""What reaches out of the game, and what reaches in: every place of the source that opens a connection, hands something to the Windows shell,
starts a program or loads a library is named here. A new one makes this test fail, so that somebody looks at it before it ships.

    python -I tests/net_outside_test.py [source folder]

The list is short on purpose: the menu goes online in two places, both only after a yes of the player (the update check, the test reports), it
shows folders in one place, it starts no program at all, and the Lua side of the mods has none of it. What the tools of the developers do is
listed, too: they run on the developer's PC, not the player's.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[1]
done, bad = 0, []


def check(what, ok, note=""):
    global done
    done += 1
    if not ok:
        bad.append(what)
        print("FAIL", what, note)


def text(name):
    return (ROOT / name).read_text(encoding="utf-8", errors="replace")


def having(pattern, folders, endings):
    found = set()
    for folder in folders:
        for f in (ROOT / folder).rglob("*"):
            if f.is_file() and f.suffix in endings and "build" not in f.relative_to(ROOT).parts and "third_party" not in f.parts and re.search(pattern, f.read_text(encoding="utf-8", errors="replace")):
                found.add(f.relative_to(ROOT).as_posix())
    return found


PROGRAM = ("menu", "hook", "sdk", "studio/src")
CODE = (".h", ".inc", ".cpp", ".c")

# ---- the program: the game's process on the player's PC
check("online: the update check and the test reports, nothing else", having(r"\bWinHttp[A-Z]\w+\(", PROGRAM, CODE) == {"menu/platform_pages.inc", "menu/test_reports_run.h"})
check("online: no other way to a network (sockets, WinINet, downloads, pipes with names of other PCs)",
      having(r"WSAStartup|\bsocket\s*\(|\bconnect\s*\(|InternetOpen|InternetConnect|\bHttpOpenRequest|URLDownload|URLOpenStream|IXMLHTTPRequest|WinHttpRequest\.|IBackgroundCopy|CreateNamedPipe|WNetAddConnection", PROGRAM, CODE) == set())
check("shell: folders are shown in one place, with a rule of its own (tests/folderstest.cpp)", having(r"ShellExecute|SHOpenFolderAndSelectItems|IShellDispatch|ShellExecuteEx", PROGRAM, CODE) == {"menu/folders.h"})
check("programs: none is started, by no way", having(r"CreateProcess|WinExec\s*\(|\b_?w?system\s*\(\s*[^)]|_w?popen\s*\(|\b_w?spawn[lv]p?e?\s*\(|\b_w?exec[lv]p?e?\s*\(|ShellExecuteEx|CoCreateInstance\s*\(\s*CLSID_(?:Shell|WScript)", PROGRAM, CODE) == set(),
      str(sorted(having(r"CreateProcess|WinExec\s*\(|\b_?w?system\s*\(\s*[^)]|_w?popen\s*\(|\b_w?spawn[lv]p?e?\s*\(|\b_w?exec[lv]p?e?\s*\(", PROGRAM, CODE))))
check("this PC: its registry is not read, nor a number or name that stands for the whole PC", having(r"\bReg(?:Get|Set|Open|Create|Query|Delete|Enum)\w+\s*\(|MachineGuid\"|GetVolumeInformation|GetComputerName|GetUserName|GetAdapters", PROGRAM, CODE) == set())
check("folders are copied without the functions for links (std::filesystem::copy brings them)", having(r"\b(?:fs|filesystem)::(?:copy|copy_symlink|read_symlink|create_\w*link)\s*\(", PROGRAM, CODE) == set())
LOADS = {
    "hook/foreign/engine.cpp": "plugins of other authors, out of the folders the player put them into",
    "hook/plugins.cpp": "our own menu and plugins: VINCO and VINCO\\plugins beside the hook",
    # old names on purpose: the file of ours that mods made for that loader look for
    "menu/foreign_host.cpp": "VINCO\\foreign\\ViceHook.dll, ours, by its whole path",
    "menu/studio3d.inc": "VincoStudio.dll, ours, by its whole path",
    "hook/input.cpp": "xinput1_4.dll of Windows",
    "hook/painter.cpp": "d2d1.dll and dwrite.dll of Windows",
    "hook/overlay.cpp": "dxgi.dll: the one the game has loaded already (a layer brings its own, so not from the Windows folder)",
    "menu/features/radio_apps.cpp": "combase.dll of Windows",
    "menu/features/radio_play.cpp": "the media libraries of Windows",
    "menu/release_horn.inc": "winmm.dll of Windows, only while the release test plays its own tone",
}
check("libraries: loaded in the places named here only", having(r"\bLoadLibrary(?:Ex)?[AW]?\s*\(|\bLoadPackagedLibrary|\bAddDllDirectory|\bSetDllDirectory", PROGRAM, CODE) == set(LOADS), str(sorted(having(r"\bLoadLibrary(?:Ex)?[AW]?\s*\(", PROGRAM, CODE) ^ set(LOADS))))
for name in ("hook/input.cpp", "hook/painter.cpp", "menu/features/radio_apps.cpp", "menu/features/radio_play.cpp", "menu/release_horn.inc"):
    calls = re.findall(r"LoadLibrary(?:Ex)?W\(([^;]*?)\)[,;) ]", text(name))
    check(f"libraries: {name} takes those of Windows out of the Windows folder only", bool(calls) and all("LOAD_LIBRARY_SEARCH_SYSTEM32" in c for c in calls), str(calls))

# ---- the Lua side: a mod has none of it
sandbox = text("menu/lua/sandbox.cpp")
check("mods: no library of Lua that reaches the PC is opened (io, os whole, package, debug)", not re.search(r"luaopen_(io|os|package|debug)\b|luaL_openlibs", "\n".join(text(f.relative_to(ROOT).as_posix()) for f in (ROOT / "menu/lua").glob("*.cpp")))
      or all(word in sandbox for word in ("clock", "date", "difftime", "time")))
check("mods: the Lua side has no network, no shell, no program, no library", having(r"WinHttp|ShellExecute|CreateProcess|LoadLibrary|showFolder|vhreports|vhupdate", ("menu/lua",), CODE) == set())
check("mods: none of ours asks for what the sandbox does not have", having(r"\bio\.(open|popen|lines)|os\.(execute|remove|rename|getenv|exit|tmpname)|\bloadfile\s*\(|\bdofile\s*\(|package\.(loadlib|cpath)|\bdebug\.", ("mods-builtin",), (".lua",)) <= {"mods-builtin/scripts/better-life/parts/home/decor_test.lua", "mods-builtin/scripts/street-race/test.lua"})  # that one tries os.exit() and expects the refusal

# ---- what the developers' tools do, on their own PC
ONLINE = {
    "tools/map_places.py": "asks a public list of places, when the developer starts it",
    "tools/build_thumb_atlas.py": "--fetch: saves pictures of a public list, when the developer asks for it",
    "server/test-reports/check_server.py": "asks our own server, the address compiled into the menu",
}
check("tools: those that ask the internet themselves", having(r"urllib\.request|http\.client|\brequests\.|ftplib|smtplib|\bsocket\.(socket|create_connection)", ("tools", "server"), (".py",)) == set(ONLINE),
      str(sorted(having(r"urllib\.request|http\.client|\brequests\.|ftplib|smtplib|\bsocket\.(socket|create_connection)", ("tools", "server"), (".py",)) ^ set(ONLINE))))
check("tools: nothing of the internet is run or unpacked (no archive is opened that was fetched)", not having(r"tarfile|shutil\.unpack_archive|zipfile\.ZipFile\([^)]*\)\.extract|\.extractall\(|\bexec\(|\beval\(", ("tools", "server"), (".py",)),
      str(sorted(having(r"tarfile|shutil\.unpack_archive|\.extractall\(|\bexec\(|\beval\(", ("tools", "server"), (".py",)))))
scripts = {f.relative_to(ROOT).as_posix(): f.read_text(encoding="utf-8", errors="replace") for f in [*(ROOT / "tools").glob("*.ps1"), *ROOT.glob("*.bat"), *ROOT.glob("*.cmd")]}
check("scripts: none downloads or runs a thing from an address", not [n for n, t in scripts.items() if re.search(r"Invoke-WebRequest|Invoke-RestMethod|\biwr\b|\birm\b|Net\.WebClient|DownloadFile|DownloadString|Start-BitsTransfer|\bcurl\b|bitsadmin|certutil\s+-urlcache|Invoke-Expression|\biex\b", t)])
check("scripts: none asks for the rights of an administrator", not [n for n, t in scripts.items() if re.search(r"-Verb\s+RunAs|#Requires\s+-RunAsAdministrator|runas\s", t, re.I)])
setup = scripts["tools/setup-and-build.ps1"]
installs = re.findall(r"^\s*& winget install[^\n]*", setup, re.M)
check("setup: winget installs after a Y only, an exact id, and from its own list alone", len(installs) == 1 and "--id $id -e --source winget" in installs[0] and setup.index("Ask-Yes \"Install $name now with winget") < setup.index(installs[0]), str(installs))
check("installer: it fetches nothing, it copies what lies beside it", not re.search(r"https?://(?!github\.com/BattleOnTheRock/VINCO)|Net\.|winget|Expand-Archive", scripts["tools/install-vinco.ps1"]))

# ---- what the build fetches: a commit by its whole name, an archive by its checksum
cmake = text("CMakeLists.txt") + text("cmake/vinco_lua.cmake") + "".join(f.read_text(encoding="utf-8") for f in (ROOT / "tests/cmake").glob("*.cmake")) + (text("studio/CMakeLists.txt") if (ROOT / "studio/CMakeLists.txt").exists() else "")
declared = re.findall(r"FetchContent_Declare\((\w+)(.*?)\)\s*\n", cmake, re.S)
check("build: two things are fetched, MinHook and Lua", sorted(name for name, _ in declared) == ["lua", "minhook"], str([n for n, _ in declared]))
for name, body in declared:
    pinned = re.search(r"GIT_TAG\s+[0-9a-f]{40}\b", body) if "GIT_REPOSITORY" in body else re.search(r"URL_HASH\s+SHA256=[0-9a-f]{64}\b", body)
    check(f"build: {name} is fetched over https and pinned to its content", bool(pinned) and bool(re.search(r"(GIT_REPOSITORY|URL)\s+https://", body)) and "http://" not in body)
check("build: nothing else comes from an address (file(DOWNLOAD), ExternalProject, a package manager)", not re.search(r"file\s*\(\s*DOWNLOAD|ExternalProject_Add|vcpkg|conan|CPMAddPackage|execute_process\s*\([^)]*(curl|git clone)", cmake, re.I))
flow = text(".github/workflows/build.yml")
check("workflow: no action of somebody else, no secret, reading rights only", "uses:" not in flow and "secrets." not in flow and re.search(r"^permissions:\n  contents: read\n", flow, re.M) is not None and "pull_request_target" not in flow)
pack = text(".github/workflows/release-package.yml")
used = re.findall(r"^\s*(?:- )?uses:\s*(.+?)\s*$", pack, re.M)
check("release package: only actions of GitHub itself, each by its whole commit", bool(used) and all(re.fullmatch(r"actions/[\w-]+@[0-9a-f]{40} # v\d+\.\d+\.\d+", u) for u in used), str(used))
check("release package: by hand only", re.search(r"^on:\n  workflow_dispatch:\n", pack, re.M) is not None and not re.search(r"^  (push|pull_request|pull_request_target|schedule|release|workflow_run|workflow_call|repository_dispatch):", pack, re.M))
jobs = dict(re.findall(r"^  (\w+):\n((?:    .*\n|\n)+)", pack[pack.index("\njobs:\n") + 6:] + "\n", re.M))
rights = {name: re.findall(r"^      ([\w-]+): (\w+)$", (re.search(r"^    permissions:\n((?:      .*\n)+)", body, re.M) or [None, ""])[1], re.M) for name, body in jobs.items()}
check("release package: what builds can only read, what certifies runs nothing of ours", re.search(r"^permissions: \{\}$", pack, re.M) is not None and rights == {
    "package": [("contents", "read")], "certify": [("id-token", "write"), ("attestations", "write")], "trial": [("id-token", "write"), ("attestations", "write")]}
    and not any(re.search(r"git (init|fetch|clone|checkout)|python|actions/checkout", jobs[name]) for name in ("certify", "trial")), str(rights))
check("release package: it publishes nothing and knows no secret", "secrets." not in pack and not re.search(r"gh (release|api|pr|issue)|git push|git tag", pack))
runs = [a or b for a, b in re.findall(r"^\s+run: \|\n((?:          .*\n|\n)+)|^\s+run: (.*)$", pack, re.M)]
check("release package: what somebody types in comes as a variable, never as a part of a command", len(runs) > 8 and not any("${{" in r for r in runs), str(len(runs)))

# ---- nothing secret is part of the source, and the real server setting never gets in
ignore = text("server/test-reports/.gitignore")
check("server: the real setting and local secrets are never committed", all(re.search(rf"^{re.escape(name)}$", ignore, re.M) for name in ("wrangler.jsonc", ".dev.vars")) and not (ROOT / "server/test-reports/.dev.vars").exists())
example = text("server/test-reports/wrangler.example.jsonc")
check("server: the example names no account, logs nothing and shows no version before it is live", '"account_id"' not in example and re.search(r'"observability":\s*\{\s*"enabled":\s*false', example) is not None and re.search(r'"preview_urls":\s*false', example) is not None)
check("server: no key or token is written into a file of the source", not having(r"(?i)\b(api[_-]?token|api[_-]?key|bearer)\b\s*[:=]\s*[\"'][A-Za-z0-9_\-]{24,}[\"']|CLOUDFLARE_API_TOKEN\s*=\s*\S{20,}|-----BEGIN [A-Z ]*PRIVATE KEY", ("server", "tools", "menu", ".github"), (".mjs", ".py", ".ps1", ".jsonc", ".json", ".yml", ".h", ".inc", ".md", ".toml")))

print(f"net_outside_test: {'FAIL' if bad else 'PASS'} ({done} checks, {len(bad)} faults)")
sys.exit(1 if bad else 0)
