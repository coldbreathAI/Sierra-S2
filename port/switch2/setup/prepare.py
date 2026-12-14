#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a new Sierra SD tree from the owner's PC installation and optional PS2 disc."""

import argparse
import hashlib
import json
import locale
import os
from pathlib import Path
import re
import shutil
import struct
import sys
import tempfile

HERE = Path(__file__).resolve().parent
SWITCH2 = HERE.parent
RELEASE = SWITCH2.parents[1] / "switch" / "SierraSA"
CONVERTER = SWITCH2 / "convert" / ("sierra-rw.exe" if os.name == "nt" else "sierra-rw")
PS2_ID = "SLES_525.41 PAL 2.01"
LANG = "es" if (locale.getlocale()[0] or "").lower().startswith(("es", "spanish")) else "en"
OPTIONAL = {"audio/CONFIG/AudioEventHistory.txt", "data/AudioEvents.txt", "stream.ini",
            "movies/GTAtitles.mpg", "movies/Logo.mpg"}
CHUNK = 4 * 1024 * 1024


def tr(en, es):
    return es if LANG == "es" else en


def manifest(path, expected_count):
    """Only original filenames and checksums are shipped, never the data."""
    files = {}
    seen = set()
    for line in path.read_text(encoding="ascii").splitlines():
        match = re.fullmatch(r"([0-9a-f]{64})  ((?:(?:anim|audio|data|models|movies|text)/"
                             r"[A-Za-z0-9._/ -]+)|stream\.ini)", line)
        if not match:
            raise ValueError(path.name)
        digest, name = match.groups()
        if (name.casefold() in seen or any(x in ("", ".", "..") for x in name.split("/"))
                or Path(name).suffix.lower() in {".exe", ".dll", ".asi", ".bat", ".cmd", ".b"}):
            raise ValueError(path.name)
        files[name] = digest
        seen.add(name.casefold())
    if len(files) != expected_count:
        raise ValueError(path.name)
    return files


def locate(pc, files):
    """Read directory entries once per directory and preserve canonical SD names."""
    dirs = {}
    found = {}
    missing = []
    for name in files:
        p = pc
        for part in name.split("/"):
            if p not in dirs:
                entries = {}
                for child in p.iterdir():
                    entries.setdefault(child.name.casefold(), []).append(child)
                dirs[p] = entries
            matches = dirs[p].get(part.casefold(), [])
            if len(matches) > 1:
                raise ValueError(tr("Duplicate names", "Nombres duplicados") + f" → {p / part}")
            if not matches:
                if name not in OPTIONAL:
                    missing.append(name)
                break
            p = matches[0]
            if p.is_symlink() or not p.resolve().is_relative_to(pc):
                raise ValueError(tr("Linked file or folder", "Archivo o carpeta enlazado") + f" → {p}")
        else:
            if not p.is_file():
                raise ValueError(str(p))
            found[name] = p
    if missing:
        label = tr("Choose the PC 1.0 folder containing data and models. Missing files",
                   "Elige la carpeta de PC 1.0 que contiene data y models. Faltan archivos")
        raise ValueError(f"{label} ({len(missing)})\n  " + "\n  ".join(missing[:8]))
    return found


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as src:
        for chunk in iter(lambda: src.read(CHUNK), b""):
            h.update(chunk)
    return h.hexdigest()


def validate_nro(nro):
    if not nro.is_file():
        raise ValueError(tr("Extract the full release ZIP or specify --nro. Missing",
                            "Descomprime el ZIP completo o indica --nro. Falta") + f" → {nro}")
    with nro.open("rb") as f:
        header = f.read(4096)
        mod = int.from_bytes(header[4:8], "little")
        f.seek(int.from_bytes(header[24:28], "little"))
        if (header[16:20] != b"NRO0" or header[mod + 64:mod + 76] != struct.pack("<4sII", b"OUN0", 2, 1)
                or f.read(4) != b"ASET"):
            raise ValueError(tr("Invalid Switch 2 NRO", "NRO de Switch 2 incorrecto") + f" → {nro}")


