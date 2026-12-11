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
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("Not a PE file: missing PE signature")
    sections = struct.unpack_from("<H", data, pe + 6)[0]
    opt_size = struct.unpack_from("<H", data, pe + 20)[0]
    magic = struct.unpack_from("<H", data, pe + 24)[0]
    if magic not in (0x10B, 0x20B):
        raise ValueError(f"Unsupported PE optional-header magic: {magic:#x}")
    table = pe + 24 + opt_size
    for i in range(sections):
        off = table + 40 * i
        name = data[off:off + 8].split(b"\0", 1)[0]
        if name == b".text":
            raw_size, raw_ptr = struct.unpack_from("<II", data, off + 16)
            if raw_ptr + raw_size > len(data):
                raise ValueError(".text section extends beyond end of file")
            return data[raw_ptr:raw_ptr + raw_size]
    raise ValueError("PE has no .text section")


def pe_layout(path: Path):
    data = path.read_bytes()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    sections = struct.unpack_from("<H", data, pe + 6)[0]
    opt_size = struct.unpack_from("<H", data, pe + 20)[0]
    opt = pe + 24
    headers_size = struct.unpack_from("<I", data, opt + 60)[0]
    table = opt + opt_size
    entries = []
    for i in range(sections):
        off = table + 40 * i
        name = data[off:off + 8].split(b"\0", 1)[0].decode("ascii", "replace")
        virtual_size, virtual_address, raw_size, raw_ptr = struct.unpack_from("<IIII", data, off + 8)
        characteristics = struct.unpack_from("<I", data, off + 36)[0]
        if raw_size:
            entries.append((name, virtual_size, virtual_address, raw_size, raw_ptr, characteristics,
                            data[raw_ptr:raw_ptr + raw_size]))
    return data, headers_size, entries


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
    image = args.exe.read_bytes()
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
    bcj_filters = [{"id": lzma.FILTER_X86, "start_offset": 0}, *filters]
    lz_bcj = lzma.compress(raw, format=lzma.FORMAT_RAW, filters=bcj_filters)
    if lzma.decompress(lz_bcj, format=lzma.FORMAT_RAW, filters=bcj_filters) != raw:
        raise SystemExit("ERROR: x86-BCJ LZMA round-trip failed")
    # DZT1: magic, version, codec, raw bytes, payload bytes, CRC32.
    header = struct.pack("<4sHHIII", b"DZT1", 1, 1, len(raw), len(custom),
                         binascii.crc32(raw) & 0xFFFFFFFF)
    args.out.write_bytes(header + custom)
    whole_lz = lzma.compress(image, format=lzma.FORMAT_RAW, filters=filters)
    if lzma.decompress(whole_lz, format=lzma.FORMAT_RAW, filters=filters) != image:
        raise SystemExit("ERROR: whole-PE LZMA round-trip failed")
    # Test the x86 BCJ transform across the complete PE as a pure reversible
    # filter. This is a measurement only; it is not assumed to be safe as a
    # loader format until the exact bytes round-trip.
    whole_bcj_lz = lzma.compress(image, format=lzma.FORMAT_RAW, filters=bcj_filters)
    if lzma.decompress(whole_bcj_lz, format=lzma.FORMAT_RAW, filters=bcj_filters) != image:
        raise SystemExit("ERROR: whole-PE BCJ+LZMA round-trip failed")
    filters4 = [{**filters[0], "dict_size": 4 << 20}]
    whole_lz4 = lzma.compress(image, format=lzma.FORMAT_RAW, filters=filters4)
    if lzma.decompress(whole_lz4, format=lzma.FORMAT_RAW, filters=filters4) != image:
        raise SystemExit("ERROR: whole-PE 4MiB LZMA round-trip failed")
    bcj_filters4 = [{"id": lzma.FILTER_X86, "start_offset": 0}, *filters4]
    whole_bcj_lz4 = lzma.compress(image, format=lzma.FORMAT_RAW, filters=bcj_filters4)
    if lzma.decompress(whole_bcj_lz4, format=lzma.FORMAT_RAW, filters=bcj_filters4) != image:
        raise SystemExit("ERROR: whole-PE BCJ+4MiB LZMA round-trip failed")
    whole_z = zlib.compress(image, 9)
    if zlib.decompress(whole_z) != image:
        raise SystemExit("ERROR: whole-PE zlib round-trip failed")
    whole_custom = lzss_encode(image)
    if lzss_decode(whole_custom, len(image)) != image:
        raise SystemExit("ERROR: whole-PE LZSS round-trip failed")
    whole_header = struct.pack("<4sHHIII", b"DZEX", 1, 2, len(image), len(whole_lz),
                               binascii.crc32(image) & 0xFFFFFFFF)
    Path("DEADZONE.whole.dzex").write_bytes(whole_header + whole_lz)
    # Approximate section-wise container: keep PE headers and any gaps/overlay,
    # compress each section independently, and apply x86-BCJ only to .text.
    pe_image, headers_size, entries = pe_layout(args.exe)
    section_payload = 0
    section_meta = 0
    section_details = []
    ranges = []
    for name, vsize, va, raw_size, raw_ptr, characteristics, chunk in entries:
        if name == ".text":
            packed = lzma.compress(chunk, format=lzma.FORMAT_RAW, filters=bcj_filters)
            codec = "BCJ+LZMA2"
        else:
            packed = lzma.compress(chunk, format=lzma.FORMAT_RAW, filters=filters)
            codec = "LZMA2"
        if name == ".text":
            restored = lzma.decompress(packed, format=lzma.FORMAT_RAW, filters=bcj_filters)
        else:
            restored = lzma.decompress(packed, format=lzma.FORMAT_RAW, filters=filters)
        if restored != chunk:
            raise SystemExit(f"ERROR: section round-trip failed for {name}")
        section_payload += len(packed)
        section_meta += 36
        section_details.append((name, raw_size, len(packed), codec))
        ranges.append((raw_ptr, raw_ptr + raw_size))
    ranges.sort()
    gaps = 0
    cursor = headers_size
    for start, end in ranges:
        if start > cursor:
            gaps += start - cursor
        cursor = max(cursor, end)
    overlay = max(0, len(pe_image) - cursor)
    section_container_estimate = 24 + headers_size + section_meta + section_payload + gaps + overlay
    print(f"Whole PE raw:       {len(image):,} bytes")
    print(f"Section-wise pack:  {section_container_estimate:,} bytes (headers/gaps retained)")
    for name, raw_size, packed_size, codec in section_details:
        print(f"  {name:8s} {raw_size:>8,} -> {packed_size:>8,} bytes [{codec}]")
    print(f"Whole PE LZSS:      {len(whole_custom):,} bytes ({100*len(whole_custom)/len(image):.1f}% of raw)")
    print(f"Whole PE zlib 9:    {len(whole_z):,} bytes ({100*len(whole_z)/len(image):.1f}% of raw)")
    print(f"Whole PE LZMA2 1MiB:{len(whole_lz):,} bytes ({100*len(whole_lz)/len(image):.1f}% of raw)")
    print(f"Whole PE BCJ+LZMA:  {len(whole_bcj_lz):,} bytes ({100*len(whole_bcj_lz)/len(image):.1f}% of raw)")
    print(f"Whole PE LZMA2 4MiB:{len(whole_lz4):,} bytes ({100*len(whole_lz4)/len(image):.1f}% of raw)")
    print(f"Whole PE BCJ+4MiB: {len(whole_bcj_lz4):,} bytes ({100*len(whole_bcj_lz4)/len(image):.1f}% of raw)")
    print(f"Whole PE DZEX:      {len(whole_header)+len(whole_lz):,} bytes (header included)")
    print(f"PE .text raw:       {len(raw):,} bytes")
    print(f"Custom LZSS:        {len(custom):,} bytes ({100*len(custom)/len(raw):.1f}% of raw)")
    print(f"zlib level 9:       {len(z):,} bytes ({100*len(z)/len(raw):.1f}% of raw)")
    print(f"LZMA2 1 MiB dict:   {len(lz):,} bytes ({100*len(lz)/len(raw):.1f}% of raw)")
    print(f"x86 BCJ + LZMA2:    {len(lz_bcj):,} bytes ({100*len(lz_bcj)/len(raw):.1f}% of raw)")
    print(f"DZT1 archive:       {args.out.stat().st_size:,} bytes (header included)")
    print(f"CRC32:              {binascii.crc32(raw) & 0xFFFFFFFF:08X}")
    print("Round-trip checks:  PASS (all codecs byte-exact)")
    print("NOTE: analysis probe only; not a runnable/self-unpacking PE.")


if __name__ == "__main__":
    main()
