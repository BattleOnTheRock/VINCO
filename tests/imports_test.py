#!/usr/bin/env python3
"""What the built files ask of Windows: every function a virus scanner, or a careful reader, would ask about is named here with its reason.

    python -I tests/imports_test.py [VINCO.asi VINCOHook.dll ...]      without a file: those of package/bin, else those of build

A file is only read, never loaded. A function of WATCHED that stands in the import list of a file and not in ALLOWED makes the test fail:
then somebody looks where it comes from. It is taken out if nothing needs it, or it gets a line with its reason. The way out is never to look
such a function up by its name at run time, so that it is missing in the list: the second part of this test fails for that.
"""
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
done, bad = 0, []


def check(what, ok, note=""):
    global done
    done += 1
    if not ok:
        bad.append(what)
        print("FAIL", what, note)


# ---- the import list of a 64-bit Windows file --------------------------------------------------------------------------------------
def imports(data):
    """[(dll, function)], also those that are loaded late (delay load)."""
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[:2] != b"MZ" or data[pe:pe + 4] != b"PE\0\0" or struct.unpack_from("<H", data, pe + 24)[0] != 0x20B:
        raise ValueError("not a 64-bit Windows file")
    count, optional = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    sections = [struct.unpack_from("<IIII", data, pe + 24 + optional + 40 * i + 8) for i in range(count)]

    def at(rva):
        for size, start, raw, offset in sections:
            if start <= rva < start + max(size, raw):
                return rva - start + offset
        raise ValueError(f"nothing lies at {rva:X}")

    def text(rva):
        return data[at(rva):data.index(b"\0", at(rva))].decode("latin-1")

    found = []
    for directory, step, name_at, names_at in ((1, 20, 12, 0), (13, 32, 4, 16)):
        rva, size = struct.unpack_from("<II", data, pe + 24 + 112 + 8 * directory)
        place = at(rva) if rva else None
        while place is not None and struct.unpack_from("<I", data, place + name_at)[0]:
            dll, table = text(struct.unpack_from("<I", data, place + name_at)[0]), at(struct.unpack_from("<I", data, place + names_at)[0])
            while (entry := struct.unpack_from("<Q", data, table)[0]) != 0:
                found.append((dll.lower(), f"#{entry & 0xFFFF}" if entry >> 63 else text((entry & 0x7FFFFFFF) + 2)))
                table += 8
            place += step
    return found


# ---- what is looked at -------------------------------------------------------------------------------------------------------------
WATCHED = re.compile(r"""^(?:K32)?(?:
    (?:Read|Write)ProcessMemory | OpenProcess | OpenThread | VirtualAllocEx | VirtualProtectEx? | CreateRemoteThread(?:Ex)? | QueueUserAPC | (?:Get|Set)ThreadContext
  | (?:Suspend|Resume)Thread | CreateToolhelp32Snapshot | (?:Process|Module|Thread)32\w+ | EnumProcess\w* | GetModuleBaseName\w* | GetMappedFileName\w*
  | \w*ProcessImage(?:File)?Name\w* | GetPackageFamilyName | TerminateProcess | Nt\w+ | Zw\w+ | Ldr\w+
  | CreateProcess\w* | WinExec | ShellExecute\w* | GetExitCodeProcess | CreatePipe | CreateNamedPipe\w*
  | GetAsyncKeyState | GetKeyboardState | ToUnicode\w* | ToAscii\w* | GetRawInput\w+ | RegisterRawInput\w+ | SetWindowsHook\w* | SendInput | keybd_event | mouse_event
  | AttachThreadInput | BlockInput | GetClipboardData | SetClipboardData | AddClipboardFormatListener | BitBlt | PrintWindow | EnumWindows | FindWindow\w*
  | DeviceIoControl | Create(?:SymbolicLink|HardLink)\w* | SetFileAttributes\w* | IsDebuggerPresent | CheckRemoteDebuggerPresent | OutputDebugString\w*
  | GetVolumeInformation\w* | GetComputerName\w* | GetUserName\w* | GetAdapters\w* | GetProcAddress | LoadLibrary\w* | LoadPackagedLibrary
  | Reg(?:Get|Set|Open|Create|Query|Delete|Enum)\w+ | WinHttp\w+ | Internet\w+ | Http\w+ | URLDownload\w* | WSA\w+ | socket | connect | Crypt\w+ | BCrypt\w+ | NCrypt\w+ | \#\d+
)$""", re.X)
DLLS = {"kernel32.dll", "user32.dll", "gdi32.dll", "ole32.dll", "shell32.dll"}  # any other library of Windows is named with its reason, too

