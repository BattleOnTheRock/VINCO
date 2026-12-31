#!/usr/bin/env python3
"""Signs the list of VINCO's own mods, and the index of a mods update, with the project's key (ECDSA P-256).

The menu knows its mods by their files. Mods that are newer than the menu come with a list signed by us (menu/mod_signed.h); the menu has
only the public half of the key (menu/mods_key.h). The private half is a file on the owner's PC, outside the repository. Whoever has it can
make any mod look like one of ours: keep it where no other program and no backup in a cloud reads it, and keep a copy offline.

    python -I tools/sign_mods.py --new-key <file outside the repository>     makes a key pair, once. Never overwrites a file
    python -I tools/sign_mods.py --public <key file>                         prints the line for menu/mods_key.h
    python -I tools/sign_mods.py --key <key file> --sign <file>              writes <file minus .txt>.sig beside it (or --out <file>)
    python -I tools/sign_mods.py --verify <file> --sig <file.sig> [--key <key file>]     against the key file, else against menu/mods_key.h

Windows' own CNG (bcrypt.dll) does the work, the same library the menu checks with. Nothing is installed, nothing goes online.
tools/make_release.py and tools/mods_pack.py call sign() of this file with the path given to them as --mods-key.
"""
import argparse
import ctypes
import hashlib
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
HEAD = "VINCO-MODS-KEY 1 - the PRIVATE key that signs VINCO's mods. Never share, never commit, never upload."
PRIVATE_MAGIC, PUBLIC_MAGIC = 0x32534345, 0x31534345  # BCRYPT_ECDSA_PRIVATE_P256_MAGIC, BCRYPT_ECDSA_PUBLIC_P256_MAGIC


class NoKey(Exception):
    pass


def _cng():
    if sys.platform != "win32":
        raise NoKey("signing needs Windows (bcrypt.dll)")
    lib = ctypes.WinDLL("bcrypt.dll")
    void, u32, wide = ctypes.c_void_p, ctypes.c_ulong, ctypes.c_wchar_p
    lib.BCryptOpenAlgorithmProvider.argtypes = [ctypes.POINTER(void), wide, wide, u32]
    lib.BCryptCloseAlgorithmProvider.argtypes = [void, u32]
    lib.BCryptGenerateKeyPair.argtypes = [void, ctypes.POINTER(void), u32, u32]
    lib.BCryptFinalizeKeyPair.argtypes = [void, u32]
    lib.BCryptExportKey.argtypes = [void, void, wide, ctypes.c_char_p, u32, ctypes.POINTER(u32), u32]
    lib.BCryptImportKeyPair.argtypes = [void, void, wide, ctypes.POINTER(void), ctypes.c_char_p, u32, u32]
    lib.BCryptSignHash.argtypes = [void, void, ctypes.c_char_p, u32, ctypes.c_char_p, u32, ctypes.POINTER(u32), u32]
    lib.BCryptVerifySignature.argtypes = [void, void, ctypes.c_char_p, u32, ctypes.c_char_p, u32, u32]
    lib.BCryptDestroyKey.argtypes = [void]
    for f in ("BCryptOpenAlgorithmProvider", "BCryptCloseAlgorithmProvider", "BCryptGenerateKeyPair", "BCryptFinalizeKeyPair", "BCryptExportKey", "BCryptImportKeyPair",
              "BCryptSignHash", "BCryptVerifySignature", "BCryptDestroyKey"):
        getattr(lib, f).restype = ctypes.c_long
    return lib


def _must(status, what):
    if status < 0:
        raise NoKey(f"{what} failed (0x{status & 0xFFFFFFFF:08X})")


class _Key:
    """A key of CNG for as long as the block runs: blob is a BCRYPT_ECCKEY_BLOB, or None for a new pair."""

    def __init__(self, blob, private):
        self.lib, self.how, self.key = _cng(), ctypes.c_void_p(), ctypes.c_void_p()
        _must(self.lib.BCryptOpenAlgorithmProvider(ctypes.byref(self.how), "ECDSA_P256", None, 0), "opening ECDSA P-256")
        if blob is None:
            _must(self.lib.BCryptGenerateKeyPair(self.how, ctypes.byref(self.key), 256, 0), "making a key")
            _must(self.lib.BCryptFinalizeKeyPair(self.key, 0), "making a key")
        else:
            _must(self.lib.BCryptImportKeyPair(self.how, None, "ECCPRIVATEBLOB" if private else "ECCPUBLICBLOB", ctypes.byref(self.key), blob, len(blob), 0), "reading the key")

    def __enter__(self):
        return self

    def __exit__(self, *_):
        if self.key:
            self.lib.BCryptDestroyKey(self.key)
        self.lib.BCryptCloseAlgorithmProvider(self.how, 0)

    def export(self):
        size = ctypes.c_ulong()
        out = ctypes.create_string_buffer(8 + 96)
        _must(self.lib.BCryptExportKey(self.key, None, "ECCPRIVATEBLOB", out, len(out), ctypes.byref(size), 0), "writing the key")
        return out.raw[:size.value]


