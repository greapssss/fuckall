#!/usr/bin/env python3
"""Build an isolated exact-literal bytecode candidate for drawInteriorRoom()."""
from __future__ import annotations
import pathlib
import re
import sys

NUMBER = re.compile(r"^[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?[fF]?$")
CALL = re.compile(r"\bcube\s*\(")


def matching(src: str, opening: int, left: str, right: str) -> int:
    depth = 0
    quote = None
    escaped = False
    line_comment = False
    block_comment = False
    i = opening
    while i < len(src):
        c = src[i]
        n = src[i + 1] if i + 1 < len(src) else ""
        if line_comment:
            if c == "\n":
                line_comment = False
        elif block_comment:
            if c == "*" and n == "/":
                block_comment = False
                i += 1
        elif quote:
            if escaped:
                escaped = False
            elif c == "\\":
                escaped = True
            elif c == quote:
                quote = None
        elif c == "/" and n == "/":
            line_comment = True
            i += 1
        elif c == "/" and n == "*":
            block_comment = True
            i += 1
        elif c in ("'", '"'):
            quote = c
        elif c == left:
            depth += 1
        elif c == right:
            depth -= 1
            if depth == 0:
                return i
        i += 1
    raise ValueError(f"unmatched {left} at offset {opening}")


def split_args(src: str) -> list[str]:
    result = []
    start = 0
    paren = bracket = brace = 0
    quote = None
    escaped = False
    line_comment = block_comment = False
    i = 0
    while i < len(src):
        c = src[i]
        n = src[i + 1] if i + 1 < len(src) else ""
        if line_comment:
            if c == "\n":
                line_comment = False
        elif block_comment:
            if c == "*" and n == "/":
                block_comment = False
                i += 1
        elif quote:
            if escaped:
                escaped = False
            elif c == "\\":
                escaped = True
            elif c == quote:
                quote = None
        elif c == "/" and n == "/":
            line_comment = True
            i += 1
        elif c == "/" and n == "*":
            block_comment = True
            i += 1
        elif c in ("'", '"'):
            quote = c
        elif c == "(":
            paren += 1
        elif c == ")":
            paren -= 1
        elif c == "[":
            bracket += 1
        elif c == "]":
            bracket -= 1
        elif c == "{":
            brace += 1
        elif c == "}":
            brace -= 1
        elif c == "," and paren == bracket == brace == 0:
            result.append(src[start:i].strip())
            start = i + 1
        i += 1
    result.append(src[start:].strip())
    return result


def function_span(src: str, signature: str) -> tuple[int, int]:
    start = src.find(signature)
    if start < 0:
        raise SystemExit(f"function not found: {signature}")
    opening = src.find("{", start)
    return start, matching(src, opening, "{", "}") + 1


def main() -> None:
    source = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "deadzone/main.cpp")
    target = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else "deadzone/main.interior-bytecode.cpp")
    original = source.read_text(encoding="utf-8")
    start, end = function_span(original, "static void drawInteriorRoom")
    room = original[start:end]

    values: list[str] = []
    value_ids: dict[str, int] = {}
    records: list[list[int]] = []
    replacements: list[tuple[int, int, int]] = []
    pos = 0
    for match in CALL.finditer(room):
        opening = room.find("(", match.start())
        closing = matching(room, opening, "(", ")")
        args = split_args(room[opening + 1:closing])
        if len(args) != 9 or not all(NUMBER.fullmatch(arg) for arg in args):
            pos = closing + 1
            continue
        row = []
        for arg in args:
            if arg not in value_ids:
                value_ids[arg] = len(values)
                values.append(arg)
            row.append(value_ids[arg])
        record_id = len(records)
        records.append(row)
        replacements.append((match.start(), closing + 1, record_id))

    if not records:
        raise SystemExit("no constant cube() calls found in drawInteriorRoom()")
    if len(values) > 256:
        raise SystemExit(f"{len(values)} unique literals exceed the bytecode's 8-bit value index")

    for a, b, record_id in reversed(replacements):
        room = room[:a] + f"drawInteriorCube({record_id})" + room[b:]
    result = original[:start] + room + original[end:]

    table_values = ",\n ".join(values)
    table_commands = ",\n ".join("{" + ",".join(map(str, row)) + "}" for row in records)
    helper = f"""
// Generated exact-literal geometry bytecode for drawInteriorRoom().
static const float dzInteriorValues[] = {{
 {table_values}
}};
static const unsigned char dzInteriorCommands[][9] = {{
 {table_commands}
}};
static void drawInteriorCube(unsigned int command) {{
 const unsigned char* c=dzInteriorCommands[command];
 cube(dzInteriorValues[c[0]],dzInteriorValues[c[1]],dzInteriorValues[c[2]],
      dzInteriorValues[c[3]],dzInteriorValues[c[4]],dzInteriorValues[c[5]],
      dzInteriorValues[c[6]],dzInteriorValues[c[7]],dzInteriorValues[c[8]]);
}}
"""
    _, cube_end = function_span(result, "static void cube(")
    result = result[:cube_end] + "\n" + helper + result[cube_end:]
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(result, encoding="utf-8")

    original_room = original[start:end]
    print(f"Candidate source: {target}")
    print(f"Converted literal cube calls: {len(records)}")
    print(f"Unique literal values: {len(values)}")
    print(f"Bytecode payload: {len(records) * 9} command bytes + {len(values) * 4} value bytes")
    print(f"Room source reduction: {len(original_room)} -> {len(room)} characters before shared tables")
    print("All original numeric tokens are retained verbatim; no coordinate/color quantization.")
    print("Only drawInteriorRoom() constant cube calls are transformed; dynamic loops and other functions are untouched.")


if __name__ == "__main__":
    main()
