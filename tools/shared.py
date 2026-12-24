"""Small functions that several tools need.

Tools are run with "python -I", which leaves their own folder out of the search path. So a tool begins with:
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    import shared
"""
import os
import pathlib
import re
import shutil
import struct
import subprocess
import zlib


def joaat(text):
    """The game's 32-bit hash of a name (Jenkins, one byte at a time, lower case)."""
    h = 0
    for byte in text.lower().encode("utf-8"):
        h = (h + byte) & 0xFFFFFFFF
        h = (h + (h << 10)) & 0xFFFFFFFF
        h ^= h >> 6
    h = (h + (h << 3)) & 0xFFFFFFFF
    h ^= h >> 11
    return (h + (h << 15)) & 0xFFFFFFFF


def write_whole(path, content):
    """Writes a text (UTF-8 with LF) or bytes under a temporary name and renames it then: a stop in between leaves the old file as it was.
    A file that holds the same already is not touched. True: written."""
    path, data = pathlib.Path(path), content.encode("utf-8") if isinstance(content, str) else bytes(content)
    if path.exists() and path.read_bytes() == data:
        return False
    path.parent.mkdir(parents=True, exist_ok=True)
    draft = path.with_name(f"{path.name}.{os.getpid()}.tmp")
    try:
        draft.write_bytes(data)
        os.replace(draft, path)
    finally:
        draft.unlink(missing_ok=True)
    return True


def png(width, height, rgba):
    """The bytes of a PNG file: 8 bits for each of red, green, blue and alpha, `rgba` line by line from the top."""
    stride = width * 4
    if width < 1 or height < 1 or len(rgba) != stride * height:
        raise ValueError(f"{len(rgba)} bytes are no picture of {width} x {height}")
    packer, packed, above = zlib.compressobj(9), [], None
    for start in range(0, len(rgba), stride):
        line = bytes(rgba[start:start + stride])
        # Each line begins with its filter: 0 as it is, 2 the difference to the line above, here only for a line that repeats it.
        packed.append(packer.compress(b"\2" + bytes(stride) if line == above else b"\0" + line))
        above = line
    packed.append(packer.flush())
    chunks = [(b"IHDR", struct.pack(">2I5B", width, height, 8, 6, 0, 0, 0)),  # 8 bits, RGBA, the only packing and filters, not interlaced
              (b"IDAT", b"".join(packed)), (b"IEND", b"")]
    return b"\x89PNG\r\n\x1a\n" + b"".join(
        struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data)) for kind, data in chunks)


def write_png(path, width, height, rgba):
    """Writes such a file as a whole, as write_whole does."""
    return write_whole(path, png(width, height, rgba))


def install_menu(game, root, asi=None, library=()):
    """An installed VINCO for the page renderer in the new folder `game`, laid out as beside the real game (menu/folders.h): the menu in
    mods/VINCO, the Lua mods in mods/scripts, out of the finished package of `root` (tools/build-windows.ps1). asi: another VINCO.asi.
    library: more files for the menu's folder. Returns mods/VINCO, which is what pagerender.exe wants. unlink_pages before it is deleted."""
    package, menu = root / "package" / "bin", pathlib.Path(game) / "mods" / "VINCO"
    menu.mkdir(parents=True)
    skip = shutil.ignore_patterns("*.before-*")
    for file in (package / "VINCO").iterdir():
        if file.suffix in (".png", ".tsv"):
            shutil.copy2(file, menu)
    for file in (asi or package / "VINCO" / "VINCO.asi", *library):
        shutil.copy2(file, menu)
    for source, target in (("lang", menu / "lang"), ("mapnames", menu / "mapnames"), ("mods-builtin/scripts", menu.parent / "scripts")):
        shutil.copytree(root / source, target, ignore=skip)
    pages = package / "VINCO" / "thumbs"  # many and large: only linked
    subprocess.run(["cmd", "/c", "mklink", "/J", str(menu / "thumbs"), str(pages)], check=True, capture_output=True)
    return menu


def unlink_pages(game):
    """Takes the link to the picture pages out of an installation of install_menu. Do it before the folder is deleted: nothing may ever
    delete the pictures behind it."""
    subprocess.run(["cmd", "/c", "rmdir", str(pathlib.Path(game) / "mods" / "VINCO" / "thumbs")], capture_output=True)


def renderer_said(log):
    """What render.log of pagerender.exe tells about a walk through an installation of install_menu. (faults, about the lists): no mods although
    they were put there, and what of --game-lists was left out or had to be made up."""
    faults, lists = [], []
    mods = re.findall(r"Lua mods: \d+ of (\d+) running", log)
    if not mods or int(mods[0]) == 0:  # they are in the folder, so the menu looked somewhere else, or nobody plays
        faults.append("the menu found none of the Lua mods in mods/scripts")
    left = re.search(r"^game lists: (\d+) lines left out, (.*)", log, re.M)
    if left:
        lists.append(f"{left[1]} line{'s' * (left[1] != '1')} of the file left out, {left[2]}")
    made = re.search(r"^game lists: .*; not in the file and made up: ?(.*)", log, re.M)
    if made and made[1].strip() != "nothing":
        lists.append(f"not in the file, so the pictures show made-up ones: {', '.join(made[1].split())}")
    return faults, lists


def tell_once(lists, told):
    """What of --game-lists is not in the pictures as the file has it. Each walk says the same: `told` has what was printed already."""
    for line in lists:
        if line not in told:
            told.add(line)
            print(f"--game-lists: {line}", flush=True)


def text_faults(log):
    """The faults of the measuring (tests/pagerender_check.inc) in render.log, and how many texts are shortened."""
    lines = [line[7:] for line in log.splitlines() if line.startswith("check: ") and "\t" in line]
    cut = [line for line in lines if ": CUT\t" in line]
    return [line for line in lines if line not in cut], len(cut)