RUNTIME = {  # the C and C++ library, which is part of each file so that a player has nothing to install
    "GetProcAddress": "the C library; ours: functions that not every Windows or game has, see LATE below",
    "LoadLibraryExW": "the C library; ours: libraries of Windows, from its own folder only (tests/net_outside_test.py names each)",
    "IsDebuggerPresent": "the C library asks it before it ends a broken program; no line of ours does",
    "TerminateProcess": "the C library ends a broken program",
    "VirtualProtect": "the C library shuts its own table of functions",
}
HASH = {"bcrypt.dll": "see BCryptHashData",
        **{f"BCrypt{f}": "SHA-256 of a mod's files, to know one again; nothing is encrypted"
           for f in ("OpenAlgorithmProvider", "CloseAlgorithmProvider", "CreateHash", "DestroyHash", "HashData", "FinishHash")}}
SIGNED = {f"BCrypt{f}": "checks our signature on the list that newer mods bring, with the public key alone (menu/mod_signed.h); nothing is encrypted, no key is made or kept"
          for f in ("ImportKeyPair", "VerifySignature", "DestroyKey")}
ALLOWED = {
    "VINCO.asi": RUNTIME | HASH | SIGNED | {
        "TerminateProcess": "the C library; ours: Quit game, when the game does not close by itself (menu/features/small.cpp)",
        "VirtualProtect": "the C library; ours: one word of the game's code is exchanged for a row (menu/game/image.cpp)",
        "LoadLibraryW": "VincoStudio.dll, ours, by its whole path (menu/studio3d.inc)",
        "OpenProcess": "which program plays the music, with the right to ask for its name alone (menu/features/radio_apps.cpp)",
        "QueryFullProcessImageNameW": "the same",
        "GetPackageFamilyName": "the same, for programs of the Store",
        "GetModuleBaseNameW": "the name of the file that holds the game (menu/util/windows_help.h)",
        "ShellExecuteW": "shows a folder in the Explorer (menu/folders.h), nothing else is started",
        "GetAsyncKeyState": "the menu's keys, only while the game is in front (menu/menu.cpp, keyDown)",
        "ToUnicodeEx": "text fields of the menu: the letter on the player's own keyboard",
        "SendInput": "keys to the game: its map, its pause menu, the phone, the release test",
        "EnumWindows": "the game's own window",
        "GetClipboardData": "the path of a folder with music, when the player presses that row (menu/radio.inc)",
        "SetClipboardData": "a text of the menu to paste elsewhere, when the player presses that row (menu/util/windows_help.h)",
        "WinHttpOpen": "the update check and the fault reports, each only after a yes of the player (tests/net_outside_test.py)",
        **{f"WinHttp{f}": "the same" for f in ("CloseHandle", "Connect", "OpenRequest", "QueryHeaders", "ReadData", "ReceiveResponse", "SendRequest", "SetOption", "SetTimeouts", "WriteData")},
        "winhttp.dll": "see WinHttpOpen",
        "d3d11.dll": "the pictures the release test takes of the game's window, on this PC only (menu/release_shot.h)", "dxgi.dll": "the same",
    },
    "VINCOHook.dll": RUNTIME | {
        "QueryFullProcessImageNameW": "the name of the game's own program, which tells the layer it runs on (hook/layers_known.h)",
        "VirtualProtect": "the C library; ours: a detour is written into the game's code (hook/detour.cpp, MinHook)",
        "LoadLibraryW": "VINCO.asi and plugins (hook/plugins.cpp), dxgi.dll under Wine (hook/overlay.cpp)",
        "ReadProcessMemory": "its own process alone: a read that says no where there is nothing, instead of a crash (hook/image.cpp)",
        "OpenProcess": "is the game that left a copy of a plugin behind still running? With the right to wait alone (hook/plugins.cpp)",
        "OpenThread": "MinHook, and the end of a drawing thread (hook/overlay.cpp)",
        "SuspendThread": "MinHook: the game's threads stand still while a detour is written",
        "ResumeThread": "the same", "GetThreadContext": "the same", "SetThreadContext": "the same",
        "CreateToolhelp32Snapshot": "the same: the list of the threads", "Thread32First": "the same", "Thread32Next": "the same",
        "EnumProcessModules": "where the game's image lies, and the files named in a crash report", "GetModuleBaseNameW": "the same", "GetMappedFileNameW": "the same",
        "GetAsyncKeyState": "the menu's keys", "GetRawInputData": "the mouse in the menu", "GetRawInputBuffer": "the same",
        "AttachThreadInput": "the game gets the keyboard back after a window of ours", "EnumWindows": "the game's own window",
        "SetFileAttributesW": "a copy of a plugin that is only for reading can be removed again (hook/plugins.cpp)",
    },
    "VincoStudio.dll": RUNTIME,
    # old names on purpose: the file that plugins made for that loader look for
    "ViceHook.dll": RUNTIME | HASH | {
        "ReadProcessMemory": "its own process alone, as in VINCOHook.dll (hook/foreign/exports.cpp, memRead)",
        "GetAsyncKeyState": "answers a plugin that asks for a key", "ToUnicodeEx": "the same, for a letter", "EnumWindows": "the game's own window",
        "LoadLibraryW": "plugins of other authors, out of the folders the player put them into",
    },
}
# Functions that not every Windows, Wine or game has are looked up at run time. A name of WATCHED is never one of them.
LATE = re.compile(r"\"((?:K32)?[A-Za-z_]\w{4,60})\"")


