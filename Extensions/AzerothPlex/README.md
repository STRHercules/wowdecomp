# Azeroth Plex

Open `/plex music` or `/plex cinema` in the world. Use **Open Plex sign-in** to authorize the client in your browser, then select your Plex server and library. Plex authorization uses the worker's Windows DPAPI store under `%LOCALAPPDATA%\WarcraftXL\plex-player`. The client saves the selected music server, library, and playback volume in account SavedVariables.

The panel has three parts: a sidebar for navigation, the content pane, and a now-playing bar that is always visible. **Music** and **Cinema** switch at the top; the server button beside the close button changes server or signs out.

- **Music**: the sidebar lists your music libraries. The open library shows Artists, Albums, Songs and Playlists. Search looks within the active view. Select a track to play it, or use **+** to add it to the queue. Playing from an album or playlist replaces the queue with the tracks on the current page. **Up next** (or **Queue** on the player bar) shows the queue, which holds up to 48 tracks. While a track plays, a now-playing card replaces the mini player: generated album art in the album's colours, a waveform you can click to seek, artist, title, album and year, track and queue position, the next track, transport and volume. Drag it anywhere, use **–** for a compact bar or the strip button for a slim bar along the top of the screen, **×** to hide it until the next track (the plain mini player takes over), and **Now playing card** in the sidebar (or `/plex np`) to turn it off.
- **Cinema**: the sidebar lists your movie and TV libraries with their views, plus Continue watching, On deck, New movies, New episodes, Recently watched and the Plex watchlist. A title opens its details page with Play or Resume, a live preview while it plays, and audio and subtitle choices once playback starts. The player bar adds playback speed (right-click steps down), **Skip intro/credits** during a Plex marker, and an **Up next** countdown for the following episode.
- **Watch Together** creates or joins a room by code (and public rooms when the relay allows them). In a room it shows members and ready state, the shared queue (the host can reorder and remove entries), ready checks, control requests, **Go live** / **Watch live**, the host's control, queue and track-matching settings, and what to do if you disconnect.

Browsing shows each item's Plex poster or cover (fetched in the background for the page you are on). The buttons at the top right of a library page switch between **list**, **compact** and a **poster grid**; right-click a song in the grid to queue it. Use the mouse wheel over any list or the sidebar, and the arrows beside the page count for larger libraries.

## Cinema screen

In Cinema, open **Cinema screen** in the sidebar (or **Screen** on the player bar, or `/plex screen`). The controls open in a small movable popout and the main panel closes, so the screen stays in view while you adjust it; the popout remembers where you drag it. `/plex place` places the screen without opening anything.

- **Placement** places the screen in front of your character, nudges it by half-yard steps, and adjusts width, height, distance, and rotation. The client saves the placement for its map. Until video plays, a placed screen shows a gold-framed test card so you can see where it is. **Pin to my viewport** switches to a viewport overlay: drag it by its header and resize it from the bottom-right corner, or use the pinned sliders.
- **Picture** changes aspect ratio, fit, themed frame, placement outline, world occlusion, depth offset, and ambient glow. **Cinema mode** hides the panel's own preview while a physical or pinned screen is active.
- **Audio** sets distance falloff independently of the game mixer. The mini player provides playback controls when the main panel is closed.
- **Presets** contains the original cinema presets and supports saving, renaming, and deleting custom layouts. A Watch Together host can share their layout with the room.
- **Nearby** can publish your placed screen or watch a nearby broadcast. It requires the AzerothPlex media listener beside the realm server. Watch Together uses its separately configured relay.

The music and cinema tabs share one local playback session. Starting a new title replaces the current playback. Local music playback is unavailable while a watch party or live broadcast is active.

## Build

Use the companion [AzerothPlex](../../../AzerothPlex) source checkout with the native bridge changes and the x86 libmpv SDK and runtime noted in its README. Build the matching worker first, then enable the client extension.

```powershell
cmake -S ../AzerothPlex/host -B ../AzerothPlex/build/native-host -A Win32 -DMPV_ROOT=C:/path/to/x86-mpv-sdk
cmake --build ../AzerothPlex/build/native-host --config Release --target wxl-video-host
cmake -S . -B build/x64 -A x64 -DWOWDECOMP_EXTENSION_AZEROTHPLEX=ON
cmake --build build/x64 --config RelWithDebInfo --target WowClient
```

Set `AZEROTHPLEX_SOURCE_DIR` or `AZEROTHPLEX_RUNTIME_DIR` if those directories differ. The build copies the matching worker and libmpv DLL into `Plex/` beside the client executable. Keep this folder with the executable when installing or packaging the build. When rebuilding only the worker, replace the two files in that folder with the fresh worker build. The client opens a separate bridge for each game process and starts its worker on first use.
