# Implementation decisions

## The session owns the layout

A `play::Sandbox` coordinates a single local session. The Unreal pawn owns the session, receives Enhanced Input commands and updates its camera. `APlayroomHUD` draws the interface, `UPlayroomScene` presents the meshes and lights, and `UPlayroomSave` stores the binary layout. The optional SDL playtest client calls the same C++ methods through a separate SDL, OpenGL and file adapter. Its purpose is repeatable development on machines without the editor.

| Area | Where to make a change |
| --- | --- |
| Room dimensions, furniture, cupboard | [Room.cpp](../Source/Playroom/Core/Room.cpp), [DefaultGame.ini](../Config/DefaultGame.ini) |
| Selection, walking, placement, floor and stacking | [Placement.cpp](../Source/Playroom/Core/Placement.cpp) |
| Input commands, contextual menus and catalogue search | [Interface.cpp](../Source/Playroom/Core/Interface.cpp) |
| Title, pause, save and load menus | [GameMenu.cpp](../Source/Playroom/Core/GameMenu.cpp) |
| HUD layout, hit regions and rendering | [Hud.cpp](../Source/Playroom/Core/Hud.cpp), [PlayroomHUD.cpp](../Source/Playroom/Runtime/PlayroomHUD.cpp) |
| Toy miniatures | [ItemIcon.cpp](../Source/Playroom/Core/ItemIcon.cpp) |
| Session history, coupling, simulation and cameras | [Sandbox.cpp](../Source/Playroom/Core/Sandbox.cpp) |
| Rail definitions, spline sampling, adjacency, snapping | [Rail.cpp](../Source/Playroom/Core/Rail.cpp) |
| Track profile and Unreal mesh generation | [Rail.h](../Source/Playroom/Core/Rail.h), [TrackMesh.cpp](../Source/Playroom/Core/TrackMesh.cpp), [TrackSurface.cpp](../Source/Playroom/Runtime/TrackSurface.cpp) |
| Toy shapes and model pivots | [Toys.cpp](../Source/Playroom/Core/Toys.cpp) |
| Tunnel embankments and summit scenery | [TunnelHill.cpp](../Source/Playroom/Core/TunnelHill.cpp), [Mountain.cpp](../Source/Playroom/Core/Mountain.cpp) |
| Persistence and validation | [Layout.cpp](../Source/Playroom/Core/Layout.cpp) |
| Unreal entry points and Blueprint calls | [PlayroomGame.h](../Source/Playroom/Runtime/PlayroomGame.h) |
| Artist-defined pieces | [PlayroomContent.h](../Source/Playroom/Runtime/PlayroomContent.h) |
| Instancing and mesh overrides | [PlayroomScene.cpp](../Source/Playroom/Runtime/PlayroomScene.cpp) |

Every placed or stored object has a stable integer ID and a catalogue key. The renderer borrows immutable shape recipes for the current frame. Furniture, toys and track beds use a common edit and selection path. Current rolling stock uses a motor or carriage archetype. New behaviours such as a road vehicle need a simulation adapter. No racing, AI, networking or possession code runs today.

Unreal groups moving parts separately from stationary meshes. The group stays in place while individual instances move. For each moving group, `UPlayroomScene` submits this frame's transforms and the previous frame's transforms together. Temporal Super Resolution uses those positions to track pixels on each carriage, wheel and door. Every frame refreshes the history, including the first frame after a stop. Layout edits or a changed instance count reset history because the same array index may now refer to a different toy.

The HUD uses a 900-unit reference height with at least 1,000 units across. Both renderers use the same logical bounds as the menu's pointer targets. Unreal measures the runtime typeface at the viewport's pixel size, fits each label within its bounds and draws at integral coordinates. The pawn releases pointer capture while menus are open. Only pointer movement or a click replaces a keyboard selection.

Each tote card borrows a catalogue item. Its miniature uses the shape recipe and sampled track mesh, including the support piers on bridges. Renderers cache the transparent result by item key and size. A custom mesh override still needs a representative shape recipe for its miniature.

Every toy supports multiple copies. The catalogue, totes and automatic extensions create fresh objects. Moving a placed item or restoring a stored copy by ID preserves that object’s state. Multi-selection copies get new IDs and keep links between the copied objects.

There is one local player per room. An Unreal network implementation should separate the world's authoritative session from the local pawn, replicate edit commands and route state, and keep the camera and menu local. The current bounded snapshot history is for single-player editing.

## Coordinates and replacement art

