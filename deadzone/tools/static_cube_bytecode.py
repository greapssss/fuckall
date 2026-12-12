#!/usr/bin/env python3
"""Generate a whole-source exact-literal bytecode candidate for constant cube() calls."""
from __future__ import annotations
import pathlib
import re
import sys

CALL = re.compile(r"\bcube\s*\(")
NUMBER = re.compile(r"^[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?[fF]?$")


def code_mask(src: str) -> str:
    """Replace comments and literals with spaces while preserving offsets/newlines."""
    out = list(src)
    i = 0
    state = "code"
    escaped = False
    while i < len(src):
        c = src[i]
        n = src[i + 1] if i + 1 < len(src) else ""
        if state == "code":
            if c == "/" and n == "/":
                out[i] = out[i + 1] = " "
                state = "line"
                i += 2
                continue
            if c == "/" and n == "*":
                out[i] = out[i + 1] = " "
                state = "block"
                i += 2
                continue
            if c == '"':
                out[i] = " "
                state = "string"
            elif c == "'":
                out[i] = " "
                state = "char"
        elif state == "line":
            if c == "\n":
                state = "code"
            else:
                out[i] = " "
        elif state == "block":
            if c == "*" and n == "/":
                out[i] = out[i + 1] = " "
                state = "code"
                i += 2
                continue
            if c != "\n":
                out[i] = " "
        else:
            if c != "\n":
                out[i] = " "
            if escaped:
                escaped = False
            elif c == "\\":
                escaped = True
            elif (state == "string" and c == '"') or (state == "char" and c == "'"):
                state = "code"
        i += 1
    return "".join(out)


def matching(src: str, opening: int, left: str, right: str) -> int:
    depth = 0
    quote = None
    escaped = False
    line_comment = block_comment = False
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
    i = 0
    while i < len(src):
        c = src[i]
        if quote:
            if escaped:
                escaped = False
            elif c == "\\":
                escaped = True
            elif c == quote:
                quote = None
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
    target = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else "deadzone/main.static-bytecode.cpp")
    original = source.read_text(encoding="utf-8")
    mask = code_mask(original)
    values: list[str] = []
    value_ids: dict[str, int] = {}
    records: list[list[int]] = []
    replacements: list[tuple[int, int, int]] = []

    for match in CALL.finditer(mask):
        opening = original.find("(", match.start())
        closing = matching(original, opening, "(", ")")
        args = split_args(original[opening + 1:closing])
        if len(args) != 9 or not all(NUMBER.fullmatch(arg) for arg in args):
            continue
        row = []
        for arg in args:
            if arg not in value_ids:
                value_ids[arg] = len(values)
                values.append(arg)
            row.append(value_ids[arg])
        replacements.append((match.start(), closing + 1, len(records)))
        records.append(row)

    if not records:
        raise SystemExit("no constant cube() calls found")
    index_type = "unsigned char" if len(values) <= 256 else "unsigned short"
    if len(values) > 65536:
        raise SystemExit("too many unique float literals for 16-bit bytecode indexes")

    result = original
    for a, b, record_id in reversed(replacements):
        result = result[:a] + f"drawStaticCube({record_id})" + result[b:]

    values_text = ",\n ".join(values)
    commands_text = ",\n ".join("{" + ",".join(map(str, row)) + "}" for row in records)
    helper = f"""
// Generated exact-literal bytecode for all constant cube() calls.
static const float dzStaticCubeValues[] = {{
 {values_text}
}};
static const {index_type} dzStaticCubeCommands[][9] = {{
 {commands_text}
}};
static void drawStaticCube(unsigned int command) {{
 const {index_type}* c=dzStaticCubeCommands[command];
 cube(dzStaticCubeValues[c[0]],dzStaticCubeValues[c[1]],dzStaticCubeValues[c[2]],
      dzStaticCubeValues[c[3]],dzStaticCubeValues[c[4]],dzStaticCubeValues[c[5]],
      dzStaticCubeValues[c[6]],dzStaticCubeValues[c[7]],dzStaticCubeValues[c[8]]);
}}
"""
    _, cube_end = function_span(result, "static void cube(")
    result = result[:cube_end] + "\n" + helper + result[cube_end:]
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(result, encoding="utf-8")

    print(f"Candidate source: {target}")
    print(f"Converted constant cube calls: {len(records)}")
    print(f"Unique literal values: {len(values)} ({index_type} indexes)")
    print(f"Bytecode payload: {len(records) * 9 * (1 if len(values) <= 256 else 2)} command bytes + {len(values) * 4} value bytes")
    print("All numeric tokens retained verbatim; no quantization or call reordering.")
    print("Dynamic cube() calls and all non-cube rendering paths remain untouched.")


if __name__ == "__main__":
    main()