LATE_ALLOWED = {
    "hook/crash.cpp": {"NtCreateFile": "in a crash the heap may be broken, and CreateFileW needs it: ntdll itself opens the report's file. Without it: CreateFileW"},
    "hook/input.cpp": {n: "only the label of a detour in the log, the function stands in the import list" for n in ("GetAsyncKeyState", "GetRawInputBuffer", "GetRawInputData")},
}


def plain(name):
    return name[3:] if name.startswith("K32") else name


def unexplained(listed, allowed):
    out = {name for _, name in listed if WATCHED.match(name) and plain(name) not in allowed}
    return sorted(out | {dll for dll, _ in listed if dll not in DLLS and dll not in allowed})


def looked_up(text):
    """Names of WATCHED that a source hands to GetProcAddress, there or through a small function of its own in the same file."""
    text = re.sub(r"//[^\n]*", "", text)
    return sorted({n for n in LATE.findall(text) if WATCHED.match(n)}) if re.search(r"\bGetProcAddress\s*\(", text) else []


# ---- the built files
OLD = "ViceHook.dll"  # old names on purpose, as above
files = [pathlib.Path(a) for a in sys.argv[1:]]
if not files:
    package, build = ROOT / "package" / "bin", ROOT / "build"
    files = [f for f in (package / "VINCOHook.dll", package / "VINCO" / "VINCO.asi", package / "VINCO" / "VincoStudio.dll", package / "VINCO" / "foreign" / OLD) if f.exists()] \
        or [f for f in (build / "Release" / "VINCOHook.dll", build / "Release" / "VINCO.asi", build / "foreign" / "Release" / OLD) if f.exists()]
for f in files:
    if f.name not in ALLOWED:
        check(f"{f.name}: has a list here", False)
        continue
    listed = imports(f.read_bytes())
    check(f"{f.name}: its import list can be read", len(listed) > 20, str(len(listed)))
    left = unexplained(listed, ALLOWED[f.name])
    check(f"{f.name}: every watched function has its reason here", not left, ", ".join(left))
if not files:
    print("imports_test: note: no built file here, only the source was looked at")

# ---- the source: nothing goes round the list
hidden = {}
for folder in ("menu", "hook", "sdk", "studio/src"):
    for f in (ROOT / folder).rglob("*"):
        if f.is_file() and f.suffix in (".h", ".inc", ".cpp", ".c"):
            name = f.relative_to(ROOT).as_posix()
            names = [n for n in looked_up(f.read_text(encoding="utf-8", errors="replace")) if n not in LATE_ALLOWED.get(name, {})]
            if names:
                hidden[name] = names
check("source: no watched function is looked up by its name", not hidden, str(hidden))
lua = (ROOT / "cmake" / "vinco_lua.cmake").read_text(encoding="utf-8")
check("source: Lua is built without a way to start programs", "/FIlua_no_programs.h" in lua and "#define l_system(cmd) ((cmd) == NULL ? 0 : -1)" in (ROOT / "cmake" / "lua_no_programs.h").read_text(encoding="utf-8"))

# ---- the test itself finds what it is there for
check("test: a foreign function is found", unexplained([("kernel32.dll", "WriteProcessMemory"), ("kernel32.dll", "Sleep"), ("advapi32.dll", "RegGetValueW")], ALLOWED["VINCO.asi"]) == ["RegGetValueW", "WriteProcessMemory", "advapi32.dll"])
check("test: both names of a function count as one", not unexplained([("kernel32.dll", "K32GetModuleBaseNameW")], ALLOWED["VINCO.asi"]))
check("test: a name that is looked up is found", looked_up('x = GetProcAddress(m, "CreateRemoteThread");') == ["CreateRemoteThread"] and not looked_up('// GetProcAddress(m, "WinExec")\nGetProcAddress(m, "MFStartup")'))

print(f"imports_test: {'FAIL' if bad else 'PASS'} ({done} checks, {len(bad)} faults, {len(files)} files)")
sys.exit(1 if bad else 0)