All lengths use centimetres. X points into the room, Y to the right, Z up. Positive yaw turns towards Y. The floor plane is Z zero. The [floor plan](Screenshots/SplitEntryPlan.png) and [cutaway](Screenshots/SplitEntryCutaway.png) show the default shape and furniture arrangement. All measurements are provisional.

The Unreal pawn reads the following settings from [DefaultGame.ini](../Config/DefaultGame.ini). The same fields are editable on a Blueprint subclass. [RoomOptions](../Source/Playroom/Core/Shapes.h) provides the portable defaults. Rebuild the package after changing the project configuration.

| Setting | Default | Meaning |
| --- | --- | --- |
| `RoomSize` | 724 × 840 × 260 | Overall depth, full rear width and flat ceiling height |
| `RecessSize` | 224 × 310 | Depth along X and amount removed from the right along Y |
| `ClosetSize` | 204 × 230 × 159 | Width of the tote bay, depth including the doorway and clear height under the landing. The side aisle extends to the outside stair wall. |
| `StairSlopeDegrees` | 45 | Angle of the underside of the upper flight from horizontal |

The six corners in floor order are (0, 0), (724, 0), (724, 840), (224, 840), (224, 530) and (0, 530). Two coplanar slabs carry the maple boards. The entrance is on X = 0 from Y = 10 to 108. Descending the lower staircase faces the player along −Y, with the playroom to the right. The bottom hall is accessible. The stairs, front landing and entrance door beyond it provide architectural context. Stair climbing and the rest of the house are outside the playable area.

The [wall with the phone ledge](Screenshots/SplitEntryLedge.png) is 500 cm long by default. Adjust `RoomSize.X` to move the back wall while leaving the entrance and landing in place. The lower half projects 29 cm into the room. The 32 cm wooden cap sits at the first whole railway level at or above half the ceiling height. In the default room, level 11 is 132 cm above the floor. One strut standing on the cap reaches 144 cm and two reach 156 cm. The top face supports props, including when a player removes their support.

The [rotary phone](Screenshots/SplitEntryPhone.png) starts in the middle. The TV and crate face into the room from the corner beside the return. Warm white plaster runs down to 11.5 cm walnut skirting in the playroom. The utility room walls meet the floor without skirting.

The window and daylight share the futon's original centreline. The [jade table lamp](Screenshots/SplitEntryLamp.png) starts on the writing desk. Its own furniture entry, `desk.lamp`, lets players move, store or restore it separately. [JadeLamp.cpp](../Source/Playroom/Runtime/JadeLamp.cpp) builds one procedural mesh per lamp. Its first section keeps the fittings, bulbs and solder opaque. The second uses `M_JadeGlass` for the eight translucent panes. Vertex colours control tint and opacity, with darker veins blocking more light. UV0 carries the glow and metallic weights. Simplified shapes handle hit testing and placement previews. The SDL client draws its own hollow shade with a separate pass for the glass. Lights follow the fixtures in both renderers. The desktop and web previews limit light cast onto nearby surfaces to the eight lamps closest to the camera.

The short wall sits at `RoomSize.Y - RecessSize.Y`. The 92 × 138 cm opening centres on X = 112. Above it, the slope rises from Z = 159 at Y = 530 to Z = 260 at Y = 429. Its run is the height difference divided by the tangent of the angle. The other side of X = 224 stays full height.

Inside the closet, the flat ceiling spans the totes and the entire pipe wall, from X = −114 to X = 214. Turn right past the door, then right again into the 104 cm wide space under the descending flight. The lower treads form the ceiling here. Their undersides start at 141.2 cm and drop 17.8 cm every 28 cm toward the hall. Changing the landing height or shortening the available stair run adjusts the treads and placement limits together.

The dry ridge at Y = 530 measures 7.62 cm high and 3.81 cm thick. Movement raises the 21 cm radius walking body over it only when the overhead tread clears the player's head. The player stands 174 cm tall or 108 cm crouched. The lowest part of the alcove fits small objects and the free camera. The door opens to 165° in a clear room and retains its original 114° stop when an object occupies the new resting position.

[Room.cpp](../Source/Playroom/Core/Room.cpp) limits undersized inputs to fit three totes, an entrance and a usable return. The slope, lighting, door, furniture and closet use the resulting dimensions. The minimum overall size is 480 × 540 × 232 cm. The cupboard needs at least 180 cm across, 156 cm deep and 150 cm high. The short wall needs room for the 108 cm entrance and the slope run. Start with a fresh slot when changing dimensions.

