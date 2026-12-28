# CLAUDE.md

Sources of "Armies of Exigo HD", a hi-res mod for **Armies of Exigo** 1.4: a patched exe (`tools\mkexe.py`) that loads `aoxhook.dll`
(`src\`) in place of libxml2, plus GUI layout templates (`tools\make_layouts.py`).

Read before working on a part:
- `docs\development.md`: source tree with one line per module, template syntax, resolutions, log and dumps, building. `README.md` is for
  players: features, settings with their cvars, replacing textures.
- the comments at the top of the `src\` module: what it hooks, how the engine behaves there, why it is done this way. They are the only
  copy of that knowledge, so new findings about the engine go there, not here.

## Commands

```
python aox.py build       # exe + dll + layouts + test -> build\  (each is also a separate command)
python aox.py deploy      # copy build\ into the game folder; refuses while the game is running
python aox.py installer   # build + installer in build\installer\
python tools\dx.py <va> [n]          # disassemble the ru14 exe
python tools\match_exe.py en14 [va]  # rewrite the en14 address table / look up one address
```

## The game install

- The live game is in a separate folder (`C:\Games\Armies of Exigo`, from the registry or `AOX_GAME`). The mod owns only `ExigoHD.exe`,
  `aoxhook.dll` and `xmlmod\layouts\` there; leave everything else as it is.
- **Run `tasklist | grep -i exigo` before launching, killing or deploying.** If the game is running, the user is playing: ask first.
- Smoke test: launch `ExigoHD.exe` from the game folder, wait ~25 s, check that the process is alive, stop it by PID. Only in the
  foreground, never as a background task.
- Screenshots capture the user's desktop, so ask the user to judge visual results.
- When a feature silently does not work, look at `aoxhook.log` next to the exe first: skipped patches are reported there. The file is
  created only on failure and may be old, check the date in the line.

## Addresses

- Two exes are supported (`GAMES` in `tools\paths.py`): `ru14` (Russian) and `en14` (English). Every address in the code, comments and docs is
  the `ru14` one, and code uses it only through `at(0x...)`, which finds the pair in the generated `src\addresses_en14.inc`.
- After using a new address run `match_exe.py en14`. What it cannot find goes to `FUNCS`/`DATA` there after a look at the code.
- Expected bytes that contain an address are built with `at()` too (`redirectCall` and `redirectImport` do it).
- `hookFn` needs the exact first whole instructions, 5..27 bytes, without relative branches.

## Conventions

- Keep the line endings each file has: git does not convert them (`* -text`), and mixed ones have broken scripted edits before. `src\` and
  `installer\` are CRLF with few exceptions, Python and Markdown files are LF, `layouts\` has both. Check by bytes in Python: `grep $'\r'` in
  Git Bash gives wrong answers.
- One module per feature with an `install*()` function called from `dllmain.cpp`, where the order matters. New `.cpp` files are picked up
  automatically. Addresses used by several modules go to `game.h`, others stay next to their code.
- Change both languages together: `README.md` / `README.ru.md`, `docs\development.md` / `development.ru.md`,
  `installer\readme_en.txt` / `readme_ru.txt`, release notes. Labels of new options: `{T:<English>}` in `make_layouts.py` and a row with all languages in `src\labels.inc` (UTF-8).
- When shipping, bump `MOD_VERSION` (`tools\paths.py`) and copy `build\aoxhook.pdb` to `build\installer\aoxhook_<version>.pdb` by hand: the next
  build overwrites it, and crash dumps of that release cannot be read without it.
- Write commit messages in English. Talk to the user in Russian.
- `layouts\` holds third-party content (`orig`, `orig_en`: the game's files, `v1`: an older widescreen mod, the reference for anchoring):
  ask before publishing it anywhere else.

## Traps

- Layouts: the evaluated text goes into the game's own file buffer. It must not exceed the original file size, and swapping the buffer
  pointer crashes.
- Template syntax lives in two places that must agree: `ev()`/`expand()` in `make_layouts.py` and `evalTemplate()` in
  `src\layout_template.cpp`.
- Layouts cannot stretch textures; only a `Background` with `BackgroundMode` `Streched` (the engine's spelling) scales.
- A new resolution goes to `gRes` (sorted) and to `RES_SAMPLE` in `make_layouts.py`, which is the size check.
- Options controls bind to cvars by name through a table that `extendOptions()` in `src\cvars.cpp` moves into the DLL: add the name of a new
  option to `more` there.
- Never write interpolated values into scene nodes: the render code updates node data itself. Hand over a copy.
- Never write into the game's `D3DPRESENT_PARAMETERS`: it takes its GUI size from there.
- Never change the version object `0xf5857c`: saves, replays and network games compare it.
- Logical and real size differ under the interface scale: `gMode.lw/lh` is what the game, GUI and mouse use, `gMode.w/h` is the back buffer.
- Already checked for dependence on FPS, time- or tick-driven: GUI animators, fades, water, sound, briefing text, movies, and particles,
  physics and weather (run in the tick `0x707350`). Fixed steps per frame were only in what `frame_rate` replaces.
- The match camera uses a vertical FOV with the viewport's aspect, so ultrawide simply shows more at the sides.

## Local data, not in git

- `archive\exe\Exigo_<id>.exe`: the original exes, needed for a build.
- `archive\_aox1440_src\re\`: reverse engineering data (`full.asm` is the whole disassembly).
- `build\ghidra\slim\<va>.c`: Ghidra decompilation of every `ru14` function (about 20,000 files, name = address without `0x`). Look here before
  disassembling. It is not made by `aox.py`, so keep it when cleaning `build\`.
- `archive\_mods_backup\dev_history.zip`: older sources, incl. `aoxhook.cpp.bak_precleanup`, the last version with diagnostics instrumentation.
- Player config: `<Documents>\Armies of Exigo\Save\<profile>\Config.con`.
