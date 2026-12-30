# Player for Spotify

What plays on a Spotify Connect speaker, on a screen remote: with its cover, the speakers, your lists and what is up
next. Not made or endorsed by Spotify.

## Setup

The remote has no network: the Hub talks to Spotify. It needs

1. Hub software with `plugin.call` for remote apps;
2. the plugin **Player for Spotify** on the Hub, signed in, with a **Spotify Speaker** device that works (Spotify Premium);
3. this app on the remote, with its permission accepted.

## The three pages

- **Playing**: title, artist, album, cover, time, and Shuffle, Repeat and **Queue**, which is only to look at: Spotify
  has no way to jump to a song in it. When the music is on another speaker it says where; Play brings it here.
- **Speakers**: every speaker Spotify lists now, with what it does. Pick one for **Control This Speaker**: the Hub's
  Spotify keys and Browse then use it, until the activity ends. That moves no music; Play does.
- **Browse**: playlists, liked songs, albums, artists, recently played and top songs. An album, a playlist or a song opens
  a page first: Play Now, Shuffle, Songs, or Add to Queue. Only Play Now and Shuffle start music. Spotify does not
  show the songs of a playlist that is not yours; it can be played.

| Key or touch | |
|---|---|
| Left, Right, or a swipe to the side | The other pages |
| Up, Down, or a swipe up or down | The rows; on Playing, Down goes to the three tiles |
| Channel up and down | Five rows |
| OK, or a tap | Picks |
| Back, the arrow at the top left | A step back, then out of the app |

**Volume, Play, Pause and skip are not the app's.** They do what the activity says, also when another speaker is
chosen: the volume keys still change the device that sets the level in your room, not the level of the other
speaker. There is no volume in this app. What wants typing, such as a search, cannot be picked.

A cover takes 5 to 40 seconds: the radio brings a remote 200 to 450 bytes a second, and the app leaves it
free in between. What you do goes before the next part of it.

Remote software that does not tell an app where a finger went down cannot tell a swipe from a tap. There,
touch only works on the tabs and the arrow.

## Permission

`plugin.call`: the app may ask the Hub's plugins questions. It asks only the plugin `spotify`.

## Build and tests

```sh
CC=arm-buildroot-linux-uclibcgnueabi-gcc ./build.sh    # bin/spotify, static
./build.sh host                                       # build/spotify-host and build/hng_emu
./build.sh host-test                                  # works the app in the emulator, with a stand-in for the Hub
python3 tests/shots.py build/shots                    # pictures of every page
```

`src/assets.h` has the letters (Latin, Greek and Cyrillic) and the icons; `src/gen_assets.mjs` draws them.
Letters it does not have show as a question mark.

## Privacy, terms, and disconnecting your account

This app is an independent, unofficial project. It is not made, sponsored or endorsed by Spotify, and is not affiliated
with Spotify AB. Spotify is a trademark of Spotify AB.

The app has no sign-in and stores nothing: it shows what the plugin on your Hub tells it. How to disconnect your account, what
happens to your data, and the terms of use are in the
[plugin's README](https://github.com/Harmony-NG/harmony-ng-plugins/blob/main/spotify/README.md#disconnecting-your-account), and
apply to the app as well.
