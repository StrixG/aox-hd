# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

Sources of a home-made hi-res mod ("Armies of Exigo HD") for **Armies of Exigo** (Russian 1.4, StarForce-free
`Exigo.exe`, SHA-1 `e79a7190b2a65b476b7680c211164cc151f38129`, id `ru14`) and English 1.4 (SHA-1 `7fda0c2d812bf02e4ae6d21a5d94fc94b309b093`, `en14`).
All addresses in the sources, comments and this file are those of `ru14`; code reaches them only through `at(0x...)`, which looks up the
pair for the running exe in the generated `src\addresses_en14.inc`. The original exes are kept in `archive\exe\Exigo_<id>.exe` (needed for a build).
The live game install is a separate folder (`C:\Games\Armies of Exigo`, found via the registry or `AOX_GAME`);
there the mod owns only `ExigoHD.exe`, `aoxhook.dll` and `xmlmod\layouts\` — don't modify anything else.

- `src\` — aoxhook.dll; `tools\` — exe patcher, layout generator, disassembler; `tests\`; `installer\`
- `layouts\orig` = original game GUI files, `layouts\orig_en` = those that differ in the English game, `layouts\v1` = an older third-party widescreen mod used as anchoring
  reference (both are third-party content: don't publish without asking)
- `build\` (ignored) — all outputs; `archive\` (ignored) — the pre-split sources (`_aox1440_src\`, incl. RE data) and
  `dev_history.zip` (incl. `aoxhook.cpp.bak_precleanup`, the last version with diagnostics instrumentation)
- `README.md` is in Russian, `README.en.md` is its English version, `installer\readme_ru.txt`/`readme_en.txt` are the players' readmes: change both languages together

## Commands

```
python aox.py build       # exe + dll + layouts + test -> build\  (each is also a separate command)
python aox.py deploy      # copy build\ into the game folder; refuses while the game is running
python aox.py installer   # build + Inno Setup 6 (per-user install) -> build\installer\
```

After using a new address: `python tools\match_exe.py en14` rewrites the table (`match_exe.py en14 <va>` shows one address); what it cannot
find goes to `FUNCS`/`DATA` there after a look at the code. Expected bytes with addresses inside must be built with `at()` too
(`redirectCall`, `redirectImport`). `aox.py test` fails on an address without `at()` or without a pair.

Verification:
- `mkexe.py` asserts the original bytes of most patches; `make_layouts.py` asserts that every template reproduces all
  sample builds and fits the original file size.
- `aox.py test` checks the hook helpers, crash dumps, interface scale (on a real D3D device), bone blending, camera smoothing at different FPS and compares the DLL's template evaluator with the Python one.
- Smoke test = launch `ExigoHD.exe` from the game folder, wait ~25 s, check the process is alive, stop it by PID.
  **Always check `tasklist | grep -i exigo` first** — if the game is running the user is playing: don't launch,
  kill, or deploy; ask. Never run game tests in the background.
- Visual results can't be checked reliably (screenshots capture the user's desktop) — ask the user to look.

## Architecture

**Exe patch (`mkexe.py`)**: the libxml2 import is renamed to `aoxhook.dll`, so the DLL loads in place of
libxml2 and forwards its exports to the real `libxml2.dll` (`aoxhook.def` + `libxml_proxy.cpp`). Static patches:
ui_Resolution validator and mode setup call the width→height helper `0x45fcc0`; "1280-class" checks become
`>= 1280`; HUD cave at `0x78ab90` maps W>1280 to a virtual 1280x1024 HUD; GUI MaxSize 8192; large address aware flag (4 GB).

**`src\`** — everything runtime. One module per feature with an `install*()` function, called in order from
`dllmain.cpp`; patch helpers are in `hook.h`, engine globals shared by modules in `game.h`, other addresses stay next
to the code that uses them. New `.cpp` files are picked up automatically. CRLF line endings; keep them consistent —
mixed endings have broken scripted edits before. Modules:
- *Resolution table* (`resolution`) `gRes`: `0x45fcc0` is jmp-patched to `ResHeight`. The game's code knows
  only the width, but the `ui_Resolution` cvar holds the whole text (`"2560x1080"`), which tells modes of one width apart;
  `gAct` = the mode really set. `initRes()` adds the desktop mode (≥1280x1024). The calls to mode setup `0x461150` go
  through `HSetMode` (rolls back a refused mode); the "did the width change" checks go through `HCurrentWidth`. The Options list
  shows only modes the D3D adapter enumerates (the game refuses others, `0x8148c0`). The match camera uses vertical FOV with the
  viewport's aspect, so ultrawide simply shows more at the sides.
- *Cvars / Options* (`cvars`): the call at `0x56427a` is redirected to `RegisterUiCvars`, which registers `ui_SkipIntro`,
  `gfx_Interpolation`, `gfx_AntiAliasing`, `gfx_Borderless`, `ui_Scale`. Options controls bind by name through a fixed table
  `0xa70b30..0xa70bbc`; unused slots were repointed to the new cvars. No free slots left.
- *VFS hook + layout templates* (`vfs`, `layout_template`): object `0xecb9ac`, vtable slot 2 (open) → `HookOpen`. For `.xml/.txt/.trig`
  it evaluates `xmlmod\layouts\<path>` for the current W×H (width read from the VFS string `"gui\<W>\"` at
  `*(char**)(0xecb9ac+0xc)`) and writes the result **into the game's own buffer** — it must not exceed the
  original size, and swapping the buffer pointer crashes. Original contents are kept (`gOv`) so buffers can be
  re-patched after a resolution change.
