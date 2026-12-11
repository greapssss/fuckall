#!/usr/bin/env python3
# Dedicated CI probe keeps all generated no-CRT code isolated from the game source.
# Static-geometry comparison is also generated from this same canonical input.
# No-CRT x86 probe records the current whole-program optimization experiment.
# Linker maps are uploaded so large code contributors can be ranked precisely.
# Optional UPX packing is measured separately from the ordinary PE size.
# CI keeps both packed and unpacked no-CRT artifacts for validation.
"""Generate an isolated x86 MSVC no-CRT candidate; never overwrites main.cpp."""
import pathlib
import sys

src = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "deadzone/main.cpp")
dst = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else "deadzone/main.nocrt.cpp")
text = src.read_text(encoding="utf-8")

if "DZ_NCRT_IMPLEMENTATION" in text:
    raise SystemExit("source already contains no-CRT helpers")

for include in ("#include <cmath>\n", "#include <cstring>\n", "#include <cstdio>\n"):
    text = text.replace(include, "")

math_names = {
    "sin": "dzSin",
    "cos": "dzCos",
    "sqrt": "dzSqrt",
    "exp": "dzExp",
    "atan2": "dzAtan2",
    "floor": "dzFloor",
    "tan": "dzTan",
    "fabs": "dzFabs",
    "lround": "dzLround",
}
for name, replacement in math_names.items():
    text = text.replace(f"std::{name}(", replacement + "(")

for name, replacement in (
    ("std::strlen(", "dzStrLen("),
    ("std::memcpy(", "dzMemcpy("),
    ("std::memmove(", "dzMemmove("),
    ("std::memset(", "dzMemset("),
    ("std::memcmp(", "dzMemcmp("),
    ("std::strstr(", "dzStrStr("),
    ("std::strrchr(", "dzStrRChr("),
    ("strstr(", "dzStrStr("),
    ("strrchr(", "dzStrRChr("),
    ("memcpy(", "dzMemcpy("),
    ("memmove(", "dzMemmove("),
    ("memset(", "dzMemset("),
    ("memcmp(", "dzMemcmp("),
):
    text = text.replace(name, replacement)

# Replace the two CRT sprintf call sites with tiny fixed-buffer formatters.
old_outfit = 'char line[96];std::sprintf(line,"%d  %s%s",i+1,outfitNames[i],i==outfitStyle?"   < SELECTED >":"");'
new_outfit = (
    "char line[96];char* out=line;out=dzAppendUInt(out,(unsigned int)(i+1),1);"
    "*out++=' ';*out++=' ';out=dzAppendText(out,outfitNames[i]);"
    "out=dzAppendText(out,i==outfitStyle?\"   < SELECTED >\":\"\");*out=0;"
)
if old_outfit not in text:
    raise SystemExit("outfit sprintf call did not match; no candidate generated")
text = text.replace(old_outfit, new_outfit)

old_clock = 'int hh=int(worldHour),mm=int((worldHour-hh)*60.0f);char clock[64];std::sprintf(clock,"DAY %02d   %02d:%02d",dayNumber,hh,mm);'
new_clock = (
    'int hh=int(worldHour),mm=int((worldHour-hh)*60.0f);char clock[64];char* out=clock;'
    'out=dzAppendText(out,"DAY ");out=dzAppendUInt(out,(unsigned int)dayNumber,2);'
    '*out++=\' \';*out++=\' \';out=dzAppendUInt(out,(unsigned int)hh,2);'
    '*out++=\':\';out=dzAppendUInt(out,(unsigned int)mm,2);*out=0;'
)
if old_clock not in text:
    raise SystemExit("clock sprintf call did not match; no candidate generated")
text = text.replace(old_clock, new_clock)

# Keep the renderer's temporary diagnostic buffers out of large stack frames.
text = text.replace("char text[4096];", "char* text=dzShaderText;")
text = text.replace("char log[2048]{};", "char* log=dzErrorText;dzErrorText[0]=0;")

