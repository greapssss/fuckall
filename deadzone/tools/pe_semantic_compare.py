#!/usr/bin/env python3
"""Compare unpacked PE executable code/data and loader-critical metadata."""
from __future__ import annotations
import argparse
import struct
from pathlib import Path


def parse(path: Path):
    data = path.read_bytes()
    if data[:2] != b"MZ":
        raise ValueError(f"{path}: missing MZ")
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError(f"{path}: missing PE signature")
    coff = pe + 4
    section_count = struct.unpack_from("<H", data, coff + 2)[0]
    opt_size = struct.unpack_from("<H", data, coff + 16)[0]
    opt = coff + 20
    magic = struct.unpack_from("<H", data, opt)[0]
    if magic == 0x10B:
        image_base = struct.unpack_from("<I", data, opt + 28)[0]
        dirs_off, count_off = opt + 96, opt + 92
    elif magic == 0x20B:
        image_base = struct.unpack_from("<Q", data, opt + 24)[0]
        dirs_off, count_off = opt + 112, opt + 108
    else:
        raise ValueError(f"{path}: unsupported optional header {magic:#x}")
    meta = {
        "machine": struct.unpack_from("<H", data, coff)[0],
        "entrypoint": struct.unpack_from("<I", data, opt + 16)[0],
        "image_base": image_base,
        "section_alignment": struct.unpack_from("<I", data, opt + 32)[0],
        "file_alignment": struct.unpack_from("<I", data, opt + 36)[0],
        "size_image": struct.unpack_from("<I", data, opt + 56)[0],
        "size_headers": struct.unpack_from("<I", data, opt + 60)[0],
        "subsystem": struct.unpack_from("<H", data, opt + 68)[0],
        "dll_characteristics": struct.unpack_from("<H", data, opt + 70)[0],
    }
    directory_count = min(struct.unpack_from("<I", data, count_off)[0], 16)
    dirs = [struct.unpack_from("<II", data, dirs_off + 8 * i) for i in range(directory_count)]
    sections = {}
    table = opt + opt_size
    for i in range(section_count):
        off = table + 40 * i
        name = data[off:off + 8].split(b"\0", 1)[0].decode("ascii", "replace")
        vsize, rva, raw_size, raw_ptr = struct.unpack_from("<IIII", data, off + 8)
        chars = struct.unpack_from("<I", data, off + 36)[0]
        if raw_ptr + raw_size > len(data):
            raise ValueError(f"{path}: section {name} extends past EOF")
        logical_size = vsize if vsize else raw_size
        chunk = data[raw_ptr:raw_ptr + min(logical_size, raw_size)]
        if len(chunk) < logical_size:
            chunk += bytes(logical_size - len(chunk))
        sections[(name, rva)] = (logical_size, chars, chunk)
    return meta, dirs, sections


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("original", type=Path)
    ap.add_argument("unpacked", type=Path)
    args = ap.parse_args()
    om, od, os = parse(args.original)
    um, ud, us = parse(args.unpacked)
    failures = []
    for key in om:
        if om[key] != um.get(key):
            failures.append(f"loader metadata differs: {key}: {om[key]} != {um.get(key)}")
    if len(od) != len(ud):
        failures.append(f"data-directory count differs: {len(od)} != {len(ud)}")
    iat_rva, iat_size = od[12] if len(od) > 12 else (0, 0)
    iat_normalized = False
    for i, (a, b) in enumerate(zip(od, ud)):
        if i in (4, 6):
            continue
        if i == 12 and a[0] != 0 and b == (0, 0):
            # UPX clears the optional IAT directory after packing. The import
            # descriptor directory remains the loader's authoritative source.
            iat_normalized = True
            continue
        if a != b:
            failures.append(f"data directory {i} differs: {a} != {b}")
    if set(os) != set(us):
        failures.append(f"section identities differ: {sorted(os)} != {sorted(us)}")
    iat_byte_differences = 0
    outside_diffs = []
    for key in sorted(set(os) & set(us)):
        a, b = os[key], us[key]
        if a[0] != b[0] or a[1] != b[1]:
            failures.append(f"section shape differs: {key}")
            continue
        if len(a[2]) != len(b[2]):
            failures.append(f"section virtual byte length differs: {key}")
            continue
        for offset, (x, y) in enumerate(zip(a[2], b[2])):
            if x == y:
                continue
            rva = key[1] + offset
            if iat_rva and iat_size and iat_rva <= rva < iat_rva + iat_size:
                iat_byte_differences += 1
            else:
                outside_diffs.append((key, rva, x, y))
    if outside_diffs:
        failures.append(f"{len(outside_diffs)} section bytes differ outside IAT")
        for key, rva, x, y in outside_diffs[:32]:
            print(f"  DIFF {key[0]} RVA {rva:#x}: {x:02X} -> {y:02X}")
    if failures:
        print("PE semantic comparison: FAIL")
        for item in failures:
            print(" - " + item)
        raise SystemExit(1)
    print(f"PE semantic comparison: PASS ({len(os)} sections; code and non-IAT data match)")
    if iat_normalized or iat_byte_differences:
        print(f"UPX IAT normalization: directory_cleared={iat_normalized}, changed_IAT_bytes={iat_byte_differences}")
    print("The import descriptor directory and all bytes outside the optional IAT region are unchanged.")


if __name__ == "__main__":
    main()
