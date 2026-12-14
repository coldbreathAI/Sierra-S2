# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the CLI against files produced by test.cpp (in a private build tree)."""
import struct
import subprocess
import sys
import tempfile
from pathlib import Path


def run(src, dst, expected):
    proc = subprocess.run([exe, src, dst], capture_output=True, timeout=15)
    assert proc.returncode == expected, (src, dst, proc.returncode, proc.stderr)


def reject(data, ext):
    src = tmp / ('invalid' + ext)
    dst = tmp / ('unexpected' + ext)
    src.write_bytes(data)
    run(src, dst, 1)
    assert not dst.exists()


def check(ext, name, magic, position):
    src = tmp / ('input_' + name + ext)
    dst = tmp / ('converted_' + name + ext)
    data = (fixtures / (name + ext)).read_bytes()
    src.write_bytes(data)
    run(src, src, 1)
    run(src, dst, 0)
    output = dst.read_bytes()
    assert src.read_bytes() == data and output != data
    run(src, dst, 1)
    assert dst.read_bytes() == output
    assert struct.unpack_from('<I', output, 4)[0] + 12 == len(output)
    mid = data.index(magic) + position
    reject(data[:mid] + struct.pack('<I', 9) + data[mid+4:], ext)
    reject(data[:-1], ext)
    reject(data[:4] + b'\xff'*4 + data[8:], ext)
    reject(b'', ext)
    reject(data + b'xyz', ext)
    padded = tmp / ('padded' + ext)
    src.write_bytes(data + b'\x00' * (-len(data) % 2048))
    run(src, padded, 0)
    assert padded.read_bytes() == output
    if ext == '.txd':
        reject(output, ext)
        bad = bytearray(data)
        struct.pack_into('<I', bad, mid + 12, 36)
        reject(bad, ext)
    else:
        src.write_bytes(data + data)
        double = tmp / 'double.dff'
        run(src, double, 0)
        assert double.read_bytes() == output + output


if __name__ == '__main__':
    exe, fixtures = (Path(arg).resolve() for arg in sys.argv[1:])
    with tempfile.TemporaryDirectory(dir=fixtures) as directory:
        tmp = Path(directory)
        check('.txd', 'pattern', b'PS2\x00', 0)
        check('.dff', 'triangle', struct.pack('<I', 0x510), 24)
        run(fixtures / 'pattern.txd', tmp / 'bad.dff', 1)
    print('OK: CLI validation, invalid platforms, bounds, no overwrite, sector padding and multiple clumps')

