# Mountain Gift Set and track dimensions

These notes record the supplied box photos, manual excerpts and community measurements. The loose inventory comes from the **Mega Set**. The chalet, cargo truck and spiral come from the separate **Mountain Gift Set** photo. The counts below describe the physical set and impose no stock limit on the sandbox.

## Mega Set loose inventory

| Piece | Quantity | Nominal length or measurement status |
| --- | ---: | --- |
| Straight | 4 | 15.24 cm |
| Short straight | 2 | 7.62 cm |
| Elevated straight | 1 | Likely 15.24 cm |
| Elevated short straight | 1 | Likely 7.62 cm |
| Curve | 4 | Unverified |
| Elevated curve | 2 | Unverified |
| Ramp assembly | 2 | Unverified for this set |
| Short ramp | 2 | Unverified |
| Crossing | 1 | Unverified |
| Double curve | 1 | Unverified |
| Turn-off | 1 | Unverified |
| Support column | 4 | Unverified for this set |
| Support top | 2 | Unverified |
| Guardrail | 2 | Unverified |

## Dimensional references

All dimensions are in centimetres. Confidence reflects the supplied references. Exact factory geometry remains unverified.

| Measurement | Value | Basis |
| --- | ---: | --- |
| Short and standard straight | 7.62, 15.24 | High confidence, nominal 3 and 6 inches |
| Extra-long straight | 22.86 | Community reference, three short modules |
| Standard incline horizontal run | 38.10 | Community report of five short modules |
| One riser | 10.20 | Community report of 102 mm, close to a seller's 4-inch estimate (10.16 cm) |
| Two, three and four risers | 20.40, 30.60, 40.80 | Calculated from the reported riser |
| Lower and upper ramp halves | 19.05 each | Estimated horizontal run assuming an even split |
| Standard and jumbo 90° bends | 15.24, 22.86 | Provisional centreline radii inferred from layout diagrams |
| Small end ramp | 6.35 | Approximate seller measurement |
| High Chimes Clock Tower | 45.72 | Approximate overall height from seller listings |

The standard incline’s endpoints are about 39.44 cm apart, with an average grade of 26.77% (about 15°). The eased rail path is longer than that diagonal. The [G6170 elevation pack instructions](https://service.mattel.com/instruction_sheets/G6170pr-0920.pdf) illustrate the two-part assembly. The [community ramp notes](https://www.stlfinder.com/model/geotrax-sloped-ramp-track/3860781) supplied the original span and rise. The [printable ramp](https://www.thingiverse.com/thing:5324937) uses a shorter, steeper design.

The [Conductor's Crossing instructions](https://service.mattel.com/instruction_sheets/G4695pr-0920.pdf) distinguish the two bend sizes. Their estimated quarter-circle arc lengths are 23.94 and 35.91 cm. Dimensions for the original curved incline and double curve remain unknown. Further comparison material includes the [standard straight](https://www.thingiverse.com/thing:5324906), [compatible tracks](https://www.thingiverse.com/thing:2627683), [curved track](https://www.thingiverse.com/thing:372993) and [GeoTrain layout editor](https://github.com/Krevo/geotrain).

## How Playroom uses the measurements

The [metric constants](../Source/Playroom/Core/Rail.h) keep the two provisional curve radii adjustable. The [track definitions](../Source/Playroom/Core/Rail.cpp) use separate save keys to preserve existing layouts.

`metric.short`, `metric.standard` and `metric.extra` span one, two and three short modules. `metric.curve` and `metric.jumbo` turn 90°. The Mountain ramp covers six short modules to the mountain, then another 16 cm to reach the center of the summit. The mountain dimensions below are gameplay choices.

| Track | Save key | Horizontal run | Rise | Typical route |
| --- | --- | ---: | ---: | --- |
| Standard incline | `metric.incline` | 38.10 cm | 10.2 cm | Between adjacent levels |
| Mountain ramp | `alpine.ridge` | 61.72 cm | 25.8 cm | Tunnel hill to the 36 cm summit |

### Building a mountain

The tall mountain (`mountain.peak`) stands on the floor. Its cliff supports the track at a joint 36 cm above the floor, in front of the chalet. The mountain itself contains no rails.

1. Place the ground curl. Its 270° sweep and two built-in cylindrical posts are Playroom design choices. Press **E** to switch between a capped tip (`alpine.end`) and an open connector (`alpine.curl`). Clear the curl and disconnect the lower track before closing the tip.
2. From the curl, press **F** twice to add the tunnel hill (`alpine.hill`) and Mountain ramp. The hill straddles the ground track and supports the curl’s upper exit at 10.2 cm. You can also point the ramp at the arch to snap it into place.
3. Press **F** at the top of the ramp to place the tall mountain. To build in reverse, select a mountain and press **Shift+F** for the ramp, then **F** for the hill. The half-turn Mountain incline is also available as a separate route from the floor.
4. Select the bare mountain and press **F** to fit the green end stop (`mountain.buffer`). Its 8 cm of running track and 8 cm buffer put a stopped cargo truck alongside the hatch. To fit a regular end stop or continue the line, hold that piece and press **F**. Once the train is clear, select the rail itself to move or store it independently of the mountain.

The cargo truck and tall mountain each have loaded and empty states. Delivering a crate through the chalet hatch changes the mountain to `mountain.loaded`. Taking the crate from the bottom tray leaves the summit rail in place.

### Supporting the 36 cm summit

Three 10.2 cm struts reach 30.6 cm. Both mountain platforms add the missing 5.4 cm at floor level. For manual placement, put down the **Gray mountain platform** for gray struts or the teal **Mountain platform** for elevated supports. Press **F** three times to stack the matching pieces.

With automatic height correction, snap a 10.2 cm strut to a track divider at 36 cm. One click places the platform and the first strut together. Press **F** twice to finish the stack at exactly 36 cm.

### Earlier saves

Rooms saved with the 45.72 cm `alpine.summit` ramp retain their original joint at the edge of the 36 cm mountain (`mountain.base` or `mountain.tray`). Their longer green stop (`mountain.stop`) keeps its full 24 cm of running track plus an 8 cm buffer. This preserves the route and the position of any parked train. For the shallower route, rebuild from the tunnel hill with the current ramp, mountain and stop.

The 20.4 cm lodge and its cargo tray remain available in rooms that already contain them. The old lower ramp (`alpine.approach`, 45.72 cm run and 10.2 cm rise) and upper extension (`alpine.extension`, 60.96 cm run and 15.6 cm rise) keep their original sockets. Press **F** at the open top of an old lower ramp to add the upper section if there is no lodge there.

The retired direct ramps (`alpine.ramp` and `mountain.ramp`) keep their original 45.72 cm run and 20.4 or 36 cm rise in existing layouts. New builds use the gentler approach from the arch.

On a bundled classic `mountain`, right-click and choose **Detach summit track** to separate the base and green end stop. The rail keeps its original identity so a parked train stays on it. Undo restores the bundle.

Earlier keys such as `short`, `long` and `incline` preserve the original 20 cm and 40 cm straights and 40 × 12 cm ramp. Earlier `legacy.*` bends retain their 38 cm geometry. Replacing those keys in an existing save would move sockets and could break connected routes.
