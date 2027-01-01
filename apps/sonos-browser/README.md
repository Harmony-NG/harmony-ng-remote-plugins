# Sonos Browser

Requires Harmony-NG 4.2.0 or newer with plugin.call and the running sonos-upnp 0.3.0 hub plugin or later. Enable plugin state reporting for Now Playing. Browsing works without it. Open Sonos from Apps or assign it as an activity app.

Now Playing shows cached status and metadata. Refresh reads the latest report. Favourites and Playlists show four titles per page. Use Change to cycle configured players. Search Sonos matches parts of saved names using telephone keypad digits (5299 for Jazz). It does not search streaming services.

Check the room before confirming Play now. Radio plays directly. Other selections append to the queue and start at the first new track. Existing tracks stay in the queue. Grouped rooms require ungrouping first. A large playlist can continue loading after the app times out. Check the queue before trying again to avoid duplicates. Refresh the list if another remote browsed or two minutes passed.

Run ./build.sh host-test for simulated views or ./build.sh with CC set to the ARM compiler for the remote.
