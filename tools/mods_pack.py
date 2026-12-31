#!/usr/bin/env python3
"""The archive "only the mods": VINCO-<version>-mods-only.zip, for people who want the newest mods and not a new menu.

tools/make_release.py writes it with every release, out of the mods of the package. In it:
  mods/scripts/...               the built-in mods as the package has them: no tests, no Game probe, nothing a player or a mod writes
  mods/VINCO/VINCO-MODS.txt      which version of the mods this is, which menu they need at least, and every file with its SHA-256
  mods/VINCO/VINCO-MODS.sig      our signature over that list (tools/sign_mods.py), when a key was given
  READ-ME-MODS-ONLY.txt          how to install it, in English, German and Spanish
  install-vinco.ps1              the installer: -ModsOnly
  and the licence pages
The menu knows its own mods by their files (menu/mod_grants.h). Newer mods beside an older menu would look changed to it; the signed list
is what tells it that they are ours (menu/mod_signed.h reads the form written here: change the two together).
"""
import hashlib
import pathlib
import re
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import own_mods  # noqa: E402

LIST_NAME, SIGN_NAME = "VINCO-MODS.txt", "VINCO-MODS.sig"
# The first menu that reads a signed list. Mods of an archive run with an older menu, too, but that menu takes them for changed ones.
SIGNED_SINCE = "1.1.0"
KINDS = (".lua", ".ini", ".txt")  # what a mod of ours is made of; the menu's own update takes nothing else (menu/mod_update.h)
MOD = re.compile(r"[a-z0-9][a-z0-9-]{0,63}")
PART = re.compile(r"[A-Za-z0-9_.-]+")

READ_ME = """VINCO: only the mods, version {mods}
{repo}

ENGLISH
This archive holds the {count} built-in Lua mods of VINCO and nothing of the menu. Take it when you have VINCO {menu} or newer and
want the newest mods without replacing the menu. VINCO-{version}-win64.zip holds the same mods: with it you do not need this one.

It needs VINCO {menu} or newer. With an older menu some mods do not start, and the menu takes them for changed mods.
{signed_en}

Install (close the game first)
  With the script: it checks every file, keeps what it replaces, takes away files of ours that the new version no longer has,
  and never touches a mod of somebody else.
     powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "<your layer>\\mods" -ModsOnly
  By hand: copy what is in the folder "mods" of this archive into your mods folder and let Windows replace the files.
     If MODS > Library then says of one of our mods that a file "does not belong to it", delete that file: an older version left it.
     If a mod of somebody else lies in a folder with one of the names below, leave our folder of that name out.
What stays: your settings, what the mods have saved (settings.json, store.json), your finds, everything you or a mod wrote,
the mods of other people, and the menu.
Go back: the script puts what it replaced into mods\\VINCO-backups\\mods-<version>-<time>. Copy that folder's content back.

DEUTSCH
Dieses Archiv enthält die {count} eingebauten Lua-Mods von VINCO und nichts vom Menü. Nimm es, wenn du VINCO {menu} oder neuer hast
und die neuesten Mods möchtest, ohne das Menü zu ersetzen. In VINCO-{version}-win64.zip sind dieselben Mods: Damit brauchst du es nicht.

Es braucht VINCO {menu} oder neuer. Mit einem älteren Menü starten manche Mods nicht, und das Menü hält sie für veränderte Mods.
{signed_de}

Einbauen (vorher das Spiel schließen)
  Mit dem Skript: Es prüft jede Datei, hebt auf, was es ersetzt, nimmt Dateien von uns weg, die es in der neuen Version nicht
  mehr gibt, und fasst nie einen Mod von jemand anderem an.
     powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "<dein Layer>\\mods" -ModsOnly
  Von Hand: Kopiere den Inhalt des Ordners "mods" aus diesem Archiv in deinen mods-Ordner und lass Windows die Dateien ersetzen.
     Sagt MODS > Bibliothek danach bei einem unserer Mods, eine Datei gehöre nicht dazu ("does not belong to it"), lösche diese
     Datei: Sie stammt aus einer älteren Version.
     Liegt ein Mod von jemand anderem in einem Ordner mit einem der Namen unten, lass unseren Ordner mit diesem Namen weg.
Was bleibt: deine Einstellungen, was die Mods gespeichert haben (settings.json, store.json), deine Funde, alles, was du oder ein
Mod geschrieben hat, die Mods anderer und das Menü.
Zurück: Das Skript legt, was es ersetzt hat, nach mods\\VINCO-backups\\mods-<Version>-<Zeit>. Kopiere den Inhalt dieses Ordners zurück.

ESPAÑOL
Este archivo contiene los {count} mods Lua incluidos de VINCO y nada del menú. Úsalo si tienes VINCO {menu} o posterior y quieres
los mods más nuevos sin cambiar el menú. VINCO-{version}-win64.zip trae los mismos mods: con él no necesitas este.

Necesita VINCO {menu} o posterior. Con un menú más antiguo algunos mods no arrancan, y el menú los toma por mods modificados.
{signed_es}

Instalar (cierra antes el juego)
  Con el script: comprueba cada archivo, guarda lo que sustituye, quita los archivos nuestros que la versión nueva ya no tiene
  y nunca toca un mod de otra persona.
     powershell -ExecutionPolicy Bypass -File install-vinco.ps1 -Mods "<tu capa>\\mods" -ModsOnly
  A mano: copia el contenido de la carpeta "mods" de este archivo en tu carpeta mods y deja que Windows sustituya los archivos.
     Si MODS > Biblioteca dice después de uno de nuestros mods que un archivo no le pertenece ("does not belong to it"), borra
     ese archivo: lo dejó una versión anterior.
     Si hay un mod de otra persona en una carpeta con uno de los nombres de abajo, no copies nuestra carpeta de ese nombre.
Lo que se queda: tus ajustes, lo que los mods han guardado (settings.json, store.json), tus hallazgos, todo lo que tú o un mod
habéis escrito, los mods de otras personas y el menú.
Volver atrás: el script deja lo que sustituyó en mods\\VINCO-backups\\mods-<versión>-<hora>. Copia de vuelta el contenido de esa carpeta.

The mods / Die Mods / Los mods: {names}.
Free to use, not for sale: LICENSE.md. Single-player only. Use at your own risk.
"""
SIGNED = {
    True: ("The list of the files is signed by us (mods\\VINCO\\VINCO-MODS.sig): by it the menu knows that these mods are VINCO's own.",
           "Die Liste der Dateien ist von uns signiert (mods\\VINCO\\VINCO-MODS.sig): Daran erkennt das Menü, dass diese Mods von VINCO sind.",
           "La lista de archivos está firmada por nosotros (mods\\VINCO\\VINCO-MODS.sig): por ella el menú sabe que estos mods son de VINCO."),
    False: ("This archive is not signed: the menu asks you about each of these mods as it does for a mod of somebody else.",
            "Dieses Archiv ist nicht signiert: Das Menü fragt dich bei jedem dieser Mods so, wie bei einem Mod von jemand anderem.",
            "Este archivo no está firmado: el menú te pregunta por cada uno de estos mods como por un mod de otra persona."),
}


