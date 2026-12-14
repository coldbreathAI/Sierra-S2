#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run with python3 -B port/switch2/setup/test_prepare.py. No game files needed."""
import contextlib
import hashlib
import io
import os
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

import prepare


class PackageTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.pc = self.root / "Clean PC install"
        self.out = self.root / "Output \u2606"
        self.nro = self.root / "sample.nro"
        header = bytearray(4096)
        struct.pack_into("<I", header, 4, 240)
        header[16:20] = b"NRO0"
        struct.pack_into("<I", header, 24, 4096)
        struct.pack_into("<4sII", header, 304, b"OUN0", 2, 1)
        self.nro.write_bytes(header + b"ASET")
        for name in ("DATA/gTa.DAt", "models/IMG", "data_extra/test.dat", "DATA/injected.asi",
                     "gta_sa.EXE", "X.DLL", "mods/custom/texture.txd", "user/save.b"):
            path = self.pc / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"fixture")
        self.files = dict.fromkeys(("data/gta.dat", "models/img", "movies/Logo.mpg"),
                                  hashlib.sha256(b"fixture").hexdigest())

    def build(self, **args):
        with patch.object(prepare, "manifest", return_value=self.files), \
                patch.object(prepare, "RELEASE", self.root / "release"), \
                contextlib.redirect_stdout(io.StringIO()):
            prepare.prepare(self.pc, self.out, self.nro, **args)

    def test_interactive_paths(self):
        with patch("builtins.input", side_effect=[f'"{self.pc}"', "", str(self.root)]) as ask:
            self.assertEqual(prepare.prompt(False), (self.pc, self.root / "Ready-for-SD", None))
        self.assertIn("Choose the installed PC", ask.call_args_list[0].args[0])
        self.assertIn("Enter to skip", ask.call_args_list[1].args[0])
        self.assertIn("Ready-for-SD", ask.call_args_list[2].args[0])

    def test_default_output(self):
        with patch("sys.argv", ["prepare.py", "--pc", str(self.pc)]), patch.object(prepare, "prepare") as run:
            self.assertEqual(prepare.main(), 0)
        self.assertEqual(run.call_args.args[:2], (self.pc, Path("Ready-for-SD")))

    def test_only_english_mod_guide_is_copied(self):
        docs = self.root / "release/mods"
        docs.mkdir(parents=True)
        (docs / "README.txt").write_bytes(b"Mod setup")
        (docs / "other.txt").write_bytes(b"unrelated")
        self.build()
        dst = self.out / "switch/SierraSA/mods"
        self.assertEqual(list(dst.iterdir()), [dst / "README.txt"])
        self.assertEqual((dst / "README.txt").read_bytes(), b"Mod setup")

    def test_reference_lists(self):
        names = prepare.manifest(prepare.HERE / "pc.sha256", 407)
        self.assertIn("data/script/main.scm", names)
        self.assertIn("text/spanish.gxt", names)
        self.assertEqual(len(prepare.manifest(prepare.HERE / "ps2-input.sha256", 8)), 8)

    def test_manifest_validation(self):
        fixture = self.root / "examples"
        for name in ("data/../user/foo", "data/test.EXE", "text/x.dll", "mods/other", "/absolute"):
            fixture.write_text("0" * 64 + "  " + name, encoding="ascii")
            with self.assertRaises(ValueError):
                prepare.manifest(fixture, 1)

    def test_no_mods_saves_or_executables(self):
        self.build()
        dst = self.out / "switch" / "SierraSA"
        names = {p.relative_to(dst).as_posix() for p in dst.rglob("*") if p.is_file()}
        self.assertEqual(names, {"data/gta.dat", "models/img", "SierraSA.nro"})
        self.assertTrue((dst / "mods").is_dir())
        self.assertEqual((self.pc / "user/save.b").read_bytes(), b"fixture")

    def test_no_overwrites(self):
        target = self.out / "switch/SierraSA/user/GTASAsf1.b"
        target.parent.mkdir(parents=True)
        target.write_bytes(b"keep")
        with self.assertRaises(FileExistsError):
            self.build()
        self.assertEqual(target.read_bytes(), b"keep")

    def test_changed_required_file(self):
        (self.pc / "DATA/gTa.DAt").write_bytes(b"mod")
        with self.assertRaisesRegex(ValueError, "data/gta.dat"):
            self.build()
        self.assertFalse(self.out.exists())
        self.assertFalse(list(self.root.glob("s2-*")))

    def test_missing_data(self):
        (self.pc / "models/IMG").unlink()
        with self.assertRaisesRegex(ValueError, "models/img"):
            self.build()
        self.assertFalse(self.out.exists())

    def test_source_and_destination_must_be_separate(self):
        self.out = self.pc / "new"
        with self.assertRaises(ValueError):
            self.build()
        self.assertFalse(self.out.exists())

    def test_invalid_nro(self):
        self.nro.write_bytes(b"wrong")
        with self.assertRaises(ValueError):
            self.build()
        self.assertFalse(self.out.exists())

    def test_disc_failure_does_not_publish_pc_only(self):
        invalid_iso = self.root / "bad.iso"
        invalid_iso.write_bytes(b"wrong")
        with patch.object(prepare, "ps2_pack", side_effect=ValueError("ISO")):
            with self.assertRaisesRegex(ValueError, "ISO"):
                self.build(ps2=invalid_iso, converter=Path(os.sys.executable))
        self.assertFalse(self.out.exists())
        self.assertFalse(list(self.root.glob("s2-*")))

    @unittest.skipIf(os.name == "nt", "Windows generally merges equivalent names")
    def test_ambiguous_names(self):
        (self.pc / "data").mkdir()
        with self.assertRaises(ValueError):
            self.build()
        self.assertFalse(self.out.exists())


if __name__ == "__main__":
    unittest.main()

