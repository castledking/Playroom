# Desktop playtest client

This optional development tool runs the project's C++ sandbox in a small SDL window. It shares the room geometry, placement, collision checks, input commands, rail network, simulation, HUD and layout codec with the Unreal module. It has its own OpenGL renderer and file adapter. A passing run leaves Unreal Build Tool, Enhanced Input bindings, Unreal materials and the SaveGame wrapper to verify separately.

Windows and macOS [desktop previews](../../Packaging/README.md#github-actions) bundle Grand Tour and City Express. Their save folders are `%APPDATA%\Playroom\PlayroomPreview` and `~/Library/Application Support/Playroom/PlayroomPreview` respectively. Use **Esc** for the pause menu. To exercise the title screen, bundled layouts, fonts, layout round trip and locomotive motion without a graphics context, run the installed executable with `--verify`.

## Local Linux build

From the project root, use a C++20 compiler, CMake 3.20 or newer, pkg-config, the SDL2 and SDL2_ttf development libraries, and OpenGL 3.3. Install Adwaita Sans, Liberation Sans or DejaVu Sans for the interface.

```sh
cmake -S . -B build -DPLAYROOM_PLAYTEST=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 4
ctest --test-dir build --output-on-failure
build/Tools/Playtest/playtest
```

Press H for controls, F11 for fullscreen and F10 to quit. F5 saves and F9 loads the selected slot under `Saved/Playtest` relative to the working directory. These files are separate from Unreal saves.

Choose **Autosaves** from the title or pause menu to recover one of the three newest versions across all slots. They live in the profile's `Autosaves` subfolder. The `--verify` check exercises rotation and restoration in a temporary profile. Scripted walkthroughs skip automatic writes.

## Reproducing a session

When xvfb-run and xauth are available at configuration time, CTest runs the walkthrough inside a temporary working directory on a virtual X display. It enters the cupboard, browses a tote, builds a loop, runs a train in both directions, saves, then loads in a second process. It checks the HUD text and rendering calls. Visual quality still requires inspecting the captures.

For one frame, run `build/Tools/Playtest/playtest --smoke room.ppm`. To keep the walkthrough captures and its test save for inspection, use a separate working directory. The commands below expect a desktop session. On headless Linux prefix each invocation of the binary with `SDL_VIDEODRIVER=x11 xvfb-run -a`.

```sh
root="$PWD"
output=$(mktemp -d)
cd "$output"
"$root/build/Tools/Playtest/playtest" --script "$root/Tools/Playtest/Walkthrough.txt"
"$root/build/Tools/Playtest/playtest" --script "$root/Tools/Playtest/Restore.txt"
printf '%s\n' "$output"
```

Scripts send logical controls to the shared sandbox and advance simulation in steps of at most 1/60 second. Each line can hold one command.

| Command | Effect |
| --- | --- |
| `press KEY [ctrl\|shift]` | Send a key, mouse button or wheel action |
| `look YAW PITCH` | Turn in degrees, positive right and up |
| `move SECONDS FORWARD RIGHT UP` | Apply movement axes for the given duration |
| `wait SECONDS` | Advance time without movement |
| `expect TEXT` | Fail unless at least one HUD entry contains this substring |
| `capture FILE.ppm` | Render and write a frame to the given path |

The movement durations and camera angles assume the default room dimensions, spawn point and walking speed. Update both scripts together if these change.