helpers = r"""
// DZ_NCRT_IMPLEMENTATION: diagnostic x86 helpers; this file is generated only for CI probes.
static char dzShaderText[4096];
static char dzErrorText[2048];

static char* dzAppendText(char* out,const char* in){
    while(*in)*out++=*in++;
    return out;
}
static char* dzAppendUInt(char* out,unsigned int value,unsigned int minDigits){
    char digits[10];unsigned int count=0;
    do{digits[count++]=char('0'+value%10u);value/=10u;}while(value&&count<10);
    while(count<minDigits)digits[count++]='0';
    while(count)*out++=digits[--count];
    return out;
}

static void* dzMemcpy(void* dest,const void* src,unsigned int count){
    volatile unsigned char* d=(volatile unsigned char*)dest;
    const volatile unsigned char* s=(const volatile unsigned char*)src;
    for(unsigned int i=0;i<count;++i)d[i]=s[i];
    return dest;
}
static void* dzMemmove(void* dest,const void* src,unsigned int count){
    volatile unsigned char* d=(volatile unsigned char*)dest;
    const volatile unsigned char* s=(const volatile unsigned char*)src;
    if((ULONG_PTR)d<(ULONG_PTR)s){for(unsigned int i=0;i<count;++i)d[i]=s[i];}
    else if((ULONG_PTR)d>(ULONG_PTR)s){for(unsigned int i=count;i>0;--i)d[i-1]=s[i-1];}
    return dest;
}
static void* dzMemset(void* dest,int value,unsigned int count){
    volatile unsigned char* d=(volatile unsigned char*)dest;
    for(unsigned int i=0;i<count;++i)d[i]=(unsigned char)value;
    return dest;
}
static int dzMemcmp(const void* a,const void* b,unsigned int count){
    const volatile unsigned char* x=(const volatile unsigned char*)a;
    const volatile unsigned char* y=(const volatile unsigned char*)b;
    for(unsigned int i=0;i<count;++i)if(x[i]!=y[i])return x[i]<y[i]?-1:1;
    return 0;
}
static unsigned int dzStrLen(const char* s){
    unsigned int n=0;while(s&&s[n])++n;return n;
}
static char* dzStrStr(const char* haystack,const char* needle){
    if(!haystack||!needle)return nullptr;
    if(!*needle)return (char*)haystack;
    for(const char* p=haystack;*p;++p){
        const char* a=p;const char* b=needle;
        while(*a&&*b&&*a==*b){++a;++b;}
        if(!*b)return (char*)p;
    }
    return nullptr;
}
static char* dzStrRChr(const char* s,int ch){
    if(!s)return nullptr;
    const char* found=nullptr;
    do{if((unsigned char)*s==(unsigned char)ch)found=s;}while(*s++);
    return (char*)found;
}

// Compiler-generated calls to these C symbols are served locally, not by VCRUNTIME/UCRT.
extern "C" void* __cdecl memcpy(void* d,const void* s,unsigned int n){return dzMemcpy(d,s,n);}
extern "C" void* __cdecl memmove(void* d,const void* s,unsigned int n){return dzMemmove(d,s,n);}
extern "C" void* __cdecl memset(void* d,int c,unsigned int n){return dzMemset(d,c,n);}
extern "C" int __cdecl memcmp(const void* a,const void* b,unsigned int n){return dzMemcmp(a,b,n);}
extern "C" unsigned int __cdecl strlen(const char* s){return dzStrLen(s);}
extern "C" int _fltused=0x9875;

// MSVC Win32 helper: signed 64-bit integer to double (used by QPC timing).
// The compiler references the intrinsic spelling without C's x86 leading underscore.
#pragma comment(linker,"/alternatename:__ltod3=___ltod3")
extern "C" double __cdecl __ltod3(__int64 value){
    double result;
    __asm {
        fild qword ptr [value]
        fstp qword ptr [result]
    }
    return result;
}

// The game targets Win32 in CI. x87 keeps math local without importing UCRT math.
static float dzSin(float x){
    float y;
    __asm {
        fld x
        fsin
        fstp y
    }
    return y;
}
static float dzCos(float x){
    float y;
    __asm {
        fld x
        fcos
        fstp y
    }
    return y;
}
static float dzSqrt(float x){
    float y;
    __asm {
        fld x
        fsqrt
        fstp y
    }
    return y;
}
static float dzAtan2(float y,float x){
    float r;
    __asm {
        fld x
        fld y
        fpatan
        fstp r
    }
    return r;
}
static float dzTan(float x){
    float y;
    __asm {
        fld x
        fptan
        fstp st(0)
        fstp y
    }
    return y;
}
static float dzFabs(float x){
    float y;
    __asm {
        fld x
        fabs
        fstp y
    }
    return y;
}
static float dzFloor(float x){
    float y;unsigned short oldcw,newcw;
    __asm{
        fnstcw oldcw
        mov ax,oldcw
        and ax,0F3FFh
        or ax,0400h
        mov newcw,ax
        fldcw newcw
        fld x
        frndint
        fstp y
        fldcw oldcw
    }
    return y;
}
static long dzLround(float x){
    float adjusted=x>=0.0f?x+0.5f:x-0.5f;
    long result;unsigned short oldcw,newcw;
    __asm{
        fnstcw oldcw
        mov ax,oldcw
        and ax,0F3FFh
        or ax,0C00h
        mov newcw,ax
        fldcw newcw
        fld adjusted
        fistp result
        fldcw oldcw
    }
    return result;
}
static float dzExp(float x){
    float y;
    __asm{
        fld x
        fldl2e
        fmulp st(1),st(0)
        fld st(0)
        frndint
        fxch st(1)
        fsub st(0),st(1)
        f2xm1
        fld1
        faddp st(1),st(0)
        fscale
        fstp st(1)
        fstp y
    }
    return y;
}
"""

