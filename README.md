<h1 align="center">Armies of Exigo HD</h1>

<p align="center">Armies of Exigo 1.4 on modern monitors: high resolutions, sharp interface, smooth motion</p>

<p align="center">
  <a href="https://github.com/StrixG/aox-hd/releases/latest"><img src="https://img.shields.io/github/v/release/StrixG/aox-hd?label=release&color=b8860b" alt="Latest release"></a>
  <a href="https://www.moddb.com/mods/armies-of-exigo-hd"><img src="https://img.shields.io/badge/ModDB-Armies%20of%20Exigo%20HD-c00000" alt="ModDB"></a>
</p>

<p align="center"><b>English</b> | <a href="README.ru.md">Русский</a></p>

![A match at 2560x1440 with the interface at 125%](docs/images/match.jpg)

## Features

**Picture**
- Resolutions up to 7680x4320, including 21:9 and 32:9, with an interface that is not stretched
- Interface scale up to 300%, as far as the resolution allows: text stays sharp, 3D is rendered at full resolution
- MSAA anti-aliasing
- Your own textures of any size in place of the game's

**Smoothness**
- Smooth motion on high refresh rate monitors: the game itself moves everything only 30 times a second
- The camera and the score screen run at the same speed at any FPS
- Smooth camera flights in cutscenes

**Convenience**
- Borderless window, choice of the monitor; the cursor does not slip onto a second monitor
- Choice of the text language
- The mouse wheel scrolls lists and zooms the camera
- Option to skip the intro movies; Alt+F4 closes the game after a confirmation

**Stability**
- Up to 4 GB of memory instead of 2
- Fixes of engine bugs: flickering transparent objects, shadows of buildings not yet started
- A crash dump you can send to the author

| Main menu | Options |
| :---: | :---: |
| ![Main menu](docs/images/menu.jpg) | ![Options, Video tab](docs/images/options.jpg) |

## Installation

1. Download `ArmiesOfExigo_HD_Setup_<version>.exe` from [GitHub](https://github.com/StrixG/aox-hd/releases/latest) or [ModDB](https://www.moddb.com/mods/armies-of-exigo-hd) (there in a ZIP) and run it.
   The installer finds the game folder itself.
2. Play using the **Armies of Exigo HD** shortcut. The bottom left corner of the menu should say `1.4.<mod version> HD`.
3. Choose the resolution and the interface scale in **Options > Video**.

The game's own files are not changed: the mod makes `ExigoHD.exe` from your `Exigo.exe` and adds `aoxhook.dll`, `xmlmod\layouts\` and its readme.
To uninstall it, use "Installed apps" in Windows.

<details>
<summary>Supported versions of the game</summary>

| Version | SHA-1 of `Exigo.exe` |
| --- | --- |
| English 1.4 | `7fda0c2d812bf02e4ae6d21a5d94fc94b309b093` |
| Russian 1.4, without StarForce | `e79a7190b2a65b476b7680c211164cc151f38129` |

With any other `Exigo.exe` nothing is installed.
</details>

> [!NOTE]
> In the English version, the internet play screens keep their original 1280x1024 layout at higher resolutions.

## Settings

All of them are in the game's Options. The last column is the name in `Config.con` of the profile.

| Setting | Where | What it does | `Config.con` |
| --- | --- | --- | --- |
| Interface Scale | Video | 100, 125, 150, 175, 200, 250 or 300% | `ui_Scale`: 0–6 |
| Anti-Aliasing | Video | Off, MSAA 2x, 4x, 8x | `gfx_AntiAliasing`: 0–3 |
| Smooth Motion | Video | Smooth motion between game ticks, on by default | `gfx_Interpolation` |
| Borderless Window | Video | Window instead of full screen; Gamma has no effect in it | `gfx_Borderless` |
| Monitor | Video | Monitor for the game; full screen moves after a restart | `gfx_Monitor`: 0 = primary |
| Camera Sway When Moving | Video | The camera tilts while scrolling and zooming, as in the original | `cam_MoveSway` |
| Language | Game | Language of the texts, after a restart | `ui_Language`: 0 = as installed |
| Skip Intro Movies | Game | Skips the movies at the start | `ui_SkipIntro` |

<details>
<summary>Limits of the interface scale</summary>

The interface needs at least 1280x1024 logical pixels, so the largest scale depends on the resolution:

| Resolution | Limit |
| --- | --- |
| 1920x1080 | 105% |
| 2560x1440 | 141% |
| 3840x2160 | 211% |

The list in Options shows only the steps that fit. A scale changed during a match applies after returning to the menus.
</details>

<details>
<summary>Languages and voices</summary>

The list shows the languages found in the game's archives. In the English version these are English, German, French, Spanish, Italian,
Polish, Czech, Hungarian and Chinese (traditional and simplified). Voices change only if their archives are installed
(`Data.de-DE.ork` and the like).
</details>

<details>
<summary>Where the monitor and the language are kept</summary>

The game needs both before it reads `Config.con`, so the mod also keeps them in the registry, in `HKCU\Software\Armies of Exigo HD`.
If the chosen monitor is missing, the game starts on the primary one.
</details>

## Replacing textures

Put a file into `xmlmod\textures` in the game folder, and the mod draws it in place of the game's texture with the same path.
The archives are not changed: delete the file to get the original back.

1. Create the folder `xmlmod\textures_dump` and start the game. In about a minute in the main menu the mod saves about 7200 textures there
   (260 MB). When it has finished, `done.txt` appears.
2. Edit a texture and put it into `xmlmod\textures` under the same path:
   `textures_dump\summer\x.dds` → `textures\summer\x.dds` (`.png`, `.tga` and `.bmp` work too).
3. Restart the game. When the originals are no longer needed, delete `textures_dump`.

<details>
<summary>Advice and details</summary>

- Any size, but the sides should be powers of two, otherwise the picture is stretched to them. Keep the proportions and the layout of the original.
- DDS (DXT1, DXT5) with mip levels is best: it loads faster and takes less memory. The mod makes missing levels itself.
- Both folders are looked for when the game starts. A file that cannot be read is named in `aoxhook.log`, and the original stays.
- The mod uses the interface textures of `gui\1280`; those of `gui\800` and `gui\1024` belong to smaller resolutions.
- The minimap and the icons inside text are made from the original textures.
- The archives keep only hashes of the file names, so the mod collects names from the exe, the models and the data files and tries them in
  every folder. This finds about 85% of all files. Textures it did not find are saved when the game loads them.
</details>

## If something does not work

| Problem | What to do |
| --- | --- |
| The resolution you need is not in the list | Only the modes reported by the graphics adapter are shown. For 4K on a smaller monitor, turn on DSR or VSR in the driver |
| No anti-aliasing with dgVoodoo (`D3D9.dll` in the game folder) | Set `Antialiasing = appdriven` in `dgVoodoo.conf` |
| A feature of the mod does not work | Look at `aoxhook.log` next to `ExigoHD.exe`. It appears only after errors and may be old: check the date in the line |
| The game crashed | Send the author the file `AoXHD_*.dmp` from `Documents\Armies of Exigo\Crash` |

Problems can be reported in [Issues](https://github.com/StrixG/aox-hd/issues).

## For developers

Building, source tree, layout templates, reading the log and the dumps: [docs/development.md](docs/development.md).
