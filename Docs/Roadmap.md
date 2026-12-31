# Playroom roadmap

## Version 0.4.0 and Desktop Preview 4

- Keep the static room between frames and update only moving vehicles, lights and placement previews. The Linux renderer caches shadows for stationary scenery. The previews skip drawing scenery outside the camera view.
- The browser Grand Tour now has five trains. The small four-way is shared, so changing either approaching train’s speed can cause a stop.
- Select part or all of a coupled train and pick it up together. Drive the cargo truck between railways with two floor ramps. The mountain climb, clock tower, paired struts and support platforms now work with modular heights.
- The catalogue has six labelled straight lengths in both finishes, a support height filter and a separate jade desk lamp.

- Tight, standard and outer bends, compact turnouts, parallel forks, a T junction, a Y switch and a three-way fork are available in both track finishes.
- The Silver streamliner and coach can run across a train-activated Rainbow Bridge. Grand Central has three open bays for independent lower tracks. Its three yellow lamps are decorative.
- Trains slow on climbs and coast out of descents. Above 27 cm/s the bodies lean outward on turns while the wheels follow the track.
- Track tests cover closure, all eight T settings, reverse running, the station switch swap, adjacent trains, platform separation, bridge lighting and save round trips.

## Version 0.3.0 and Desktop Preview 3

- The title and pause menus have an **Autosaves** browser with the latest three recovery copies across all layouts. Manual saves, Continue and the quick-save shortcuts stay separate.
- [City Express](Screenshots/RailFitCityExpress.png) brings together a two-level station, a city crossing with a yellow tower, nine gray track variants and an express locomotive with matching coaches. Both circuits run when the layout opens. The station fittings are decorative.
- Each open track end has a projecting tab and a slot cut through the bed. Joined tracks show the other piece's plastic inside the outline, including where an incline meets a straight.
- The desk lamp has translucent jade panes with opaque bronze fittings and warm bulbs in both renderers.

## Version 0.2.0 and Desktop Preview 2

- Ctrl+click selects individual pieces. Ctrl+Shift+click selects a connected railway with its supports and trains. Press **E** to move the selection as a unit, or copy, paste, duplicate and store it. One undo reverses a group edit.
- Rectangular puzzle seams and a joint indicator make it easier to line up struts. The phone ledge sits at the eleventh railway level, 132 cm above the floor in the default room. Older layouts adjust when loaded.
- Press **X** to reverse the placement end of a curve or incline. **F** continues a turn or descent. The building camera now uses **C** to descend, leaving Ctrl available for shortcuts.

## Earlier renderer and platform checks

