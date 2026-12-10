# DEADZONE developer tools

These tools are offline development utilities. They are not linked into the game executable.

## Material Lab

Open `material_lab.html` in a browser. It exports `.dzmat` procedural material recipes.

**Current runtime note:** the Windows game target does not include `dz_material.h` and does not load `default.dzmat`. Material Lab and the C++ material generator are experimental tooling, not an active in-game asset pipeline.

## Texture Studio

Open `texture-studio/index.html` in a modern browser. It exports compact `.dztx` textures (DZT1 format). The game has an optional loader for:

`textures/shop_sign.dztx`

If the file is absent or invalid, the game keeps its procedural sign rendering. The editor project format is for editing only and is not read by the game.

## Headless preview

`headless_preview.cpp` and `headless_shim` are development-only helpers for generating preview frames. They are not part of the Windows game target.
