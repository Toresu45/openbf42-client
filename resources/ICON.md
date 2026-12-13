# OpenBF42 application icon

The icon is original artwork for OpenBF42, released under GPL-3.0-or-later. Both numerals are hand-defined polygon outlines. The olive plate, bevels and paint gradients are drawn by the generator. It requires only the macOS developer tools and reads no image, typeface or game data.

Regenerate the packaged ICNS from the repository root on macOS.

```sh
swift tools/generate_app_icon.swift resources/OpenBF42.icns
```

The output includes 16 through 1024-pixel rasterizations and Retina-size entries. Identical output was verified across two runs with the same macOS tools.

The 128-pixel README image is the generated icon set’s `icon_128x128.png` member, exported with `iconutil -c iconset`.