Movement, free flight and placement use the same incline. At a given height, the slope excludes a rectangle from the plan. Check the player’s circular footprint or each rotated object part against that rectangle. A track also needs 10.75 cm of headroom for rolling stock, including on ramps. The query for the cursor uses the inclined surface itself. Navigation is kinematic and does not depend on a baked navigation mesh.

Use a Blueprint child of PlayroomPawn to edit the Scene component's **Mesh Overrides**. Keys such as `desk`, `tv`, `curve`, `engine` or `right.branch` replace the committed object's art. Use centimetres and a floor-level origin for furniture, the first socket for tracks and the centre between wheel contacts at wheel-bottom height for vehicles. The collision recipe, translucent preview and route geometry remain independent. Use a Blueprint child of PlayroomGameMode with that pawn as Default Pawn Class and select the game mode in Maps & Modes. The default room requires neither Blueprint.

Shapes provide kinematic collision volumes. Walking uses a swept sequence of short horizontal steps. Selection traces oriented boxes. Placement tests vertical intervals and oriented footprints, then checks the graph for track bed overlap. Bins and furniture can stack. Removing a support under props attempts a vertical settle in the same edit. Loose toys do not tumble or roll under gravity. Door rotation waits if the player or the building camera obstructs it. Small toys can be stepped over.

## Adding catalogue content

In Unreal, create a Data Asset of type PlayroomItem, set a unique stable key and display name, then add the asset to the pawn's **Additional Items** array.

- For a prop, add local box, sphere or cylinder shapes. Enable Solid for the principal collision volumes. Set a category, for example `Toys`. `track`, `trains` and `structures` also identify the physical totes.
- For rolling stock, set Vehicle to Engine or Carriage. Leave Shapes empty to use the standard dimensions, or supply a local collision recipe. These items appear in the train tote and use the current 16 cm coupling pitch.
- For a track, specify sockets and one or more cubic paths. The game creates the bed and rails from the sampled paths. Tracks appear in the track tote. The editor adapter passes definitions through the same validator as the portable tests.
- To make a 30 cm straight, set two sockets at (0, 0, 0) and (30, 0, 0), yaw 180 and 0, both using compatibility `standard`. Use one path from 0 to 1 with control points (10, 0, 0) and (20, 0, 0). Set Travel to Both.
- End stops use To = -1, a terminal point and a buffer length. A switch has two paths sharing the Switch Socket. Both paths must be at least 18 cm long to keep a preceding car on the points during a reversal. Set Switch Socket to -1 on other tracks.
- Definitions register on the game thread before session construction. Identical registrations are safe across repeated Play sessions. Restart the editor after changing an existing definition, and use a new key if an old save would become incompatible.

## Route and edit invariants

The graph builds directed path choices over paired sockets. Endpoints connect only at the same XYZ location within 0.001 cm, with matching compatibility and opposing headings within 0.001 degrees. Sockets point outwards. A flat circular bend is sampled directly by distance. Climbs ease to a horizontal tangent at each socket. Curved climbs integrate their 3D speed over 64 intervals with Simpson’s rule. Cubic Data Asset paths and legacy bends keep 64 chord intervals. The motor advances by signed distance and preserves the remainder through each transition.

The placement magnet first measures how close each available socket is to the view ray. Aiming at an elevated exit uses its exact world pose before floor projection or grid rounding. A nearer floor socket can win the aim test. For ordinary placement the magnet considers endpoints up to 13 cm away while avoiding jumps of an entire storey. It computes the candidate's full pose from each compatible socket pair, tests swept track footprints and prefers a valid multiple connection for loop closure. Shift+F uses the opposite socket of the new path. The graph only connects actual endpoints, including on crossings.

Each train holds a cursor with piece ID, path index, distance and facing. Each coupled carriage also has a preceding vehicle ID. Simulation steps last at most 1/60 second. The whole train advances together or stops at an open end. When reversing on a turnout, the adjacent vehicle occupying the points guides the following car. The player can change an unoccupied switch without predefining routes. Close vehicles on the same level use a conservative distance check. This is a buffer stop, with no impact force or derailment.

The signed motor setting is the cruising speed. Each step averages the vertical component of the unit tangent under each vehicle, giving the motor car 1.5 times the mass of a coach. The toy drivetrain uses an effective gravitational acceleration of 180 cm/s² along the grade. Downhill acceleration scales by `1 − (speed / 110)²`, so even the slowest setting picks up speed and long drops approach 110 cm/s smoothly. Gravity also spends excess speed on the next climb before the geared motor takes over. Under power, torque maintains at least 48% of cruise speed uphill.