runtime_block_in_helpers = r"""
// Compiler-generated calls to these C symbols are served locally, not by VCRUNTIME/UCRT.
extern "C" void* __cdecl memcpy(void* d,const void* s,unsigned int n){return dzMemcpy(d,s,n);}
extern "C" void* __cdecl memmove(void* d,const void* s,unsigned int n){return dzMemmove(d,s,n);}
extern "C" void* __cdecl memset(void* d,int c,unsigned int n){return dzMemset(d,c,n);}
extern "C" int __cdecl memcmp(const void* a,const void* b,unsigned int n){return dzMemcmp(a,b,n);}
extern "C" unsigned int __cdecl strlen(const char* s){return dzStrLen(s);}
extern "C" int _fltused=0x9875;

// MSVC Win32 helper: signed 64-bit integer to double (used by QPC timing).
// The compiler references the intrinsic spelling without C's x86 leading underscore.
#pragma comment(linker,"/alternatename:__ltod3=___ltod3")
extern "C" double __cdecl __ltod3(__int64 value){
    double result;
    __asm {
        fild qword ptr [value]
        fstp qword ptr [result]
    }
    return result;
}
"""

runtime_helpers = r"""
// No-CRT runtime helpers are deliberately isolated in a /GL- object.
extern "C" void* __cdecl memcpy(void* dest,const void* src,unsigned int count){
    volatile unsigned char* d=(volatile unsigned char*)dest;
    const volatile unsigned char* s=(const volatile unsigned char*)src;
    for(unsigned int i=0;i<count;++i)d[i]=s[i];
    return dest;
}
extern "C" void* __cdecl memmove(void* dest,const void* src,unsigned int count){
    volatile unsigned char* d=(volatile unsigned char*)dest;
    const volatile unsigned char* s=(const volatile unsigned char*)src;
    if((unsigned long)d<(unsigned long)s){for(unsigned int i=0;i<count;++i)d[i]=s[i];}
    else if((unsigned long)d>(unsigned long)s){for(unsigned int i=count;i>0;--i)d[i-1]=s[i-1];}
    return dest;
}
extern "C" void* __cdecl memset(void* dest,int value,unsigned int count){
    volatile unsigned char* d=(volatile unsigned char*)dest;
    for(unsigned int i=0;i<count;++i)d[i]=(unsigned char)value;
    return dest;
}
extern "C" int __cdecl memcmp(const void* a,const void* b,unsigned int count){
    const unsigned char* x=(const unsigned char*)a;
    const unsigned char* y=(const unsigned char*)b;
    for(unsigned int i=0;i<count;++i)if(x[i]!=y[i])return x[i]<y[i]?-1:1;
    return 0;
}
extern "C" unsigned int __cdecl strlen(const char* s){
    const volatile unsigned char* p=(const volatile unsigned char*)s;
    unsigned int n=0;while(p&&p[n])++n;return n;
}
extern "C" int _fltused=0x9875;
#pragma comment(linker,"/alternatename:__ltod3=___ltod3")
extern "C" double __cdecl __ltod3(__int64 value){
    double result;
    __asm {
        fild qword ptr [value]
        fstp qword ptr [result]
    }
    return result;
}
"""

split_runtime = "--split-runtime" in sys.argv[3:]

if split_runtime:
    helpers = helpers.replace(runtime_block_in_helpers, "")

anchor = "#include <algorithm>\n"
if anchor not in text:
    raise SystemExit("include anchor missing; no candidate generated")
text = text.replace(anchor, anchor + helpers + "\n", 1)

# Insert a direct process entry after WinMain; the candidate has no CRT startup.
entry = r"""
// Diagnostic only: this candidate intentionally bypasses the Microsoft CRT startup.
extern "C" __declspec(noreturn) void WINAPI DZEntry(){
    const HINSTANCE instance=GetModuleHandleA(nullptr);
    const int result=WinMain(instance,nullptr,nullptr,SW_SHOWDEFAULT);
    ExitProcess((UINT)result);
}
"""
if "int WINAPI WinMain(" not in text:
    raise SystemExit("WinMain not found; no candidate generated")
if text.rstrip().endswith("#endif"):
    pos = text.rfind("#endif")
    text = text[:pos] + entry + "\n" + text[pos:]
else:
    raise SystemExit("final platform guard not found; no candidate generated")

dst.write_text(text, encoding="utf-8")
if split_runtime:
    runtime_dst = dst.parent / "dz_nocrt_runtime.cpp"
    runtime_dst.write_text(runtime_helpers, encoding="utf-8")
    print(f"Generated split runtime helpers: {runtime_dst}")
print(f"Generated x86 no-CRT candidate: {dst}")
