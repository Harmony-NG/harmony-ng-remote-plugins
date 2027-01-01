# Player for LMS

What a player of Lyrion Music Server (LMS, Squeezebox) plays, on a screen remote: with its cover, the players,
the server's lists and the queue.

![What plays, the players, browsing, a station, albums and the queue](src/screens.png)

An independent, unofficial project: not made or endorsed by the Lyrion project.

## Setup

The remote has no network: the Hub talks to the server. It needs

1. Hub software with `plugin.call` for remote apps;
2. the plugin **Player for LMS** on the Hub (0.1.0 or newer), with an **LMS Player** device that works;
3. this app on the remote, with its permission accepted.

## The three pages

- **Playing**: title, artist, album, cover, time, and Shuffle, Repeat and **Queue**, which opens at the track that
  plays: pick one to jump to it. With an LMS activity in more than one room this is the player of the one that runs.
- **Players**: every player the server has now, with what it does. Pick one for **Control This Player**: the Hub's
  LMS keys and Browse then use it, until the activity ends.
- **Browse**: favorites, radio, playlists, albums, artists and apps. An album, a track or a station opens a page
  first: Play Now, Play Next, Add to Queue. Only Play Now, and a track in the queue, start music.

| Key or touch | |
|---|---|
| Left, Right, or a swipe to the side | The other pages |
| Up, Down, or a swipe up or down | The rows; on Playing, Down goes to the three tiles |
| Channel up and down | Five rows |
| OK, or a tap | Picks |
| Back, the arrow at the top left | A step back, then out of the app |

**Volume, Play, Pause and skip are not the app's.** They do what the activity says, also when another player is
chosen: the volume keys still change the device that sets the level in your room, not the level of the other
player. There is no volume in this app. What wants typing, such as a search, cannot be picked.

A cover takes 5 to 40 seconds: the radio brings a remote 200 to 450 bytes a second, and the app leaves it
free in between. What you do goes before the next part of it.

Remote software that does not tell an app where a finger went down cannot tell a swipe from a tap. There,
touch only works on the tabs and the arrow.

## Permission

`plugin.call`: the app may ask the Hub's plugins questions. It asks only the plugin `lyrion`.

## Build and tests

```sh
CC=arm-buildroot-linux-uclibcgnueabi-gcc ./build.sh    # bin/lyrion, static
./build.sh host                                       # build/lyrion-host and build/hng_emu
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

This is an independent community project. It is not affiliated with, endorsed, sponsored or approved by Lyrion, Logitech, the Harmony-NG project or any other company or person named here.

The author does not own, and claims no rights in, the Lyrion products, software, firmware, protocols or APIs this plugin talks to. All product names, logos and trademarks, and all rights in the products and their interfaces, belong to their respective owners and are reserved to them. Names are used only to identify the devices the plugin works with.

The plugin is written from publicly available documentation and from the author's own integrations. Where it was tested on a real device, the README says which device and what was sent. It contains no vendor code, firmware, assets or confidential information, and it ships no credentials, keys or tokens: users bring their own.

The software is provided "as is", without warranty of any kind, express or implied, including fitness for a particular purpose and non-infringement. Use it at your own risk. The author accepts no responsibility or liability for any damage, data loss, malfunction, loss of warranty or service, or any other consequence of using it, including damage to your devices or network. Controlling a device this way may be outside what its manufacturer supports or warrants; you are responsible for following the manufacturer's terms.

If you hold rights in something used here and want it changed or removed, open an issue and it will be handled promptly.

## Maintainer

Meir Miyara. Issues: [hng-intg-lmserver](https://github.com/mase1981/hng-intg-lmserver/issues), where the source of this app is kept too.
