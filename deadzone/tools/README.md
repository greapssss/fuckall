# DEADZONE Material Lab

Open `material_lab.html` in a browser (double-click the file). The editor works offline.

1. Choose a material preset.
2. Adjust color, detail, grime, roughness, scale, and seed.
3. Click **Export .dzmat**.
4. Replace `deadzone/assets/default.dzmat` with the exported file.
5. Rebuild DEADZONE:

```bash
cmake --build build
./build/DEADZONE.exe
```

The runtime currently loads `assets/default.dzmat` when the game starts.
