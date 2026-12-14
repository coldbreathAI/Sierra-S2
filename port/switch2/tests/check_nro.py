#!/usr/bin/env python3
"""Read-only, SDK-independent package check for Sierra's libounce NRO and link ELF."""

import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def region(data, off, size, label):
    require(0 <= off <= off + size <= len(data), f"{label} out of bounds")
    return memoryview(data)[off:off + size]


def align(value):
    return (value + 4095) & ~4095


def check_nro(nro):
    entry, mod, tag, magic, ver, length, flags = struct.unpack_from("<II8s4sIII", nro)
    require((entry, tag) == (0x14000020, b"HOMEBREW"), "invalid startup branch or tag")
    require((magic, ver, flags) == (b"NRO0", 0, 0), "invalid NRO0 header")
    require(0x1000 <= length <= len(nro) - 56, "invalid image size")
    segments = list(struct.iter_unpack("<II", nro[32:56]))
    end = 0
    for start, size in segments:
        require(start == end and size and size == align(size), "invalid NRO segment layout")
        end += size
    require(end == length, "NRO segments do not cover the image")
    bss, reserved = struct.unpack_from("<II", nro, 56)
    require(bss and bss == align(bss) and not reserved and not any(nro[96:128]),
            "invalid BSS or reserved bytes")
    require(128 <= mod <= 4096 - 76 and mod % 4 == 0, "invalid MOD0 position")
    require(nro[mod:mod + 4] == b"MOD0", "missing MOD0")
    # NroOunceInfo follows MOD0 and three 12-byte libnx extension blocks.
    for i, marker in enumerate((b"LNY0", b"LNY1", b"LNY2")):
        pos = mod + 28 + i * 12
        require(nro[pos:pos + 4] == marker, f"invalid MOD0 extension {i}")
    require(struct.unpack_from("<4sII", nro, mod + 64) == (b"OUN0", 2, 1),
            "missing libounce Switch 2 startup record (OUN0, platform 2, version 1)")
    return segments, length, bss, mod


