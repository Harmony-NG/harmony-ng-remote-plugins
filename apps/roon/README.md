# Player for Roon

What Roon plays, on a screen remote: with its cover, the zones, and Roon's own lists.

![What plays, the zones, a zone, and browsing](src/screens.png)

An independent, unofficial project: not made or endorsed by Roon Labs.

## Setup

The remote has no network: the Hub talks to Roon. It needs

1. Hub software with `plugin.call` for remote apps;
2. the Roon plugin on the Hub (0.3.0 or newer), with a **Roon Zone** device that works;
3. this app on the remote, with its permission accepted.

After an update from an older Roon plugin, Roon may ask for the plugin again: in Roon, **Settings >
Extensions > Enable** next to **Harmony Hub**.

## The three pages

- **Playing**: title, artist, album, cover, time, and Shuffle, Repeat and Roon Radio.
  With a Roon activity in more than one room this is the zone of the one that runs.
- **Zones**: every zone Roon has, with what it does. Pick one for **Control This Zone** (the Hub's Roon
  keys and Browse then use it, until the activity ends) or **Move Music Here**: the music goes to that zone
  and arrives **paused**.
- **Browse**: playlists, albums, artists, genres and live radio. Roon says what can be done with an album or
  a track: Play Now, Add Next, Queue, Start Radio. Only this starts music.

| Key or touch | |
|---|---|
| Left, Right, or a swipe to the side | The other pages |
| Up, Down, or a swipe up or down | The rows; on Playing, Down goes to the three tiles |
| Channel up and down | Five rows |
| OK, or a tap | Picks |
| Back, the arrow at the top left | A step back, then out of the app |

**Volume, Play, Pause and skip are not the app's.** They do what the activity says, also when another
zone is chosen: the volume keys still change the device that sets the level in your room, not the level of
the other zone. There is no volume in this app.

A cover takes 5 to 40 seconds: the radio brings a remote 200 to 450 bytes a second, and the app leaves it
free in between. What you do goes before the next part of it.

Remote software that does not tell an app where a finger went down cannot tell a swipe from a tap. There,
touch only works on the tabs and the arrow.

## Permission

`plugin.call`: the app may ask the Hub's plugins questions. It asks only the plugin `roon`.

## Build and tests

```sh
CC=arm-buildroot-linux-uclibcgnueabi-gcc ./build.sh    # bin/roon, static
./build.sh host                                       # build/roon-host and build/hng_emu
./build.sh host-test                                  # works the app in the emulator, with a stand-in for the Hub
python3 tests/shots.py build/shots                    # pictures of every page
```

`src/assets.h` has the letters (Latin, Greek and Cyrillic) and the icons; `src/gen_assets.mjs` draws them.
Letters it does not have show as a question mark.

## Support Development

If you find this app useful, consider supporting development:

[![GitHub Sponsors](https://img.shields.io/badge/Sponsor-GitHub-pink?style=for-the-badge&logo=github)](https://github.com/sponsors/mase1981)
[![Buy Me A Coffee](https://img.shields.io/badge/Buy%20Me%20A%20Coffee-FFDD00?style=for-the-badge&logo=buy-me-a-coffee&logoColor=black)](https://www.buymeacoffee.com/meirmiyara)
[![PayPal](https://img.shields.io/badge/PayPal-00457C?style=for-the-badge&logo=paypal&logoColor=white)](https://paypal.me/mmiyara)

Your support helps maintain this app. Thank you!

## Disclaimer

This is an independent community project. It is not affiliated with, endorsed, sponsored or approved by Roon Labs, Logitech, the Harmony-NG project or any other company or person named here.

The author does not own, and claims no rights in, the Roon Labs products, software, firmware, protocols or APIs this plugin talks to. All product names, logos and trademarks, and all rights in the products and their interfaces, belong to their respective owners and are reserved to them. Names are used only to identify the devices the plugin works with.

The plugin is written from publicly available documentation and from the author's own integrations. Where it was tested on a real device, the README says which device and what was sent. It contains no vendor code, firmware, assets or confidential information, and it ships no credentials, keys or tokens: users bring their own.

The software is provided "as is", without warranty of any kind, express or implied, including fitness for a particular purpose and non-infringement. Use it at your own risk. The author accepts no responsibility or liability for any damage, data loss, malfunction, loss of warranty or service, or any other consequence of using it, including damage to your devices or network. Controlling a device this way may be outside what its manufacturer supports or warrants; you are responsible for following the manufacturer's terms.

If you hold rights in something used here and want it changed or removed, open an issue and it will be handled promptly.

## Maintainer

Meir Miyara. Issues: [hng-intg-roon](https://github.com/mase1981/hng-intg-roon/issues), where the source of this app is kept too.
