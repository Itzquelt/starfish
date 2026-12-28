# Starfish (v1.0.0)

Open-source **offline story-mode** modular fursuit mod with a clean **F12** overlay, live suit swapping, and a 256-color customizer.

> **Requires VISE (Luau scripting runtime).** Developed and tested on **VODKA** + **VISE** — place the files in the matching folders for your emulator of choice. Inspired by [Foxie117's GTAFUR](https://www.youtube.com/watch?v=XBn0rTyv0sM) mod.

## Features
- **Standalone F12 Side-Card UI (`starfish.luau`):** Monochrome overlay rendered with a baked **Silkscreen Regular 400** font atlas (no pause blur, full gameplay visible behind the menu).
- **One-Row Equip / Remove:** Single swapping **Equip the Suit** / **Take off the Suit** row at the top of the card.
- **Default Fursonas:** `Fox (Orange)`, `Fox (Black)`, and `Lion`, all working independently in free-roam with a live **`1.0s`** resetting swap countdown and clean tail refresh.
- **Custom Fursonas (256-Color Palette):** Starts from the pure black base; pick head models, patterns (`Plain`, `Stars`, `Lion`, `Tipped`), and exact **256-color palette** swatches per zone (`Body` 3, `Paws` 3, `Feet` 2, `Tail` 2) with **CURRENT / UNSAVED** preview boxes and one-tap **Enter** apply.
- **Presets & Part Toggles:** `Full Suit`, `Partial`, and `Mini Partial` (head only). Removing parts restores whatever outfit was worn before equipping the suit instead of leaving the character naked. Direct `[x]` / `[ ]` toggles for `Head`, `Body`, `Paws`, `Feet`, and `Tail`.
- **Preview Camera:** Always active while the F12 menu is open, front-facing by default, automatically frames the hovered part, supports right-stick / `Q`+`E` orbit, and pulls closer before walls and objects so it doesn't clip.
- **Save-Safe Design:** Zero persistent inventory or wardrobe writes; uses per-character state tables, untouched original outfit snapshots, a `1.0s` post-restore settle window, and delayed collection release.
- **Live Color Companion (`starfish_tint.asi`):** C++20 plugin that watches `scripts/.data/starfish.json` and updates live catalog-0 tint/mask records in-process using double-buffered variant allocation and release-fenced writes.

## Requirements
- **VISE** (for running `starfish.luau` and `vise.storage` / `ui_kit.draw`)
- Your emulator / host launcher *(developed on **VODKA** + **VISE**)*
- Offline story mode only

## Install
Close the game/emulator before copying plugin files.

Copy these files into your emulator's folder:

| File | Copy To |
| :--- | :--- |
| `starfish_tint.asi` *(from Releases or `build\Release\starfish_tint.asi`)* | `<emulator>\plugins\starfish_tint.asi` |
| `vise\starfish\main.luau` *(rename to `starfish.luau`)* | `<emulator>\scripts\starfish.luau` |
| `vise\starfish\starfish_silkscreen_atlas.png` | `<emulator>\scripts\starfish_silkscreen_atlas.png` |
| `vise\starfish\starfish_silkscreen_font.luau` | `<emulator>\scripts\lib\starfish_silkscreen_font.luau` |

> **Tip:** Both `starfish_tint.asi` and `starfish.luau` are required together. Without `starfish_tint.asi`, **Default Fursonas** and **Custom Fursonas** colors will not change live.

## Controls
- **`F12`** — Open / close the Starfish menu
- **Up / Down** (or **`W` / `S`**) — Move selection (preview camera follows hovered part)
- **Left / Right** (or **`A` / `D`**) — Cycle choices or toggle `[x]` / `[ ]` rows
- **`Enter`** — Equip / Take off, open submenu, or apply hovered color swatch
- **Right Stick** (or **`Q` / `E`**) — Orbit preview camera

## Build From Source

### Prerequisites
- **Windows x64**
- **CMake 3.21+**
- **Visual Studio 2022** with the *Desktop development with C++* workload (MSVC v143)
- **Git** (used by CMake to fetch `nlohmann/json` and `Dear ImGui` automatically)

### 1. Configure & Build
From the repository root:
```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64 -DSTARFISH_USE_SHVI=OFF
cmake --build build --config Release
```

To build **only** the live color companion plugin (`starfish_tint.asi`):
```powershell
cmake --build build --config Release --target starfish_tint
```

Compiled outputs land in `build\Release\`:
- `starfish_tint.asi` — live tint/mask companion plugin (required for the Luau mod)
- `starfish.asi` — modular C++20 stub plugin scaffold + `build\Release\config\fursuits.json`
- `starfish_stub_runner.exe` — standalone console smoke test
- `starfish_unit_tests.exe` — CTest unit test suite

### 2. Run Tests (Optional)
```powershell
ctest --test-dir build -C Release --output-on-failure
.\build\Release\starfish_stub_runner.exe
```

### 3. Build Offline (Without Fetching ImGui)
```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64 -DSTARFISH_USE_SHVI=OFF -DSTARFISH_ENABLE_IMGUI=OFF -DSTARFISH_FETCH_DEPS=OFF
```
*(Requires `nlohmann/json` installed locally or placed under `third_party/nlohmann_json`.)*

## Known Limitations
- **Lucia compatibility:** Fursuits may glitch on Lucia.
- **Vehicles:** Fursuits have not been optimized for cars yet.
- **Head coloring:** Heads use diffuse textures instead of 3-channel RGB masks, so **Head** switches between head models rather than palette zones.
- **Arrow-key bleed:** Because `vise.input` is read-only, arrow keys can still trigger background D-pad navigation while the menu is open.
- **No `Esc` binding:** `Esc` handling is intentionally omitted so it doesn't interfere with the pause menu.

**THERE MAY BE MORE BUGS/LIMITATIONS THEN LISTED!**

## Credits
Made with **Gemini Helium** (via Antigravity), **Deepseek V4.1 Flash 1214**, and **Qwen 4 35B A3B** (via OpenCode).

## License
Licensed under the **MIT License** — see [LICENSE](LICENSE).
