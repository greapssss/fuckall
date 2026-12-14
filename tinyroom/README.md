# TINYROOM

A tiny procedural first-person concrete-room prototype. No image files, imported meshes, asset packs, or external runtime libraries.

## Controls
- Click the window to capture the mouse.
- W/S: move forward/back relative to view; A/D: strafe left/right relative to view.
- Shift: run.
- Mouse: look (right moves view right; up moves view up).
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
Three 16x16 seamless concrete maps are generated in memory from periodic aggregate, pore, grain, and crack patterns. Geometry is built from runtime primitives. Lighting uses three attenuated ceiling point lights with layered projected soft shadows for the room blocks (not full dynamic shadow maps). The renderer uses a low-resolution framebuffer and a PSX-style post-process shader with live controls for pixelation, chromatic aberration, ordered dithering, color depth, vignette, lens distortion, film grain, saturation, and motion blur.