- Moving trains now supply per-instance motion to Unreal's temporal renderer. The world automation test checks that moving parts retain their last poses and that a repeated frame has zero velocity. Two fixed-camera captures in the Linux game confirmed the repeated outlines on the blue carriage, windows and wheels cleared up with TSR still enabled.
- To repeat the comparison, copy `Examples/GrandTourR40.sav` into a temporary profile as `Saved/SaveGames/Playroom_3.sav`. Run the development game with `-UserDir=<absolute-profile-path> -PlayroomRailSurvey=3 -PlayroomMotionSurvey -UseFixedTimeStep -fps=60`. The survey writes `RailFitMoving.png` and `RailFitPassing.png` under that profile's `Saved/Screenshots` and exits.
- Rebuilt the Linux Shipping packages. Verified their SHA-256 checksums and opened Grand Tour and saved a layout from the AppImage in a fresh profile.
- The [universal Mac preview](https://github.com/castledking/Playroom/actions/runs/52409308542) passed 13 tests on macOS. The unpacked app passed the arm64 and x86_64 headless checks, ad hoc signature verification and a room render on the Apple silicon runner.
- The [Windows x64 preview](https://github.com/castledking/Playroom/actions/runs/52410080201) passed 13 tests and an unpacked package check on Windows Server 2025. The Windows executable also completed the rendered walkthrough and restart under Wine with substitute test fonts. Interactive testing on a Windows desktop is still open.
- Windows previews use ClangCL. In the [MSVC 19.52 run](https://github.com/castledking/Playroom/actions/runs/52409697908), the turnout test reported zero positions for seven successive curve pieces despite advancing their angles. Recheck that fixture before switching compilers. The exact cause is still open.

## Version 0.1.0

The [play guide](../README.md#start-playing) covers starting a new room, playing Grand Tour and loading saved layouts. The [packaging guide](../Packaging/README.md) covers standalone builds. The room and toys use provisional geometry.

### Release verification

The Linux x86-64 Shipping build launched from the AppImage and from an extracted tarball on a virtual 1920 × 1080 display. The AppImage registered and unregistered through libappimage in an isolated profile. Both packages passed their SHA-256 checks.

In a fresh profile the AppImage opened Play Grand Tour and saved slot 7. Cancelling an overwrite preserved the file byte for byte. Confirming the next overwrite produced an exact backup. After quitting, the tarball's **Continue** option restored slot 7. The pause menu also loaded that layout and returned to the title screen, where **New playroom** opened an empty building area.

The 0.1.0 Unreal release covers Linux. Full Unreal builds for Windows and macOS still require separate hosts with the engine and native SDKs.

### Development verification

The results below come from earlier Linux Development builds with Unreal Engine 5.9.0 and from the portable test suites.

| Check | Observed outcome |
| --- | --- |
| Unreal build and cook | Linux editor and game targets compiled with the bundled Clang 20.1.8 toolchain. BuildCookRun cooked Entry, packaged the materials and staged the game |
| Unreal automation | ItemAssets, SaveRoundTrip, ExampleLayouts and BuildAndRun passed. The tests use the null renderer, a temporary save slot and a separate game process for Enhanced Input and mesh registration |
| Split-entry room | [Packaged views](../README.md#explore-the-room) at 2560 × 1440. The Enhanced Input test walked to the short door, opened it, crouched inside, searched the green tote and placed a curve while the train ran. |
| Under the lower flight | Unreal input crossed the dry ridge, stopped under the descending stairs and returned to the totes. Portable tests measured both ridge faces, checked the flat ceiling and lower treads, placed objects across the former wall and reloaded a layout with the previous door stop. |
| Furniture and trim | Tested moving the [phone](Screenshots/SplitEntryPhone.png) along the [ledge](Screenshots/SplitEntryLedge.png), lowering and stacking props, removing their support, undo and reloading at two room sizes. Tested migration from the previous two room layouts with custom furniture and retained railway IDs. |
| Room fit and old saves | Tested the recess and slope at two room sizes, raised track clearance, moving a tote, furniture restoration and safe rejection of incompatible saves. Station Loop, Highlands and Grand Tour loaded in the revised room. |
| Track geometry | A 21-piece figure eight closed at an arbitrary rotation using either the compact crossing or tower. Tests compare the 10 cm switch lead and branch against a half straight plus a bend. Both crossing sizes allow extension on either axis by clicking an arm or choosing it from the menu. |
| Mesh fit | Checked the bed, bevels, rail spacing, wheels, end caps, triangle winding, guard posts and rail tops across current and legacy pieces. Unreal shared one track mesh across eight curves. |
| Example layouts | Station Loop, Highlands and the original [Grand Tour](Screenshots/GrandTour.png) retained their 38 cm paths when migrated to v3. The new example loaded without migration. All four layouts round-tripped in Unreal and kept their running trains moving for 120 simulated seconds. |
| Packaged rail survey | The Linux Development package loaded the original Grand Tour from example slot 3 and the R40 layout from slot 4 in isolated profiles. Verified the five [R40 views](../README.md#explore-grand-tour) at 2560 × 1440 and compared the example files byte for byte after loading. Both runs exited successfully with the existing Vulkan allocator warning. |
| [Grand Tour R40](Screenshots/RailFitOverview.png) | The layout generator joins 57 pieces with 57 links and 15 loose supports. It runs both trains for 240 simulated seconds and verifies traffic under and over the clock tower and through the hill tunnel. The [blue bridge](Screenshots/RailFitPoints.png) leaves the switch clear. |
| Display quality | Packaged game starts borderless at desktop resolution with Epic scalability, 100% resolution scale and TSR. `-PlayroomKeepSettings` opts out. Checked runtime font rasterization at 2560 × 1440 and [3840 × 2160](Screenshots/HudEngine4K.png) on virtual Linux displays. |
| Tote menus | [Track](Screenshots/HudTrack.png), [train](Screenshots/HudTrains.png) and [structure](Screenshots/HudStructures.png) cards share hit regions with the pointer. HudTests checked selection at four aspect ratios, all 38 current and seven legacy icons, search, paging, stored objects, repeat placement and wheel speed. The Unreal world test checks capture and camera stability when leaving a tote. |
| Packaged controls | In a separate Grand Tour profile, clicked a left switch, changed categories by mouse and keyboard, placed a straight with Shift+click and snapped the next preview to it. Three wheel steps raised cab speed from 13 to 28 cm/s and three lowered it back to 13. |
| Packaged Highlands | On a 1600 × 900 virtual display, saved and reloaded slot 2 in a separate process. Saw [two trains pass through the tower](Screenshots/ClockTower.png). Placed a third locomotive on the other upper line and ran it to both end stops. Started the mountain locomotive and observed it stop at [the chalet](Screenshots/Mountain.png) |
| Vertical construction | Portable tests covered the 10 cm turnout gap, independent tower placement on straight and curved track and across joints, blocked upper crossing, both tunnel hills, curved climbs, strut stacking, suspension bridge anchors, raised railings and the dedicated summit joint |
| Elevated placement | Connected all four tower exits without supports on straight and rotated towers. Tested a perpendicular lower track before and after adding trestles, ran a locomotive through and checked that storing a support leaves the rail links intact. Verified bridge placement at one, two and three levels and old saves with loose supports. |
| Bridge playtest | Unreal Enhanced Input placed a straight on the second storey, seated a red suspension bridge on a trestle and fitted another under the far end. In a separate Linux profile, removed one trestle under a [two-level bridge](Screenshots/StackedBridge.png), [snapped it back](Screenshots/BridgeFootSnap.png) and drove a locomotive underneath. In a fresh profile, placed a trestle, pressed 9 then F and verified the red deck stayed 24 cm above the floor after reloading. |
| Multiple copies | Checked repeated placement of towers, mountains and inclines using the catalogue, quick keys, duplication and automatic extension. Verified storage, undo, redo, save/load and snapping to the second mountain. |
| Packaged floor arch | Placed a tower over a straight, stored it and placed the empty arch beside the intact line. Loaded a copy of the v1 Highlands example, saved to a new slot and restarted the package. Both trains continued moving. |
| Linux Vulkan | In an isolated 1440 × 810 display, walked to the door, opened it, crouched inside, searched the green tote and took a curve. Built the 12-piece station and bridge loop, started the motor and used the follow camera |
| Packaged restart | F5 saved slot 9 in a test profile. After exiting, rebuilding and launching a new process, F9 restored the open cupboard and running railway. The optional example also loaded in a fresh profile |
| Packaged editing | Left-click placed a curve and locomotive in the normal launch. Checked reverse, the cab view, red and mint previews, the futon context menu, storage library, deleting the bridge, stopping at the gap and undo |
| Linux, GCC 16.2, CMake RelWithDebInfo | All 13 checks passed, including HudTests, RoomTests, RoomSaveTests, GrandTourLayout and PlaytestWalkthrough |
| Linux, Clang 23.1, AddressSanitizer and UndefinedBehaviorSanitizer | All eleven portable C++ suites and GrandTourLayout passed |
| Graph | 100,000 lap advance and reverse, frame-by-frame loops, misalignment, crossings, turnouts, ramps, raised clearance, traffic direction, open ends, and a 500-piece line passed |
| Interaction | Entered the cupboard, verified crouch clearance, retrieved from the track tote, closed a loop, removed pieces and used undo, redo and object restoration |
| Trains | Simultaneous engines, coupling, release, speed, stop, reverse on occupied points, climb and descent, follow and locomotive cameras covered |
| Save | Exact round trips, invalid versions, truncated data, stale edges, missing vehicles and cyclic couplings covered |
| Optional SDL client | Two separate processes, a 12-piece loop, 65 simulated seconds each way, save and restart with a running motor. [SDL capture](Screenshots/restored.png) |
| Scale | SandboxTests creates 500 tracks, projects a held curve and assembles 240 frames. It prints CPU time excluding rendering. No packaged-game frame rate measured |

### Next acceptance pass

1. Test save recovery on disk-full and read-only profiles. Check that the current room and backups survive.
2. Build and exercise Windows and macOS packages using the [packaging guide](../Packaging/README.md). Check Play In Editor separately.
3. Check more Linux desktops and window sizes, especially focus changes and moving between displays with different desktop scaling.
4. Build a fresh elevated layout using both tunnel hill variants in packaged play. Check switch occupancy, long consists on turns and manoeuvring at the summit from the locomotive camera.
5. Profile a 500-piece layout with several moving trains on real GPUs. Investigate the Vulkan allocator warning on exit. The Linux renderer logged an unfreed buffer during shutdown. The process exited successfully.
6. Refine room proportions. Replace blockout surfaces, add edge wear, fabric, aged wood, plastic and softer bounce light. Check the floor still reads clearly from a child's eye level and from the cab.

### Limits to address before expanding

- The blockout uses simple primitives, shape-based collision and deterministic movement. Precision placement permits suspended objects. Door motion checks the player. Loose objects do not react dynamically to impacts or to a swinging door.
- Search accepts letters and spaces. Numbers choose visible cards. All toys support multiple copies. Bin lids have no animation.
- Further vehicle work includes wheel rotation, finer collision envelopes for parallel tracks and stations, curve-aware couplers and switch feedback. Tune these against physical toy dimensions.
- Persistence is local and manual. Add migrations before incompatible format changes. Profile snapshot memory before increasing the layout budget.

### Later collections

After Unreal acceptance, separate world ownership from local input for multiplayer planning. Add racing tracks, ramps, launches and controllable vehicles as another collection. Miniature inhabitants, passenger boarding and character possession can then share object IDs and camera control. Community content needs validated asset namespaces and compatibility rules. These systems are deferred.