def check_elf(elf, nro, segments, length, bss, mod):
    fields = struct.unpack_from("<16sHHIQQQIHHHHHH", elf)
    ident, kind, machine, ver, entry, ph, sh, _, ehsize, pes, np, ses, ns, names = fields
    require(ident[:7] == b"\x7fELF\x02\x01\x01" and (kind, machine, ver, entry) == (3, 183, 1, 0),
            "expected AArch64 ELF64 little-endian ET_DYN with entry 0")
    require((ehsize, pes, ses) == (64, 56, 64) and ph >= 64 and sh >= 64 and 0 < names < ns,
            "invalid ELF header or missing section table")
    programs = list(struct.iter_unpack("<II6Q", region(elf, ph, np * pes, "program headers")))
    loads = [p for p in programs if p[0] == 1]
    dynamic = [p for p in programs if p[0] == 2]
    require(not any(p[0] == 3 for p in programs) and len(dynamic) == 1, "unexpected ELF loader")
    require([p[1] for p in loads] == [5, 4, 6], "expected RX, R, RW ELF load segments")
    for i, (p, (start, size)) in enumerate(zip(loads, segments)):
        _, _, off, addr, _, fs, ms, a = p
        require(addr == start and fs > 0 and align(fs) == size and ms >= fs
                and (i == 2 or ms == fs) and a >= 4096 and not a & (a - 1) and (off - addr) % a == 0,
                f"inconsistent ELF load segment {i}")
        data = region(elf, off, fs, f"ELF segment {i}")
        # elf2nro replaces only bytes 0x10..0x7f of the linked text segment.
        skip = 128 if i == 0 else 0
        if i == 0:
            require(data[:16] == nro[:16] and fs >= mod + 76, "ELF startup mismatch")
        require(data[skip:] == memoryview(nro)[start + skip:start + fs], f"ELF/NRO segment {i} mismatch")
        require(not any(nro[start + fs:start + size]), f"nonzero NRO padding in segment {i}")
    mem_end = loads[2][3] + loads[2][6]
    require(align(mem_end) == length + bss, "ELF/NRO BSS length mismatch")

    sections = list(struct.iter_unpack("<II4QII2Q", region(elf, sh, ns * ses, "section headers")))

    def contents(index):
        require(0 < index < ns, "invalid ELF section index")
        sec = sections[index]
        require(sec[1] != 8, "expected file-backed ELF section")
        return region(elf, sec[4], sec[5], f"section {index}")

    require(sections[names][1] == 3, "missing ELF section name table")
    strings = bytes(contents(names))
    by_name = {}
    for i, (name, typ, flags, addr, off, size, link, _, a, entsize) in enumerate(sections):
        end = strings.find(b"\0", name)
        require(end >= name and link < ns and (not a or not a & (a - 1))
                and (not entsize or size % entsize == 0), f"invalid ELF section {i}")
        key = strings[name:end].decode("ascii")
        require(key not in by_name, f"duplicate section {key}")
        by_name[key] = i
        if i and typ != 8:
            contents(i)
        if flags & 2 and size:
            require(any(p[3] <= addr and addr + size <= p[3] + p[6]
                        and (typ == 8 or (addr - p[3] == off - p[2] and off + size <= p[2] + p[5]))
                        and (not flags & 1 or p[1] & 2) and (not flags & 4 or p[1] & 1)
                        for p in loads), f"unmapped ELF section {key}")

    for name, kind in ((".text", 1), (".rodata", 1), (".data", 1), (".dynamic", 6),
                       (".note.gnu.build-id", 7), (".bss", 8), (".symtab", 2)):
        require(name in by_name and sections[by_name[name]][1] == kind, f"missing or invalid {name}")
    dyn = sections[by_name[".dynamic"]]
    require(dynamic[0][2:4] == (dyn[4], dyn[3]) and dynamic[0][5] == dyn[5],
            "inconsistent PT_DYNAMIC")
    tags = [t for t, _ in struct.iter_unpack("<qQ", contents(by_name[".dynamic"]))]
    require(tags and tags[-1] == 0 and 1 not in tags, "invalid dynamic table or external dependency")
    note = contents(by_name[".note.gnu.build-id"])
    n, size, typ, owner = struct.unpack_from("<III4s", note)
    require((n, typ, owner) == (4, 3, b"GNU\0") and 0 < size <= 32, "invalid build ID note")
    build = bytes(region(note, 16, size, "build ID"))
    require(any(build) and build.ljust(32, b"\0") == nro[64:96], "ELF/NRO build ID mismatch")

    symtab = by_name[".symtab"]
    link = sections[symtab][6]
    require(sections[link][1] == 3 and sections[symtab][9] == 24, "invalid symbol table")
    strings = bytes(contents(link))
    fields = (b"_DYNAMIC", b"__bss_start__", b"__bss_end__", b"__eh_frame_hdr_start", b"__eh_frame_hdr_end")
    wanted = {b"__ounce_platform", b"__nx_mod0", *fields}
    symbols = {}
    for idx, info, _, sec, value, _ in struct.iter_unpack("<IBBHQQ", contents(symtab)):
        end = strings.find(b"\0", idx)
        require(end >= idx, "invalid ELF symbol name")
        key = strings[idx:end]
        if key in wanted:
            require(sec and key not in symbols, f"undefined or duplicate symbol {key!r}")
            symbols[key] = value
            if key == b"__ounce_platform":
                require(sec == 0xfff1 and info >> 4 == 1 and value == 2,
                        "ELF __ounce_platform is not global ABS 2 (Switch 2)")
            if key == b"__nx_mod0":
                require(sec == by_name[".text"] and value == mod, "invalid ELF __nx_mod0")
    require(symbols.keys() == wanted, f"missing ELF symbols {wanted - symbols.keys()}")
    refs = struct.unpack_from("<5I", nro, mod + 4)
    require(all(symbols[k] == mod + offset for k, offset in zip(fields, refs))
            and symbols[b"_DYNAMIC"] == dyn[3] and symbols[b"__bss_end__"] == mem_end
            and symbols[b"__bss_start__"] == sections[by_name[".bss"]][3], "inconsistent MOD0 references")
    return build.hex()


def check_icon(icon):
    """Check JPEG structure, not pixel decoding. Use --icon to pin the artwork."""
    require(icon[:2] == b"\xff\xd8" and icon[-2:] == b"\xff\xd9", "invalid JPEG envelope")
    pos, seen = 2, set()
    while pos < len(icon) - 2:
        prefix, tag, size = struct.unpack_from(">BBH", icon, pos)
        require(prefix == 255 and size >= 2, "invalid JPEG marker")
        part = region(icon, pos + 4, size - 2, "JPEG segment")
        pos += size + 2
        if tag == 0xc0:
            require(tag not in seen and len(part) == 15
                    and struct.unpack_from(">BHHB", part) == (8, 256, 256, 3),
                    "icon must be 256x256, 8-bit, three-component JPEG")
        elif tag == 0xda:
            require({0xc0, 0xc4, 0xdb} <= seen and len(part) == 10 and part[0] == 3
                    and pos < len(icon) - 2, "incomplete baseline JPEG")
            jpeg = bytes(icon)
            while (pos := jpeg.find(255, pos)) >= 0:
                require(pos + 1 < len(icon), "truncated JPEG scan")
                marker = icon[pos + 1]
                if marker == 0xd9:
                    require(pos == len(icon) - 2, "trailing JPEG data")
                    return
                require(marker in (0x00, 0xff) or 0xd0 <= marker <= 0xd7, "unexpected JPEG scan marker")
                pos += 1 if marker == 0xff else 2
            raise ValueError("missing JPEG EOI")
        elif 0xc1 <= tag <= 0xcf and tag != 0xc4:
            raise ValueError("expected baseline JPEG")
        seen.add(tag)
    raise ValueError("missing JPEG scan")


