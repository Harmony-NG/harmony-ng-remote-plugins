# Weather

The weather on a touchscreen remote: now, the next 6 hours and the next 5 days.

![Now, the next 6 hours, the next 5 days, and a rainy night](src/screens.png)

## Setup

The remote has no network, so the Hub fetches the weather. It needs Harmony-NG 4.1.0 or newer and:

1. the [Weather plugin](https://github.com/Harmony-NG/harmony-ng-plugins/tree/main/weather) on the Hub;
2. a **Weather** device (Device Studio > Add Device) with your town, whose state source is the plugin;
3. this app on the remote, with its permissions accepted.

The app uses the first device whose name has "weather" in it. Fahrenheit or Celsius and the name at
the top are settings of that device.

## Keys

| Key or touch | |
|---|---|
| Swipe, tap, Left, Right, Channel up and down | The other pages |
| OK | The next page, and from the last to the first |
| Back, the arrow at the top left | Leaves the app |

The remote tells an app only where a finger left the screen. So on the first page any swipe goes to
the second, on the last page any swipe goes back, and on the middle page the half of the screen where
the swipe ended decides.

## Permissions

| Permission | Why |
|---|---|
| `devices.read` | Finds the Weather device and reads its state |
| `events` | Is told when that state changes |
| `devices` | Sends `Refresh` to the Weather device, and nothing to any other |

## Build and tests

```sh
CC=arm-buildroot-linux-uclibcgnueabi-gcc ./build.sh     # bin/weather, static
./build.sh host                                        # build/weather-host and build/hng_emu
./build.sh host-test                                   # works the app in the emulator
```

`tests/hng_emu.c` is the SDK's emulator with three changes: it draws only the newest frame and gives
back only that one, as `remote_ui` does; it can lose frames; and it can send a finger going down,
moving and going up one by one. `tests/fake_hub.py` answers as the Hub's gateway does.
`tests/shots.py <folder>` takes the pictures.

`src/assets.h` holds the letters and icons. `src/gen_assets.mjs` writes it from the Inter fonts and
the icons in that file.

## Credits

Weather data by [Open-Meteo.com](https://open-meteo.com)
([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)). Letters: Inter, SIL Open Font License
1.1 (`LICENSES.md`).