A vehicles-only move records the grabbed car and signed positions along the train. The placement preview advances the other cars outward along the destination graph in 16 cm steps. It checks the track ends, occupied positions and short loops before committing. Couplings survive where the selected chain reaches a selected locomotive. A partial move releases the broken links in the same undo checkpoint as placement. Cancelling leaves the original chain intact.

The simulation applies half a velocity update at each end of the move. Substeps keep travel within 0.75 cm even on long descents so cars follow each other through points and stop close to buffers. All coupled vehicles advance by the same signed arc distance. On level track, speed returns to cruise with a 1.35 second time constant and extra quadratic drag above cruise. Stops, reversals and loading a save clear the adjustment.

Each car leans outward in proportion to lateral acceleration estimated from its change in heading over the committed step. The effect fades in between 27 and 45 cm/s, with a maximum of 3.5 degrees. The cab camera follows half the roll and the chase camera stays level. The shared frame supplies body roll to both renderers and picking. Wheels, underframes and couplers keep the track pitch and yaw without leaning.

An edit first creates a proposal. Cancellation retains the original object. Committing an edit updates the graph and the static scene revision. Moving trains, door and preview use separate instance groups. Undo and redo keep up to 64 full layout snapshots. A snapshot includes the train positions at that edit. Entering an object menu or moving an existing object suspends train motion.

### Track profile

The socket plane is the bottom of the bed. All built-in track uses an 8 cm bed, 4.8 cm between rail centres and 1.5 cm from the socket plane to the running surface. Trains, previews and wheels use the same dimensions. The two straight families use 10 cm and 7.62 cm modules. Both sand and gray variants use the same `straightSizes` table. A quarter turn at 40 cm radius advances one extra-long straight along each axis. The standard turnout, Y and three-way fork all begin with a 10 cm straight lead. On that shared section, placing a train follows the selected points.

`Path::turn` takes the centreline radius in centimetres. Socket positions and tangents come from the same arc as motion and rendering. Tight 20 cm, standard 40 cm and outer 60 cm bends preserve the 20 cm lateral spacing of the parallel fork. Existing 38 cm legacy definitions still use their saved cubic paths. These are modular Playroom dimensions.

The three approach switches of `fork.t` use bits 0, 1 and 2 of the saved branch field. Bit 0 selects left or right from the stem. Bits 1 and 2 divert each side toward the stem when set. Each train chooses a path on entry and a coupled vehicle can retrace the path of the car ahead. The three-way fork (`fork.three` and `gray.fork.three`) uses 0 for straight, 1 for left and 2 for right. Swapping a Y adds one to the saved branch to preserve its route. Other switches accept only 0 or 1.

Each built-in socket has a 2.12 × 1 cm rectangular tab and a matching through-cut on the opposite side. Their profiles are defined in the flat socket frame so that curves, slopes and straights can all mate. Each tab keeps its own piece’s colour. Both renderers and the catalogue use the same mesh. These details leave the graph, placement checks and save format unchanged.

The Unreal mesh builder sweeps a bevelled profile along the train path, including the exact socket positions and headings. A switch shares its lead and crossings have channels at the intersecting rails. Raised rails include a moulded centre rack. The scene caches a transient static mesh per definition, elevation variant and switch state. Placed pieces share instances. Previews reuse the geometry with a translucent material. Box recipes remain available for selection, collision and as a fallback when the track material is missing. The graph also checks the station canopy, platform and bridge towers. Loose trestles and integral legs never gate rail placement.

### Elevated railway

The 10 cm half straight shares its length with the lead into a turnout branch. The classic incline rises 12 cm in 40 cm. The metric incline rises 10.2 cm in 38.1 cm. Separate keys preserve existing socket positions. The 90° climbing curves use a 40 cm radius.

The Mountain ramp starts on the hill arch at 10.2 cm. A single cubic path climbs 25.8 cm over 61.72 cm to the 36 cm summit. The last 16 cm of the run reach into the mountain so the chalet stays in place. The green end stop is correspondingly shorter, keeping the buffer and parked truck in their previous positions. Its horizontal tangent handles each span 20% of the run. The original 180° Mountain incline reaches the same summit from the floor. Each mountain supplies a placement pose with no graph edges. `summitOffset` gives the local joint for that model. Placement transforms that point in both directions for snapping a rail to the cliff or fitting the mountain under an existing crest. A separate green end stop provides a terminal path, or a regular track continues through. Detaching an older integrated summit keeps the rail ID and cursor positions on the stop. See [Mountain Set](MountainSet.md) for cargo, approach geometry and compatibility with earlier layouts.

