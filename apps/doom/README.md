# Doom

The Doom engine on a Harmony-NG screen remote: [doomgeneric](https://github.com/ozkl/doomgeneric)
(GPL-2.0, `LICENSE`) at the commit `build.sh` names, with `src/doomgeneric_hng.c` as its platform
layer over the SDK in `../../sdk`. No sound.

## Game data

The package holds no game data: bring your own IWAD. The registered or retail WADs may not be
shared; the shareware `doom1.wad` and [Freedoom](https://freedoom.github.io/) can be. An IWAD is 4 to
15 MB, more than a package may be (1 MB, sent over the radio), so it goes over USB, with the remote
on the Linux 6.18 system and connected to a computer:

```sh
python3 tools/remote_plugin.py put doom DOOM.WAD     # in a harmony-ng checkout
```

It lands in `/data/plugin-data/doom`, the app's own folder, where settings and saved games go
too. Removing the app removes the folder. Without an IWAD the app says how to copy one.

## Keys

| Key | |
|---|---|
| D-pad | Move and turn |
| OK | Fire; select in the menu |
| Back | Menu |
| Play / Pause | Use (doors, switches) |
| Rewind, Forward | Strafe left, right |
| Record | Run (hold) |
| Stop, Yellow | Map |
| Channel up, down | Next, previous weapon |
| 1 to 7 | Weapon |
| Green, Red | Yes, No (questions) |
| Blue | Turn the picture a quarter, full size, for the remote held sideways (its top to the left); the d-pad turns with it |

Activities and Off always leave the app.

## Build

```sh
CC=arm-buildroot-linux-uclibcgnueabi-gcc ./build.sh     # bin/doom, static
./build.sh host-test                                   # the key, drawing and IWAD checks
```
