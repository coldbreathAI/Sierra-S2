"""Run with python3 port/switch2/tests/check_options.py on Linux or WSL.

Needs a GNU-compatible C++ compiler, glibc and linker. Uses the real settings and
options sources. Caller data, user directories and project builds are unused.
CXX overrides g++. Set SANITIZE=1 for address and undefined behavior checks.
"""
import configparser
import os
from pathlib import Path
import shlex
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
PLATFORM = ROOT / "port/linux/platform"
DEFAULTS = (1, 1, 15)
CHANGED = (2, 0, 6)
OTHER = "[Other]\nKeep=x=y\n"
SAVED = OTHER + "[Sierra]\nIntro=0\nFixMask=06\nProfile=2\n"


def build(binary, switch):
    args = shlex.split(os.environ.get("CXX", "g++"))
    args += ["-std=gnu++98", "-O1", "-fno-exceptions", "-fno-rtti", "-pthread",
             "-I", str(ROOT / "src/Game"), "-I", str(PLATFORM), "-pipe",
             "-Wl,--wrap=fflush,--wrap=rename,--wrap=fopen,--wrap=fclose"]
    if switch:
        args += ["-D__SWITCH__", "-D__SWITCH2__"]
    if os.getenv("SANITIZE") == "1":
        args += ["-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-no-pie"]
    subprocess.run(args + [Path(__file__).resolve().with_name("options.cpp"), PLATFORM / "SierraOptions.cpp",
                           PLATFORM / "settings.cpp", "-o", binary], cwd=binary.parent, check=True)


def exercise(root, switch):
    binary = root / "test-options"
    build(binary, switch)
    ini = root / "settings.ini"
    pending, backup, temporary = (root / ("settings.ini." + s) for s in ("pending", "bak", "new"))
    (root / ".sierra-options-test").touch()
    count = 0

    def run(mode, expected=DEFAULTS):
        nonlocal count
        subprocess.run([binary, mode, *map(str, expected)], cwd=root, check=True)
        count += 1

    def clear():
        for path in (ini, pending, backup, temporary):
            path.unlink(missing_ok=True)

    def verify(expected):
        config = configparser.ConfigParser()
        config.read(ini)
        assert tuple(config.getint("Sierra", key) for key in ("Profile", "Intro", "FixMask")) == expected
        assert config["Other"]["Keep"] == "x=y"
        assert not temporary.exists() and not pending.exists()
        run("read", expected)  # fresh process, no cached INI values

    run("invalid")
    assert not ini.exists()
    ini.write_text(OTHER)
    run("cycle")
    verify(CHANGED)
    run("restore", CHANGED)
    verify((2, 0, 15))

    for fault in ("open", "flush", "close", "install"):
        for present in (False, True):
            clear()
            if present:
                ini.write_text(SAVED)
            if fault == "open":
                temporary.mkdir()
            expected = CHANGED if present else DEFAULTS
            run(fault, expected)
            if fault == "open":
                temporary.rmdir()
            assert not pending.exists() and not temporary.exists()
            assert (ini.read_text() == SAVED) if present else not ini.exists()
            run("read", expected)

    for mode in ("read-denied", "read-short", "read-close", "read-huge"):
        clear()
        data = SAVED + ("Key=" + "X" * 65536 + "\n" if mode == "read-huge" else "")
        ini.write_text(data)
        run(mode, CHANGED)
        assert ini.read_text() == data and not temporary.exists()

    if switch:
        clear()
        pending.write_text(SAVED)
        run("read-pending", CHANGED)
        assert ini.read_text() == SAVED and not pending.exists()
        clear()
        ini.write_text(SAVED)
        run("defer", CHANGED)  # installation and immediate rollback both fail
        assert not ini.exists() and pending.read_text() == SAVED
        run("read", CHANGED)  # pending restored before options are applied
        assert ini.read_text() == SAVED and not pending.exists()
        pending.write_text("[Sierra]\nProfile=0\n")
        run("read", CHANGED)  # committed file wins over stale pending
        assert ini.read_text() == SAVED and backup.read_text() == "[Sierra]\nProfile=0\n"

    clear()
    long_value = "X" * 1018 + "Profile=0"
    ini.write_text("[Sierra]\nJunk=" + long_value + "\n")
    run("restore")
    assert "Junk=" + long_value + "\n" in ini.read_text()
    for values, expected in [
        ("; comment\r\nProfile = 2 \r\n Intro = 0\nFixMask= 6", CHANGED),
        ("Profile=0\nIntro=0\nFixMask=0", (0, 0, 0)),
        ("Profile=2\nProfile=0\nFixMask=1", (0, 1, 1)),
        ("Profile=3\nIntro=2\nFixMask=16", DEFAULTS),
        ("Profile=002\nIntro=000\nFixMask=006", CHANGED),
        ("Profile=0002\nIntro=0000\nFixMask=0006", DEFAULTS),
        ("[Sierra\nProfile=0\nIntro=0\nFixMask=6", DEFAULTS),
        ("[Other]\n[Sierra\nProfile=0\n[Sierra]\nIntro=0", (1, 0, 15)),
        ("Profile=2\nProfile=0\0bad\nIntro=0\nFixMask=6", CHANGED),
        ("Junk=" + long_value, DEFAULTS),
        ("Profile=2\nIntro=bad\nFixMask=-1", (2, 1, 15)),
        ("Profile=+2\nIntro=-0\nFixMask=0xE", DEFAULTS),
        ("Profile=\nIntro= \nFixMask=", DEFAULTS),
        ("Profile=2x\nIntro=0.0\nFixMask=" + "9" * 150, DEFAULTS),
        ("Profile=" + "0" * 31 + "x\nIntro=0\nFixMask=4", (1, 0, 4)),
    ]:
        ini.write_text("[Sierra]\n" + values + "\n")
        try:
            run("read", expected)
        except subprocess.CalledProcessError:
            print("Rejected fixture:", repr(values), "expected", expected, flush=True)
            raise
    print(("Switch file replacement" if switch else "POSIX replacement"), count, "isolated runs passed")


if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Run without -O so disk assertions are checked.")
    for use_switch in (True, False):
        with tempfile.TemporaryDirectory(prefix="sierra-options-") as directory:
            exercise(Path(directory), use_switch)