Gray tracks copy the stock route definitions at registration. The independent `gray.*` keys preserve finish through saves, the catalogue and the storage library. `railProfile` selects the same geometry, camera angles and placement controls as the original profile. `railFamily` still distinguishes legacy radius variants for inventory and migration.

The `city` crossing is offset 10 cm from the front socket. Its X route passes between the buildings and its Y route crosses the plaza. The catalogue offers `grand.hall` and `metric.grand.hall` with three open bays beneath an upper line. **Fit all 3 lower tracks** fills empty bays at local Y = −10, 0 and 10 cm with individually editable extra-long straights in a single undoable step. The train clearance check uses lateral separation as well as distance, so adjacent trains can pass without disabling crossing protection.

After validating a save's original connections and trains, `Layout::splitGrandStations` converts a fitted station into the matching open hall. It recreates each lower route as a separate 40 cm straight and moves its vehicles to that rail without changing travel distance or direction. The upper line keeps the station ID and moves from path 2 to path 0. Stored stations only need an open hall. If two free IDs are unavailable for a placed station, the bundle stays intact so the existing railway can still run.

The Rainbow Bridge has a static deck and a single moving light overlay per occupied bridge. Its Unreal point light is pooled. A passing coach keeps the lamps lit after the locomotive leaves. Integral bridge bearings that would intrude into a lower rail are hidden when the layout changes.

The tower stands at Z = 0. Its arch is centred at local (10, 0, 0) and contributes no track. With the magnet on, the centre follows the closest floor spline and the walls align with its tangent. The graph checks the walls and overhead clearance separately, so the floor line can pass through at any point along a piece. The middle crossing and top arch have three independent paths. A level is 10.2 cm for the metric tower and 12 cm for the classic tower.

| Path | Sockets | Travel |
| --- | --- | --- |
| 0 | 0, 1 | Across the arch along Y, one level up |
| 1 | 2, 3 | Parallel to the arch along X, one level up |
| 2 | 4, 5 | Across the top arch along Y, two levels up |

Each line is bidirectional. The middle lines intersect at their midpoints with no junction socket there. The build menu selects a path for extension and leaves train routing alone. The tunnel hills each own a lower path 0 and an upper path 1. The graph reserves space for masonry, terrain and rooflines. Rolling stock checks height before applying separation or coupling so a train underneath can pass one overhead.

The tower has its own full-length walls. The half, short, long and curve keys each have a cached raised shape recipe. At one full level or higher, the preview and the placed track use that recipe. Returning to the floor removes the guardrails.

The metric strut and support are 10.2 cm tall. Classic `strut` and `support` pieces remain 12 cm tall. A divider with a gap of 5.4 cm plus whole metric tiers gets a matching base beneath the first tier. Gray struts use `metric.plinth.gray` and elevated supports use the original teal `metric.plinth`. The gap is measured from the shelf or top of the existing stack. The preview checks clearance for both pieces, and placement reserves both IDs before recording one undo checkpoint.

All trestles are optional. The view ray can target a trestle top, raised joint or bridge foot. Rail placement ignores loose supports in the surface and obstruction checks. The track graph still enforces clearance between trains and tracks. When a lower line passes within 1 cm of a trestle centre, the opening can turn along that line during the same edit. Manual placements away from the centre can still produce cosmetic overlaps.

Bridges keep their saved origin at the rail bed. A new bridge starts a storey above the floor. Each pair of attached piers extends one storey down, so placing a bridge on a trestle puts its deck two storeys up. The two bearing positions also give the magnet its attachment targets. Four cached shape variants cover the possible combinations of built-in piers and existing loose supports. This prevents overlapping legs in older saves. A bridge placed at ground level uses the flat model. Neither the piers nor the guardrails add object IDs or save fields.

## Menus and save slots

[GameMenu](../Source/Playroom/Core/GameMenu.h) handles title, pause, slot selection and confirmations. The host supplies slot availability and timestamps, then executes the requested action. **Continue** selects the latest occupied slot. **Play Grand Tour** and **Play City Express** open editable copies of [Grand Tour R40](../Examples/GrandTourR40.sav) and [City Express](../Examples/CityExpress.sav). [Playroom.Build.cs](../Source/Playroom/Playroom.Build.cs) stages both as read-only game files. The desktop preview builds their equivalent layout payloads with [MakeGrandTour](../Tools/MakeGrandTour.cpp) and [MakeCityExpress](../Tools/MakeCityExpress.cpp). New rooms and tours select the first empty slot, or slot 1 if all are occupied. Neither action writes a player save.

