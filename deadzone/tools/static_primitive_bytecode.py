#!/usr/bin/env python3
"""Generate exact-literal bytecode for static cube/prism/facetedBall/softBall calls."""
from __future__ import annotations
import pathlib, re, sys
from static_cube_bytecode import code_mask, matching, split_args, function_span

PRIMITIVES = {"cube": 10, "cone": 11, "prism": 9, "spike": 11, "facetedBall": 9, "softBall": 10}
NUMBER = re.compile(r"^[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?[fF]?$")

def main() -> None:
    source = pathlib.Path(sys.argv[1] if len(sys.argv)>1 else "deadzone/main.cpp")
    target = pathlib.Path(sys.argv[2] if len(sys.argv)>2 else "deadzone/main.static-primitives.cpp")
    original = source.read_text(encoding="utf-8")
    mask = code_mask(original)
    shared_values = []
    shared_ids = {}
    values = {n: shared_values for n in PRIMITIVES}
    ids = {n: shared_ids for n in PRIMITIVES}
    records = {n: [] for n in PRIMITIVES}
    record_ids = {n: {} for n in PRIMITIVES}
    replacements = []
    for name, max_args in PRIMITIVES.items():
        for match in re.finditer(r"\b"+re.escape(name)+r"\s*\(", mask):
            opening = mask.find("(", match.start())
            closing = matching(original, opening, "(", ")")
            args = split_args(original[opening+1:closing])
            if not args or len(args)>max_args or not all(NUMBER.fullmatch(a) for a in args):
                continue
            row=[]
            for arg in args:
                if arg not in ids[name]:
                    ids[name][arg]=len(values[name]); values[name].append(arg)
                row.append(ids[name][arg])
            key=tuple(row)
            if key not in record_ids[name]:
                record_ids[name][key]=len(records[name])
                records[name].append((row,len(args)))
            idx=record_ids[name][key]
            replacements.append((match.start(),closing+1,name,idx))
    total=sum(map(len,records.values()))
    if not total: raise SystemExit("no static primitive calls found")
    result=original
    for a,b,name,idx in sorted(replacements,reverse=True):
        result=result[:a]+f"drawStatic_{name}({idx})"+result[b:]
    helpers=[]
    for name,max_args in PRIMITIVES.items():
        rows=records[name]
        if not rows: continue
        vals=values[name]; typ="unsigned char" if len(vals)<=256 else "unsigned short"
        table=",".join("{"+",".join(map(str,row+[0]*(max_args-len(row))))+"}" for row,_ in rows)
        counts=",".join(str(count) for _,count in rows)
        helpers.append(f"""
static const {typ} dz_{name}_c[][{max_args}]={{{table}}};
static const unsigned char dz_{name}_n[]={{{counts}}};
static void drawStatic_{name}(unsigned int i) {{
 const {typ}* c=dz_{name}_c[i]; const float* v=dz_shared_values;
 switch(dz_{name}_n[i]) {{
""")
        for count in sorted(set(n for _,n in rows)):
            args=",".join(f"v[c[{j}]]" for j in range(count))
            helpers.append(f" case {count}: {name}({args}); break;")
        helpers.append(" }\n}\n")
    helpers.insert(0, "static const float dz_shared_values[]={"+",".join(shared_values)+"};")
    ends=[]
    for name in PRIMITIVES:
        try: ends.append(function_span(result,"static void "+name+"(")[1])
        except SystemExit: pass
    if not ends: raise SystemExit("could not locate primitive definitions")
    pos=max(ends)
    result=result[:pos]+"\n"+"\n".join(helpers)+result[pos:]
    target.parent.mkdir(parents=True,exist_ok=True)
    target.write_text(result,encoding="utf-8")
    print(f"Converted static primitive calls: {total}")
    print(f"Unique command rows after exact deduplication: {sum(map(len,records.values()))}")
    for name in PRIMITIVES:
        if records[name]: print(f"{name}: {len(records[name])} calls, {len(values[name])} exact literals")
    print("Numeric tokens and call order preserved; no quantization. Dynamic calls remain unchanged.")

if __name__=="__main__": main()