def copy_pc(nro, dest, files, found):
    dest.mkdir(parents=True)
    shutil.copyfile(nro, dest / "SierraSA.nro")
    validate_nro(dest / "SierraSA.nro")
    (dest / "mods").mkdir()
    for name in ("LEEME.txt", "README.txt"):
        if (RELEASE / "mods" / name).is_file():
            shutil.copyfile(RELEASE / "mods" / name, dest / "mods" / name)
    omitted = set(files) - set(found)
    for i, (name, src) in enumerate(found.items(), start=1):
        if i == 1 or i % 50 == 0 or i == len(found):
            print(f"PC   {i}/{len(found)}", flush=True)
        dst = dest / name
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src, dst)
        if digest(dst) != files[name]:
            if name in OPTIONAL:
                dst.unlink()
                omitted.add(name)
                continue
            raise ValueError(tr("Restore this file from a clean PC 1.0 installation",
                                "Restaura este archivo desde una instalación limpia de PC 1.0") + f" → {name}")
    if omitted:
        print(tr("Optional files skipped", "Archivos opcionales omitidos"), ", ".join(sorted(omitted)))


def extract_ps2(iso, data, edition):
    """Limit disc reads to approved paths and verify inputs before running Sierra RW."""
    disc = edition.Disc(iso)
    try:
        off, size = disc.paths.get("system.cnf", (0, 0))
        cfg = disc.read(off, min(size, 4096)).upper()
        if not all(part in cfg for part in (b"SLES_525.41", b"2.01", b"PAL")):
            raise ValueError(tr("Expected a disc image of", "Se necesita la ISO de") + f" {PS2_ID}")
        for name, expected in manifest(HERE / "ps2-input.sha256", 8).items():
            off, length = disc.paths.get(name, (0, 0))
            if not 0 < length < 512 * 1024**2:
                raise ValueError(f"{PS2_ID} → {name}")
            path = data / name
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("xb") as out:
                for i in range(0, length, CHUNK):
                    out.write(disc.read(off + i, min(length - i, CHUNK)))
            if digest(path) != expected:
                raise ValueError(tr("Disc data does not match", "Los datos no coinciden con") +
                                 f" {PS2_ID} → {name}")
    finally:
        disc.iso.close()


def ps2_pack(iso, stage, dest, jobs, converter):
    sys.path.insert(0, str(SWITCH2 / "edition"))
    import edition
    source = stage / "disc"
    cache = stage / "cache"
    out = dest / "editions" / "ps2"
    print(tr("Checking PS2 HD disc", "Verificando el disco de PS2 HD"), flush=True)
    extract_ps2(iso, source, edition)
    print(tr("Converting PS2 HD. This can take a while.",
             "Convirtiendo PS2 HD. Esta operación puede tardar."), flush=True)
    edition.convert_folder(source, dest, cache, converter, jobs, "all")
    errors = json.loads((cache / "failures-all.json").read_text())
    if errors:
        name = next(iter(errors))
        raise ValueError(f"Sierra RW → {name} ({errors[name]})")
    edition.assemble(source, dest, cache, out, "all")
    report = json.loads((out / "report.json").read_text())
    counts = [sum(g.get(key, 0) for g in report["groups"].values()) for key in ("dff", "txd", "textures")]
    # The disc has 74 empty dictionaries. For these the engine uses the PC files.
    if counts != [15005, 3890, 31928] or list(report["fallback"].values()) != ["empty TXD"] * 74:
        raise ValueError(tr("Incomplete PS2 HD conversion", "Conversión PS2 HD incompleta"))
    print("PS2 HD OK", flush=True)


def prepare(pc, out, nro, ps2=None, jobs=4, converter=CONVERTER):
    pc = pc.expanduser().resolve(strict=True)
    out = out.expanduser().absolute()
    if not pc.is_dir():
        raise ValueError(tr("Choose an installed PC folder", "Elige una carpeta instalada de PC"))
    if os.path.lexists(out):
        raise FileExistsError(tr("Choose a new output folder", "Elige una carpeta de salida nueva") + f" → {out}")
    if out.resolve().is_relative_to(pc):
        raise ValueError(tr("Choose a location outside the PC installation",
                            "Elige una ruta fuera de la instalación de PC"))
    nro = nro.expanduser().resolve()
    validate_nro(nro)
    if ps2:
        ps2 = ps2.expanduser().resolve(strict=True)
        converter = converter.expanduser().resolve()
        if not converter.is_file() or not os.access(converter, os.X_OK):
            raise ValueError(tr("Install Sierra RW or specify --converter",
                                "Instala Sierra RW o indica --converter") + f" → {converter}")
    files = manifest(HERE / "pc.sha256", 407)
    found = locate(pc, files)
    required = sum(f.stat().st_size for f in found.values()) + nro.stat().st_size
    if ps2:
        required += 8_000_000_000
    out.parent.mkdir(parents=True, exist_ok=True)
    if shutil.disk_usage(out.parent).free < required:
        raise OSError(tr("Not enough free space. Allow", "Espacio insuficiente. Reserva") +
                      (" 16 GB" if ps2 else " 6 GB"))
    # Keep all working files on the destination drive. Exclusive mkdir protects
    # existing installations, including one created during a long conversion.
    with tempfile.TemporaryDirectory(dir=out.parent, prefix="s2-") as tmp:
        stage = Path(tmp)
        dest = stage / "switch" / "SierraSA"
        copy_pc(nro, dest, files, found)
        if ps2:
            ps2_pack(ps2, stage, dest, jobs, converter)
        out.mkdir()
        (stage / "switch").rename(out / "switch")
    print(tr("Ready. Copy the switch folder to the root of your SD card.",
             "Listo. Copia la carpeta switch a la raíz de tu tarjeta SD."))
    print(out / "switch")


