#!/usr/bin/env python3
"""Compare and optionally rewrite embedded GLSL with the game's exact LZ token format."""
import pathlib, re, subprocess, sys, tempfile

SOURCE = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "deadzone/main.cpp")
MINIFIER = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else "shader_minifier.exe")
OUTPUT = pathlib.Path(sys.argv[3]) if len(sys.argv) > 3 else None

def unpack(src, raw_size):
    si = di = 0
    out = bytearray()
    while si < len(src) and di < raw_size:
        flags = src[si]; si += 1
        for bit in range(8):
            if di >= raw_size:
                break
            if flags & (1 << bit):
                if si + 1 >= len(src):
                    raise ValueError("truncated back-reference")
                token = src[si] | (src[si + 1] << 8); si += 2
                dist, length = (token >> 4) + 1, (token & 15) + 3
                if dist > len(out) or length > raw_size - len(out):
                    raise ValueError("invalid back-reference")
                for _ in range(length):
                    out.append(out[-dist])
                    di += 1
            else:
                if si >= len(src):
                    raise ValueError("truncated literal")
                out.append(src[si]); si += 1
                di += 1
    if di != raw_size or si != len(src):
        raise ValueError(f"round-trip mismatch: output={di}/{raw_size}, input={si}/{len(src)}")
    return bytes(out)

def pack(src):
    """Greedy encoder matching unpackData(): 4 KiB distance, 3..18 byte matches."""
    out = bytearray()
    pos = 0
    while pos < len(src):
        flag_at = len(out)
        out.append(0)
        flags = 0
        for bit in range(8):
            if pos >= len(src):
                break
            best_len = best_dist = 0
            start = max(0, pos - 4096)
            for prev in range(pos - 1, start - 1, -1):
                dist = pos - prev
                limit = min(18, len(src) - pos)
                length = 0
                while length < limit and src[pos + length] == src[pos + length - dist]:
                    length += 1
                if length >= 3 and length > best_len:
                    best_len, best_dist = length, dist
                    if length == limit:
                        break
            if best_len >= 3:
                flags |= 1 << bit
                token = ((best_dist - 1) << 4) | (best_len - 3)
                out.extend((token & 255, token >> 8))
                pos += best_len
            else:
                out.append(src[pos])
                pos += 1
        out[flag_at] = flags
    return bytes(out)

text = SOURCE.read_text(encoding="utf-8")
pattern = re.compile(
    r"static const unsigned char\s+(\w+)\[\]\s*=\s*\{(.*?)\};"
    r"\s*static const unsigned short\s+(\w+_RAW)\s*=\s*(\d+)\s*;",
    re.S,
)
rows = []
minified_by_name = {}
with tempfile.TemporaryDirectory() as td:
    tmp = pathlib.Path(td)
    for name, body, raw_name, raw_s in pattern.findall(text):
        if not (name.endswith("_VS") or name.endswith("_FS")):
            continue
        packed = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{1,2})", body))
        raw = unpack(packed, int(raw_s))
        src = tmp / f"{name}.glsl"
        dst = tmp / f"{name}.min.glsl"
        src.write_bytes(raw)
        proc = subprocess.run(
            [str(MINIFIER.resolve()), "--format", "text", "--preserve-externals",
             "-o", str(dst), str(src)],
            capture_output=True, text=True,
        )
        if proc.returncode:
            raise SystemExit(f"{name}: Shader Minifier failed: {proc.stderr}\n{proc.stdout}")
        mini = dst.read_bytes()
        new_packed = pack(mini)
        if unpack(new_packed, len(mini)) != mini:
            raise SystemExit(f"{name}: internal LZ round-trip failed")
        minified_by_name[name] = (mini, new_packed, raw_name)
        rows.append((name, len(raw), len(packed), len(mini), len(new_packed)))
if not rows:
    raise SystemExit("No packed shader arrays found")
print("Shader Minifier comparison using the game's LZ format")
print("Shader       raw   old-LZ  minified  new-LZ  delta")
for name, raw, old, mini, new in rows:
    print(f"{name:10s} {raw:5d} {old:7d} {mini:9d} {new:7d} {new-old:+6d}")
print(f"TOTAL      {sum(r[1] for r in rows):5d} {sum(r[2] for r in rows):7d} "
      f"{sum(r[3] for r in rows):9d} {sum(r[4] for r in rows):7d} "
      f"{sum(r[4]-r[2] for r in rows):+6d}")

if OUTPUT:
    def replace_shader(match):
        name, body, raw_name, raw_s = match.groups()
        if name not in minified_by_name:
            return match.group(0)
        mini, packed_new, _ = minified_by_name[name]
        values = ",".join(f"0x{b:02x}" for b in packed_new)
        lines = [values[i:i+96] for i in range(0, len(values), 96)]
        array_body = ",\n ".join(lines)
        return (f"static const unsigned char {name}[] = {{\n {array_body}\n}};\n"
                f"static const unsigned short {raw_name} = {len(mini)};")
    rewritten = pattern.sub(replace_shader, text)
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text(rewritten, encoding="utf-8")
    print(f"Candidate source written to {OUTPUT}; original source unchanged.")
else:
    print("Read-only mode: no source files or embedded shader arrays were modified.")
