#!/usr/bin/env python3
"""Measure lossless dictionary compression of a PE executable's .text section.

Analysis prototype only: it does not modify or produce a runnable PE.
"""
from __future__ import annotations
import argparse, binascii, lzma, struct, zlib
from pathlib import Path


def pe_text_section(path: Path) -> bytes:
    data = path.read_bytes()
    if data[:2] != b"MZ":
        raise ValueError("Not a PE file: missing MZ signature")
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\\0\\0":
        raise ValueError("Not a PE file: missing PE signature")
    sections = struct.unpack_from("<H", data, pe + 6)[0]
    opt_size = struct.unpack_from("<H", data, pe + 20)[0]
    magic = struct.unpack_from("<H", data, pe + 24)[0]
    if magic not in (0x10B, 0x20B):
        raise ValueError(f"Unsupported PE optional-header magic: {magic:#x}")
    table = pe + 24 + opt_size
    for i in range(sections):
        off = table + 40 * i
        name = data[off:off + 8].split(b"\\0", 1)[0]
        if name == b".text":
            raw_size, raw_ptr = struct.unpack_from("<II", data, off + 16)
            if raw_ptr + raw_size > len(data):
                raise ValueError(".text section extends beyond end of file")
            return data[raw_ptr:raw_ptr + raw_size]
    raise ValueError("PE has no .text section")


def lzss_encode(src: bytes) -> bytes:
    # Groups of 8 tokens; one flag bit per token. Match = 12-bit distance,
    # 4-bit (length-3), with a 4096-byte window and maximum match length 18.
    out = bytearray()
    chains: dict[bytes, list[int]] = {}
    pos, size = 0, len(src)
    while pos < size:
        flag_pos = len(out)
        out.append(0)
        flags = 0
        for bit in range(8):
            if pos >= size:
                break
            best_len = best_dist = 0
            if pos + 3 <= size:
                candidates = chains.get(src[pos:pos + 3], ())
                checked = 0
                for prev in reversed(candidates):
                    dist = pos - prev
                    if dist > 4096:
                        break
                    checked += 1
                    if checked > 96:
                        break
                    limit = min(18, size - pos)
                    length = 3
                    while length < limit and src[prev + length] == src[pos + length]:
                        length += 1
                    if length > best_len:
                        best_len, best_dist = length, dist
                        if length == limit:
                            break
            if best_len >= 3:
                out.extend(struct.pack("<H", ((best_dist - 1) << 4) | (best_len - 3)))
                consumed = best_len
                flags |= 1 << bit
            else:
                out.append(src[pos])
                consumed = 1
            for q in range(pos, min(pos + consumed, size - 2)):
                bucket = chains.setdefault(src[q:q + 3], [])
                bucket.append(q)
                while bucket and q - bucket[0] > 4096:
                    del bucket[0]
            pos += consumed
        out[flag_pos] = flags
    return bytes(out)


def lzss_decode(src: bytes, expected_size: int) -> bytes:
    out = bytearray()
    p = 0
    while p < len(src) and len(out) < expected_size:
        flags = src[p]
        p += 1
        for bit in range(8):
            if len(out) >= expected_size:
                break
            if flags & (1 << bit):
                if p + 2 > len(src):
                    raise ValueError("Truncated LZSS back-reference")
                word = struct.unpack_from("<H", src, p)[0]
                p += 2
                distance, length = (word >> 4) + 1, (word & 15) + 3
                if distance > len(out):
                    raise ValueError("Invalid LZSS back-reference distance")
                for _ in range(length):
                    out.append(out[-distance])
            else:
                if p >= len(src):
                    raise ValueError("Truncated LZSS literal")
                out.append(src[p])
                p += 1
    if len(out) != expected_size or p != len(src):
        raise ValueError("LZSS round-trip size/stream mismatch")
    return bytes(out)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("exe", type=Path)
    ap.add_argument("--out", type=Path, default=Path("DEADZONE.text.dztxt"))
    args = ap.parse_args()
    raw = pe_text_section(args.exe)
    custom = lzss_encode(raw)
    if lzss_decode(custom, len(raw)) != raw:
        raise SystemExit("ERROR: custom dictionary codec round-trip failed")
    z = zlib.compress(raw, 9)
    if zlib.decompress(z) != raw:
        raise SystemExit("ERROR: zlib round-trip failed")
    filters = [{"id": lzma.FILTER_LZMA2, "dict_size": 1 << 20, "lc": 3,
                "lp": 0, "pb": 2, "mode": lzma.MODE_NORMAL,
                "nice_len": 64, "mf": lzma.MF_BT4, "depth": 0}]
    lz = lzma.compress(raw, format=lzma.FORMAT_RAW, filters=filters)
    if lzma.decompress(lz, format=lzma.FORMAT_RAW, filters=filters) != raw:
        raise SystemExit("ERROR: LZMA round-trip failed")
    # DZT1: magic, version, codec, raw bytes, payload bytes, CRC32.
    header = struct.pack("<4sHHIII", b"DZT1", 1, 1, len(raw), len(custom),
                         binascii.crc32(raw) & 0xFFFFFFFF)
    args.out.write_bytes(header + custom)
    print(f"PE .text raw:       {len(raw):,} bytes")
    print(f"Custom LZSS:        {len(custom):,} bytes ({100*len(custom)/len(raw):.1f}% of raw)")
    print(f"zlib level 9:       {len(z):,} bytes ({100*len(z)/len(raw):.1f}% of raw)")
    print(f"LZMA2 1 MiB dict:   {len(lz):,} bytes ({100*len(lz)/len(raw):.1f}% of raw)")
    print(f"DZT1 archive:       {args.out.stat().st_size:,} bytes (header included)")
    print(f"CRC32:              {binascii.crc32(raw) & 0xFFFFFFFF:08X}")
    print("Round-trip checks:  PASS (all codecs byte-exact)")
    print("NOTE: analysis probe only; not a runnable/self-unpacking PE.")


if __name__ == "__main__":
    main()
