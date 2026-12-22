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
| `aurora`, `dusk`, `tide` | theme | Colour variants of Colourful |
| `original-aurora`, `original-dusk`, `original-tide` | theme | Colour variants of Original, each with its own wallpaper |

The six themes also come with the remote firmware ("bundled"). Installing one from here replaces
the firmware's copy, and later firmware updates keep it; a removed one stays removed. Their
fonts and icons are those of the firmware's Colourful and Original themes (`"assets"` in
`theme.json`), which are part of every remote.

## Layout

```
themes/<id>/manifest.json   "target": "remote", "type": "theme", id, name, version, ...
themes/<id>/theme.json      the theme (palette, layout, fonts, wallpaper)
apps/<id>/manifest.json     an app: its program in bin/, built with the SDK in harmony-ng
repository.json             the catalog ("catalog": "remote-plugins"), written by CI
repository.json.sig         its signature, checked by the Hub
```

## Releasing

Change a plugin and raise `version` in its `manifest.json`. On `main`, CI
(`.github/workflows/release.yml`) packs every plugin, publishes each new version as the release
`<id>-v<version>` with `<id>-<version>.tar.gz`, rewrites `repository.json` from the published
packages (URL, SHA-256, size) and signs it with the `OTA_SIGNING_KEY` secret. Without that secret
the catalog is left unsigned and Hubs refuse it.

To pack locally:

```sh
python3 scripts/build_repository.py pack dist
```

A package is `manifest.json` first, then the other files: plain files and folders only, no hidden
names, at most 1 MB. A manifest never carries `"bundled"` (that marks the firmware's own copies).
