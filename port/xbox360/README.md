# Xbox 360 porting tools

[English](README.md) | [Français](README.fr.md)

This folder holds everything needed to build REDRIVER2 for the Xbox 360, send it to the console, and read what the console writes. The porting code itself lives elsewhere (see the end of this file).

All paths below are relative to the repository root `REDRIVER2/`, unless stated otherwise.

## Overview

| File | Role | Runs on |
|---|---|---|
| `deps.sh` | Downloads and builds the required tools (SDK, compilers) | PC, once |
| `build.sh` | Builds `default.xex`, the program the Xbox 360 launches | PC |
| `CMakeLists.txt` | Build recipe called by `build.sh` | (by `build.sh`) |
| `deploy.py` | Sends the game, or the dashboard pictures, to the console over FTP | PC |
| `artwork.py` | Makes the dashboard pictures (used by `deploy.py art`) | (by `deploy.py`) |
| `where.sh` | Turns a crash report into function names and line numbers | PC |
| `prepare_xenon.cpp` | First start on the console: makes the game's files from the discs | Console (inside the game) |
| `system_xenon.cpp` | System layer (files, sound, controller, log) of the port on the xSDK | Console (inside the game) |

## Order of use

1. **Once**: `port/xbox360/deps.sh`. It installs the packages listed in xSDK's documentation (`docs/GETTING_STARTED.md` of xSDK), then downloads the sources and builds the tools in `../deps`.
2. Build: `port/xbox360/build.sh`. The result is `build-xbox360/default.xex`.
3. Send: `deploy.py` (see below), then start the game on the console.
4. After a crash, or to read the log: `deploy.py log`, then `where.sh` if a `[fault]` report appears.

## `deps.sh`

Prepares the build environment. Run it once, or after a version change.

- Downloads three repositories, each at a fixed version (a precise commit):
  - `xsdk`: the free SDK for Xbox 360;
  - `vulkan4xenon`: the Vulkan layer used by the renderer;
  - `glslang-xenon`: the shader compiler, adapted to the console's graphics chip limits.
- Builds the PowerPC toolchain (`toolchain`), in `../deps/toolchain`. The work folder `toolchain-work` is very large (about 7 GB).
- Logs: `../deps/toolchain-build.log` and `../deps/glslang-build.log`.
- Variables: `DEPS` (dependencies folder, `../deps` by default), `JOBS` (number of parallel jobs, 4 by default).

On failure, the script shows the last lines of the log and stops.

## `build.sh`

Produces `build-xbox360/default.xex`.

Steps, in order: builds the xSDK library, then `vulkan4xenon`, then the shaders (`render/shaders/build.sh`), then runs CMake and Ninja with `CMakeLists.txt`.

- All the detail goes to `build-xbox360/build.log`.
- On screen, only warnings are shown, plus the size of the `.xex` if all went well. On failure: the first 20 errors at most, and the path of the full log.
- Variables: `DEPS`, `XSDK` (xSDK folder), `XSDK_TOOLCHAIN` (toolchain), `XBOX360_BUILD` (output folder).
- Builds with `-j4` at most: on a machine with 3.8 GB of memory, that is the reasonable limit.

## `CMakeLists.txt`

Describes the `default` program:

