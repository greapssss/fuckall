#pragma once
// Headless shim: just enough of Win32 for main.cpp's render code to compile on Linux/OSMesa.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <GL/osmesa.h>
#define WINAPI
typedef void* HWND; typedef void* HDC; typedef void* HGLRC;
typedef union { int64_t QuadPart; } LARGE_INTEGER;
inline void* wglGetProcAddress(const char* n){ return (void*)OSMesaGetProcAddress(n); }
inline void* GetProcAddress(void*, const char*){ return nullptr; }
inline void* GetModuleHandleA(const char*){ return nullptr; }
inline void OutputDebugStringA(const char* s){ fputs(s,stderr); }
inline void SwapBuffers(HDC){}
#define VK_UP 0x26
#define VK_DOWN 0x28
#define VK_LEFT 0x25
#define VK_RIGHT 0x27
#define VK_SHIFT 0x10
#define VK_ESCAPE 0x1B
