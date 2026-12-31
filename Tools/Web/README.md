# Grand Tour in the browser

The [public tour](https://castled.codes/playroom/) runs the shared C++ sandbox through WebAssembly.
It renders the same meshes, moving trains, item icons and HUD as the desktop preview using WebGL 2.
The host page handles keyboard and mouse input, fullscreen, pause and restart. Browser pointer lock
requires a click. Esc releases the pointer and cancels the current action or pauses the game.
A keyboard and mouse are required for the full controls.

The client fetches one authored [room](../../Examples/GrandTourWeb.bin). It has no save-slot menu,
filesystem, autosave timer or game server. Edits and undo history disappear when the page reloads.
The published room stays fixed until it is deliberately re-exported. Building the website never reads
the player's live saves.

## Build and stage

Use an activated Emscripten SDK (tested with 7.0.5), CMake 3.20+ and Ninja. From the project root, run

```sh
emcmake cmake -S . -B build-web/wasm -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-web/wasm --target playroom_web
cmake --install build-web/wasm --prefix "$PWD/build-web/stage/playroom"
python3 -m http.server 8251 --bind 127.0.0.1 --directory build-web/stage
```

Open [the staged tour](http://127.0.0.1:8251/playroom/). The install step stamps asset URLs together
so that layout and binary updates invalidate browser caches. Serve the whole staged directory under
`/playroom/` with `index.html` as the index, over HTTPS with `application/wasm` for the WebAssembly file.
The local castled.codes site serves its `castled.codes/playroom/` directory immediately. Test outside
that directory before publishing. Publish the staged files including the nested `downloads/` directory. The title and pause menus
open [Downloads](https://castled.codes/playroom/downloads/) separately so players can keep their session.

## Desktop downloads

Publish the Linux AppImage and tarball, Windows preview ZIP and universal Mac preview ZIP on the
same stable GitHub release with their SHA-256 files. Keep the filenames in `downloads/index.html`
and refresh its fallback links, version and sizes when shipping. The page uses GitHub's latest
stable release API and switches all packages together once every download is available. It keeps
the pinned links if the API is unavailable or the release is incomplete. The station image is a
WebP copy of [the Unreal screenshot](../../Docs/Screenshots/RailFitGrandCentral.png).

## Refresh the room

Build the native exporter with a host compiler in a separate build directory. Use a copy of a manual
Unreal save. The optional trailing numbers are IDs of additional engines to start in the exported
room only. The 0.4.0 tour starts five trains. Its steam locomotive runs at 65 cm/s to clear the shared crossing before the silver train arrives. Recheck the timing when changing layouts.

```sh
cmake -S . -B build-web/native -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-web/native --target MakeGrandTourWeb
build-web/native/MakeGrandTourWeb path/to/copied-room.sav build-web/candidate.bin
build-web/native/MakeGrandTourWeb build-web/candidate.bin
```

The exporter removes the Unreal wrapper and discarded construction pieces, keeps the room furnishings
and checks a load/encode round trip. Every running train must stay running and revisit its starting
track within ten simulated minutes. Review the candidate, then replace `Examples/GrandTourWeb.bin`
with it and repeat the web install. The native `WebTourLayout` CTest checks the published example.
The desktop tour files are independent.

## Browser test

With Node, Playwright and a WebGL 2 capable Chromium available, run the following against the staged
build. Set `CHROMIUM` to use an installed browser or omit it for Playwright's Chromium.

```sh
npm install --prefix build-web/checks --no-save playwright
NODE_PATH="$PWD/build-web/checks/node_modules" CHROMIUM=/usr/bin/chromium \
  node Tools/Web/Smoke.cjs http://127.0.0.1:8251/playroom/
```

The test uses the opening camera's target for a real edit, checks undo and redo, searches the catalogue,
switches cameras, pauses and resets. It checks for persistent browser storage and unexpected writes.
The public host may add its own Cloudflare page performance beacon. The browser test permits only
that endpoint for POST requests. The browser test is optional and is excluded from the published files.
