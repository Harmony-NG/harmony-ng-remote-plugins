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
