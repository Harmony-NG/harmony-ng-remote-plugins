# Weather

The weather on a touchscreen remote: now, the next 6 hours and the next 5 days.

![Now, the next 6 hours, the next 5 days, and a rainy night](src/screens.png)

## Setup

The remote has no network, so the Hub fetches the weather. It needs Harmony-NG 4.1.0 or newer and:

1. the [Weather plugin](https://github.com/Harmony-NG/harmony-ng-plugins/tree/main/weather) on the Hub;
2. a **Weather** device (Device Studio > Add Device) with your town, whose state source is the plugin;
3. this app on the remote, with its permissions accepted.

The app uses the first device whose name has "weather" in it and that gives weather. Fahrenheit or
Celsius and the name at the top are settings of that device.

## Keys

| Key or touch | |
|---|---|
| Swipe, tap, Left, Right, Channel up and down | The other pages |
| OK | The next page, and from the last to the first |
| Back, the arrow at the top left | Leaves the app |

Older remote software tells an app only where a finger left the screen, not where it went down. There,
on the first page any swipe goes to the second, on the last page any swipe goes back, and on the middle
page the half of the screen where the swipe ended decides.

The app keeps the last weather in its own folder. When that is less than 3 hours old, it shows at once
the next time, and the new weather follows.

When the Hub sends no newer forecast, the hours and days that have passed go, and the first page says
how old the weather is. While the Hub has no weather at all, the app waits for the Hub's event and
asks again after 1 minute, then 2, up to every 5. On a Hub with so many devices that it cannot list
them for an app, the app waits for the next weather event, which can take 15 minutes the first time.

The place's name can have Latin, Greek and Cyrillic letters. A name with others shows as "Weather".

## As a page of the remote

With remote software that has [app pages](https://github.com/Harmony-NG/harmony-ng/pull/1252), the
weather can be a page next to your activities: on the remote, Settings > Preferences > **Weather
page**. Swiping past its last page goes on to the remote's next page, and swiping back from the first
one goes to the activities. Left, Right and the channel keys do the same.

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
([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)), rounded to whole numbers; every page with weather
says so. Location data based on [GeoNames](https://www.geonames.org) (CC BY). Letters: Inter, SIL Open Font License
1.1 (`LICENSES.md`).
