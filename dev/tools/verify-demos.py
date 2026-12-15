"""Verify all MMCX demos in a portable Mesen2 --testrunner instance."""
import os
import pathlib
import shutil
import struct
import subprocess
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
BUILD = ROOT / "dev/mesen2/bin/win-x64/Release"
PORTABLE = ROOT / "build/mesen-test"
MESEN = PORTABLE / "Mesen.exe"
LUA = ROOT / "dev/tools/verify.lua"
OUT = ROOT / "build/verify"

DEMOS = [
    "starflight3d", "colonysim", "worldstream", "crypt3d", "turbooutrun",
    "fractalscope", "voxelflight", "synthstudio", "galaxyforge", "neonpinball",
    "murmuration", "clothlab", "riftloop", "lumen", "petalwave",
]


def setup_portable():
    if PORTABLE.exists():
        shutil.rmtree(PORTABLE)
    shutil.copytree(BUILD, PORTABLE)
    (PORTABLE / "settings.json").write_text("{}", encoding="utf-8")


def write_png(path: pathlib.Path, rgb: bytes, w: int = 256, h: int = 240):
    def chunk(tag: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    rows = b"".join(b"\x00" + rgb[y * w * 3 : (y + 1) * w * 3] for y in range(h))
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    idat = zlib.compress(rows, 6)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b""))


def main() -> int:
    OUT.mkdir(parents=True, exist_ok=True)
    setup_portable()

    ok = True
    for name in DEMOS:
        rom = ROOT / f"build/{name}.nes"
        raw = OUT / f"{name}.rgb"
        png = OUT / f"{name}.png"
        env = os.environ.copy()
        env["MMCX_VERIFY_RAW"] = str(raw)
        env["MMCX_VERIFY_NAME"] = name
        res = subprocess.run(
            [str(MESEN), "--testrunner", str(rom), str(LUA), "--debug.scriptWindow.allowIoOsAccess=true", "--nes.port1.type=NesController", "--timeout=20"],
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
        )
        for line in (res.stdout + "\n" + res.stderr).splitlines():
            if "VERIFY" in line or "error" in line.lower():
                print(line)
        if res.returncode != 0 or not raw.exists() or raw.stat().st_size != 256 * 240 * 3:
            print(f"FAIL: {name} (rc={res.returncode})", file=sys.stderr)
            ok = False
            continue
        rgb = raw.read_bytes()
        write_png(png, rgb)
        colors = {rgb[i : i + 3] for i in range(0, len(rgb), 3)}
        print(f"  -> {png.name}: {len(colors)} unique NES colors rendered")
        if len(colors) < 4:
            print(f"FAIL: {name} rendered fewer than 4 colors", file=sys.stderr)
            ok = False

    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
