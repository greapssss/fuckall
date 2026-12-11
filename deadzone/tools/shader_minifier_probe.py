#!/usr/bin/env python3
"""Read-only Shader Minifier probe for the game's already-LZ-packed GLSL arrays."""
import pathlib, re, subprocess, sys, tempfile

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
                for _ in range(length): out.append(out[-dist])
            else:
                if si >= len(src): raise ValueError(f"truncated literal at src={si}/{len(src)} raw={di}/{raw} flags={flags:#04x} bit={bit}")
                out.append(src[si]); si += 1
    if len(out) != raw or si != len(src): raise ValueError("round-trip length mismatch")
    return bytes(out)

def pack(data):
    out = bytearray(); pos = 0
    while pos < len(data):
        flag_pos = len(out); out.append(0); flags = 0
        for bit in range(8):
            if pos >= len(data): break
            best_len = best_dist = 0
            start = max(0, pos - 4096)
            for candidate in range(pos - 1, start - 1, -1):
                if data[candidate] != data[pos]: continue
                length = 1
                while length < 18 and pos + length < len(data) and data[candidate + length] == data[pos + length]:
                    length += 1
                if length >= 3 and length > best_len:
                    best_len, best_dist = length, pos - candidate
                    if length == 18: break
            if best_len >= 3:
                token = ((best_dist - 1) << 4) | (best_len - 3)
                out.extend((token & 255, token >> 8)); pos += best_len
                flags |= 1 << bit
            else:
                out.append(data[pos]); pos += 1
        out[flag_pos] = flags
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
        repacked = pack(mini)
        try:\n            restored = unpack(repacked, len(mini))\n        except Exception as exc:\n            raise SystemExit(f"{name}: repack round-trip failed; packed={len(repacked)} raw={len(mini)}: {exc}")\n        if restored != mini: raise SystemExit(f"{name}: local pack round-trip mismatch")
        rows.append((name, len(raw), len(packed), len(mini), len(repacked), len(repacked)-len(packed)))
if not rows:
    raise SystemExit("No packed shader arrays found")
print("Read-only Shader Minifier + existing LZ codec comparison")
print("Shader       raw   old-LZ  minified  min-LZ  delta")
for row in rows: print(f"{row[0]:10s} {row[1]:5d} {row[2]:7d} {row[3]:8d} {row[4]:7d} {row[5]:+6d}")
print(f"TOTAL       {sum(r[1] for r in rows):5d} {sum(r[2] for r in rows):7d} {sum(r[3] for r in rows):8d} {sum(r[4] for r in rows):7d} {sum(r[5] for r in rows):+6d}")
print("No source files or embedded shader arrays were modified.")