- *Render interpolation* (30 Hz ticks → render rate; `interp_track`, `interp_mesh`, `interp_ground`, `frame`): hooks on Mesh::Update variants, `0x7976d0` (node matrix),
  `0x7977a0` (selection ring), HP-bar patch at `0x799f6c`, bone eval `0x81b210` (model-space screw blend, `screwMat`),
  SetAnimA/B, frame hook `0x6da8b0` (per-frame phase + restoring pending blended poses). Never write
  interpolated values into scene nodes in place — the render code updates node data itself.
- *Frame-rate independence* (`frame_rate`, `camera_math`, `game_clock`): code that advanced by a fixed step per frame now goes by
  time, the original constants being "per 1/30 s" (`kRefFps`). `0x4b4de0` (match camera: turn/zoom keys, smoothing, return to
  centre) is reimplemented and called from `0x443927`; `0x4a8d70` (score screen count-up) is replaced. IAT `GetTickCount`
  (`0x9b1178`) → a 1 ms clock (the system one steps by 15.6 ms). Checked and already time- or tick-driven: GUI animators, fades,
  water, sound, briefing text, movies (drawn once per video frame), particles/physics/weather (run in the tick `0x707350`).
- *Mouse wheel* (`window`, `wheel`): a thread subclasses the `"eXigo Gui"` window; wheel scrolls GUI lists or zooms the camera.
- *Alt+F4* (`window`, `close_confirm`): the window procedure sets a flag, the confirmation runs from the frame hook.
- *Engine bug fixes* (`render_fixes`): fog-refresh alpha, shadow of unstarted buildings.
- *Options window centring* (`options_window`): OptionsWindow vtable `0x9bab98` slot 17.
- *Crash dumps* (`crash_dump`): `<Documents>\Armies of Exigo\Crash\AoXHD_*.dmp`. The game catches hardware exceptions as C++
  ones, and on current Windows the search for their handler can break off without calling any filter, so a vectored handler
  dumps at the throw; `crashDumpsTick` deletes the dump if the game survived (AI errors) and draws another frame. Also hooked:
  `0x7e5a70` (the game's fatal exceptions) and the unhandled exception filter (other threads).
  The dump's comment holds the version, code, address and free memory; open it with the matching `build\aoxhook.pdb`.
- *Version label* (`version_label`): the menus show "1.4.<MOD_VERSION> HD" (`MOD_VERSION` in `tools\paths.py`, also used by the installer and dumps). Up to 1280 it is the game's label (`0x52b4f0`), above that a label in
  `MainDesktop1280`/`LanDesktop1280` (`VERSION` in `make_layouts.py`), because menu windows clip their children. Keep both texts
  the same; never change the version object `0xf5857c` (saves, replays and network games compare it).
- *Interface scale* (`resolution`, `gui_scale`, `display`): the game runs in a smaller logical mode (`gMode.lw/lh`, at least 1280x1024;
  GUI size, layouts `W`/`H`, `curWidth()`, mouse), the back buffer has the real one (`gMode.w/h`). Viewports and `Clear` rects are scaled
  in device hooks; `XYZRHW` draws go through a small vertex shader (hand-written vs_2_0 tokens: one constant per instruction, constants
  c250+). Do not hook `SetFVF`/`SetVertexShader`: the runtime exchanges those vtable entries. Never write into the game's
  D3DPRESENT_PARAMETERS, it takes its GUI size from there. The scale changes with a mode change, i.e. in the menus.
- *Fonts under the scale* (`font_hires`, `glyph_cell`): the GUI fonts use the FreeType inside the exe (`0x9252e0` FT_Load_Char, `0x923eb0`
  FT_Set_Char_Size) and 128x128 atlases. Each new glyph (`0x6f5f78`) is rasterized again 4x larger into a second texture with mips, attached
  to the game's one as private data; `begin2D` exchanges them. Metrics stay the game's. Other 2D textures get linear filtering.
- *Borderless window* (`display`, `msaa`): the game keeps believing in exclusive mode; `HReset`/`HCreateDev` make the device windowed.
  All client coordinates of the game window are converted (IAT hooks, `mouseToGame`).
- *Camera flights* (`camera_flight`): `0x4b4a30`, `0x43f230` replaced, `0x795090` blends the recorded keys; time = game time + tick phase.
- *MSAA* (`msaa`): IAT `Direct3DCreate9` wrapped; CreateDevice/Reset/CreateDepthStencilSurface/TestCooperativeLevel
  hooks. dgVoodoo (`D3D9.dll`, `dgVoodoo.conf`) must keep `Antialiasing = appdriven`.

`hookFn(va, expectedBytes, n, hook)` only patches when the prologue bytes match — new hooks need the exact
first whole instructions (no relative branches), 5..27 bytes. Skipped patches are reported in `aoxhook.log` next to
the exe (created only on failure): check it first when a feature silently does not work.

**Layout templates (`make_layouts.py`)**: builds the GUI files with the original transformations
(`anchor_xml.py` = v1-derived anchoring, `center_xml.py` = centre 1280x1024 menus, `desktop()`,
`loadscreen()`, `options()`) for 14 sample resolutions in a temp dir, then fits every number that varies as
`c + kx*(W-1280)/2 + ky*(H-1024)/2` and writes it as `{expr}`. Template syntax (must stay in sync between
`ev()/expand()` in Python and `evalTemplate()` in C): `W`, `H`, integers, `+ - * /` (`/` = floor division),
unary `-`, `max`, `min`; `{f:...}` float with 6 decimals; `{RES}` = resolution list; a leading `{ALL}` means the
template also applies at 1280x1024 (otherwise only W>1280). Non-linear values (load-screen cover rect,
`Aspect`) are emitted as expressions directly in the transformation code. Layouts can't stretch textures;
only `Background` with `BackgroundMode` (`Streched`) scales.

Changing the resolution list = edit `gRes` (sorted; also `RES_SAMPLE` in `make_layouts.py`, the size check) and rebuild the DLL (no layout rebuild needed).

## Other

- Player config: `<Documents>\Armies of Exigo\Save\<profile>\Config.con`.
- `tools\dx.py <va> [n]` disassembles from the game exe (pefile + capstone).
- Installer (`installer\AoX_HD.iss`) finds the game via `HKLM32\...\Uninstall\Armies of Exigo_is1`, takes its payload from
  `build\`, but carries no exe: `patch_exe.iss` patches a copy of the player's `Exigo.exe` in `{tmp}` with the byte diff generated by
  `mkexe.installer_patches()` and checks the SHA-1 before and after. Game versions: `GAMES` (`paths.py`) + `src\addresses_<id>.inc`;
  for `en14` it also puts `build\layouts_en` (English labels, templates from `orig_en`) over the common layouts; its uninstaller removes only mod files. Bump `MOD_VERSION` (`tools\paths.py`) when shipping changes.
- The user communicates in Russian; player-facing texts (readme, Options labels, release notes) are in Russian and English.
