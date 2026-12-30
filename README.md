# Harmony-NG remote plugins

Themes and apps for the touchscreen remotes (Harmony Elite, Ultimate, Ultimate One and Home) on
the Linux 6.18 system of [Harmony-NG](https://github.com/Harmony-NG/harmony-ng). This is the
official catalog the Hub's web app shows under **Remote plugins**; the Hub installs a package on a
remote over the radio. The package format, the checks and the gateway are described in
[docs/REMOTE_PLUGINS.md](https://github.com/Harmony-NG/harmony-ng/blob/main/docs/REMOTE_PLUGINS.md).

These are not Hub plugins (those are in
[harmony-ng-plugins](https://github.com/Harmony-NG/harmony-ng-plugins) and run on the Hub).

## Contents

| Plugin | Type | |
|---|---|---|
| `dark`, `light` | theme | Light text on dark rows, and dark text on light rows |
| `aurora`, `dusk`, `tide` | theme | Colour variants of Colourful |
| `original-aurora`, `original-dusk`, `original-tide` | theme | Colour variants of Original, each with its own wallpaper |
| `signature-glass` | theme | Translucent rows, telephone keypad and a Help shortcut in the footer |
| `snake` | app | A game: the SDK's canvas example |
| `bt-pair` | app | Bluetooth pairing through the Hub (`bt.pair`, `devices.read`): the SDK's view example |
| `weather` | app | The weather now, for the next 6 hours and the next 5 days. Needs the Weather plugin on the Hub, see [apps/weather](apps/weather/README.md) |
| `roon` | app | Player for Roon: what Roon plays with its cover, its zones and its music lists. Needs the Roon plugin on the Hub (`plugin.call`), see [apps/roon](apps/roon/README.md) |
| `lyrion` | app | Player for LMS: what a player of Lyrion Music Server plays with its cover, the players, the music lists and the queue. Needs the plugin Player for LMS on the Hub (`plugin.call`), see [apps/lyrion](apps/lyrion/README.md) |
| `spotify` | app | Player for Spotify: what plays on a Spotify Connect speaker with its cover, the speakers, your music lists and the queue. Needs the plugin Player for Spotify on the Hub (`plugin.call`), see [apps/spotify](apps/spotify/README.md) |
| `doom` | app | The Doom engine ([doomgeneric](https://github.com/ozkl/doomgeneric), GPL-2.0). No game data: copy your own IWAD over USB, see [apps/doom](apps/doom/README.md) |

Apps need a remote whose firmware runs plugin apps (plugin API 1), and sign-in on the Hub. Each app
is under its own license where it has one (`apps/doom/LICENSE`). Weather, Player for Roon, Player for LMS and Player for Spotify include the licenses of their letters and picture reader (`LICENSES.md` in each app). Signature Glass, Dark and Light include their font and icon licenses (`LICENSES.md` in each theme). Everything else is MIT.

Aurora, Dusk, Tide and their Original variants ship with the remote firmware. Installing one from here replaces
the firmware's copy, and later firmware updates keep it; a removed one stays removed. Their
fonts and icons are those of the firmware's Colourful and Original themes (`"assets"` in
`theme.json`), which are part of every remote.

Dark and Light shipped with the remote firmware until it dropped them to keep its update small;
they are built from `remote/themes` of harmony-ng with `tools/remote_render/build_theme.py`. A
remote keeps the copy an older firmware installed, and installing one from here replaces it.
They need Harmony-NG 4.0.2 or newer: older firmware refuses `dark` and `light` as reserved
built-in names.

## Layout

```
themes/<id>/manifest.json   "target": "remote", "type": "theme", id, name, version, ...
themes/<id>/theme.json      the theme (palette, layout, fonts, wallpaper)
apps/<id>/manifest.json     an app: build.sh builds its program into bin/ with sdk/
apps/<id>/src/              the app's source (not packed)
apps/common/                what the Roon, Lyrion and Spotify apps share: the picture reader, and the emulator of their tests
sdk/                        hng_app.h and remote_app_proto.h, the app SDK (one header), copied from
                            tools/remote_plugin_sdk/ and payload/source/remote/ of harmony-ng
tests/                      checks of the packing script (python3 -m unittest discover -s tests)
repository.json             the catalog ("catalog": "remote-plugins"), written by CI
repository.json.sig         its signature, checked by the Hub
```

## Releasing

Change a plugin and raise `version` in its `manifest.json`. On `main`, CI
(`.github/workflows/release.yml`) runs the tests, builds the apps with the remote's toolchain
(Bootlin `armv5-eabi--uclibc--stable-2026.08-1`), packs every plugin, publishes each new version as the release
`<id>-v<version>` with `<id>-<version>.tar.gz`, rewrites `repository.json` from the published
packages (URL, SHA-256, size) and signs it with the `OTA_SIGNING_KEY` secret: the remote catalog key, which Hubs accept for this
catalog only (`OTA_CATALOG_PUBKEYS` in harmony-ng), never for firmware. Without that secret
the catalog is left unsigned and Hubs refuse it.

To pack locally:

```sh
CC=arm-buildroot-linux-uclibcgnueabi-gcc sh apps/snake/build.sh   # each app first
python3 scripts/build_repository.py pack dist
```

A package is `manifest.json` first, then the other files: plain files and folders only, no hidden
names, at most 1 MB. A manifest never carries `"bundled"` (that marks the firmware's own copies).