def _read(key_file):
    """The private blob out of a key file."""
    key_file = pathlib.Path(key_file)
    if not key_file.is_file():
        raise NoKey(f"no key file at {key_file}")
    lines = key_file.read_text(encoding="ascii", errors="replace").split()
    blob = bytes.fromhex(lines[-1]) if lines and re.fullmatch(r"[0-9a-f]{208}", lines[-1]) else b""
    if not key_file.read_text(encoding="ascii", errors="replace").startswith("VINCO-MODS-KEY 1") or int.from_bytes(blob[:4], "little") != PRIVATE_MAGIC:
        raise NoKey(f"{key_file} is no key file of tools/sign_mods.py")
    return blob


def new_key(key_file):
    key_file = pathlib.Path(key_file).resolve()
    if key_file == ROOT or ROOT in key_file.parents:
        raise NoKey("the key must lie outside the repository")
    with _Key(None, True) as key:
        blob = key.export()
    with open(key_file, "x", encoding="ascii", newline="\n") as f:  # "x": never over a key that is there
        f.write(HEAD + "\n" + blob.hex() + "\n")
    return blob[8:72]


def public_of(key_file):
    """X and Y, 64 bytes."""
    return _read(key_file)[8:72]


def sign(key_file, data):
    """The signature over the bytes: r then s, 64 bytes."""
    with _Key(_read(key_file), True) as key:
        size, out, digest = ctypes.c_ulong(), ctypes.create_string_buffer(64), hashlib.sha256(data).digest()
        _must(key.lib.BCryptSignHash(key.key, None, digest, 32, out, 64, ctypes.byref(size), 0), "signing")
        if size.value != 64:
            raise NoKey("the signature has not 64 bytes")
        return out.raw


def verify(public, data, signature):
    if len(public) != 64 or len(signature) != 64 or not any(public):
        return False
    try:
        with _Key(PUBLIC_MAGIC.to_bytes(4, "little") + (32).to_bytes(4, "little") + public, False) as key:
            return key.lib.BCryptVerifySignature(key.key, None, hashlib.sha256(data).digest(), 32, signature, 64, 0) == 0
    except NoKey:
        return False


def header_line(public):
    return "inline constexpr unsigned char kModsKey[64] = {" + ", ".join(f"0x{b:02x}" for b in public) + "};"


def header_key(root=ROOT):
    """The public key the program is built with (menu/mods_key.h): 64 bytes, or None when there is none (all zero, or no such file)."""
    page = pathlib.Path(root) / "menu" / "mods_key.h"
    said = re.search(r"kModsKey\[64\] = \{([^}]*)\};", page.read_text(encoding="utf-8")) if page.is_file() else None
    if not said:
        return None
    numbers = [int(n, 0) for n in re.findall(r"0x[0-9a-fA-F]{1,2}|\d+", said[1])]
    if len(numbers) == 1 and numbers[0] == 0:
        return None
    if len(numbers) != 64 or max(numbers) > 255:
        raise NoKey("menu/mods_key.h: kModsKey has not 64 bytes")
    return bytes(numbers) if any(numbers) else None


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--new-key", type=pathlib.Path)
    p.add_argument("--public", type=pathlib.Path)
    p.add_argument("--key", type=pathlib.Path)
    p.add_argument("--sign", type=pathlib.Path)
    p.add_argument("--out", type=pathlib.Path)
    p.add_argument("--verify", type=pathlib.Path)
    p.add_argument("--sig", type=pathlib.Path)
    a = p.parse_args()
    try:
        if a.new_key:
            public = new_key(a.new_key)
            print(f"sign_mods: the key is in {a.new_key.resolve()}. Keep it private, and keep a copy offline.\nFor menu/mods_key.h:\n{header_line(public)}")
        elif a.public:
            print(header_line(public_of(a.public)))
        elif a.sign:
            if not a.key:
                sys.exit("sign_mods: --sign needs --key <key file>")
            out = a.out or a.sign.with_suffix(".sig")
            out.write_text(sign(a.key, a.sign.read_bytes()).hex() + "\n", encoding="ascii", newline="\n")
            print(f"sign_mods: {out}")
        elif a.verify:
            if not a.sig:
                sys.exit("sign_mods: --verify needs --sig <file>")
            public = public_of(a.key) if a.key else header_key()
            if public is None:
                sys.exit("sign_mods: menu/mods_key.h holds no key: nothing can be signed for this program")
            text = a.sig.read_text(encoding="ascii", errors="replace").strip()
            good = bool(re.fullmatch(r"[0-9a-fA-F]{128}", text)) and verify(public, a.verify.read_bytes(), bytes.fromhex(text))
            print(f"sign_mods: {'the signature fits' if good else 'the signature does NOT fit'}")
            return 0 if good else 1
        else:
            p.print_help()
    except FileExistsError:
        sys.exit(f"sign_mods: {a.new_key} is there already. A key is never overwritten: every mod signed with it would stop being ours")
    except NoKey as e:
        sys.exit(f"sign_mods: {e}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
