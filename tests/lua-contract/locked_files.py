"""A file of a mod that another program (a virus scanner, a backup, a cloud folder) holds at the wrong moment.

  python -I locked_files.py <modtest.exe> <new empty folder>

Two cases, each in a folder of its own below the new one:
  store     store.json holds values and cannot be opened while the mods load and the mod asks for them the first time. Later the mod
            saves one more value. Wanted: nothing of the old values is lost. (A host that does not start the mod until the file can be
            read is right as well: modtest then says that the mod does not start, and the file stays as it was.)
  manifest  manifest.ini says "permissions = none" and cannot be opened while the mods load.
            Wanted: the mod does not get more than its manifest allows (it stays off with a reason, or the host waits and reads again).
The files are held with a share mode of nobody, as such programs do. Exit code 0: both as wanted."""
import ctypes, json, pathlib, subprocess, sys, threading, time
from ctypes import wintypes

k = ctypes.WinDLL("kernel32", use_last_error=True)
k.CreateFileW.restype = wintypes.HANDLE
k.CreateFileW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, ctypes.c_void_p, wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE]
k.CloseHandle.argtypes = [wintypes.HANDLE]
NOBODY = wintypes.HANDLE(-1).value

SPEND = """local big = string.rep("x", 1 << 20)
function Spend(seconds) local from = os.clock() while os.clock() - from < seconds do big:find("y", 1, true) end end
"""
MAIN = {"store": SPEND + """vh.log("first read: money = " .. tostring(vh.store.get("money")))
vh.on_frame(function() end)
""", "manifest": """local ok, why = pcall(vh.cash_add, 1)
vh.log("cash_add allowed: " .. tostring(ok))
vh.on_frame(function() end)
"""}
TEST = {"store": """T.wait(100)
Spend(4.5)
pcall(vh.store.set, "last_seen", 7)
T.wait(3000)
T.pass("ran")
""", "manifest": 'T.wait(100)\nT.pass("ran")\n'}


def hold(path, seconds, said):
    end = time.time() + 60
    while time.time() < end:  # as soon as the file is there
        if path.exists():
            h = k.CreateFileW(str(path), 0x80000000, 0, None, 3, 0, None)
            if h not in (None, NOBODY):
                said.append("held")
                time.sleep(seconds)
                k.CloseHandle(h)
                return
        time.sleep(0.0005)


def case(name, exe, root):
    mods, work = root / name / "mods", root / name / "work"
    mod = mods / "locked"
    mod.mkdir(parents=True), work.mkdir(parents=True)
    (mod / "manifest.ini").write_text("name = Locked\nversion = 1.0.0\nauthor = test\ndefault = off\npermissions = none\n", encoding="utf-8")
    (mod / "main.lua").write_text(MAIN[name], encoding="utf-8")
    (mod / "test.lua").write_text(TEST[name], encoding="utf-8")
    if name == "manifest":  # copying them takes a moment: time to take the manifest before the mods load
        for i in range(3000): (mod / f"zz{i:04}.txt").write_text("x")
    said = []
    file = work / "scripts" / "locked" / ("store.json" if name == "store" else "manifest.ini")
    old = {"money": 12345, "house": "Vice Beach 9"}
    if name == "store":  # there and held before the program starts: modtest cannot put its own empty one in its place
        file.parent.mkdir(parents=True)
        file.write_text(json.dumps(old), encoding="utf-8")
    t = threading.Thread(target=hold, args=(file, 3.5, said), daemon=True)
    t.start()
    while name == "store" and not said and t.is_alive(): time.sleep(0.01)
    keep = ["-keep"] if name == "store" else []  # else modtest empties its work folder first
    out = subprocess.run([exe, str(mods), str(work), "locked", "-v", *keep], capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=300).stdout
    t.join(10)
    if not said: return f"{name}: the file could not be held in time, no verdict", False
    if name == "store":
        now = json.loads(file.read_text(encoding="utf-8"))
        lost = [k for k in old if now.get(k) != old[k]]
        return f"store: {'LOST: ' + ', '.join(lost) if lost else 'nothing is lost'} (the file afterwards: {json.dumps(now)})", not lost
    allowed = "cash_add allowed: true" in out
    return f"manifest: {'NOT KEPT: the mod may move money although its manifest says none' if allowed else 'the mod got no more than its manifest allows'}", not allowed


def main():
    if len(sys.argv) != 3: print(__doc__); return 2
    exe, root = str(pathlib.Path(sys.argv[1]).resolve()), pathlib.Path(sys.argv[2]).resolve()
    good = True
    for name in ("store", "manifest"):
        text, ok = case(name, exe, root)
        print(("pass " if ok else "FAIL ") + text)
        good = good and ok
    return 0 if good else 1


if __name__ == "__main__": sys.exit(main())
