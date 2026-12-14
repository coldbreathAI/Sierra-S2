"""Host C++98 checks, Linux or WSL. No game files needed.

Run python3 port/switch2/tests/lighting/run.py. Optionally add --pc FILE
and/or --ps2 FILE. Use - for one input stream. All data stays in memory.
SANITIZE=1 enables address, undefined behaviour and float-cast checks.
"""
import argparse
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile


HERE = Path(__file__).resolve().parent
GAME = HERE.parents[3] / "src/Game"


def isolated_loader():
    # Keep the actual loader, sample times, table types and blend arithmetic.
    # This avoids linking the game or duplicating the parser in the test.
    core = GAME / "Core"
    source = (core / "Init_overlay.cpp").read_text()
    start = source.rindex("namespace\n{", 0, source.index("    struct SierraBand"))
    loader = source[start:source.index("void CPopCycle::Initialise()", start)]
    declarations = (core / "TimeCycle.h").read_text()
    arrays = re.findall(r"static (\w+) (m_\w+)(\[NUM_TIMECYCLE_HOURS\]\[NUM_TIMECYCLE_WEATHERS\]);",
                        declarations)
    if not arrays:
        raise RuntimeError("Missing CTimeCycle tables")
    result = "struct CTimeCycle {\nstatic void Initialise(bool);\n"
    result += """static float m_ExtraColourInter;
    static float GetAmbientRed() { ++reads; return 0.25f; }
    static float GetAmbientGreen() { ++reads; return 0.5f; }
    static float GetAmbientBlue() { ++reads; return 1.1f; }
"""
    result += "".join(f"static {t} {name}{dims};\n" for t, name, dims in arrays) + "};\n"
    result += "float CTimeCycle::m_ExtraColourInter;\n"
    result += "".join(f"{t} CTimeCycle::{name}{dims};\n" for t, name, dims in arrays)
    cycle = (core / "TimeCycle.cpp").read_text()
    result += next(l for l in cycle.splitlines() if l.startswith("static uint8 aTimeSamples[")) + "\n"
    files = (core / "FileLoader.cpp").read_text()
    start = files.index("char *CFileLoader::LoadLine(s_native fid)")
    result += files[start:files.index("\n}", start) + 2] + "\n"
    fx = (GAME / "Renderer/PostEffects.cpp").read_text()
    start = fx.index("    struct ConsoleBands")
    result += loader + fx[start:fx.index("\n    };", start) + 7] + "\n"
    grass = (GAME / "Pipes/PC_GrassRenderer.cpp").read_text()
    start = grass.index("    struct SierraGrassLight")
    return result + grass[start:grass.index("\n    };", start) + 7] + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pc", type=Path)
    parser.add_argument("--ps2", type=Path)
    args = parser.parse_args()
    if args.pc == args.ps2 == Path("-"):
        parser.error("Only one table can come from stdin")
    with tempfile.TemporaryDirectory(prefix="sierra-light-") as work:
        binary = Path(work) / "check"
        (Path(work) / "lighting.inc").write_text(isolated_loader())
        cc = shlex.split(os.environ.get("CXX", "g++"))
        flags = ["-std=gnu++98", "-O1", "-funsigned-char", "-fno-exceptions", "-fno-rtti",
                 "-D_GNU_SOURCE", "-DPLATFORM_LINUX", "-I", GAME, "-I", work]
        if os.getenv("SANITIZE") == "1":
            flags.extend(["-g", "-fsanitize=address,undefined,float-cast-overflow",
                          "-fno-sanitize-recover=all", "-fno-omit-frame-pointer", "-no-pie"])
        subprocess.run(cc + flags + [HERE / "test.cpp", "-o", binary], check=True)
        subprocess.run([binary], check=True)
        for mode, path in (("pc", args.pc), ("ps2", args.ps2)):
            if path:
                data = sys.stdin.buffer.read() if path == Path("-") else path.read_bytes()
                subprocess.run([binary, mode], input=data, check=True)


if __name__ == "__main__":
    main()
