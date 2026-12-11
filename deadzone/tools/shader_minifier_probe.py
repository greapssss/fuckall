#!/usr/bin/env python3
"""Read-only Shader Minifier probe for the game's already-LZ-packed GLSL arrays."""
import pathlib, re, subprocess, sys, tempfile, zlib

SOURCE = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "deadzone/main.cpp")
MINIFIER = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else "shader_minifier.exe")

def unpack(src, raw):
    si = di = 0
    out = bytearray()
    while si < len(src) and di < raw:
        flags = src[si]; si += 1
        for bit in range(8):
            if di >= raw: break
            if flags & (1 << bit):
                if si + 1 >= len(src): raise ValueError("truncated backref")
                token = src[si] | (src[si+1] << 8); si += 2
                dist, length = (token >> 4) + 1, (token & 15) + 3
                if dist > len(out) or length > raw - len(out): raise ValueError("invalid backref")
                for _ in range(length): out.append(out[-dist]); di += 1
            else:
                if si >= len(src): raise ValueError(f"truncated literal at src={si}/{len(src)} raw={di}/{raw} flags={flags:#04x} bit={bit}")
                out.append(src[si]); si += 1; di += 1
    if len(out) != raw or si != len(src): raise ValueError("round-trip length mismatch")
    return bytes(out)


text = SOURCE.read_text(encoding="utf-8")
pattern = re.compile(r"static const unsigned char\s+(\w+)\[\]\s*=\s*\{(.*?)\};\s*static const unsigned short\s+\w+_RAW\s*=\s*(\d+)\s*;", re.S)
rows = []
with tempfile.TemporaryDirectory() as td:
    tmp = pathlib.Path(td)
    for name, body, raw_s in pattern.findall(text):
        if not (name.endswith('_VS') or name.endswith('_FS')):
            continue
        packed = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{1,2})", body))
        raw = unpack(packed, int(raw_s))
        src = tmp / f"{name}.glsl"
        dst = tmp / f"{name}.min.glsl"
        src.write_bytes(raw)
        proc = subprocess.run([str(MINIFIER.resolve()), "--format", "text", "--preserve-externals", "-o", str(dst), str(src)], capture_output=True, text=True)
        if proc.returncode:
            raise SystemExit(f"{name}: Shader Minifier failed: {proc.stderr}\n{proc.stdout}")
        mini = dst.read_bytes()
        old_z = len(zlib.compress(raw, 9))
        new_z = len(zlib.compress(mini, 9))
        rows.append((name, len(raw), len(packed), len(mini), old_z, new_z, new_z-old_z))
if not rows:
    raise SystemExit("No packed shader arrays found")
print("Read-only Shader Minifier comparison (zlib is a proxy, not the game codec)")
print("Shader       raw   old-LZ  minified  zlib-old  zlib-new  z-delta")
for row in rows: print(f"{row[0]:10s} {row[1]:5d} {row[2]:7d} {row[3]:8d} {row[4]:9d} {row[5]:9d} {row[6]:+8d}")
print(f"TOTAL       {sum(r[1] for r in rows):5d} {sum(r[2] for r in rows):7d} {sum(r[3] for r in rows):8d} {sum(r[4] for r in rows):9d} {sum(r[5] for r in rows):9d} {sum(r[6] for r in rows):+8d}")
print("No source files or embedded shader arrays were modified.")
