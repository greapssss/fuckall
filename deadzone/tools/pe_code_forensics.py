#!/usr/bin/env python3
"""Read-only PE32 size forensics. Does not modify the executable."""
import collections
import pathlib
import struct
import sys

try:
    from capstone import Cs, CS_ARCH_X86, CS_MODE_32
    from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG
except ImportError:
    raise SystemExit("Install dependency first: python -m pip install capstone")

def u16(b, o): return struct.unpack_from("<H", b, o)[0]
def u32(b, o): return struct.unpack_from("<I", b, o)[0]

def parse_pe(data):
    if data[:2] != b"MZ": raise ValueError("Not an MZ executable")
    pe = u32(data, 0x3c)
    if data[pe:pe+4] != b"PE\0\0": raise ValueError("Invalid PE signature")
    nsec = u16(data, pe+6)
    opt_size = u16(data, pe+20)
    opt = pe+24
    magic = u16(data, opt)
    if magic != 0x10b: raise ValueError(f"Expected PE32, optional-header magic is {magic:#x}")
    image_base = u32(data, opt+28)
    entry = u32(data, opt+16)
    sec_align = u32(data, opt+32)
    file_align = u32(data, opt+36)
    table = opt+opt_size
    sections=[]
    for i in range(nsec):
        o=table+i*40
        name=data[o:o+8].split(b"\0",1)[0].decode("ascii","replace")
        vsize, rva, rawsize, rawptr=struct.unpack_from("<IIII",data,o+8)
        sections.append((name,vsize,rva,rawsize,rawptr))
    return image_base,entry,sec_align,file_align,sections

def operand_sig(ins):
    out=[]
    for op in ins.operands:
        if op.type == X86_OP_REG:
            out.append("r:"+ins.reg_name(op.reg))
        elif op.type == X86_OP_MEM:
            m=op.mem
            out.append("m:"+str((ins.reg_name(m.base) if m.base else "",ins.reg_name(m.index) if m.index else "",m.scale)))
        elif op.type == X86_OP_IMM:
            out.append("imm")
        else:
            out.append("t:"+str(op.type))
    return ins.mnemonic+" "+",".join(out)

def main(path):
    data=pathlib.Path(path).read_bytes()
    image_base,entry,sa,fa,sections=parse_pe(data)
    print(f"PE32 image_base=0x{image_base:08X} entry_rva=0x{entry:08X} section_align={sa} file_align={fa}")
    textsec=next((s for s in sections if s[0]==".text"),None)
    for name,vs,rva,rs,rp in sections:
        print(f"SECTION {name:8} RVA=0x{rva:08X} virtual={vs:8} raw={rs:8} raw_ptr=0x{rp:08X}")
    if not textsec: raise SystemExit("No .text section found")
    _,vs,rva,rs,rp=textsec
    code=data[rp:rp+rs]
    md=Cs(CS_ARCH_X86,CS_MODE_32)
    md.detail=True
    ins=list(md.disasm(code,rva))
    decoded=sum(i.size for i in ins)
    print(f"\n.text: {len(code)} raw bytes; decoded {len(ins)} instructions; undecoded/trailing bytes approximately {len(code)-decoded}")
    for width in (4,6,8):
        seen=collections.defaultdict(list)
        for i in range(0,len(ins)-width+1):
            chunk=ins[i:i+width]
            sig=tuple(operand_sig(x) for x in chunk)
            seen[sig].append((chunk[0].address-rva, b"".join(x.bytes for x in chunk)))
        repeats=[(sig,locs) for sig,locs in seen.items() if len(locs)>=3]
        repeats.sort(key=lambda x:(-len(x[1]),-sum(len(b) for _,b in x[1])))
        print(f"\nRepeated normalized sequences: {width} instructions; groups={len(repeats)}")
        for sig,locs in repeats[:12]:
            exact=collections.Counter(raw for _,raw in locs)
            print(f"  occurrences={len(locs):3} exact_duplicate_groups={sum(1 for n in exact.values() if n>1):2} offsets="+",".join(f"0x{x:04X}" for x,_ in locs[:8]))
            print("    "+" | ".join(sig))
    # Exact windows only: exclude linker padding (INT3/NOP) and require every
    # instruction in the window to be meaningful. This avoids counting padding
    # runs as enormous "duplicates".
    for width in (12,16,24):
        seen=collections.defaultdict(list)
        for i in range(len(ins)):
            start=ins[i].address-rva
            end=start+width
            if end>len(code): continue
            cursor=start
            valid=True
            for x in ins[i:]:
                xo=x.address-rva
                if xo>=end: break
                if xo!=cursor or x.mnemonic in ("int3","nop","nopw","nopl"):
                    valid=False
                    break
                cursor+=x.size
            if not valid or cursor!=end: continue
            seen[code[start:end]].append(start)
        dup=[(raw,offs) for raw,offs in seen.items() if len(offs)>=2]
        dup.sort(key=lambda x:(-len(x[1]),-len(x[0])))
        print(f"\\nExact repeated non-padding {width}-byte windows: {len(dup)} groups")
        for raw,offs in dup[:12]:
            print(f"  count={len(offs)} offsets="+",".join(f"0x{x:04X}" for x in offs[:12]))
    print("\nNOTE: patterns are leads for source-level review, not guaranteed removable bytes.")
    print("Read-only analysis: executable was not patched or rewritten.")

if __name__=="__main__":
    if len(sys.argv)!=2: raise SystemExit("usage: pe_code_forensics.py path/to/DEADZONE.exe")
    main(sys.argv[1])
