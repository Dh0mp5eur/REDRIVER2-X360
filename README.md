# REDRIVER2-X360

**English** | [Français](README.fr.md)

A native Xbox 360 port of **Driver 2** (PlayStation, 2000), based on [REDRIVER2](https://github.com/OpenDriver2/REDRIVER2), the game's code reverse-engineered back to C. It is not an emulator: the game is compiled for the console, entirely with open tools, [xSDK](https://github.com/xenosworks/xsdk) and [vulkan4xenon](https://github.com/xenosworks/vulkan4xenon), without the Microsoft Xbox 360 SDK.

**The game isn't included:** you need your own two discs: European (PAL) in English, French, German, Italian or Spanish, or American (NTSC). The German, Italian and Spanish versions are **tested on PC only**; the American one only partly on the console. The Japanese version doesn't work.

This is an unofficial, fan-made port. REDRIVER2's own README is kept in [README.REDRIVER2.md](README.REDRIVER2.md).

## Features

- Story, Take A Ride, mini-games and two-player split screen
- Movies with subtitles, music, sound effects, voices and controller vibration
- 1280×720 widescreen picture with texture filtering, at the game's own rate: 25 frames per second with European discs, 30 with American ones
- Smoother edges, outlines of trees and fences included, and sharper texts; both can be turned off in `config.ini`
- Saves and replays in the same format as REDRIVER2 on PC
- Game texts in the console's language: English, French, German, Italian or Spanish
- Menus, voices, movies and mission texts in the language of your discs

## Status

| | State |
| --- | --- |
| Console with ABadAvatar | Tested |
| RGH and JTAG consoles | **Not tested** |
| Widescreen (16:9) output | Tested, on a 1080p TV |
| 4:3 output | **Not tested** |
| Chicago, Havana | Tested |
| Las Vegas, Rio | Tested |
| English and French discs | Tested, with their preparation on the console |
| German, Italian and Spanish discs | **Tested on PC only** |
| American discs (NTSC) | The start of the story, and Take A Ride in Chicago hold 30 frames per second on the console, split screen 23 to 30; the rest is **tested on PC only** |
| Whole story | Beginning tested on the console; the first seconds of 21 missions checked on PC |
| Japanese discs, and first editions of the others | Not tried |

Nothing in the program is specific to ABadAvatar, so it should start on RGH and JTAG consoles too. If you try one, please say how it went.

## What you need

- An Xbox 360 that can run unsigned homebrew, with a dashboard such as Aurora, and about 2.3 GB free on its hard drive
- Your own dumps of the game's two discs, both of the same version, as raw `.bin` images (MODE2/2352):
  - European, English: **SLES-02993** and **SLES-12993**
  - European, French: **SLES-02994** and **SLES-12994**
  - European, German: **SLES-02995** and **SLES-12995**
  - European, Italian: **SLES-02996** and **SLES-12996**
  - European, Spanish: **SLES-02997** and **SLES-12997**
  - American: **SLUS-01161** and **SLUS-01318**
- A way to copy files to the console, such as FTP

## Install

1. Download `REDRIVER2-X360-<version>.zip` from the [Releases](https://github.com/Dh0mp5eur/REDRIVER2-X360/releases) page and unzip it.
2. Copy its `Driver2` folder to the console's hard drive.
3. Copy your two `.bin` images into it, beside `default.xex`:

```text
Driver2/
  default.xex
  config.ini
  DRIVER2/
  disc1.bin        your first disc
  disc2.bin        your second disc
```

Then start `default.xex` from your dashboard. At this first start, the console makes the game's files from your two discs, with a progress bar, then the game starts. It took a minute and a half on the test console, and happens only once.

- Both discs must be of the same version: not two languages, nor an American disc with a European one.
- The images can have any name of 42 characters or fewer, the limit of the console's drive, as long as they end in `.bin`. The usual names are longer: rename them, `disc1.bin` and `disc2.bin` for example.
- **Both `.bin` files are deleted from the console once everything is made**, and only then. Keep your own copies.
- About 2.3 GB must be free at first; the game then takes about 1 GB.
- If the console goes off on the way, start the game again: the work goes on where it was.
- If a disc is missing, is not the right one, or if space is lacking, the screen says so and nothing is lost.

The internal hard drive is tested; a USB drive isn't.

## Build it yourself

You need a PC with Linux, or Windows with WSL, and several GB free for the compilers. Everything here was done on Debian 13.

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

Then install as above: `default.xex` comes from `build-xbox360/`, `config.ini` and `DRIVER2/` from `data/`. The scripts below can do it for you.

### Send everything over FTP

A script checks your two images, then sends them with `default.xex` and the other files. They become `disc1.bin` and `disc2.bin` on the console, and stay as they are on the PC:

```bash
XBOX_HOST=<address> XBOX_USER=<name> XBOX_PASS=<password> XBOX_DIR=<folder on the console> \
  port/xbox360/deploy.py new discs /path/to/disc1.bin /path/to/disc2.bin
```

`new` creates the folder. If the copy is cut off, run the same command again: it only sends what is missing.

### Or prepare the files on a PC

The PC can do the same work, for example if the console lacks space. This command makes everything in `../game/run`, in about a minute, and needs 1.5 GB of free space. Your images are only read.

<!-- prepare -->
```bash
python3 -I port/tools/prepare.py /path/to/disc1.bin /path/to/disc2.bin
```

On Windows, double-click `port\tools\prepare.bat` and choose your two discs one after the other, or drop both files onto it. It needs [Python 3](https://www.python.org/downloads/). To make the files again, first delete or rename `../game/run/DRIVER2`.

Then copy `default.xex` and everything in `../game/run` to one folder on the console, without the `.bin` files. `deploy.py new`, without `discs`, does it over FTP; leave `new` out the next times.

### Pictures for Omni360 and Aurora

The dashboards show no picture for the game by themselves. This command downloads its cover, background and logo from the [LaunchBox Games Database](https://gamesdb.launchbox-app.com/games/images/499-driver-2-the-wheelman-is-back), adapts them, and sends them over FTP:

```bash
sudo apt install python3-pil     # once; elsewhere: python3 -m pip install Pillow
XBOX_HOST=<address> XBOX_USER=<name> XBOX_PASS=<password> port/xbox360/deploy.py art both
```

- Write `omni360` or `aurora` instead of `both` for only one of them.
- For Aurora, let it detect the game first: the script then finds the game's folder by itself.
- Only Driver 2's pictures are replaced. Those already there are first copied to `../artworks/backup/`, in the same folders as on the console: send them back over FTP to undo. Screenshots in Aurora are left alone.
- If a dashboard is not found, give its folder on the console in `OMNI360_DIR` or `AURORA_DIR`.
- Restart the dashboard to see the pictures.

These pictures belong to their respective owners. This repository contains only the links to them, and they must not be added to it or to a release.

## Controls

![The controls in a car](docs/images/controls-driving.png)

![Tanner's controls on foot](docs/images/controls-on-foot.png)

| Controller | Driving | On foot |
| --- | --- | --- |
| Left stick or D-pad | Steer | Move |
| RT | Accelerate | Walk forward |
| LT | Brake, reverse | Walk back |
| A | Handbrake | Action, get in a car |
| B | Wheelspin | |
| Y | Get out of the car | Action, get in a car |
| Right stick | Look left or right | Same |
| X, or right stick down | Look behind | Same |
| LB | Steer harder | |
| RB | Horn, siren | |
| Back | Change view | |
| Start | Pause | Pause |

In the menus, A confirms and B goes back. Any button skips a movie.

### Changing the layout

Open `config.ini`, beside `default.xex`, with a text editor. In `[controls_game]`, each line is an action of the game, under the name of its PlayStation button, followed by the Xbox control that does it. Change what is after `=`, then restart the game.

| Action | Line | Value |
| --- | --- | --- |
| Accelerate | `cross` | `righttrigger` |
| Brake, reverse | `square` | `lefttrigger` |
| Handbrake; action on foot | `triangle` | `a` |
| Wheelspin | `circle` | `b` |
| Get out of or in a car | `r3` | `y` |
| Look left / right | `l2` / `r2` | `-rightx` / `rightx` |
| Look behind | `l3` | `x+righty` |
| Steer harder | `l1` | `leftshoulder` |
| Horn, siren | `r1` | `rightshoulder` |
| Change view | `select` | `back` |

- Buttons: `a`, `b`, `x`, `y`, `back`, `start`, `leftshoulder` (LB), `rightshoulder` (RB), `leftstick` and `rightstick` (stick clicks), `dpup`, `dpdown`, `dpleft`, `dpright`.
- Triggers: `lefttrigger` (LT), `righttrigger` (RT).
- Stick directions: `rightx` (right), `-rightx` (left), `righty` (down), `-righty` (up); the same with `leftx` and `lefty`.
- `x+righty` means either of the two. `none` turns an action off.
- Don't write anything after the value, not even a comment.

For example, `cross=a` accelerates with A; then give the handbrake, `triangle`, another button. `[controls_menu]` does the same for the menus. Both players share the same layout. The file also says how to go back to the PlayStation's layout.

If you update and keep your old `config.ini`, you keep the old layout, with A to accelerate. To change, copy the `[controls_game]` and `[controls_menu]` sections from the new one.

The controller pages of the options and the full-screen map show the Xbox 360 controller's buttons, and follow `config.ini`.

## Saves and updates

- `Save/` and `Replays/` are created beside `default.xex`. Back them up, and keep them when you update.
- Settings are only kept if you choose to save them in the menu.
- To update, replace only `default.xex`, unless the release's page says otherwise. Your discs are not needed again. `deploy.py` leaves your saves alone, but replaces a `config.ini` you changed on the console with the PC's.

## Settings

Edit `config.ini` beside `default.xex`, then restart the game. The most useful settings:

| Section | Setting | Effect |
| --- | --- | --- |
| `[render]` | `bilinearFiltering` | `1` smooths textures, `0` keeps them sharp |
| `[render]` | `antialiasing` | Smoother edges. `2`, the default: 4 samples per pixel; it also smooths the outlines of trees and fences, and textures and texts stay sharp. `1`: smooths the whole finished picture, texts and movies too. `0`: none. Also `2` if your `config.ini` has no such line |
| `[render]` | `hdText` | `1`, the value in `config.ini`: sharper texts, with REDRIVER2's fonts (movie subtitles don't change). `0`: the discs' texts. Also `0` if your `config.ini` has no such line |
| `[game]` | `drawDistance` | How far the city is drawn, 441 to 1800 |
| `[game]` | `fieldOfView` | 128 to 384; 256 is the default |
| `[game]` | `dynamicLights` | `1` turns on dynamic street lights |
| `[game]` | `fps30` | European discs only: `1` plays at 30 frames per second instead of 25. The whole game then runs 20% faster, as the American version does. `0`, the original speed, is the default |
| `[controls_game]` | | Which Xbox button does what: see [Changing the layout](#changing-the-layout) |

The file is shared with REDRIVER2 on PC, so window, keyboard and disc image settings do nothing here. Neither does `languageId`: the language is the console's.

## Troubleshooting

- **To change the language of the discs,** delete `DRIVER2/` on the console, copy the one from `data/` again and add the two new `.bin` files.
- **Menus and other texts are in two different languages.** Menus, voices, movies and missions come from your discs; the other texts follow the console's language. Set the console to the language of your discs.
- **Voices heard in the city only have subtitles in English.** The discs have none. The English ones come from REDRIVER2.
- **Split screen slows down a little.** The busiest scenes of Chicago go down to about 24.5 frames per second with European discs. At 30 frames per second (American discs, or `fps30=1`), they go down to about 23.
- **A movie doesn't play.** A missing movie is skipped: check `DRIVER2/FMV/` on the console.
- **Anything else:** [open an issue](https://github.com/Dh0mp5eur/REDRIVER2-X360/issues) with the city or mission, how to reproduce the problem, and the `default.log` written beside `default.xex`. It describes the last session.

## Possible improvements

Nothing here is started or promised.

- **Japanese version.** Its discs would have to be studied first.
- **Progressive pedals.** The triggers are only on or off, as the game's pedals were buttons. Its driving and its replays would have to change.
- **More than 30 frames per second.** To be studied, and much harder: the game's speed is tied to its frames, and the console's processor doesn't have the time today.
- **Better graphics.** To be studied: what else the console can add without losing frames.

The German, Italian, Spanish and American versions need someone to try them on a console. If you own these discs and want to help, [open an issue](https://github.com/Dh0mp5eur/REDRIVER2-X360/issues). Please never post the discs' files.

## For developers

What is specific to the port is in [`port/`](port); changes to the game itself are in `src_rebuild/`, and those to PsyCross in [its fork](https://github.com/Dh0mp5eur/PsyCross/tree/xbox360).

The PlayStation's data is little-endian and the Xbox 360 is big-endian. So the game also runs on PC without a window, as an x86 and as a PowerPC program, and both must give exactly the same result. The tests need the game's files and a few more packages:

```bash
sudo apt install gcc-i686-linux-gnu g++-i686-linux-gnu gcc-powerpc-linux-gnu g++-powerpc-linux-gnu qemu-user
port/tests/run_tests.sh     # 3D maths, sound, four games, saves
port/tests/trace_all.sh     # 74 scenarios, about 5 minutes; after run_tests.sh
port/tests/gpu.sh           # vertices sent to the graphics chip
port/tests/video.sh         # movies
port/tests/prepare.sh       # first start, from the English and French images and any other version's
port/tests/artwork.py       # deploy.py art, against a made-up console; needs Pillow
```

After a crash on the console, `port/xbox360/where.sh default.log` gives the lines of code involved. It needs the build that crashed.

## Credits

**The game's code**

- [REDRIVER2](https://github.com/OpenDriver2/REDRIVER2) by SoapyMan, Fireboyd78 and its contributors, with early format work by Krishty and someone972: the game itself. This port would not exist without it.
- [PsyCross](https://github.com/OpenDriver2/PsyCross), from the same team: the PlayStation library layer. It started from Gh0stBlade's emulator code in [TOMB5](https://github.com/TOMB5/TOMB5).
- [ini](https://github.com/rxi/ini) by rxi, which reads `config.ini`, and Fabian Giesen's [half-float conversions](https://gist.github.com/rygorous/2156668), both included in the projects above.

**The Xbox 360 port**

- [ctr360](https://github.com/dougieprishpreed/ctr360) by dougieprishpreed, a port of Crash Team Racing: the model for this one. Parts of its renderer, sound, movie decoder, crash log and first-start screen are reused here. It is based on [CTR Native](https://github.com/CTR-tools/ctr-native) and [CTR-ModSDK](https://github.com/CTR-tools/CTR-ModSDK) by CTR-tools.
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
