# Armies of Exigo HD

English | [Русский](README.ru.md)

A high-resolution mod for Armies of Exigo 1.4. It supports the English version (`Exigo.exe` SHA-1 `7fda0c2d812bf02e4ae6d21a5d94fc94b309b093`)
and the Russian one (StarForce-free `Exigo.exe`, SHA-1 `e79a7190b2a65b476b7680c211164cc151f38129`). Addresses in the code are those of
the Russian exe; for the English one they are translated through the table `src\addresses_en14.inc`.

Features:

- resolutions up to 7680x4320, including 21:9 and 32:9, selectable in Options, with an interface that is not stretched;
- smooth motion between game ticks (30 Hz) on high refresh rate monitors;
- interface scale (up to 300%, as far as the resolution allows): text stays sharp and 3D is rendered at full resolution;
- borderless window instead of fullscreen; in both modes the cursor stays off the second monitor;
- choice of the monitor and of the language of the texts in Options;
- the camera and the score screen run at the same speed at any FPS, and camera flights in cutscenes are smooth;
- MSAA anti-aliasing and skipping of the intro movies, both in Options;
- the mouse wheel scrolls lists and zooms the camera, Alt+F4 closes the game after a confirmation;
- up to 4 GB of memory instead of 2, and a crash dump you can send to the author;
- replacing the game's textures with your own, of any size, from the folder `xmlmod\textures`;
- engine bug fixes: flickering transparent objects, shadows of buildings not yet started.

## Installing and playing

1. Run `ArmiesOfExigo_HD_Setup_<version>.exe` from the [latest release](https://github.com/StrixG/aox-hd/releases/latest). It finds the game
   folder and makes `ExigoHD.exe` from your own `Exigo.exe`. If your version of `Exigo.exe` is not supported, nothing is installed.
2. Play using the "Armies of Exigo HD" shortcut (`ExigoHD.exe`). The bottom left corner of the menu should say `1.4.<mod version> HD`.
3. Resolution, interface scale, monitor, borderless window, anti-aliasing and smooth motion are in Options > Video;
   skipping the intro movies is in Options > Game.

The mod does not change the game's own files: it adds `ExigoHD.exe`, `aoxhook.dll`, `xmlmod\layouts\` and its readme.
Uninstall it from Windows "Installed apps". If the game folder contains dgVoodoo (`D3D9.dll`), anti-aliasing needs
`Antialiasing = appdriven` in `dgVoodoo.conf`.

In the English version, the internet play screens keep their original 1280x1024 layout at higher resolutions.

## Source tree

```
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
config\dgVoodoo.conf   dgVoodoo settings the mod was tested with (a copy, not used by the build)
build\                 build output (not in git)
archive\               old versions and reverse engineering data (not in git)
```

## Building

You need Visual Studio with C++ x86 (found through vswhere), Python 3 and, for the installer, Inno Setup 6.
The game folder is taken from the registry; set `AOX_GAME` to use another one.

```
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

## Interface layouts

`xmlmod\layouts\<path>` is a game file in which every coordinate that depends on the screen size is written as an expression in
braces: `{W-12}`, `{(W-1280)/2}`, `{max(W,(H*1280+368)/736)}`. `W` and `H` are the screen size, `/` is integer division rounding
down; `max`, `min` and unary minus are available. `{f:...}` is a fractional value with 6 decimals (Aspect), `{RES}`, `{SCALES}`, `{MONITORS}` and `{LANGUAGES}` are the
resolution and scale lists for Options, `{T:...}` is a label of the mod in the language of the game (`src\labels.inc`), and `{ALL}` at the start of a file applies the template at 1280x1024 too (otherwise only in wider
modes). The DLL evaluates a template when the game opens the file and writes the result into the game's buffer. The result cannot be
longer than the original file; the generator checks this.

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

## Options (Config.con of the profile)

- `ui_SkipIntro`: skip the intro movies (Options > Game)
- `gfx_AntiAliasing`: 0/1/2/3 = off / MSAA 2x/4x/8x (Options > Video)
- `gfx_Interpolation`: smooth motion between server ticks (30 Hz), 1 by default (Options > Video > Smooth Motion)
- `gfx_Borderless`: borderless window (Options > Video), 0 by default; the gamma setting has no effect in it
- `gfx_Monitor`: number of the monitor, 0 = primary (Options > Video > Monitor). A borderless window moves at once, exclusive full screen
  after a restart: the game creates its device before it reads the config, so the choice is also kept in the registry
  (`HKCU\Software\Armies of Exigo HD`). If the monitor is missing, the game starts on the primary one
- `ui_Language`: language of the texts, item of the list in Options > Game > Language, 0 = as installed; works after a restart, kept in the
  registry too. The list shows the languages found in the game's archives: in the English version these are English, German, French, Spanish,
  Italian, Polish, Czech, Hungarian and Chinese. Voices change only if their archives are installed (`Data.de-DE.ork` and the like). The
  mod's own labels follow the language (`src\labels.inc`)
- `cam_MoveSway`: the camera tilts while scrolling and zooming, as in the original game, 1 by default (Options > Video > Camera Sway When Moving)
- `ui_Scale`: interface scale, 0..6 = 100/125/150/175/200/250/300% (Options > Video)

The scale is limited by the resolution, because the layouts need at least 1280x1024 logical pixels: 141% at 2560x1440,
211% at 3840x2160, 105% at 1920x1080. A scale changed during a match applies after returning to the menus.

## Replacing textures

The file `xmlmod\textures\<path of the texture>.dds` (or `.png`, `.tga`, `.bmp`) in the game folder is drawn in place of that texture. The game's
archives are not changed: delete the file to get the original back.

1. Create the folder `xmlmod\textures_dump` and start the game. In about a minute in the main menu the mod finds and saves the game's textures
   there, about 7200 files, 260 MB. When it has finished, the file `done.txt` appears. Textures it did not find are saved when the game loads them.
2. Edit a texture and put it into `xmlmod\textures` under the same path: `textures_dump\summer\x.dds` -> `textures\summer\x.dds` (or `x.png`).
3. Restart the game. When the originals are no longer needed, delete `textures_dump`.

- Any size, but the sides should be powers of two, otherwise the picture is stretched to them. Keep the proportions and the layout of the original.
- DDS (DXT1, DXT5) with mip levels is best: it loads faster and takes less memory. The mod makes missing levels itself.
- Both folders are looked for when the game starts. A file that cannot be read is named in `aoxhook.log`, and the original stays.
- The mod uses the interface textures of `gui\1280`; those of `gui\800` and `gui\1024` belong to smaller resolutions.
- The minimap and the icons inside text are made from the original textures.

The archives keep only hashes of the file names, so the mod collects names from the exe, the models and the data files and tries them in every
folder. This finds about 85% of all files.

## Troubleshooting

If the game's bytes at a patch address differ from the expected ones, the DLL skips that patch and writes the address with the expected and
actual bytes to `aoxhook.log` next to `ExigoHD.exe`. The file appears only after such errors and is started afresh by the next
one, so check the date in the line.

After a crash the DLL saves `Documents\Armies of Exigo\Crash\AoXHD_*.dmp`. Its comment holds the mod version, the error code and
address, and the amount of free memory. Open it with the `aoxhook.pdb` of the same build: keep `build\aoxhook.pdb` of every
released version, since the next build overwrites it.

## Disassembler

`python tools\dx.py <va> [n]` prints n instructions of `Exigo.exe` starting at the address (needs pefile and capstone).
