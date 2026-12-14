# TINYROOM

A tiny procedural first-person concrete-room prototype. No image files, imported meshes, asset packs, or external runtime libraries.

## Controls
- Click the window to capture the mouse.
- WASD: move.
- Shift: run.
- Mouse: look.
- Esc: release the mouse; Esc again closes the game.

## Build (MSYS2 UCRT64 / MinGW)
Run from the repository root:

```sh
cmake -S tinyroom -B tinyroom/build -G Ninja
cmake --build tinyroom/build -j
```

The executable is `tinyroom/build/TINYROOM.exe`.

## Build (Visual Studio)
```powershell
cmake -S tinyroom -B tinyroom/build -A Win32 -DCMAKE_BUILD_TYPE=Release
cmake --build tinyroom/build --config Release --parallel
```

The GitHub Actions workflow builds Win32 Release, packs a second executable with UPX, tests the packed file, and publishes both files as an artifact.

## Procedural rendering
Three 16x16 seamless concrete maps are generated in memory from deterministic noise and periodic functions. Geometry is built from runtime primitives. The renderer uses a low-resolution framebuffer and a small post-process shader for lens distortion, edge blur, chromatic aberration, vignette, grain, and subtle frame blending.
