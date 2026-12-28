# Development

English | [Русский](development.ru.md) | [← README](../README.md)

The code is patched at fixed addresses. Those in the code and comments belong to the Russian exe; for the English one they are translated
through the table `src\addresses_en14.inc`.

- [Building](#building)
- [Source tree](#source-tree)
- [Interface layouts](#interface-layouts)
- [Resolutions](#resolutions)
- [Log and crash dumps](#log-and-crash-dumps)
- [Disassembler](#disassembler)

## Building

You need Visual Studio with C++ x86 (found through vswhere), Python 3 and, for the installer, Inno Setup 6.
The game folder is taken from the registry; set `AOX_GAME` to use another one.

```text
python aox.py build        everything into build\, then the tests
python aox.py deploy       copy build\ into the game folder (the game must be closed)
python aox.py installer    build + installer in build\installer\
```

The installer contains no exe: `mkexe.py` writes only the changed bytes to `build\exe_patches\`, and `installer\patch_exe.iss`
applies them to a copy of the player's `Exigo.exe` and checks the SHA-1 of the result. Supported game versions are listed in `GAMES` in
`tools\paths.py`. A build needs the original exes of all versions: `archive\exe\Exigo_ru14.exe` and `Exigo_en14.exe`.
`python tools\match_exe.py en14` makes the address table of the other version by comparing the code of the two exes; run it again
after adding a new `at(0x...)` to the code.

The mod version is `MOD_VERSION` in `tools\paths.py`; the menu label, the installer and the crash dumps take it from there.

The steps `exe`, `dll`, `layouts` and `test` can be run separately, and commands can be combined: `python aox.py dll deploy`.

## Source tree

```text
aox.py                 build, tests, deployment to the game (python aox.py lists the commands)
src\                   aoxhook.dll, one module per feature
  dllmain.cpp            order in which the modules are installed
  hook, game.h           patching of the game code with a check of the original bytes and a log; shared engine addresses
  libxml_proxy           forwards the exports of libxml2.dll (the DLL is loaded in its place)
  resolution, cvars      resolution table and mode switching; new variables and Options items
  vfs, layout_template   replacement of GUI files; template evaluation
  interp_*               interpolation: track = clock and history, mesh = models, ground = selection rings and HP bars
  frame_rate, camera_math, game_clock   independence from FPS: camera, score screen, game clock
  camera_flight          smooth scripted camera flights
  camera_sway            option to turn off the camera sway when scrolling and zooming
  gui_scale              interface scale at the D3D level
  font_hires, glyph_cell sharp text under the scale: glyphs are rasterized larger into a second texture
  display                borderless window, mouse coordinate conversion
  frame, window          frame hook; window procedure
  wheel, close_confirm   mouse wheel; Alt+F4 with a confirmation
  options_window, msaa   centred Options window; D3D device parameters and anti-aliasing
  crash_dump             crash dumps in Documents\Armies of Exigo\Crash
  texture_pack           replacement textures from xmlmod\textures
  texture_dump           saving of the originals: search for names in the archives, GTEX -> DDS
  version_label          the "1.4.<mod version> HD" label in the corner of the menu
  render_fixes           engine bug fixes
  monitor                choice of the monitor
  language               choice of the language
  labels, labels.inc     labels of the mod's options in all languages
  early_setting          settings the game needs before it reads its config (registry)
tools\                 mkexe.py (exe patches), match_exe.py (address table), make_layouts.py + anchor_xml.py + center_xml.py,
                       dx.py (disassembler)
layouts\               original GUI files of the game and files of the older widescreen mod v1 (input of make_layouts.py)
tests\                 hooks, crash dumps, scale (on a real D3D device), glyphs, interpolation, camera, addresses, installer;
                       comparison of the DLL's template evaluator with the generator's
installer\             Inno Setup 6 script + readmes for players (Russian and English)
docs\                  this file and the pictures of the README
config\dgVoodoo.conf   dgVoodoo settings the mod was tested with (a copy, not used by the build)
build\                 build output (not in git)
archive\               old versions and reverse engineering data (not in git)
```

## Interface layouts

`xmlmod\layouts\<path>` is a game file in which every coordinate that depends on the screen size is written as an expression in braces:

| Syntax | Meaning |
| --- | --- |
| `{W-12}`, `{(W-1280)/2}` | Integer expression: `W` and `H` are the screen size, `/` is division rounding down, unary minus is available |
| `{max(W,(H*1280+368)/736)}` | `max` and `min` of two values |
| `{f:...}` | Fractional value with 6 decimals (Aspect) |
| `{RES}`, `{SCALES}`, `{MONITORS}`, `{LANGUAGES}` | Lists for Options |
| `{T:...}` | Label of the mod in the language of the game, by its English text (`src\labels.inc`) |
| `{ALL}` at the start of a file | The template applies at 1280x1024 too, otherwise only in wider modes |

The DLL evaluates a template when the game opens the file and writes the result into the game's buffer. The result cannot be longer than
the original file; the generator checks this.

`make_layouts.py` builds the layouts with the original transformations for 14 resolutions of different aspect ratios, fits
every number that varies with `c + kx*(W-1280)/2 + ky*(H-1024)/2` and checks that the template reproduces all the samples.
Non-linear values (loading screen cover, Aspect) are written as expressions directly in the transformations.

## Resolutions

The `gRes` table in `src\resolution.cpp` holds width×height pairs from 1280x1024 to 7680x4320, including 21:9 and 32:9.
The game only knows the width, but the `ui_Resolution` cvar holds the full text of the item (`"2560x1080"`), which tells modes of
the same width apart. The native resolutions of the monitors are added automatically if they are between 1280x1024 and 8192x8192.
Options lists only the modes reported by the graphics adapter, because the game refuses the others (4K appears on a lower-resolution
monitor if you enable DSR/VSR in the driver). If a mode still fails to start, the previous one is restored. To add a permanent
resolution, put it in `gRes` (in ascending order) and rebuild the DLL; the layouts do not need rebuilding.

## Log and crash dumps

If the game's bytes at a patch address differ from the expected ones, the DLL skips that patch and writes the address with the expected and
actual bytes to `aoxhook.log` next to `ExigoHD.exe`. The file appears only after such errors and is started afresh by the next
one, so check the date in the line.

After a crash the DLL saves `Documents\Armies of Exigo\Crash\AoXHD_*.dmp`. Its comment holds the mod version, the error code and
address, and the amount of free memory. Open it with the `aoxhook.pdb` of the same build: keep `build\aoxhook.pdb` of every
released version, since the next build overwrites it.

## Disassembler

`python tools\dx.py <va> [n]` prints n instructions of `Exigo.exe` starting at the address (needs pefile and capstone).
