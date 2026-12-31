# Playroom

**Version 0.4.0** · A first-person toy railway sandbox built with Unreal Engine 5.9. Build a loop on the floor, run trains through a three-level clock tower, or ride along in the cab. The room and toys use original placeholder models and provisional dimensions.

![Grand Tour R40 with trains on the upper and lower circuits](Docs/Screenshots/RailFitOverview.png)

## Playing Playroom

[Download for Linux, Windows or macOS](https://castled.codes/playroom/downloads/) · [GitHub Releases](https://github.com/castledking/Playroom/releases)

### Browser Grand Tour

[Play Grand Tour in your browser](https://castled.codes/playroom/) with a keyboard, mouse and WebGL 2.
The web preview opens above the city with five trains running. **WASD** moves the camera, **Space / C**
changes height and **B** switches to walking. Aim at a train and press **V** to ride. Use **Tab** for
toys, **H** for controls and **Esc** to cancel or pause.

The browser keeps edits and undo history in memory. Resetting or reloading restores the published room.
This tour uses the [web build](Tools/Web/README.md) of the desktop preview renderer and a separate
layout from the downloadable Grand Tour.

### Linux release

Download **[Playroom-Linux.AppImage](https://github.com/castledking/Playroom/releases/download/v0.4.0/Playroom-Linux.AppImage)**. From the download directory, make it executable and launch it.

```sh
chmod +x Playroom-Linux.AppImage
./Playroom-Linux.AppImage
```

The standalone game does not need the Unreal Editor. If you prefer an unpacked build, download **[Playroom-Linux.tar.gz](https://github.com/castledking/Playroom/releases/download/v0.4.0/Playroom-Linux.tar.gz)** and keep the extracted files together.

```sh
tar -xzf Playroom-Linux.tar.gz
./Playroom/Playroom.sh
```

### Windows and macOS previews

Download [Desktop Preview 4](https://github.com/castledking/Playroom/releases/tag/v0.4.0) for your platform. Extract the entire ZIP and keep the folder together.

- [Windows x64](https://github.com/castledking/Playroom/releases/download/v0.4.0/PlayroomPreview-Windows-x64.zip) — open **PlayroomPreview.exe**.
- [macOS 13 or newer, Apple silicon and Intel](https://github.com/castledking/Playroom/releases/download/v0.4.0/PlayroomPreview-Mac-universal.zip) — open **PlayroomPreview.app**.

These previews use the same C++ sandbox, Grand Tour, City Express, menus and train controls with a simpler OpenGL renderer. They save to their own slots. The Windows executable is unsigned and the Mac app has an ad hoc signature without notarization. See the [packaging guide](Packaging/README.md#github-actions) for build and verification details and the [roadmap](Docs/Roadmap.md) for platform coverage.

### Start playing

[Title screen](Docs/Screenshots/Title.png) · [Pause menu](Docs/Screenshots/Paused.png) · [Load layout](Docs/Screenshots/Layouts.png)

| Title screen | What opens |
| --- | --- |
| **New playroom** | A furnished room with an empty floor. Follow the [first loop walkthrough](#build-your-first-loop) to start building. |
| **Play Grand Tour** | An editable copy of the built-in railway. The original template is read-only. Save to a slot to keep your changes. |
| **Play City Express** | Start an editable two-train layout in the building camera. Press **B** to walk. |
| **Load layout** | Your manual saves in slots 1–9. |
| **Autosaves** | The three most recent recovery copies across all layouts, newest first. |
| **Continue** | The most recent manual save. This appears once you have a manual save. |

Click a menu item or use the arrow keys and **Enter**. Press **Esc** during play to pause. From there you can save, load, check controls, return to the title screen or quit. If you’re holding a piece or riding a train, **Esc** first cancels placement or leaves train view. In a menu, **Esc** goes back.

### Save your layout

For a manual save, open **Save layout** from the pause menu, then click a slot or press **1–9**. During play, **[** and **]** cycle slots, **F5** saves to the selected slot and **F9** loads it.

Choose **Autosaves** from the title or pause menu, then select a version by its slot number and timestamp. **1** opens the newest version across all layouts. Restoring a copy leaves your manual saves intact. Use **Save layout** to keep a recovered version permanently.

Playroom saves after five seconds without another edit, every 30 seconds while you keep building, and once a minute if only the trains are moving. Pausing also captures changes. Unchanged layouts and placement previews do not use up a version. The `Autosaves` subfolder holds three copies in total. Each new autosave replaces the oldest one, even if it came from a different slot. Cycling the manual save target leaves the source slot label unchanged until you save or load another layout.

The game asks for confirmation before overwriting a saved layout or replacing the current room. **Cancel** is selected by default. To keep both versions, save to an empty slot first.

Both Linux release formats keep layouts in `${XDG_DATA_HOME:-$HOME/.local/share}/Playroom/Saved/SaveGames`. By default that’s `~/.local/share/Playroom/Saved/SaveGames`. The files are named `Playroom_1.sav` through `Playroom_9.sav`. Each overwrite keeps one previous copy, such as `Playroom_1_previous.sav`.

To use a separate profile, set `PLAYROOM_USER_DIR` to an absolute directory. The game appends `Saved/SaveGames` to that directory.

```sh
PLAYROOM_USER_DIR="$HOME/Playroom-test" ./Playroom-Linux.AppImage
```

### Explore City Express

Choose **Play City Express** on the title screen. The yellow express pulls two coaches through the red city arch and the lower station. A second train crosses the station overhead and descends to the floor on a curved ramp. Use **E** on the gray switch to send the express into the siding. At the stop, press **X** to reverse and **T** to restart.

[Full layout](Docs/Screenshots/RailFitCityExpress.png) · [Grand Central Station](Docs/Screenshots/RailFitGrandCentral.png) · [City Center](Docs/Screenshots/RailFitCityCenter.png)

To use these toys in another layout, press **Tab** or open the corresponding tote.

| Tote | Search | What to try |
| --- | --- | --- |
| Structures | **Grand Central** | **Grand Central Hall** starts with three open bays. Lay rails by hand or right-click and choose **Fit all 3 lower tracks**. When you load an older two-track station, its lower rails become separate pieces. A layout with fewer than two free object slots keeps the original station intact. |
| Structures | **City Center** | One line passes through the arch between the buildings. The other crosses the plaza. Trains go straight across in either direction. |
| Track | **Gray** | Straights, bends, switches, crossings and stops fit the standard sockets. Gray beds stay gray at every height. Sand beds turn green one level up. |
| Trains | **Express** | Place the locomotive and coaches separately. Press **K** to couple a nearby coach behind the train. |
| Trains | **Silver** | Couple the Silver streamliner to its matching coach or any other carriage. |
| Structures | **Rainbow bridge** | The arch and coloured panels light up while any engine or carriage occupies the bridge. |

These are original toy models sized to the Playroom railway. The station clock, steps, baggage chute and three amber signals are scenery. Trains can pass each other in the three lower bays.

### Explore Grand Tour

The lower line passes through the tower arch and tunnel hill. The upper line crosses the bridges and the tower's second storey. Aim at the parked mountain engine and press **T** to climb to the chalet. At the top, press **X** and then **T** to head back down. Press **V** to follow a train or see the line from its cab.

[Corner](Docs/Screenshots/RailFitCorner.png) · [Suspension bridge](Docs/Screenshots/RailFitBridge.png) · [Junction](Docs/Screenshots/RailFitPoints.png) · [Mountain incline](Docs/Screenshots/RailFitMountain.png)

### Display quality

On desktops of at least 1920 × 1080, the game defaults to borderless fullscreen at desktop resolution. It uses Epic quality, 100% resolution scale and temporal super resolution (TSR). On a 4K desktop this renders at 3840 × 2160. Pass `-PlayroomKeepSettings` to preserve custom settings or `-Windowed -ResX=1920 -ResY=1080` to request a window for one run. Play In Editor keeps the editor viewport size.

## Build your first loop

![The split-entry playroom from the entrance](Docs/Screenshots/SplitEntryEntrance.png)

1. Walk past the toy bins and turn right. Look for the short wooden door under the sloped ceiling. Press **E** to open it, then **C** to crouch before entering. Walk back past the slope before standing up.
2. Aim at the green track tote, press **E**, type **curve** and press **Enter**. Back out with the piece, stand up and find a clear patch of floor. **B** switches to the building camera.
3. Aim down, wait for a mint preview and left-click. Press **F** seven times. Each press mates the next piece to an open socket. The eighth curve should report both ends connected. Leave roughly a metre clear around the first piece.
4. Get a locomotive from the red tote, or press **4**. Aim at the rails and left-click. Press **T** to start. **V** cycles through follow, locomotive and the previous view.
5. Return to the room view. Try removing an unoccupied track with **Delete**. The train stops at the gap. **Ctrl+Z** restores the previous layout. For an oval, insert the same total straight length on the two opposite sides of a circle.
6. Open the pause menu and save to an empty slot. Return to the title screen and load that slot. Check that the track, locomotive and motor state match what you saved.

The revised room checks old layouts before loading them. If the game reports that an item no longer fits, your current scene and the save file are unchanged. Switch to another slot before saving to preserve the original.

[A 12-piece railway](Docs/Screenshots/UnrealLoop.png) · [Following the train](Docs/Screenshots/UnrealTrain.png)

## Controls

The [track](Docs/Screenshots/HudTrack.png), [train](Docs/Screenshots/HudTrains.png) and [structure](Docs/Screenshots/HudStructures.png) totes show a miniature of each item. Click a card or use its number on the current page. Outside a menu, number keys pick the pieces listed below.

| Action | Input |
| --- | --- |
| Move, look, crouch, slow down, move faster | WASD, mouse, C, Shift, left Alt |
| Toggle building view, rise, descend | B, Space, C |
| Select, interact, open context menu | Left-click, E, right-click |
| Browse toys or stored objects | E on a tote, Tab for the catalogue, L for storage. Click a card or press its number to take that item |
| Find a toy | Type to filter, Backspace to edit. Click a category or use square brackets. Esc, Tab or right-click closes the menu |
| Filter by support height | In Tab, clear **Show 10.2cm supported objects** to hide those pieces and browse classic 12 cm alternatives. The setting applies across totes and storage for this session. |
| Browse by keyboard | Arrows or wheel to highlight, Enter to take, Page Up / Down to change pages, Home / End to jump to the first or last item |
| Pause, go back, cancel a held piece or leave train view | Esc |
| Show controls | H or the pause menu |
| Quick retrieval | 1 curve, 2 medium straight (20 cm), 3 extra-long straight (40 cm), 4 engine, 5 carriage |
| Building shortcuts | 6 half straight, 7 clock tower, 8 strut, 9 red suspension bridge, 0 blue suspension bridge |
| Pick up a bin, switch or vehicle | Right-click, select Pick up. E performs the primary action |
| Place or cancel | Left-click or Enter to place. Right-click or Esc to cancel. Red means the position is invalid |
| Keep building with the same toy | Shift+click or Shift+Enter places a fresh copy and keeps the next one ready. Moving an existing object ends placement |
| Turn, change reach, nudge on room axes | Q / R, wheel, arrows. Hold Shift for finer steps |
| Adjust height, reset adjustments | Page Up / Down by one level (10.2 cm or classic 12 cm), Shift for 1 cm, Home to reset reach and offsets |
| Toggle 5 cm grid or endpoint magnet | G or M while holding a piece |
| Reverse the placement end of a held incline or curve | X to descend or change the direction of the turn |
| Extend selected track with the held piece or repeat the last track | F continues a descent or turn. Shift+F connects the far end first |
| Add or remove individual objects from a selection | Ctrl+left-click. Right-click for group actions. Esc or click empty floor to clear |
| Move a train without its track | Ctrl+Shift+click any car for the whole train, or Ctrl+click individual cars. E to lift |
| Select a connected railway, its supports and trains | Ctrl+Shift+left-click a track. Click the end you want to snap first |
| Pick up a selection | E, then Q / R to rotate, left-click to place, Esc to cancel |
| Copy and paste | Ctrl+C, Ctrl+V. Aim, rotate with Q / R, then click to place the whole group |
| Duplicate, return to storage, undo, redo | Ctrl+D, Delete, Ctrl+Z, Ctrl+Y |
| Switch points | E on an unoccupied turnout. The active route is gold |
| Control targeted or selected engine | T start/stop, X reverse, minus/plus speed, V camera. The wheel adjusts speed while aiming at a train or riding it |
| Couple or release | Place a carriage close behind a locomotive on the rails and press K on the carriage. K again releases it and any followers |
| Save, load, cycle nine slots | F5, F9, square brackets |
| Restore an autosave | Esc → Autosaves → version |

### Driving a train

Use **+** and **−** to set the cruising speed. The HUD shows that setting when stopped and the actual speed while running. Watch for **Climbing**, **Downhill** and **Coasting** alongside the speed. Trains slow on climbs and freewheel downhill, even at the lowest speed setting. On long descents the speed gradually levels off near 110 cm/s. A long train accelerates as more cars come over the crest. Momentum carries onto level track or into the next climb. Lowering the throttle while coasting leaves that momentum intact. **T** stops the train immediately.

Cars stay upright at speeds up to 27 cm/s. Above that, each car leans toward the outside of its turn by up to 3.5°. Press **V** twice for the cab camera, which follows half the lean. Try 42 cm/s on a loop with an incline and watch the coach follow the engine into a bend.

### Driving the cargo truck

Place a **Cargo truck** on the floor or on a rail. Aim at it and press **M** or right-click and choose **Drive truck**. Use **W / S** to drive forward and reverse, **A / D** to steer on the floor, **Shift** for fine control and **Alt** to go faster. **V** switches between chase and cab views. **Esc** parks the truck and returns to your original camera.

Search **floor ramp** in Tab. Snap the connector to a ground-level track or use **F** to build a line from the ramp. The sand ramp turns green at the foot of an incline. The gray ramp always stays gray. Approach the low end in either direction to line up with the rails. While driving, follow the track over another ramp to return to the floor. Press **T** on the rails to resume automatic travel. Uncouple any coaches with **K** before driving manually.

### Moving a train

Aim at a single vehicle and press **E** to lift just that vehicle. For the whole train, **Ctrl+Shift+click** any car and press **E**. **Ctrl+click** adds or removes individual cars. The first car you clicked follows your aim. Point at another track, use **Q** or **R** to face the other way and click to put the cars down. Leave room for the cars on both sides of the one you grabbed.

The train starts stopped at its destination. Couplings stay intact along an uninterrupted chain back to a selected engine. Cars separated from their engine become loose. **Esc** cancels the move with the original couplings intact. **Ctrl+Z** restores the whole move.

### Editing a group

Ctrl+click each piece to include it. A plain click can also start the selection. Mint outlines and a count show which objects are selected. Press **E** to pick them up together. Aim the first selected piece at an open joint to snap the group, or press **M** for free placement. Rotation and height adjustments keep the pieces together. One undo reverses the whole edit.

Use **Ctrl+Shift+click** on an end track to pick out a whole connected line, including stacked supports at its joints. Ctrl+click to adjust the selection before moving it. When moving trains together with scenery, include the track under each vehicle. Delete returns the group to storage. Ctrl+D previews a duplicate immediately. Ctrl+C keeps a copy for repeated Ctrl+V placements.

Include the track under each vehicle when copying a train with other objects. Copies start stopped and retain couplings to copied locomotives. A selection containing only vehicles can be placed on a different track. Move or include trains before deleting their track.

### Fitting track together

Each open end has a rectangular tab and an empty slot. When two tracks snap together, the tabs keep their own colours and the outline marks the joint. When holding a strut, aim at a raised joint. Two arrows point to the seam and the HUD reads **Snapped · Joint**. Existing layouts get these markings automatically.

In the Track tote, search for `straight` or `gray straight` to see each finish in length order. The six sizes are **Short** (7.62 cm), **Half** (10 cm), **Standard** (15.24 cm), **Medium** (20 cm), **Long** (22.86 cm) and **Extra-long** (40 cm). The 90° Standard and Jumbo curves have provisional **15.24 and 22.86 cm** radii. See [Mountain Set and track dimensions](Docs/MountainSet.md) for the measurement sources.

The classic 45° and 90° curves have a **40 cm radius**. One extra-long straight spans two mediums or four halves. These measurements work at any rotation.

- Two 45° curves move the line 40 cm forward and 40 cm sideways. A curved incline covers the same ground and finishes 12 cm higher.
- Four curves reverse direction with 80 cm between track centres. Two extra-long straights span that distance. Eight curves close a circle.
- A tight 90° curve matches the small forks at a 20 cm radius. Long 45° and 90° bends have a 60 cm radius. Use a long bend outside a standard bend for concentric tracks 20 cm apart.
- **Parallel forks** divide one line into two parallel exits 20 cm apart, matching the outer bays at Grand Central. Search for `parallel` and pick the left or right version.
- **T junction** has two 90° bends and a straight across the top. Aim at an approach and press **E** to change its points. Right-click to choose any approach or choose where **F** builds.
- **3-way fork** combines both Y curves with a 40 cm straight. Search for `three way` or `gray three way`, or right-click an empty Y and choose **Swap for 3-way fork**. Press **E** to cycle straight, left and right. Right-click to set a route directly or to choose a different exit to extend with **F**.
- **Y switch** branches 45° left or right. Press **E** to change sides. To convert a station junction, right-click the existing left or right switch and choose **Swap for Y switch**. Then right-click the adjoining 40 cm bridge and choose **Swap for switch**. The game tries both hands and both orientations, preferring the one that joins the most sockets. **Ctrl+Z** undoes each swap.
- The straight route through a standard switch matches one extra-long straight. Its branch follows one half straight and a 45° bend in the chosen direction.
- Click the desired arm of either crossing, then press **F** to extend it. Right-click to choose a line when another piece hides the arm.

Older layouts retain their original geometry. To repair one, open **Tab** and search for `legacy curve` or select an old curve and press **F** to repeat it. **1** always retrieves the new curve. All radii can share a layout, but swapping a single curve shifts its far socket. Saving writes format 3, so use a separate slot if you still play older builds.

### Building on several levels

Use the blue tote for structures or press **Tab** and type a few words in any order.

You can place as many copies of each toy as you like, including clock towers, mountains and inclines. The catalogue and totes always give you a fresh copy. Use **E** to move a particular piece, **Delete** to store it or **L** to restore it.

- **Standard turnouts** have a 10 cm lead into the branch. The half straight on **6** adds that distance to the matching side of a loop.
- **Clock tower** stands on the floor with an empty arch. Press **7**, aim anywhere along a clear stretch of ground track and click. The arch follows the track, including curves and joints. You can also place the tower first and lay track underneath later. Moving or storing the tower leaves the lower line in place. An old save with an integrated floor track gains a separate 20 cm straight there on load.
- **Middle crossing** has four sockets. The **top arch** adds two more sockets one level higher. Press **2** or **3**, aim at an open track end on the second storey and click. You can build the whole upper line with no struts. For a hidden exit, right-click the tower and choose either middle track or **Build from top arch**. Retrieve a track and press **F** to attach it.
- **Straight inclines** climb 10.2 cm over 38.1 cm. Existing layouts keep their classic 12 cm pieces. Search for `curved left` or `curved right` for a climbing quarter turn. Aim at a raised joint and press **X** to preview the descent. Click to place it, then press **F** to keep descending. You can also use **Shift+F** with a fresh incline to connect its high end first. Struts targeting a joint over the phone ledge stack from the shelf. Raised straights and curves gain blue railings automatically.
- **Struts** are optional. Press **8**, aim at a raised joint and click. Each strut has two legs with room for a lower train between them. **F** stacks another matching strut. Moving or removing one leaves the rails where they are.
- **Bridges** start one level above the floor with four attached piers. For a higher bridge, place a strut with **8**, then press **9** for red or **0** for blue. Aim at the top of the strut and click, or use **F** with the strut selected. **Shift+F** sends the span the opposite way. Press **8** again, aim at either hanging foot at the far end and click to [slide the second strut underneath](Docs/Screenshots/BridgeFootSnap.png). The truss bridge works the same way. **Page Down** allows a flat span at floor level.
- **Tunnel hills** carry a straight or curved track above an independent straight tunnel. Attach a hill to a ramp crest with **F** to connect its upper track. Right-click the hill to choose the other line.
- **Mountain ramp** climbs directly from the 10.2 cm tunnel arch to the center of the 36 cm summit over a 61.72 cm run. Aim the ramp at the arch and click, or select the hill and press **F**. Press **F** again to fit the tall mountain.
- **Building downhill** starts with the mountain selected. Press **Shift+F** to fit the ramp, then **F** for the hill and **F** again for the curl. The original curved **Mountain incline** still connects the floor to the same summit.
- **Bare summits** accept a separate rail. With the mountain selected, press **F** for the green **Mountain end stop**. Hold a regular end stop or a through track and press **F** to fit it at the same joint. On an older mountain, right-click and choose **Detach summit track** to edit it separately.
- **Mountain platforms** match the selected support. Aim a **Strut** at a 36 cm divider for a gray base or an **Elevated support** for a teal base. With the magnet on, look for **Joint + platform**. Click once to place the 5.4 cm base and a 10.2 cm support, then press **F** twice to finish the stack. An occupied base turns the preview red. Both platforms are also available in the structures tote.
- **Mountain curl** stands on the floor. Press **E** to open or cap its lower connector. Use **F** three times to fit the tunnel hill, ramp and mountain. Right-click the stopped cargo truck and choose **Take cargo crate**. Click the mountain to send the crate down the chute. Take it from the bottom tray with **E** and click the truck to reload.

![A locomotive on the lower line between two struts carrying a suspension bridge](Docs/Screenshots/StackedBridge.png)

See the [track profile](Docs/Architecture.md#track-profile) for the bed width, rail spacing and wheel height shared by the track and train models.

### Explore the room

[Floor plan](Docs/Screenshots/SplitEntryPlan.png) · [Opposite corner](Docs/Screenshots/SplitEntryOpposite.png) · [Stair slope](Docs/Screenshots/SplitEntrySlope.png) · [Utility closet](Docs/Screenshots/SplitEntryCloset.png) · [Under the stairs](Docs/Screenshots/SplitEntryUnderStairs.png)

[Clock and desk](Docs/Screenshots/SplitEntryDesk.png) · [Jade lamp](Docs/Screenshots/SplitEntryLamp.png) · [Futon and window](Docs/Screenshots/SplitEntryFuton.png) · [TV and ledge](Docs/Screenshots/SplitEntryLedge.png) · [Rotary phone](Docs/Screenshots/SplitEntryPhone.png)

The **Jade table lamp** is a separate toy. Move it with **E**, store it with **Delete** or find another one in **Tab**. Its light follows it.

Aim at the rotary phone and press **E** to pick it up. Aim at the top of the wooden ledge and left-click to put it down. The ledge lines up with the eleventh railway level (132 cm). Two struts on the wood reach the 156 cm crossing above the phone. The chair and tall lamp are available through **Tab**.

## Build from source

Playroom is a native Unreal Engine 5.9 C++ project. Start with Epic's [Linux development guide](https://dev.epicgames.com/documentation/unreal-engine/linux-development-quickstart-for-unreal-engine) or [Windows setup](https://dev.epicgames.com/documentation/en-us/unreal-engine/install-unreal-engine). Install the editor and its matching C++ toolchain. The project launcher also needs Python 3.9 or newer. SDL and OpenGL development packages are only for the optional Linux client.

Set `UE_ROOT` or pass `--engine` with the path to the Engine directory or its parent. Replace the example path with your installation and run from the project root.

```sh
export UE_ROOT="/path/to/UnrealEngine"
python3 Scripts/unreal.py build
python3 Scripts/unreal.py test
python3 Scripts/unreal.py play
python3 Scripts/unreal.py shipping
```

In Windows PowerShell with the matching Visual Studio C++ tools and Windows SDK installed, use the equivalent commands.

```powershell
$env:UE_ROOT = "C:\Program Files\Epic Games\UE_5.9"
py -3 Scripts/unreal.py build
py -3 Scripts/unreal.py test
py -3 Scripts/unreal.py play
py -3 Scripts/unreal.py shipping
```

- **build** calls Unreal Build Tool for the Development Editor target.
- **test** runs the SaveGame, example layout and item asset tests in editor context and gameplay automation in a separate game world. It checks the JSON results in `Saved/AutomationReport/Railway` and `Saved/AutomationReport/World`. Both test processes use a null renderer.
- **prepare** builds the project and creates any missing materials under `Content/Playroom` (`M_Surface`, `M_Preview`, `M_Lamp`, `M_JadeGlass` and `M_Track`). The editor Python plugin uses offscreen rendering to compile the materials. It preserves existing assets. The generation script uses the [Material Editing Library](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/MaterialEditingLibrary?application_version=5.9).
- **play** performs preparation and starts the editor executable with `-game`. **editor** performs preparation and opens the editor instead. Click Play to see the runtime-generated room. The empty Entry map needs no hand-placed actors. If opening the project directly, run preparation once before checking ghost transparency or cooking. Use standalone play if editor shortcuts intercept controls.
- **package** builds a Development game, cooks the Entry map and stages the application under `Saved/StagedBuilds`.
- **shipping** builds a Shipping game. See [Packaging](Packaging/README.md) for generating standalone release files.

### Linux development launchers

Run `./play.sh` to build and play through the editor executable. Run `./play.sh --packaged` to launch the staged Linux game. This script builds a missing package once. After changing code or content, refresh the Development package with `python3 Scripts/unreal.py package`. The source launcher defaults to the project's `Saved/SaveGames` directory and accepts `PLAYROOM_USER_DIR` to select another profile.

Run `./play.sh --example` to open a separate profile in `Saved/ExampleProfile`. It copies only missing examples into the following slots. Choose a slot from the title screen to load it. Saving changes in this profile leaves the original example files intact.

| Slot | Example | What to try |
| --- | --- | --- |
| 1 | [Station Loop](Examples/StationLoop.sav) | Follow an engine around a 12-piece circuit. |
| 2 | [Highlands](Examples/Highlands.sav) | Watch [two trains pass through the tower](Docs/Screenshots/ClockTower.png) and start the [mountain engine](Docs/Screenshots/Mountain.png). |
| 3 | [Grand Tour](Examples/GrandTour.sav) | Explore the original layout with 38 cm bends. |
| 4 | [Grand Tour R40](Examples/GrandTourR40.sav) | Explore the revised circuits with 40 cm bends and 15 loose trestles. |
| 5 | [City Express](Examples/CityExpress.sav) | Run the express through the city and watch both trains meet at Grand Central. |

![Highlands with the double clock tower, mountain line and suspension bridges](Docs/Screenshots/Highlands.png)

[Empty arch](Docs/Screenshots/EmptyArch.png) · [Tower over an existing track](Docs/Screenshots/TowerOnTrack.png)

The [optional SDL playtest client](Tools/Playtest/README.md) starts with `./play.sh --playtest`. It writes separate raw layouts under `Saved/Playtest`. F11 toggles fullscreen and F10 quits in that client.

## Development

```sh
cmake -S . -B build -DPLAYROOM_PLAYTEST=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build -j 4
ctest --test-dir build --output-on-failure
```

Set `PLAYROOM_PLAYTEST=OFF` to run the portable suites and Grand Tour layout check without the SDL client. The Unreal project uses Unreal Build Tool. [Architecture](Docs/Architecture.md) covers artwork replacement, data assets and the layout format. [Validation and roadmap](Docs/Roadmap.md) lists what has been tested and the work remaining.

### Capture the room and railway

For room comparisons, use a Development package and a separate profile. The [room survey](Source/Playroom/Runtime/PlayroomSurvey.cpp) takes sixteen views, including the [cutaway](Docs/Screenshots/SplitEntryCutaway.png) and [floor plan](Docs/Screenshots/SplitEntryPlan.png), then exits.

```sh
python3 Scripts/unreal.py package
profile="$(mktemp -d)"
PLAYROOM_USER_DIR="$profile" ./play.sh --packaged -PlayroomSurvey -RenderOffscreen \
    -Unattended -NoSplash -NoSound -Windowed -ResX=2560 -ResY=1440
ls "$profile"/Saved/Screenshots/Linux/SplitEntry*.png
```

To check the packaged railway visually, run the following command on Linux. The Development build loads example slot 4 through the same loader as **F9**, captures five views under `Saved/ExampleProfile/Saved/Screenshots/Linux` and exits. The cameras assume the original Grand Tour R40 layout. The survey leaves the save file untouched.

```sh
./play.sh --example -PlayroomRailSurvey=4 -RenderOffscreen -Unattended -NoSound -Windowed -ResX=2560 -ResY=1440
```
