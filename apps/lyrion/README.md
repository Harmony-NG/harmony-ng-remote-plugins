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
  plays: pick one to jump to it. With a Lyrion activity in more than one room this is the player of the one that runs.
- **Players**: every player the server has now, with what it does. Pick one for **Control This Player**: the Hub's
  Lyrion keys and Browse then use it, until the activity ends.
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