def check_assets(nro, length, args):
    assets = memoryview(nro)[length:]
    magic, ver, io, il, no, nl, ro, rl = struct.unpack_from("<4sI6Q", assets)
    require((magic, ver) == (b"ASET", 0), "invalid ASET header")
    require(io == 56 and no == io + il and nl == 0x4000
            and ro == (no + nl if rl else 0) and no + nl + rl == len(assets),
            "invalid or overlapping ASET sections or trailing data")
    icon = region(assets, io, il, "icon")
    check_icon(icon)
    nacp = bytes(region(assets, no, nl, "NACP"))
    if args.icon:
        require(icon == args.icon.read_bytes(), "embedded icon differs from --icon")
    if args.nacp:
        require(nacp == args.nacp.read_bytes(), "embedded NACP differs from --nacp")
    if rl:
        rom = region(assets, ro, rl, "RomFS")
        hdr = struct.unpack_from("<10Q", rom)
        require(hdr[0] == 80 and 80 <= hdr[9] <= rl, "invalid RomFS header")
        for off, size in zip(hdr[1:9:2], hdr[2:9:2]):
            require(off >= 80, "invalid RomFS table offset")
            region(rom, off, size, "RomFS table")

    def field(off, size):
        raw, nul, _ = nacp[off:off + size].partition(b"\0")
        text = raw.decode("utf-8")
        require(nul and text.isprintable(), f"invalid NACP string at {off:#x}")
        return text

    title, author, version = field(0, 512), field(512, 256), field(0x3060, 16)
    for label, item in (("title", title), ("author", author), ("version", version)):
        expected = getattr(args, label)
        require(item.strip() and (expected is None or expected == item), f"unexpected NACP {label}: {item!r}")
    populated = []
    for i in range(16):
        pair = field(i * 768, 512), field(i * 768 + 512, 256)
        if pair != ("", ""):
            require(pair == (title, author), f"inconsistent NACP locale {i}")
            populated.append(i)
    languages, = struct.unpack_from("<I", nacp, 0x302c)
    require({0, 5, 6} <= set(populated) and languages & 0x61 == 0x61,
            "missing English or Spanish NACP entries or flags")
    return dict(title=title, author=author, version=version, locales=populated,
                icon_sha256=sha256(icon).hexdigest(), nacp_sha256=sha256(nacp).hexdigest(), romfs_bytes=rl)


def validate(nro, elf, args):
    segments, length, bss, mod = check_nro(nro)
    build = check_elf(elf, nro, segments, length, bss, mod)
    assets = check_assets(nro, length, args)
    root = b"sdmc:/switch/SierraSA"
    current = any(nro.find(root + suffix, 0, length) >= 0 for suffix in (b"\0", b"/"))
    legacy = nro.find(b"sdmc:/switch/CarlNX", 0, length) >= 0
    require(args.structure_only or (current and not legacy),
            f"unexpected data path (SierraSA={current}, CarlNX={legacy})")
    return dict(ok=True, platform="Switch 2", ounce_platform=2, ounce_record_version=1,
                build_id=build, nro_bytes=len(nro), nro_sha256=sha256(nro).hexdigest(),
                elf_sha256=sha256(elf).hexdigest(), segments=segments, bss_bytes=bss,
                sierra_path=current, carlnx_path=legacy, structure_only=args.structure_only, **assets)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("nro", type=Path)
    parser.add_argument("--elf", type=Path, help="unstripped link ELF, default NRO sibling with .elf extension")
    parser.add_argument("--nacp", type=Path, help="require exact NACP bytes")
    parser.add_argument("--icon", type=Path, help="require exact icon JPEG bytes")
    for key in ("title", "author", "version"):
        parser.add_argument("--" + key, help=f"require exact NACP {key}")
    parser.add_argument("--structure-only", action="store_true", help="skip SierraSA SD path requirement")
    args = parser.parse_args()
    try:
        elf = args.elf or args.nro.with_suffix(".elf")
        result = validate(args.nro.read_bytes(), elf.read_bytes(), args)
    except (ValueError, OSError, struct.error) as error:
        print(json.dumps(dict(ok=False, error=str(error))))
        return 1
    print(json.dumps(result, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