The Unreal host stores nine `UPlayroomSave` slots named `Playroom_1` through `Playroom_9`. The pause menu and **F5**/**F9** shortcuts ask for confirmation before overwriting an occupied slot or replacing a live room. Cancel is the default. Returning to the title or quitting from pause also requires confirmation. Before overwriting an occupied slot, [SaveLayout](../Source/Playroom/Runtime/PlayroomGame.cpp) copies the existing bytes to a backup with the suffix `_previous`. A failed backup aborts the write. Each slot retains one backup. The [Linux launch instructions](../README.md#save-your-layout) describe the standalone profile location.

### Autosaves

[Autosave](../Source/Playroom/Core/Autosave.cpp) starts with the committed layout and slot after a successful start, save, load or restore. The title demo has no active history. Changing a quick-save target leaves the recovery slot alone. A revision counter tracks player edits independently of preview redraws. A five-second quiet period batches edits, with a 30-second limit while building and a 60-second check for train motion. Pausing, quick-loading and orderly shutdown also check for changes. The host writes a copy only when the encoded layout differs from the baseline. A failed write keeps the old baseline for retry.

One profile keeps three recovery files across all nine slots. Both hosts read the existing filenames, sort by modification time and show the newest three with their source slots. A successful write replaces the oldest entry and removes any older per-slot copies. Each host stages the new file beside its destination before retiring old versions. The Unreal profile uses `SaveGames/Autosaves/Playroom_<slot>_<version>.sav` with the same SaveGame wrapper as manual files. The preview uses `Autosaves/layout-<slot>-<version>.bin`. The version suffix is a storage index. The displayed order comes from the timestamps. **Continue**, **Load layout**, and the choice of the first empty manual slot consult only manual files. Restoring uses the same layout validation as manual loading and leaves the manual file and its backup untouched.

## Save format 3

Existing files have no room identifier. The loader recognises the original eleven item keys plus a matching tote pose or CRT and crate pair. It moves unchanged default furnishings to the new positions and returns the original chair and tall lamp to storage. Both remain in the furniture catalogue. Custom placements and stored items retain their state. A settled TV or tote stays on the floor. The phone takes the next available ID and starts in storage if its spot is occupied. A phone anywhere in the save, including storage, prevents repeat migration. If the save has no table lamp records, each old desk contributes a lamp at its original local offset, respecting the desk’s rotation and storage state.

The loader separately checks the previous ledge height. It lifts props and strut stacks based on that surface and moves any railway built directly on it as a connected unit. Tracks already aligned with the new ledge keep their original coordinates. This adjustment happens in memory when the layout opens.

The loader checks the candidate against the revised shell, slope and headroom before replacing the live layout. It also checks for collisions with relocated furniture and the relocated door during migration. A conflict leaves the session, pending edit, undo history and file intact. The message identifies the problem. Choose an empty slot to keep the original file when saving a migrated layout.

The shared little-endian payload begins with `PLRM`, a 32-bit version and the cupboard state. A bounded table contains each object ID, UTF-8 key, storage flag, XYZ and yaw, switch state, vehicle cursor, parent ID, signed speed and running flag. The final table pairs piece IDs and socket indices. A load builds a candidate layout, resolves catalogue keys, reconstructs its graph and verifies every saved edge, active vehicle cursor and coupling chain before replacing the current state. Invalid loads leave the current session in place. Unknown versions are rejected until a migration is written.

Loading version 1 splits each placed tower's original lower track into a separate 20 cm straight. Vehicles and links follow their original lines. If the legacy tower itself was suspended above the floor, its upper routes become a compact crossing at their original height. Stored towers add no track. Versions 1 and 2 resolve affected bends, turnouts, curved tunnel hills and climbing curves to their original 38 cm cubic paths before reconstructing the graph. Their links, vehicle distances and stored pieces keep the old geometry.

Migration happens in memory. The next manual save writes version 3 with distinct keys for both radii. Builds that only read versions 1 and 2 cannot open that new file. The catalogue shows the earlier R38 family when the layout includes any such piece, placed or stored.

The ID budget is 8,192 objects, including stored items. Converting a version 1 layout requires one free ID per placed tower. The camera, open menus, hand preview and undo history are transient. To change the format, add a new version reader and a previous-version fixture before updating the writer.