def prompt(gui):
    title = tr("Choose the installed PC 1.0 game folder", "Elige la carpeta del juego instalado de PC 1.0")
    label = tr("Optional PS2 HD disc image", "ISO opcional para PS2 HD") + f" ({PS2_ID})"
    output = tr("Choose where to create Listo-SD", "Elige dónde crear Listo-SD")
    if gui:
        try:
            import tkinter as tk
            from tkinter import filedialog, messagebox
        except ImportError:
            return prompt(False)
        root = tk.Tk()
        root.withdraw()
        try:
            pc = filedialog.askdirectory(title=title, mustexist=True)
            if not pc:
                raise KeyboardInterrupt
            iso = None
            if messagebox.askyesno("Sierra S2", label + "\n" +
                                   tr("Add PS2 HD from your own ISO?", "¿Añadir PS2 HD desde tu propia ISO?")):
                iso = filedialog.askopenfilename(title=label, filetypes=[("ISO", "*.iso"), ("*", "*")])
                if not iso:
                    raise KeyboardInterrupt
            parent = filedialog.askdirectory(title=output, mustexist=True)
            if not parent:
                raise KeyboardInterrupt
            return Path(pc), Path(parent) / "Listo-SD", Path(iso) if iso else None
        finally:
            root.destroy()
    pc = input(title + "\n> ").strip().strip('"')
    if not pc:
        raise KeyboardInterrupt
    iso = input(label + tr(" [Enter to skip]", " [Intro para omitir]") + "\n> ").strip().strip('"')
    parent = input(output + f" [{Path.cwd()}]\n> ").strip().strip('"')
    return Path(pc), Path(parent) / "Listo-SD", Path(iso) if iso else None


def main():
    global LANG
    parser = argparse.ArgumentParser(description="Sierra S2 • PC 1.0 + PS2 HD")
    parser.add_argument("--pc", type=Path, help="Installed PC game folder")
    parser.add_argument("--out", type=Path, help="New folder to create (default ./Listo-SD)")
    parser.add_argument("--ps2", type=Path, help=f"Optional {PS2_ID} ISO")
    parser.add_argument("--nro", type=Path, default=RELEASE / "SierraSA.nro")
    parser.add_argument("--converter", type=Path, default=CONVERTER)
    parser.add_argument("--jobs", type=int, default=4, choices=range(1, 17))
    parser.add_argument("--lang", choices=("es", "en"), default=LANG)
    parser.add_argument("--gui", action="store_true", help="Use system folder dialogs")
    args = parser.parse_args()
    LANG = args.lang
    if not args.pc and (args.out or args.ps2):
        parser.error("--pc " + tr("is required with --out or --ps2", "es obligatorio con --out o --ps2"))
    if sys.version_info < (3, 9):
        parser.error("Python 3.9+")
    try:
        if args.pc:
            pc, out, iso = args.pc, args.out or Path("Listo-SD"), args.ps2
        else:
            pc, out, iso = prompt(args.gui)
        prepare(pc, out, args.nro, iso, args.jobs, args.converter)
        return 0
    except (KeyboardInterrupt, EOFError):
        print(tr("Cancelled.", "Cancelado."), file=sys.stderr)
        return 130
    except (OSError, ValueError, ImportError, struct.error) as error:
        print(f"ERROR   {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())

