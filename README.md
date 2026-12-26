# REDRIVER2-X360

**English** | [Français](README.fr.md)

A native Xbox 360 port of **Driver 2** (PlayStation, 2000), based on [REDRIVER2](https://github.com/OpenDriver2/REDRIVER2), the game's code reverse-engineered back to C. It is not an emulator: the game is compiled for the console, entirely with open tools, [xSDK](https://github.com/xenosworks/xsdk) and [vulkan4xenon](https://github.com/xenosworks/vulkan4xenon), without the Microsoft Xbox 360 SDK.

**The game isn't included:** you need your own European (PAL) discs.

This is an unofficial, fan-made port. REDRIVER2's own README is kept in [README.REDRIVER2.md](README.REDRIVER2.md).

## Features

- Story, Take A Ride, mini-games and two-player split screen
- Movies with subtitles, music, sound effects, voices and controller vibration
- 1280×720 widescreen picture with texture filtering, at 25 frames per second, the PAL game's own rate
- Saves and replays in the same format as REDRIVER2 on PC
- Game texts in the console's language: English, French, German, Italian or Spanish
- Menus, voices, movies and mission texts in French with the French discs; in English otherwise

## Status

| | State |
| --- | --- |
| Console with ABadAvatar | Tested |
| RGH and JTAG consoles | **Not tested** |
| Widescreen (16:9) output | Tested, on a 1080p TV |
| 4:3 output | **Not tested** |
| Chicago, Havana | Tested |
| Las Vegas, Rio | Tested on PC, **not on the console** |
| Whole story | Beginning tested on the console; the first seconds of 21 missions checked on PC |
| NTSC discs (USA, Japan) | Not supported |

Nothing in the program is specific to ABadAvatar, so it should start on RGH and JTAG consoles too. If you try one, please say how it went.

## What you need

- An Xbox 360 that can run unsigned homebrew, with a dashboard such as Aurora, and about 2 GB free on its hard drive
- Your own dumps of both European discs, as raw `.bin` images (MODE2/2352): **SLES-02993** and **SLES-12993**
- For the French version, the French discs as well: **SLES-02994** and **SLES-12994**
- A PC with Linux, or Windows with WSL, and about 5 GB free for the game's files, plus several more for the compilers. Everything here was done on Debian 13.
- A way to copy files to the console, such as FTP

There is no ready-made download yet: for now, you build `default.xex` yourself.

## Build

After `cd REDRIVER2-X360`, run every command on this page from that folder. Two folders are created **beside** it: `../deps` for the compilers and `../game` for the game's files.

```bash
sudo apt install build-essential bison flex texinfo libgmp-dev libmpfr-dev libmpc-dev \
  curl xz-utils patch python3 cmake ninja-build git
git clone --recursive https://github.com/Dh0mp5eur/REDRIVER2-X360.git
cd REDRIVER2-X360
port/xbox360/deps.sh
port/xbox360/build.sh
```

`deps.sh` downloads and builds the compilers. It only has to run once, and took about 40 minutes on an old 4-core PC. `build.sh` then writes `build-xbox360/default.xex`.

## Prepare the game's files

One command takes your images and makes everything the game needs in `../game/run`: give it the two English discs, the two French ones, or all four, in any order. A folder stands for every `.bin` in it. Your images are only read. It takes a minute or two and about 3 GB of free space with four discs.

<!-- prepare -->
```bash
python3 -I port/tools/prepare.py /path/to/disc1.bin /path/to/disc2.bin
```

On Windows, drop the `.bin` or `.cue` files onto `port\tools\prepare.bat`, or double-click it and choose them one at a time. It needs [Python 3](https://www.python.org/downloads/). The window to choose files is **not tested**.

- With the four discs, the game is in French when the console is set to French, and in English otherwise.
- With the French discs alone, the game is in French whatever the console's language, and voices have no subtitles. Tested on a PC only.
- To make the files again, or to add a language, first delete `../game/run/DRIVER2`.

Only the PAL discs in English (SLES-02993 and 12993) and French (SLES-02994 and 12994) are recognised. For Italian, German or Spanish discs, `port/tools/language_pack.py` adds their files by hand (see the top of the script). **Not tested.**

## Install

Copy `build-xbox360/default.xex` and everything in `../game/run` to one folder on the console:

```text
Driver2/
  default.xex
  config.ini
  DRIVER2/
```

Then start `default.xex` from your dashboard. The internal hard drive is tested; a USB drive isn't.

A script can do the copy over FTP. It only sends files that are missing or whose size changed:

```bash
XBOX_HOST=<address> XBOX_USER=<name> XBOX_PASS=<password> XBOX_DIR=<folder on the console> port/xbox360/deploy.py new
```

`new` creates the folder; leave it out the next times.

## Controls

| Controller | Driving | On foot |
| --- | --- | --- |
| Left stick or D-pad | Steer | Move |
| A | Accelerate | Walk forward |
| X | Brake, reverse | Walk back |
| B | Wheelspin | Run |
| Y | Handbrake | Action, get in a car |
| LB | Steer harder | |
| LT / RT | Look left / right; both: look behind | Same |
| D-pad up + Y, or right stick click | Get out of the car | Get in a car |
| Back | Change view | |
| Start | Pause | Pause |

In the menus, A confirms. Any button skips a movie.

## Saves and updates

- `Save/` and `Replays/` are created beside `default.xex`. Back them up, and keep them when you update.
- Settings are only kept if you choose to save them in the menu.
- To update, replace `default.xex` and the `DRIVER2/` files that changed. `deploy.py` leaves your saves alone, but replaces a `config.ini` you changed on the console with the PC's.

## Settings

Edit `config.ini` beside `default.xex`, then restart the game. The most useful settings:

| Section | Setting | Effect |
| --- | --- | --- |
| `[render]` | `bilinearFiltering` | `1` smooths textures, `0` keeps them sharp |
| `[game]` | `drawDistance` | How far the city is drawn, 441 to 1800 |
| `[game]` | `fieldOfView` | 128 to 384; 256 is the default |
| `[game]` | `dynamicLights` | `1` turns on dynamic street lights |
| `[controls_game]` | | Which Xbox button does what |

The file is shared with REDRIVER2 on PC, so window, keyboard and disc image settings do nothing here. Neither does `languageId`: the language is the console's.

## Troubleshooting

- **The menus are in English on a console set to French, German, Italian or Spanish.** Menus come from the discs: add the files of a disc in that language (see [French version](#french-version)).
- **Voices heard in the city have no subtitles in French.** The discs have none. The English ones come from REDRIVER2.
- **Split screen slows down a little.** The busiest scenes of Chicago go down to about 24.5 frames per second.
- **A movie doesn't play.** A missing movie is skipped: check `DRIVER2/FMV/` on the console.
- **Anything else:** [open an issue](https://github.com/Dh0mp5eur/REDRIVER2-X360/issues) with the city or mission, how to reproduce the problem, and the `default.log` written beside `default.xex`. It describes the last session.

## For developers

What is specific to the port is in [`port/`](port); changes to the game itself are in `src_rebuild/`, and those to PsyCross in [its fork](https://github.com/Dh0mp5eur/PsyCross/tree/xbox360).

The PlayStation's data is little-endian and the Xbox 360 is big-endian. So the game also runs on PC without a window, as an x86 and as a PowerPC program, and both must give exactly the same result. The tests need the game's files and a few more packages:

```bash
sudo apt install gcc-i686-linux-gnu g++-i686-linux-gnu gcc-powerpc-linux-gnu g++-powerpc-linux-gnu qemu-user
port/tests/run_tests.sh     # 3D maths, sound, four games, saves
port/tests/trace_all.sh     # 74 scenarios, about 5 minutes; after run_tests.sh
port/tests/gpu.sh           # vertices sent to the graphics chip
port/tests/video.sh         # movies
```

After a crash on the console, `port/xbox360/where.sh default.log` gives the lines of code involved. It needs the build that crashed.

## Credits

**The game's code**

- [REDRIVER2](https://github.com/OpenDriver2/REDRIVER2) by SoapyMan, Fireboyd78 and its contributors, with early format work by Krishty and someone972: the game itself. This port would not exist without it.
- [PsyCross](https://github.com/OpenDriver2/PsyCross), from the same team: the PlayStation library layer. It started from Gh0stBlade's emulator code in [TOMB5](https://github.com/TOMB5/TOMB5).
- [ini](https://github.com/rxi/ini) by rxi, which reads `config.ini`, and Fabian Giesen's [half-float conversions](https://gist.github.com/rygorous/2156668), both included in the projects above.

**The Xbox 360 port**

- [ctr360](https://github.com/dougieprishpreed/ctr360) by dougieprishpreed, a port of Crash Team Racing: the model for this one. Parts of its renderer, sound, movie decoder and crash log are reused here. It is based on [CTR Native](https://github.com/CTR-tools/ctr-native) and [CTR-ModSDK](https://github.com/CTR-tools/CTR-ModSDK) by CTR-tools.
- [balatro360](https://github.com/dougieprishpreed/balatro360), also by dougieprishpreed: its method for testing on PC.
- [xSDK](https://github.com/xenosworks/xsdk), [vulkan4xenon](https://github.com/xenosworks/vulkan4xenon) and [glslang-xenon](https://github.com/xenosworks/glslang-xenon) by xenosworks: the development kit, the graphics layer and the shader compiler. xSDK includes code from [libxenon](https://github.com/Free60Project/libxenon) (free60.org) and [Xenia](https://github.com/xenia-project/xenia) (Ben Vanik); glslang is the [Khronos Group's](https://github.com/KhronosGroup/glslang).
- [GCC](https://gcc.gnu.org/), [Binutils](https://www.gnu.org/software/binutils/) and [Newlib](https://sourceware.org/newlib/): the compiler and C library xSDK builds on.

**Tests and documentation**

- [QEMU](https://www.qemu.org/) and [Mesa](https://www.mesa3d.org/)'s lavapipe, to run and look at the game on PC.
- [psx-spx](https://psx-spx.consoledev.net/), the PlayStation hardware reference.
- [Portage_Opti](https://github.com/bfggamepassion/Portage_Opti) by bfggamepassion, a method for making ports, in French.
- [Driver-2-N64](https://github.com/Sunshinin11/Driver-2-N64) by Sunshinin11, another big-endian port of REDRIVER2, noted as a reference. None of its code is used.

The port was made by Dh0mp5eur with the help of [Claude](https://claude.com/claude-code) (Anthropic).

## License

- REDRIVER2 and PsyCross are under the MIT license: [LICENSE](LICENSE) and `src_rebuild/PsyCross/LICENSE`.
- `port/` reuses code from ctr360 and is under the **GPL-3.0**: [port/LICENSE](port/LICENSE). `default.xex` is therefore under the GPL-3.0 as a whole: anyone who distributes it must provide its source code too.
- xSDK and vulkan4xenon are under the MIT license. Their `THIRD_PARTY_NOTICES.md` files give the notices of the code they include.

*Driver 2* and its original files belong to their respective owners. This project is not affiliated with or endorsed by them, Sony or Microsoft, and this repository contains none of the discs' files.
