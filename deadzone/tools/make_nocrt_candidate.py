#!/usr/bin/env python3
"""Create an isolated no-CRT-startup candidate; never overwrites main.cpp."""
import pathlib, sys
src = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "deadzone/main.cpp")
dst = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else "deadzone/main.nocrt.cpp")
text = src.read_text(encoding="utf-8")
if "DZEntry" in text:
    raise SystemExit("source already contains DZEntry")
marker = "#endif"
pos = text.rfind(marker)
if pos < 0:
    raise SystemExit("final platform guard not found")
entry = """
// Diagnostic only: bypass the MSVC CRT startup. /GS- is required because
// the CRT security-cookie initializer is intentionally not called.
#pragma comment(linker, "/ENTRY:DZEntry")
extern "C" __declspec(noreturn) void WINAPI DZEntry() {
    const int result = WinMain(GetModuleHandleA(nullptr), nullptr, nullptr, SW_SHOWDEFAULT);
    ExitProcess(static_cast<UINT>(result));
}
"""
dst.write_text(text[:pos] + entry + text[pos:], encoding="utf-8")
print(f"Generated isolated no-CRT candidate: {dst}")