class Refused(Exception):
    pass


def version_number(text, parts=(3, 4)):
    """"1.1.0" or "1.1.0.2" as a tuple of four numbers; None when it is not written like that (versionOf in menu/mod_signed.h)."""
    if not re.fullmatch(r"\d{1,4}(\.\d{1,4}){2,3}", text or "") or text.count(".") + 1 not in parts:
        return None
    return tuple(int(n) for n in (text + ".0").split(".")[:4])


def file_path(path):
    """May the menu read this name out of a list? The same rule as filePath in menu/mod_signed.h."""
    parts = path.split("/")
    return 0 < len(path) <= 200 and len(parts) <= 8 and all(PART.fullmatch(p) and not p.endswith(".") and p.strip(".") for p in parts)


def mods_in(scripts):
    """The mods of a folder as own_mods.sums knows them: a folder with main.lua and manifest.ini. Never the Game probe."""
    scripts = pathlib.Path(scripts)
    return [m for m in sorted(scripts.iterdir()) if m.name != "probe" and (m / "main.lua").is_file() and (m / "manifest.ini").is_file()] if scripts.is_dir() else []


def needed_menu(scripts):
    """The oldest menu all these mods run with: the largest min_vinco of their manifests, and never older than the first that reads a signed list."""
    most = version_number(SIGNED_SINCE)
    for mod in mods_in(scripts):
        said = re.search(r"^\s*min_vinco\s*=\s*(\S+)", (mod / "manifest.ini").read_text(encoding="utf-8", errors="replace"), re.M)
        if said and version_number(said[1], (3,)):
            most = max(most, version_number(said[1]))
    return ".".join(str(n) for n in most[:3])


