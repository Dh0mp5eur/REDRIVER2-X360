# How the port works, and how to go on with it

For whoever wants to understand, fix or continue the Xbox 360 port. How to build and install it is in the [README](../README.md).

1. [Overview](#1-overview)
2. [Working on the port](#2-working-on-the-port)
3. [Big-endian data](#3-big-endian-data)
4. [Rendering](#4-rendering)
5. [Sound, pad, movies and saves](#5-sound-pad-movies-and-saves)
6. [Game files and languages](#6-game-files-and-languages)
7. [Performance](#7-performance)
8. [Finding a problem on the console](#8-finding-a-problem-on-the-console)
9. [Bugs fixed in the shared code](#9-bugs-fixed-in-the-shared-code)
10. [Roadmap](#10-roadmap)

## 1. Overview

[REDRIVER2](https://github.com/OpenDriver2/REDRIVER2) is the game. It calls the PlayStation's libraries, which [PsyCross](https://github.com/OpenDriver2/PsyCross) provides on PC with SDL2, OpenGL and OpenAL. The port keeps the game and most of PsyCross, and replaces what talks to the machine. The console build uses [xSDK](https://github.com/xenosworks/xsdk) and [vulkan4xenon](https://github.com/xenosworks/vulkan4xenon), never Microsoft's SDK.

| Folder | What it is |
| --- | --- |
| `src_rebuild/Game` | The game. The port's changes are mostly the conversion of data (section 3) |
| `src_rebuild/PsyCross` | Submodule, branch `xbox360` of [the fork](https://github.com/Dh0mp5eur/PsyCross/tree/xbox360) |
| `port/xbox360` | Console: build, start, time, pad, log, crash report; `deploy.py` for FTP |
| `port/render` | PsyCross's renderer (`GR_*`) on Vulkan, for the console and for screenshots on a PC |
| `port/pad` | The controller as a PlayStation pad |
| `port/audio` | The PlayStation's sound chip in software |
| `port/video` | Movies, read from the discs' own files |
| `port/prepare` | Makes the game's files on the console, at the first start |
| `port/tools` | The same on a PC |
| `port/host` | The game on a PC without a window, as x86 (little-endian) and PowerPC (big-endian) |
| `port/tests` | Tests, nearly all comparing those two |
| `port/release` | Makes a release's archives |
| `port/sources.cmake` | Source files and options shared by all these builds |

One `default.xex` plays the European version, at 50 Hz and 25 frames per second, and the American one, at 60 and 30: see [PAL and NTSC](#pal-and-ntsc). The game is C compiled as C++, as in `premake5.lua`, with `-fsigned-char`: PowerPC's `char` is unsigned by default and the game expects the opposite.

Parts of `port/` come from [ctr360](https://github.com/dougieprishpreed/ctr360), under the GPL-3.0. Look there first when something new is needed: it solved many of the same problems.

## 2. Working on the port

### Setting up

Everything was done on Debian 13, under WSL. Clone into the Linux file system, not under `C:`.

- Follow "Build it yourself" in the README. `deps.sh` puts the compilers in `../deps`. Its work folder, `toolchain-work`, takes 7 GB; of it, only `port/release/make.py` still needs a file (Newlib's licence).
- For the tests, install the packages listed in the README's "For developers", and make the game's files in `../game/run` with `port/tools/prepare.py`. No test can run without your own discs.

### The order that works

1. Change the code, then run `port/tests/run_tests.sh` (under a minute). It builds both PC versions and compares them.
2. If the change can be seen, take screenshots with `port/render/shot.sh`.
3. If it touches data or the game itself, run `port/tests/trace_all.sh`.
4. Only then build with `port/xbox360/build.sh`, send it with `deploy.py`, play, and read `default.log`.

A test that passes on PC says nothing about the traps of the console's graphics chip (section 4). Someone has to look at the television.

### Commands

Each script explains itself in its first lines.

| Command | Use |
| --- | --- |
| `port/host/build.sh [le\|be\|both]` | Build the PC versions; logs in `build-host/` |
| `port/host/run.sh le\|be [game arguments]` | Run one. A crash, or the end of `HOST_TIMEOUT`, prints the calls with files and lines |
| `port/tests/run_tests.sh` | 3D maths, sound, four games, saves |
| `port/tests/trace_all.sh [frames] [sets]` | 74 scenarios: story, mini-games, split screen, menus, special cars. `JOBS=8` runs several at once |
| `port/tests/trace.sh NAME FRAMES [game arguments]` | One scenario |
| `port/tests/pad.sh` | The controller's layouts, and the pause menu with buttons held |
| `port/tests/pages.sh [DRIVER2 folders]` | The options' controller pages, for three layouts, then in the game; look at `build-host/pages/` |
| `port/tests/map.sh [DRIVER2 folders]` | The buttons under the full-screen map: the right one for any layout, then in the game |
| `port/tests/gpu.sh` | What the primitive parser gives the renderer |
| `port/tests/video.sh` | Every movie |
| `port/tests/prepare.sh IMAGES` | The first start's work for every version whose discs are given, stopped and resumed, and what it refuses |
| `port/tests/artwork.py` | `deploy.py art`, with a false FTP server |
| `port/render/shot.sh NAME [game arguments]` | 1280×720 pictures in `build-host/shots/`; run `port/render/lavapipe.sh` once before |

Useful game arguments: `-nofmv -mission 50 -gametype 1` (Take A Ride), `-mission 1 -gametype 0` (story), `-playercar 9`, `-playfmv 0`, `-replay FILE`.

A **trace** has a line per frame: primitives, video memory, state of the game, sound. When the two versions differ, run again with `HOST_DUMP=<frame>` to list that frame's primitives. `HOST_PAD`, `HOST_KEYS`, `HOST_PAD360` and the other variables are described at the top of `port/host/stubs/trace.cpp`.

### Making a release

1. Build, then play that very `default.xex` on a console.
2. Commit everything, then `port/release/make.py vX.Y`. It writes `../release/REDRIVER2-X360-vX.Y.zip` and the source archive, which holds PsyCross: GitHub's own archives lack it, and the GPL requires the source.
3. Try the `.zip` itself, from an empty folder on the console.
4. Publish both archives.

The zip's data comes from the repository, never from `../game`. **Nothing from the discs, and no cover or logo, goes into the repository or a release.**

## 3. Big-endian data

The discs' files are little-endian, the Xbox 360 is big-endian. The rule is: **convert in place, once, right after loading**, with `Game/C/dr2endian.h`. On little-endian machines all of it compiles to nothing.

```c
SwapLE16(ptr, count);
SwapLE32(ptr, count);
SwapLEFields(ptr, count, "hhi");   // records: b = 1 byte, h = 2, i = 4
```

What must stay true:

- **Video memory stays little-endian.** Pixels and palettes given to `LoadImage` and returned by `StoreImage` have the files' byte order on every machine. Code that changes a palette converts it, changes it, and puts it back.
- **Primitives.** `r, g, b, code` and `u, v` are bytes; `x, y, clut, tpage` are native 16-bit values. Write a whole 32-bit colour with `SetLE32`, `u, v` with their `clut` or `tpage` with `SetPrimUV`, and load a colour into the GTE with `gte_ldrgbv`.
- **`DR_*` commands** are words in the PlayStation's order: read and write them with `PRIM_WORD` (`libgpu.h`).
- **Models**: their layout is described above `SwapModelData` in `models.c`. Converting data twice, for example when two cars share a model, breaks it as surely as not converting it.
- **Saves and replays** are little-endian on the drive, so they are the same as on PC.

Not covered:

- the levels of the alpha 1.6 demo (`gDemoLevel`);
- replacement models and textures (`overrideContent`) and the cutscene recorder: converted, never tested.

## 4. Rendering

`port/render/render_vk.cpp` does what PsyCross's OpenGL renderer does. The PlayStation's 1024×512 video memory is a texture, one texel per 16-bit pixel, and the shaders decode the 4, 8 and 16-bit formats. A copy in ordinary memory is the reference. What the game writes there is sent in rectangles by `GR_UpdateVRAM`.

The picture is 1280×720. The console scales it to the television's mode.

Traps of the console's chip, none of which show on a PC:

- **A texture of 16 rows or fewer is read 16 rows too far**, as if it had mipmaps. Palettes were wrong because of it. Uploads are widened to 32 rows.
- **Every variant of `psx.frag` must read all its inputs**, or registers of the draw before are overwritten. ctr360 found this one.
- **Uploads are aligned** to 8 pixels, and 4 KB in memory. Otherwise vulkan4xenon does them with the processor, very slowly.
- Shaders have no bitwise operations: use arithmetic.

**Antialiasing** (`antialiasing` in `config.ini`'s `[render]`, 2 by default, in the file and in the code when the line is missing; tried on the console on 27 December 2026):

- **1**: ctr360's edge smoothing. One more shader when the finished picture is copied to the display. It smooths everything, texts and movies included, and softens fine detail.
- **2**: 4 samples per pixel, averaged by the chip into the picture. Textures stay sharp. Outlines cut out in a texture (trees, railings) are smoothed too: see below.

With 2, picture and depth no longer fit in the chip's 10 MB, so vulkan4xenon draws the pass in 3 bands: vertices are processed 3 times. In such a pass:

- no clock or query, hence the clocks at both ends of the command buffer;
- the pass must record in 1 MB of commands, or it draws nothing;
- a pass begun again in the middle of a picture (vertex room full, pixels read back) finds depth and colour as one value per pixel, and an empty stencil. The usual frame has a single pass on the picture, so this should be rare;
- the depth image must stay multisampled: vulkan4xenon refuses to load it otherwise.

Measured on the console, split screen in Chicago, about a minute of play each, American discs. All three held 30 frames per second, up to about 6,500 triangles; busier places were not reached. Ranges are of 5-second averages:

| `antialiasing` | Graphics chip, per frame | Longest frame | `submitting` |
| --- | --- | --- | --- |
| 0 | 14.2 to 15.5 ms | 17.2 ms | 0.2 to 0.3 ms |
| 1 | 16.3 to 18.6 ms | 20.7 ms | 0.2 ms |
| 2 | 15.7 to 17.0 ms | 19.2 ms | 0.2 to 0.3 ms |

The user saw no fault with 2 and preferred it. The log had vulkan4xenon's "depth past eDRAM in bands comes back without its stencil", which it writes only once: at least one pass was begun again. When was not looked for.

**Outlines cut out in a texture** (tried on the console on 27 December 2026). With `antialiasing=2`, opaque textured draws use `psx.frag`'s `XV_COVER` variants and alpha to coverage: alpha is the share of the pixel's 4 samples to draw.

- The outline stays where it was, where half of the bilinear weight is transparent. `fwidth` makes the step from nothing to 4 samples one pixel wide, near or far.
- That slope is kept to 1 at most. On the console, dotted black lines showed in the sky beside trees, along the diagonal where a quad's two triangles meet; a PC never showed them. Likely cause, not measured: a wrong `fwidth` there. Above 1.33 it made an empty pixel draw samples, in black, and a full one lose some; at 1 or less, neither can happen, and the lines are gone on the console.
- Alpha is a whole number of quarters. The console draws n samples from alpha (4n - 2) / 16 (xSDK's `docs/HARDWARE.md`, "Alpha to coverage"), alike in every pixel; a PC's lavapipe dithers what falls between quarters, which showed as dots everywhere.
- Blended draws keep the old shader: their alpha is the blending's. So do untextured draws, and everything with 0 or 1, or without `bilinearFiltering`.
- Cost, per pixel of a 4-bit texture: 127 operations instead of 122, and 9 fetches instead of 8. On the console, Chicago alone, before that correction: 13.6 to 19.1 ms per frame (5-second averages) over 5 minutes, always at 30 frames per second; the version before took 13.2 to 17.8 ms over 40 seconds, on another route. With the correction, split screen in Chicago, 45 seconds: 16.1 to 17.4 ms, 20.5 at the longest, against 15.7 to 17.0 and 19.2 in the table above; 30 frames per second but for 29.7 once, at 6,700 triangles with 0.4 ms idle. Then Chicago alone and Havana: 30.0, up to 18.0 ms, and 29.7 for the longest frame. Las Vegas and Rio were only seen on a PC.
- Hierarchical depth loses nothing: xSDK already leaves its test off here, because our stencil has a fail operation.
- On a PC, `antialiasing` 0 and 1 give the same pictures as before to the byte (34 and 17). With 2, up to 0.8% of the pixels change, all on outlines: trees, gates, fire escapes, movie subtitles, the menu's red bar.

2 samples are not offered: the PC's software Vulkan only does 1 and 4, so they could not be looked at.

**Sharp texts** (`hdText` in `[render]`, 1 in `config.ini` since v0.12, 0 in the code when the line is missing; tried on the console on 27 December 2026). REDRIVER2's fonts in `GFX/HQ` replace the discs' two fonts and the timer's digits (`utils/hqtext.cpp`, `pres.c`, `FEmain.c`). Without the files, or with 0, the discs' are used, and the pictures are the same as before to the byte (37 compared; the menu's then showed the build's time).

- **Layout.** Every string is as wide as with the disc's font: its characters are narrowed or widened together, in one proportion. So `StringWidth`, centring and line breaks don't change, and nothing can overflow that didn't. REDRIVER2 used the new font's own widths, up to 1.7 times the old ones for some characters.
- **Characters.** All those the six versions use are there but one: `fefont` has no apostrophe ("Centrer l'écran"), so its comma is raised. It has no `"`, `+` or `#` either; none of the menus on the discs uses them.
- **Atlas.** `u` and `v` are bytes, one for 3 texels of the files' pictures, which cut characters. They are laid out again at loading, on a grid of 4 texels.
- **Memory.** Fonts are white, so only their alpha is kept, in `R8`, and the digits as grey and alpha, in `R8G8`: 384, 448 and 316 KB, 1.1 MB in all instead of 5.1. View swizzles give the shader the four channels.
- **Shader**: `psx.frag` with `XV_FORMAT` 4. It discards empty pixels: a text drawn at once, as over the full-screen map, marks the stencil, which would keep the scene out of its characters' boxes.
- `.fn2` and `.tga` headers are little-endian. The PC traces hash the pixels given to `GR_CreateRGBATexture`: menus, a mission, split screen and the map are the same in both byte orders with 1.
- **On the console**, American discs: the texts are sharp. Alone in the city, at about 3,050 triangles, 16.1 ms of the graphics chip per frame and 18.0 ms idle, against 15.0 to 17.2 and 17.0 to 18.0 for nearby counts in the build before. Split screen was not measured.
- Movie subtitles have a font of their own and don't change.
- **Fonts.** The files are REDRIVER2's, unchanged. `font2` was rendered from Arial Black (commit `db22ff2b` holds `ariblk.ttf`, Monotype's); where `fefont` and `digits.tga` come from is written nowhere. The port's author chose to keep them as REDRIVER2 provides them.

**The full-screen map's texture** (tried on the console on 27 December 2026). The game sent the map's tiles to VRAM while it drew, 16 at a time: 30 uploads, so the picture's pass was cut in 32. On the console, with `antialiasing=2`, that made two faults:

- 13.6 frames per second and 73 ms of the graphics chip while the map was open;
- skid marks and shadows over the map. It is drawn before the scene and marks the stencil to keep the scene off (`GR_SetStencilMode`), but a pass begun again finds the stencil empty. The map's depth came back and kept opaque things off; blended ones have only the stencil.

Now the whole map, the pictures of its buttons and their colours are in a texture of their own (`SetupMapTexture` in `overmap.c`, `Render_SetPages`), sent once per city, when the map is first opened: 360 KB. A frame has 3 passes and no upload, as without the map.

- The texture is laid out like VRAM, with 4-bit pages and palettes, and drawn by the same shaders. `GR_CreateRGBATexture` would not do: `u` and `v` are bytes, too few for the map's 672 rows, and its filtering is another. The image is as large as VRAM, 1 MB, because the shaders know that size.
- **To see the second fault on a PC**: `HOST_LOSE_STENCIL=1 port/render/shot.sh ...` empties the stencil of a pass begun again. The version before then shows the car's shadow, smoke and skid marks over the map; this one gives the same pictures as without the variable (four cities).
- **Compared with before**, four cities, straight, turned and moved: without rotation, 7 to 57 pixels of the 921,600 change, by 1 or 2 levels out of 255. Turned, with `antialiasing` 0, up to 114 pixels, by 1; with 2, up to 0.5% of the pixels, nearly all by 6 or less, and all on the seams between tiles: samples there read a little past the tile, which is now the real neighbour instead of whichever tile was loaded beside it. Without the map, the pictures are the same to the byte.
- **On the console**, American discs, one city, `hdText=1`, the map open for about 16 seconds: 30.0 frames per second, 21.8 to 21.9 ms of the graphics chip per frame (22.2 at the longest) instead of 73.3, and 13.4 ms idle. The 5 seconds in which it was opened have one frame of 74 ms, likely the one that sends it. The user found it smooth, with no shadow or skid mark over it.
- `default.log` counts the frames `with the full-screen map` at the end of each `[render]` line.

The game reads the picture back in one place, for the sun's glare (`sky.c`). It gets the pixels two frames late, without waiting.

Read xSDK's `docs/PITFALLS.md` before changing the renderer. ctr360 also has an xSDK patch for interlaced outputs (`tools/xsdk/patches/`), which is not applied here.

## 5. Sound, pad, movies and saves

**Sound.** `port/audio/spu.cpp` computes the 24 voices, their envelopes and the echo with integers only, so every machine gives the same samples. It runs at 44.1 kHz and is converted to 48 kHz, in a thread of its own on the console. The echo is the only one the game asks for, with its values fixed in the file.

**Pad.** The motors stop by themselves 200 ms after the game's last order, as in PsyCross. In the menus, the pause menu and its map, the left stick also works as the D-pad (`MenuStickButtons` in `pad.c`).

`port/pad/pad.cpp` turns the controller into a PlayStation one, following `[controls_game]` or, in menus and the replay editor, `[controls_menu]` of `config.ini`; the game changes from one to the other (`SwitchMappings`). A stick is a button past half its travel, a trigger past a quarter. A button held during the change, and whose use differs, waits to be let go: otherwise the handbrake would close the pause menu, and "Continue" open a car's door. Without those sections, the layout is the PlayStation's. `x+righty` in `config.ini` gives one use two controls; PsyCross on PC doesn't know it. In a car, the game reads only the stick of an analogue pad: once the D-pad steers, `main.c` passes the pad off as a digital one until the stick moves, so the wheels turn step by step as on the PlayStation, and replays already record it.

**Controller pages.** The discs' `DATA/CARCONT.RAW` and `TANCONT.RAW` (640×512, 16 colours) are pictures of the PlayStation's pad, texts included, in each disc's language. `port/pad/page.cpp` makes both pages again when they are opened, from the player's own two files: it wipes out the texts and the pad, draws an Xbox 360 controller, and cuts the texts out of the pictures to put them beside the control `[controls_game]` gives each action. Nothing from the discs is in the repository, and nothing is translated.

- `s_versions` holds, for each of the six versions, the sum of both files and where each text is. Other pictures are shown as they are. A text too long for its place is cut in two there.
- The controller and the buttons are drawn by `page_art.py` (needs Pillow), which writes `page_art.h`. The buttons are flat: the page has one shade of each colour, others would be dithered.
- The READMEs' two pictures of the controls (`docs/images/`) are made by `port/pad/readme_art.py FONT.ttf` from the same drawings, with Roboto Condensed Bold (Apache 2.0). Their texts and layout are written in the script: change them with `config.ini`'s.
- Some letters lie on the PlayStation's pad in the pictures, which is as light as their edges: they come out a little rougher.

**Full-screen map.** The texts under the map (`DrawFullscreenMap` in `overmap.c`) had pictures of the triangle, the circle and the D-pad, the only ones in the game's texts. `port/pad/map_buttons.cpp` chooses the Xbox 360 control that really does each action, following the mapping in use, `[controls_menu]`; `DrawButton` puts it in the same place.

- Back is the triangle's control or, if it has none, the cross's, which closes the map too. An action without any control is left out, with its text. Moving shows the D-pad, a stick if that does it instead, or else one of the controls.
- The drawings come from `page_art.py` too (`map_art.h`): 64×64, 4 bits, 16 colours each, about a pixel of the drawing for a pixel of the screen. One of the colours is half transparent, for the edges.
- They are in the map's own texture (section 4), beside its tiles.

**Movies.** The discs' `.STR` files are played as they are: 320×192 at 25 pictures per second on the European discs, 320×176 at 30 on the American ones, one sector in 16 for sound. The rate is measured on the first pictures (`Str_Rate`), so it is right for a second language too. `str.cpp` decodes, `movie.cpp` plays. The sound is the clock, and late pictures are dropped. Everything runs in the game's thread. If a slow drive makes pictures jump, reading in another thread is the thing to try (`read_more`). The text is shared with the PC version, in `VideoText.cpp`; `VideoPlayer.cpp`, the PC's player, was reduced to match and **has not been compiled since**.

**Saves.** `Save/` holds `config.dat` and `progress.dat`, and replays are in `Replays/`, both beside `default.xex`.

## 6. Game files and languages

At the first start, `port/prepare/prepare.cpp` makes the game's files from the two `.bin` images: it extracts the discs and decodes the cutscenes' voices. `port/tools/prepare.py` does the same on a PC. **Both must give identical files**, which `port/tests/prepare.sh` checks.

It can be stopped at any moment:

- `DRIVER2/prepare.tmp` exists as long as files are missing;
- each file is written as `NAME.part` and renamed once complete;
- `prepare.tmp` becomes `prepare.end` when everything is there. Only then are the images deleted, then `prepare.end`.

Discs are recognised by the serial number in their `SYSTEM.CNF`, whatever the file's name. The list is in both programs: `DISCS` in `prepare.py`, `s_serials` in `prepare.cpp`.

**Two languages are at work.** Menus, voices, movies and missions come from the discs. The other texts come from `DRIVER2/LANG` and follow the console's language, or English if the game doesn't have it. The voice subtitles in this repository (`XA/*.SBN`) are REDRIVER2's, in English: they are removed unless the discs are English or American.

A second language can be added to an installation by hand, with `port/tools/language_pack.py`. It puts only the files that differ in `DRIVER2/FR`, `GE`, `IT` or `SP`, with a list, `FILES.TXT`. `utils/fs.cpp` takes them when the console is in that language. Only French was tried on the console. A pack never holds English, nor changes PAL or NTSC: that is the installation's.

### What differs between the discs

All twelve images compared, by content (26 December 2026; every one is a "Rev 1"). Each disc 1 has 178 files, each disc 2 has 174, and files on both discs of a version are the same, `SYSTEM.CNF` aside.

| Version | Discs | Against the English discs |
| --- | --- | --- |
| English | SLES-02993, SLES-12993 | |
| French | SLES-02994, SLES-12994 | Programs, `MCTEXT/FTEXT.LNG`, `SCRS.BIN`, `CARCONT.RAW`, `TANCONT.RAW`, `MISSIONS.BLK`, `VOICES2.BLK`, `XABNK01` to `03`, movies and their subtitles, loading pictures, `SPLASH2.TIM` |
| German | SLES-02995, SLES-12995 | The same files as French (`GTEXT.LNG`) |
| Italian | SLES-02996, SLES-12996 | The same (`ITEXT.LNG`) |
| Spanish | SLES-02997, SLES-12997 | The same (`STEXT.LNG`) |
| American | SLUS-01161, SLUS-01318 | Programs, `SPLASH1N.TIM` for `SPLASH1P.TIM`, `SCRS.BIN`, `TANCONT.RAW`, `VEGAS.LEV` (two copies), nearly every movie and its subtitles, `XABNK01` to `04` (where one voice alone sounds different) |

Everything else, 127 files, is the same everywhere.

### PAL and NTSC

`REGION_AUTO` (`port/sources.cmake`) replaces the choice REDRIVER2 makes when compiling. `main.c` sets `gPalVersion` at the start: American if `GFX/SPLASH1N.TIM` is there and `SPLASH1P.TIM` isn't, European otherwise, so an installation made with v0.9 needs nothing. In the game, write `PAL_OR_NTSC(pal, ntsc)` or `SCREEN_H` for what depends on the discs and the picture, `video_mode` or `VBLANKS_PER_SECOND` for the speed (`system.h`), never in a static initialiser: they are not constants any more. `default.log` says `PAL version` or `NTSC version`.

**European discs at 30 frames per second** (`fps30=1` in `config.ini`, off by default). The game takes one step per frame, of the same size in both versions, so everything runs 20% faster, at the American speed; mission clocks, which count 30 steps as a second, become exact. Only the speed changes: picture, recaps, credits and `DoSpeech` still follow the discs. Replays hold steps, so they play the same with or without it. In-game cutscenes get shorter but voices don't: the game cuts a voice 120 steps after its scene, which would lose the end of up to three per language (2.8 seconds at worst, Spanish, mission 30), so `ReleaseInGameCutscene` allows 300.

The programs of the English and American discs were compared instruction by instruction. Beyond what `PAL_VERSION` covered:

- the recaps' lengths, in pictures (`RecapFrameLengthNTSC`);
- the time a city voice keeps its channel, two thirds (`DoSpeech`);
- the picture's middle, 120 instead of 128: sun, full-screen map.

Left as REDRIVER2 has them: the 512-line pictures of the menus, whose first and last 16 lines an American PlayStation cut off, and small differences in where the panels are.

The voice `XABNK02.XA[5]` is 5.8 seconds longer on the American discs. REDRIVER2's subtitles had its last three lines, 6.3 seconds late: they are in time now, and `PlayXA` leaves out lines that start after the end of a voice.

No text was translated for this port: they all come from the discs or from REDRIVER2. Please keep it so.

## 7. Performance

The processor is the limit; the graphics chip is hardly ever waited for, and takes about 15 ms of the 33 in split screen (section 4). `default.log` gives, every 5 seconds, the frames drawn, the longest one, and the time left (`us idle`, out of 40,000 per frame, or 33,333 with American discs or `fps30=1`).

The line also gives the graphics chip's time: `GPU` is its average per frame, `longest` that of one submission (normally a frame), `submitting` the processor's time in `vkQueueSubmit`. The chip's clock is read at the start and the end of each command buffer, when its slot is used again, so without waiting. The chip can start before the processor has finished submitting, and then waits for it inside the measure: the true time is between `GPU` minus `submitting` and `GPU`. Each slot has its own query pool: resetting a pool waits for the last submission that used it. On a PC these figures are the software Vulkan's and mean nothing.

Split screen in Chicago first ran at 20 to 24 frames per second. Half of the game's time was spent emulating the GTE, the PlayStation's 3D coprocessor. Its main functions were rewritten in the PsyCross fork (`GTE_RotTransPers`, `psx/cop2_access.h`, half floats), with results identical to the bit. A frame of 6,100 triangles went from 46 to about 30 ms.

Split screen now holds 25 frames per second, but for 24.5 at times above 8,000 triangles. The next things to look at are `MakeVertexQuad` and the primitive parser, in `PsyX_GPU.cpp`.

## 8. Finding a problem on the console

- **`default.log`**, beside `default.xex`, describes the last session. `deploy.py log` prints it.
  - `[render]` frames, triangles, waiting and idle times;
  - `[sound] a minute` must say 0 gaps;
  - `[movie]` pictures shown, dropped and damaged;
  - `[pad]` the controller, and whether the console accepts the motors' orders (`result 0`);
  - `[prepare]` the first start's work.
  - `open: NtCreateFile(...) failed` is usually harmless: the game looks for many optional files.
  - `SPU: transfer of 20496 bytes at 509248 goes past its memory`, in Havana by day, comes from the game's own data and is harmless.
- **A crash** leaves a `[fault]` report. `port/xbox360/where.sh default.log` gives the functions and lines, with the build that crashed.
- **A wrong picture on the console only**: put an empty file named `render_check.txt` beside the game. The console then compares its video memory with the processor's, logs the differences (`[check]`) and saves `check_N.ppm`. It stops for a second each time. Differences in the displayed picture (x < 640) are normal.
- **To reach every city and car**, add `unlockAll=1` to the `[game]` section of `config.ini`. Copy `Save/` first: if the game saves meanwhile, everything stays unlocked.

## 9. Bugs fixed in the shared code

These were found by the port and are not specific to it. The first three could go to OpenDriver2; none has been proposed yet.

| Bug | Where |
| --- | --- |
| `SaveReplayToBuffer` copied the waypoints from a pointer that had already moved past them: they were lost, and cameras were read in their place | `replays.c`, `37f68e8f` |
| `SquareRoot0` read outside its table when a sum of squares went over 31 bits | PsyCross, `a4aa369` |
| Some car models have polygons with texture set 255, which read outside a table | `cars.c`, `dbba8895` |
| Voice subtitles ran 15% late in PAL: 17 ms per frame instead of 20 | `xaplay.c`, `a792154f` |
| Differences of the American version listed in section 6 (recaps, voices, middle of the picture) | `glaunch.c`, `gamesnd.c`, `sky.c`, `overmap.c` |

## 10. Roadmap

### Never tested

RGH and JTAG consoles, 4:3 output, USB drives, the whole story. German, Italian, Spanish and American discs were only tested on a PC. First editions ("Rev 0"), which may have the same serial numbers, and the Japanese version have not been seen. `deps.sh` has not been run again from nothing since it was written.

### Known bugs

**Automatic cameras of a replay watched right after playing.** The cause is known. `InitPadRecording` (`replays.c`) sets `PlayerWayRecordPtr` when a recording begins, but not in its `else` branch, when the replay is watched. The pointer is then still after the last waypoint, and `director.c` reads past them. In a replay saved on the console, the entries after the last waypoint held `0x7fff`, the mark `director.c` leaves on the waypoints it used. To do: put the pointer back to the first waypoint in that branch, then compare both PC versions and try it on the console. Loading a replay from a file does set the pointer; whether watching it a second time in a row is affected has not been checked.

### To check on the console

**The full-screen map with `antialiasing=2`** (section 4, "The full-screen map's texture"): fast, and nothing shows over it any more (27 December 2026). Not tried: the map of a second city in the same session.

**American version**: 33 ms per frame instead of 40. Measured on the console on 27 December 2026, in Chicago: Take A Ride 30.0 frames per second over 2 minutes, at least 6 ms idle per frame (5-second averages); split screen 30.0 over 90 seconds, worst 5 seconds 29.8, with 1.2 ms idle at 6,500 triangles. Busier places don't hold it: measured later the same day, split screen above 8,000 triangles ran at 23 to 26 frames per second, with no idle time, for 25 seconds with American discs and 50 with French ones and `fps30=1`. The game then slows down; it skips nothing. Up to 6,500 triangles, it holds 30. Preparation (78 s) and the opening movie (30 pictures per second, none dropped) are fine too. The same day, with v0.10's `default.xex`: the first story movie (3,827 pictures, none dropped), its English voices and subtitles, and the first mission, at 30.0 with at least 9 ms idle. Not tried yet: the other missions and cities.

**Controller pages** (section 5): tried on the console on 27 December 2026 with the American discs. The other versions' pages were only looked at on a PC.

**Full-screen map's buttons** (section 5): seen on a PC with the six versions, and tried on the console on 27 December 2026.

**European discs at 30** (`fps30=1`): tried on the console on 27 December 2026 with French discs, in Chicago: 30.0 alone, at least 10.9 ms idle; split screen as above. Not tried: cutscenes' voices past their scene (heard to the end on a PC, mission 30), and the other languages.

### Possible improvements

- **Progressive pedals.** The game's pedals are buttons, and replays record the pad (`cjpRecord` in `replays.c`): old ones must still play the same. The two low bits of a recorded pad (L2, R2) are dropped, so they are free.
- **Other mentions of the PlayStation.** Everything was searched on 27 December 2026. Left on purpose: the replay editor's icons ("PS" for the automatic camera, a memory card for saving) and the main menu's message without a controller, "Insert Controller in Port 1", in English in every language (`FEmain.c`).
- **The full-screen map does not cover the whole 16:9 picture**: the game shows on the right, and above depending on where the player is.
- **More than 30 frames per second**, to be studied. Speeding up the steps would speed up the game, so extra pictures must be drawn between two steps, with positions in between for cars, camera, pedestrians and effects. On a 60 Hz output, only 60 is regular. One step and two drawings would have to fit in 33 ms, but on 27 December 2026 one of each took about 20 ms on average alone in Chicago, up to 27, and up to 32 in split screen. First measure the step and the drawing separately, then see what the processor can save (section 7). Split screen looks out of reach.
- **Better graphics**, to be studied. The renderer already has perspective-correct textures, a depth buffer and bilinear filtering, and draws one sample per pixel. The processor is the limit, not the graphics chip (section 7), so look first at what costs the processor nothing. Antialiasing is in, on by default (section 4): on a PC, 0 gives the same 34 pictures as before to the byte. Left to try with it on the console: places above 8,000 triangles, the other cities, the sun's glare.
- **PsyCross commits not taken**, to evaluate: `9be6c35` (colour of untextured shapes) and `7f238ef` (`rand()` as on the PlayStation; it may change how replays play).
- **Omni360's Store** has a page of ports, with covers. Its maintainer adds them, with the port author's agreement.
