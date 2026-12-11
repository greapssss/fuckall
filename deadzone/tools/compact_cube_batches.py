#!/usr/bin/env python3
"""Generate a separate exact-float, dictionary-indexed cube-batch source candidate."""
import pathlib, re, sys

src = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "deadzone/main.cpp")
dst = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else "deadzone/main.cubebatch.cpp")
text = src.read_text(encoding="utf-8")
number = re.compile(r"^[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?[fF]?$")
call = re.compile(r"^(\s*)cube\((.*)\);\s*$")
lines = text.splitlines()
out = []
groups = 0
converted = 0
run = []
trivia = []

def flush():
    global groups, converted
    if len(run) < 2:
        out.extend(trivia)
        trivia.clear()
        out.extend(run)
        run.clear()
        return
    parsed = []
    for line in run:
        m = call.match(line)
        args = [x.strip() for x in m.group(2).split(",")]
        if len(args) != 9 or not all(number.match(x) for x in args):
            out.extend(run)
            run.clear()
            return
        parsed.append(args)
    values = []
    indexes = {}
    commands = []
    for args in parsed:
        row = []
        for value in args:
            if value not in indexes:
                indexes[value] = len(values)
                values.append(value)
            row.append(indexes[value])
        commands.extend(row)
    if len(values) > 256:
        out.extend(run)
        run.clear()
        return
    out.extend(trivia)
    trivia.clear()
    indent = call.match(run[0]).group(1)
    tag = groups
    out.append(indent + f"static const float dzCubeValues{tag}[] = {{" + ",".join(values) + "};")
    out.append(indent + f"static const unsigned char dzCubeCommands{tag}[] = {{" + ",".join(map(str, commands)) + "};")
    out.append(indent + f"drawCubeBatch(dzCubeCommands{tag},{len(parsed)},dzCubeValues{tag});")
    groups += 1
    converted += len(parsed)
    run.clear()

for line in lines:
    m = call.match(line)
    if m:
        args = [x.strip() for x in m.group(2).split(",")]
        if len(args) == 9 and all(number.match(x) for x in args):
            run.append(line)
            continue
    if not line.strip() or line.lstrip().startswith("//"):
        trivia.append(line)
        continue
    flush()
    out.append(line)
flush()
out.extend(trivia)

result = "\n".join(out) + "\n"
if "static DZ_NOINLINE void drawCubeBatch(" not in result:
    signature = "static void cube("
    start = result.find(signature)
    if start < 0:
        raise SystemExit("cube() definition not found")
    brace = result.find("{", start)
    depth = 0
    end = brace
    for end in range(brace, len(result)):
        if result[end] == "{":
            depth += 1
        elif result[end] == "}":
            depth -= 1
            if depth == 0:
                end += 1
                break
    helper = """
static DZ_NOINLINE void drawCubeBatch(const unsigned char* commands,unsigned int count,const float* values){
 for(unsigned int i=0;i<count;++i){const unsigned char*c=commands+i*9;
  cube(values[c[0]],values[c[1]],values[c[2]],values[c[3]],values[c[4]],values[c[5]],values[c[6]],values[c[7]],values[c[8]]);
 }
}
"""
    result = result[:end] + helper + result[end:]
dst.parent.mkdir(parents=True, exist_ok=True)
dst.write_text(result, encoding="utf-8")
print(f"Candidate source: {dst}")
print(f"Converted {converted} constant cube calls in {groups} batches.")
print("Float values are stored as float literals without quantization; main.cpp is unchanged.")