- the common sources (`../sources.cmake`), the PsyCross GPU engine, and the console-specific files (`system_xenon.cpp`, `prepare_xenon.cpp`), plus disc preparation and the Vulkan renderer;
- the console title is `0x52443201` (the game's identifier, `TITLE_ID`); the displayed name is "REDRIVER2";
- the `RENDERER_VK` option selects the Vulkan renderer; `PROFILE_FOLDER="/Save"` sets the game's profile folder (`/Save`);
- `default.xex` and `default.log` take the target's name: the log is written next to the program on the console.

## `deploy.py`

Sends files to the console over FTP, then checks their sizes. It only sends files that are missing or of a different size: an interrupted copy resumes where it stopped. `default.xex` is always sent last.

### Connection

Three variables are required for anything that touches the console:

- `XBOX_HOST`: the console's IP address;
- `XBOX_USER` and `XBOX_PASS`: the console's FTP server credentials;
- `XBOX_DIR`: the game folder on the console (required except for `art`).

Never write these credentials into a file tracked by Git. Pass them as environment variables on the command line.

### Commands

```
port/xbox360/deploy.py                       # sends the game from ../game/run and default.xex
port/xbox360/deploy.py discs IMAGE1 IMAGE2   # sends the two discs; the console makes the game's files
port/xbox360/deploy.py log                   # prints the console's default.log
port/xbox360/deploy.py art omni360|aurora|both
port/xbox360/deploy.py new [...]             # creates XBOX_DIR if it does not exist
```

- **No argument**: sends the game folder, prepared beforehand with `port/tools/prepare.py` (in `XBOX_RUN`, `../game/run` by default), and `build-xbox360/default.xex`. The folder must already exist.
- **`discs`**: sends `default.xex`, the repository's files and the two disc images (`.bin` or `.cue`, one version only). They become `disc1.bin` and `disc2.bin` on the console. At the first start, `prepare_xenon.cpp` makes the game's files, then deletes the images. On the PC, the images are only read. The console's `config.ini` is not overwritten. If the console already has the game's files (and no preparation in progress, `DRIVER2/prepare.tmp`), the command refuses and sends nothing.
- **`log`**: prints `default.log`, the log of the last session.
- **`art`**: downloads the Omni360 and Aurora dashboard pictures (LaunchBox site), adapts them and sends them. These pictures belong to their owners: the repository holds only the links, never the pictures. Needs Pillow (`python3-pil` on Debian). The old pictures are first copied to `../artworks/backup` (`ARTWORK_DIR` to change this). The dashboard folders are looked for on the console; `OMNI360_DIR` and `AURORA_DIR` give their location if the search fails.
- **`new`**: put it before the command, to create `XBOX_DIR` if it is missing.

A full example, with no real credentials:

```
XBOX_HOST=<console-ip> XBOX_USER=<user> XBOX_PASS=<password> \
XBOX_DIR=/Hdd1/Jeux/<folder> port/xbox360/deploy.py
```

Exit code: 0 if everything is in place, 1 if files are still missing or of the wrong size.

## `artwork.py`

Module imported by `deploy.py art`. It does not run on its own.

- Downloads seven pictures (front cover, background, logo, title, back, day and night) and checks their SHA-256 hash before using them.
- Makes the files each dashboard expects: PNG and JPG images for Omni360, and an `.asset` file for Aurora. The `.asset` has a 2048-byte big-endian header, then DXT5 textures aligned on 4 KB.
- Only touches files named after the game's title identifier.

## `where.sh`

Translates the addresses of a `[fault]` report (in `default.log`) into function names and line numbers.

```
port/xbox360/where.sh default.log
port/xbox360/where.sh 82AB1234 82CD5678
```

It uses `addr2line` from the PowerPC toolchain, with `build-xbox360/default`. **The executable must be the one that crashed**: after a rebuild, the addresses no longer match. So keep the `default.xex` and its original `default`, or reproduce the crash again.

## `prepare_xenon.cpp`

Code that runs on the console at the first start with the two disc images.

- Shows a screen with a progress bar, using the SDK's text.
- Makes the game's files, with the same logic as `port/prepare/prepare.cpp` (the shared code) and `port/tools/prepare.py` (on PC). Both must produce exactly the same files.
- Restarts the game once finished. The code comes from `native_xsdk_disc_cook.c` in ctr360 (GPL-3.0).

## `system_xenon.cpp`

The port's system layer: it is, for the console, the equivalent of `port/host/stubs/system_stub.cpp` on PC. It connects the PsyCross engine (`PsyX_*` functions) to xSDK: files, threads, sound, controller, log, and crash handling (the `[fault]` report).

## Where to find the rest

- This folder only covers the tools. How the port works (rendering, memory, controller, console pitfalls) is in `docs/PORTING.md`.
- PC tests are in `port/tests/`, and the PC versions are in `port/host/`.
- Each script explains its usage in its first lines.