def list_text(scripts, version, menu, tests_from=None):
    """VINCO-MODS.txt for the mods of a folder. tests_from: the folder of the source, whose tests of these mods are named as well: the
    pack of the mod tests lays them beside, and the menu reads a test only when a list of ours names it."""
    if not version_number(version):
        raise Refused(f"the version of the mods is three or four numbers with dots, not \"{version}\"")
    if not version_number(menu, (3,)):
        raise Refused(f"the menu the mods need is three numbers with dots, not \"{menu}\"")
    lines = ["VINCO-MODS 1", f"version {version}", f"menu {menu}"]
    mods = mods_in(scripts)
    if not mods:
        raise Refused(f"no mod in {scripts}")
    for mod in mods:
        if not MOD.fullmatch(mod.name):
            raise Refused(f"the folder \"{mod.name}\" is no name of a mod (small letters, digits, -)")
        sums = {name: mod / name for name in own_mods.files_of(mod)}
        source = pathlib.Path(tests_from) / mod.name if tests_from else None
        if source and source.is_dir():
            sums.update({name: source / name for name in own_mods.files_of(source) if own_mods.is_test(f"{mod.name}/{name}") and name not in sums})
        for name in sums:
            if not file_path(name):
                raise Refused(f"{mod.name}/{name}: the menu reads no such name out of a list (letters, digits, _ . - and at most 8 folders deep)")
        lines.append(f"mod {mod.name} {len(sums)}")
        lines += [f"file {name} {hashlib.sha256(sums[name].read_bytes().replace(b'\r\n', b'\n')).hexdigest()}" for name in sorted(sums)]
    return "\n".join(lines) + "\n"


def read_list(text):
    """What a list says: (version, menu, {mod: {file: sum}}); None when it is not one. The second reading of parse in menu/mod_signed.h."""
    lines = text.split("\n")
    if len(lines) < 5 or lines[-1] != "" or lines[0] != "VINCO-MODS 1":
        return None
    version, menu = re.fullmatch(r"version (\S+)", lines[1]), re.fullmatch(r"menu (\S+)", lines[2])
    if not version or not menu or not version_number(version[1]) or not version_number(menu[1], (3,)):
        return None
    mods, left, files = {}, 0, None
    for line in lines[3:-1]:
        mod, file = re.fullmatch(r"mod (\S+) ([1-9]\d{0,4})", line), re.fullmatch(r"file (\S+) ([0-9a-f]{64})", line)
        if mod and not left and MOD.fullmatch(mod[1]) and mod[1] not in mods:
            files = mods[mod[1]] = {}
            left = int(mod[2])
        elif file and left and file_path(file[1]):
            files[file[1]] = file[2]
            left -= 1
        else:
            return None
    return None if left or not mods else (version[1], menu[1], mods)


def source_problems(root):
    """What would keep the mods of the source out of a list, or make the menu refuse them later. For the release gate; nothing: []."""
    root, out = pathlib.Path(root), []
    scripts = root / "mods-builtin" / "scripts"
    try:
        said = read_list(list_text(scripts, "0.0.0.0", needed_menu(scripts)))
        if said is None:
            out.append("mods only: the list of the source's mods cannot be read back")
        else:
            strange = sorted(f"{m}/{f}" for m, files in said[2].items() for f in files if not f.lower().endswith(KINDS))
            if strange:
                out.append(f"mods only: {strange[0]} (and {len(strange) - 1} more) is of a kind the menu's own update does not take ({', '.join(KINDS)})")
    except Refused as e:
        out.append(f"mods only: {e}")
    try:
        import sign_mods
        sign_mods.header_key(root)
    except Exception as e:  # noqa: BLE001  (a damaged header, whatever it is)
        out.append(f"mods only: {e}")
    return out


def signature_for(root, text, key_file, why_none):
    """The signature over a list or an index as the text of the .sig file, or None for an unsigned one. Stops with the reason when the key
    and the program do not fit: a list signed with another key than the program's counts for nothing, and nobody would notice before players do."""
    import sign_mods
    try:
        public = sign_mods.header_key(root)
        if key_file is None:
            if public is not None and not (why_none or "").strip():
                raise Refused("menu/mods_key.h holds a key, so the mods are signed: give --mods-key <key file>, or say why not: --no-mods-signature \"reason\"")
            return None
        if public is None:
            raise Refused("menu/mods_key.h holds no key: the program would not take the signature. Put the public key there first (tools/sign_mods.py --public <key file>) and build")
        data = text.encode("utf-8")
        signature = sign_mods.sign(key_file, data)
        if not sign_mods.verify(public, data, signature):
            raise Refused("this key file is not the one of menu/mods_key.h: the program would not take the signature")
        return signature.hex() + "\n"
    except sign_mods.NoKey as e:
        raise Refused(str(e)) from e


def read_me(version, mods_version, menu, names, signed, repo):
    en, de, es = SIGNED[bool(signed)]
    return READ_ME.format(version=version, mods=mods_version, menu=menu, count=len(names), names=", ".join(names), signed_en=en, signed_de=de, signed_es=es, repo=repo)


def parts(scripts_files, listing, signature, top):
    """What goes into the zip: [(name, file or bytes)]. scripts_files: {path below scripts: file}; top: the pages and the installer."""
    out = list(top) + [("mods/scripts/" + name, source) for name, source in sorted(scripts_files.items())]
    out.append((f"mods/VINCO/{LIST_NAME}", listing.encode("utf-8")))
    if signature:
        out.append((f"mods/VINCO/{SIGN_NAME}", signature.encode("ascii")))
    return out
