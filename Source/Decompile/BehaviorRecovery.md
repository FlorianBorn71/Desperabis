# Object behavior recovery scaffold

The first compilable C++ target is a **selector/recovery scaffold**, not a
playable port or an implementation of object movement. Its purpose is to give
each recovered case an editable, named home without hiding missing behavior.

## Used-level behavior and collision audit

The used-level audit follows the actual HERZ chapter orders, plus the museum
and ending scenes reached through application flow. It covers **31 object
scenes**: 10..26, 30..36, 50, 90, 91, 95, 96, 97 and 98. HERZ selectors
9 and 29 are presentation entries with no live object records; files outside
these reachable orders are not automatically treated as used gameplay.

Across these scenes there are **2,822 live or dormant authored objects**,
including 430 with health above 1000, and **75 distinct collision selectors**
(including None). The probe directly dispatches each non-excluded object,
then runs 300 object-update ticks per scene both normally and with dormant
groups activated. Authored pickup/interact records are also dispatched.
Collision coverage additionally requires reviewing automatic contacts,
movement/support, damage and tool-specific consumers: generic pickup or
NoEffect results alone do not establish that a collision is implemented.
These are coverage/smoke checks, not complete puzzle playthroughs.

**The audit identified level 25's crevice sequence as missing gameplay.**
It has since been restored as described below.

| Original behavior name | Native slots | State at audit |
|---|---|---|
| 150 OpeningCreviceWithExit | 59 | Unconditional UnimplementedHandler |
| 151 Behavior_151 | Runtime continuation of slot 59 | Unconditional UnimplementedHandler |
| 152 OpeningCrevice | 56..58, 60..62 | Unconditional UnimplementedHandler |

All seven authored objects start at health 1000, so this is not an unused
variant or an inactive editor template. The original 150 case tests contact
and explicitly changes its behavior to 151 at `0000:456B`; 151 then calls
`10AC:CE41`. The companion 152 case copies DS:2B0E into object word 42.
See [bounded native evidence](crevice-state-machine-evidence.txt).
This established a genuine missing trigger and continuation, rather than an
unused variant; the audit did not establish whether the whole level was
impossible to finish.

No additional missing authored behavior cases were found after excluding
the agreed legacy sky/moon controllers and the deliberately unrecovered
UnderwaterColorAnim (104) rendering effect. ShootArrows (40) and FlyingArrow
(41) contain unsupported variant branches, but all their authored variants
in these scenes take implemented paths.

No additional missing collision handler was established. Level 10's two
Type_107 records (slots 3 and 10) have behavior None and collision mask zero;
their meaning remains unclassified, not a confirmed gameplay gap. Common-only
behavior 201 and CrystalBallTableInCutScene (211) are not missing dispatch
cases in the original either.

The accompanying regression run passed 42 of 46 executable suites. The
remaining failures were park-gameplay (empty-bucket presentation expectation),
player-underwater (music LoadFile fixture), level-ten-weather (HERZ fixture),
and behavior-recovery-routes (case-status expectation). Two other suites,
fireplace-behavior and skeleton-behavior, could not rebuild because their
audio doubles lack StopAllSamples. No gameplay or test fixes were made as
part of this audit; these validation failures must not be presented as a
fully passing regression baseline or automatically counted as missing cases.

### Restored burning-forest crevice (150..152)

The author confirmed that approaching the fissure opens the ground through
model morphing, lets the player fall and ends the level. The enum names now
describe their separate roles, with unchanged native values:

- **150 CreviceFallTrigger:** player overlap sets the target heading from
  the object yaw, zeros forward/sideways motion, looks down toward horizon
  10, installs the native 65-tick player countdown and changes to 151.
- **151 CreviceOpening:** native `10AC:CE41` adds `200*ticks +
  Random(200*ticks)` to the wrapped 16-bit phase. Its unsigned high byte,
  plus signed radius-one jitter, supplies both the controller's model morph
  and the shared DS:2B0E signal. It changes placement to 3, plays effect 60
  whenever the previous signal is divisible by eight, shakes body height
  by toggling its low bit and nudges the player toward the opening.
  Above morph 45 it lowers posture, capped at -3 per tick; above 100 it
  disables its own behavior without removing the opened ground.
- **152 CreviceSegment:** copies the shared signal into the companion
  piece's morph weight. All six authored pieces therefore open together.

The existing timed-cutscene path supplies neutral input, hides weapons,
disables inventory/saving, continues physical camera movement below normal
crouch height and ends the level when the countdown expires. No KOO path,
new renderer feature, death or artificial teleport is involved. Normal
EndLevel progression/fades then lead from level 25 to level 26 and its story.
The same native countdown-to-EndLevel route is visible at `0000:C9E4..CA15`.

The `timed-meteor-cutscene` suite now checks native morph arithmetic,
signed-word overflow, both morph thresholds, companion synchronization,
the original level-25 trigger boundary, input locking, the sinking camera,
zero-frame behavior and expiry into level 26 without advancing the new scene.

## Game context and application flow

### Smoothed recorded cutscene cameras

Every KOO cutscene uses the same load-time camera preparation, including
DEMO0 (museum), DEMO6 (ending transition) and DEMO7 (crystal ball).
`GameContext::cutsceneSmoothingSeconds` defaults to **0.5 seconds**: it is the
Gaussian standard deviation, with a three-sigma window on either side.
Larger values produce broader, stronger smoothing. Set it before loading;
zero restores the exact native camera path. Negative/nonfinite settings fail
explicitly. Original KOO files are never modified.

The loader decodes X/Z, unwraps the 512-unit heading across its zero boundary,
and converts the accumulated look controls into a pitch-angle stream.
Native 0x20 lowers the target horizon toward 50; 0x10 raises it toward 130.
Returning to target 110 produces a level view. There is no separate recorded
center-look bit in the recovered C558 routine; 0x80 invokes another operation,
and remains unsupported rather than being misinterpreted as center-look.

Terrain eye Y is sampled along the original recorded X/Z at load time, using
the native terrain query and standing body-height offset. Each sample carries
the previous eye Y into stacked/repeated-floor selection. The resulting fifth
channel uses the same filter and spline as position and orientation, rather
than reading the live, quantized player height during rendering.

All five channels receive symmetric Gaussian filtering, removing keyboard
starts/stops and wall-bounce jitter without a causal filter's trailing lag.
The renderer samples a C2-continuous cubic B-spline with floating-point
coordinates at host frame rate, not just at 33 Hz. A quintic time warp brings
velocity and acceleration smoothly from/to rest at the ends. Pause/menu
time does not advance this camera, including its fractional-frame position.
KOO files themselves still have no Y track and are not rewritten.

`GetRecordedCutsceneCamera()` is **presentation only**. Native player positions,
heading, look controls, interactions, object behavior, RNG, credits and recording
duration retain their original per-tick simulation. This preserves recorded
switch/door uses, including the crystal-ball skull trigger. Strong smoothing
rounds corners and can move the view off the exact recorded line; it is not a
new collision-constrained camera planner. No renderer-core changes are needed.

`timed-meteor-cutscene` measures bounce-acceleration reduction, shortest-arc yaw,
smooth up/down/neutral pitch, stronger/weaker/disabled settings, sub-tick motion,
host-frame-rate independence, pause/resume, quantized terrain-height smoothing
and unchanged native world/RNG.

### Museum startup tour (level 98)

The museum is **98**, not 90 (the witch shop). `StartMuseumIntro` runs the
4,939 six-byte frames of `LEVEL/DEMO0.KOO` at the core's 33 Hz clock, about
150 seconds. The recording supplies X/Z/heading, fourteen downward and twelve
upward look cues, and three interaction cues. Its first native pose and
smoothed camera track are prepared before rendering. Scene 98 has no
`LEVELS.INF` timed duration.

The modern intro song starts after **33 recorded frames (1 second)**, a
hardcoded author-requested offset for its door-opening sound. This is a port
sync adjustment, not recovered DOS timing: the 33 Hz path/gameplay rate is
unchanged. Playback starts at zero gain and fades to full volume over the next
99 frames (3 seconds), multiplied by any screen-transition audio fade.
Leaving before the start point cancels the delayed start.

[Native museum evidence](museum-intro-evidence.txt) recovers all three formerly
unimplemented authored behaviors:

- **71 `FlipTRexHead`**: choose frame 2 when
  `(yaw + angle(objectX-cameraX, cameraZ-objectZ)) & 511 <= 256`, otherwise
  frame 1. This is side-dependent artwork, not a physical head rotation.
- **116 `NeonLights`**: word 34 equal to one is permanently lit. Higher values
  randomly turn off; an off fixture uses word 36's random restart interval.
  Lit display mode is 5, dark mode 35. Native light contributions cover four
  nearby lighting-cache cells. The modern object presentation owns one white,
  corona-free point light per fixture and switches it with the displayed mode;
  no core-renderer changes are needed.
- **255 `IntroCredits`** (renamed with the author's approval): add behavior
  ticks to word 36; when it exceeds word 34, present word 46's image for
  word 42 ticks, increment word 46, and subtract word 34. Authored values are
  period 440, initial phase 200, duration 350 and initial image index zero.
  Native bounds are **1..10**: index zero deliberately shows nothing, so the
  first visible image begins at tick 681, not 241. The ten original
  `ANIMS/VORSPANN.AN2` images retain their palette and signed anchors about
  native screen point (180,125). Opacity fades over sixteen ticks at each end.
  The modern UI uses existing bitmap/alpha rendering, not new text strings.

The existing door, crab, idle-animation and tracked-animation handlers cover
the remaining active museum objects. The original-scene test runs the entire
tour and rejects any failed or unimplemented behavior.

The DX11 host starts this core-owned intro instead of automatically starting
Part 2. **Escape only** skips; F1, confirm, inventory, movement, attacks and
debug level-navigation keys do not interrupt it. Loading ignores controls
until ready, requiring a fresh Escape afterward. Natural completion and skip
share the existing end-of-part world/audio cleanup and return to the main
menu with New Game selected and no resumable museum game. Held keys cannot
activate the menu. Manual level changes discard playback/credit state.

`timed-meteor-cutscene` covers all 4,939 original museum frames, all ten credit
images and their timing/fades, steady/flickering lights, facing, use cues,
single/batched equivalence, input isolation, Escape, deferred loads and
explicit load failure. `ApplicationUiTests` covers actual credit pixels and
alpha at native/wide/portrait sizes plus light reuse, toggling and retirement.

### Coffin bones, portable mirror and mercury lamp (level 34)

Recovered from [native dispatch/helpers](level34-native-evidence.txt) and
[ray stepping and map-query evidence](level34-ray-support-evidence.txt):

- Coffin 12 opens through collision 121 and activates group 20, revealing
  bones 43/45/46/47. Bones now pass selector 6's placement gate, use their
  original model 36 animation 4/frame 3 as the held weapon, and retain the
  existing ground placement/dog-feeding handler. Dogs change to chewing
  animation 4 and cease attacking/colliding after contact with a dropped bone.
  The original coffin has sound ID zero and remains silent while opening.
  Containers with an authored nonzero sound retain their native playback.
  Dropped bones rest 3 DOS units above terrain to avoid sinking into the floor;
  feeding dogs retains that small lift.
- Mirror 58 and vase 64 use collision 93/92's native weapon-inventory path.
  Successful pickup activates word 36's group, including the vase's group 30.
  Placement preserves the player's chosen heading; behavior 165 restores the
  original collision byte from velocity X, rests Y at terrain plus half its
  height, and snaps X/Z to `((position - 12) / 50) * 50 + 25`. They can be
  picked up and placed repeatedly. Placement preserves the portable's word-40
  payload, fixing the lost key after carrying the vase. Breaking either the
  untouched or carried vase reveals pickable key 40. Held bones and the vase
  are lowered by 8 DOS units; the mirror and other placeables are unchanged.
- Switch 69 activates lamp 66. Behavior 42 selects its lit frame, then rebuilds
  the beam every 20 behavior ticks, retiring the previous collision-95
  segments through lifecycle helpers. Each segment copies the original lamp's
  model bank, selects animation 2/frame 2, and traces one additional 25-unit
  8.8 step, up to 61 segments. Segment health is
  `clamp(30 * frameTickCount, 1, 500)` as in the native initializer.
- Map bit 8 stops the ray. Mirror contact changes heading to
  `(2 * mirrorHeading + 256 - incomingHeading) & 511`. Sensor 68 activates
  group 25, selects its lit frame and clears its collision type, starting door
  67's existing opening animation. It also marks its otherwise-unused behavior
  parameter with collision ID 94, preserving the activated receiver's
  presentation identity after collision is cleared and across native saves.
  Other solid contacts stop the beam; the
  generated beam objects have collision mask zero outside their trace query.

The renderer uses the original beam meshes with additive, unlit materials
and their original intensity through the existing byte-color tint path.
Per the author's requested lighting approach, only the lamp source and its
terminal wall hit receive cyan dynamic point lights: **no lights along the
beam or at mirror reflections**. The source also has a 60-unit cyan corona
while switched on. Once struck, the target switch adds a persistent **pure-red
180-unit light and 65-unit corona**. Both source and target coronas use a
30-DOS-unit depth-test bias to avoid self-occlusion by their fixtures without
moving the light or corona. Other coronas default to zero bias. The wall light is placed at the last clear
sample before the blocked map pixel, keeping it outside the wall. Lamp words
36/38/40, unused by the native lamp, store the wall-hit flag and last-clear
X/Z for presentation. They and the beam objects round-trip through native
saves without a format extension. Renderer-only effects remain in per-object
presentation contexts; removing the lamp/scene removes its lights. Native
mirror palette-table shading is not copied into a shared mutable palette;
the modern material path retains the mirror's model and facing.

`mercury-lamp-gameplay` covers original silent coffin opening, reveal, lifted dropped bones and
dog feeding, portable pickup/place/re-pickup, the authored lamp switch,
wall termination, reflection/sensor/door opening, solid-object obstruction,
the 61-segment limit, key pickup before/after carrying the vase and save
continuation. `ApplicationUiTests` measures actual lower bone/vase placement
and visible beam GPU pixels, validates the revealed key mesh and
checks cyan/red lights, switched coronas, persistent activation and cleanup.
GPU checks compare unbiased and biased corona pixels at two distances in both
perspective and orthographic projections: nearby self-occlusion is overcome,
farther walls still hide coronas, and position/size/color stay unchanged.
`LightSource::SetCoronaDepthBias` accepts finite nonnegative world-unit
distances. The packed corona entry uses its previously-unused color W for
this depth bias; dynamic-light W remains the specular amount. Embedded DX11
shader bytecode is regenerated through the existing shader compiler/generator.
The corona color modifier defaults to neutral white instead of uninitialized
memory, preventing black coronas in optimized builds.

### Foggy moon and rooftop audit (levels 19 and 36)

The graveyard's `LEVELS.INF` record uses sky tint 10 (`SkyTint::WhiteFog`).
`ConvertToMoon` now uses **25% opacity** for that tint, rather than a level-number
override. Other sky tints retain the sprite's existing opacity, and an authored
hidden moon stays hidden. Level 95 also uses this tint but has no corresponding
moon object. WARP checks original graveyard moon pixels at one quarter of their
full-opacity contribution, ordinary park-moon materials and the hidden rooftop
moon.

The original level-36 gameplay gaps below are now implemented from
[dispatch evidence](level36-dispatch-evidence.txt),
[helper evidence](level36-helper-evidence.txt) and collision 121's
`0EF0:0E7F..0EFE` branch in [interaction evidence](player-collision-evidence.txt).

As a modern safety rule, the rooftop metal pole can only leave the player's
hand where its grounded placement collides with the original slot-33 socket.
Refusal happens before allocating a world object or spending weapon resources.
Successful insertion still uses the recovered pole handler; other levels retain
their general pole-placement behavior.

| ID | Handler (existing provisional name) | Native slots | Recovered behavior |
| --- | --- | --- | --- |
| 84 | ItemHiddenInBox | 60, 68, 70, 93 | Sets pickup collision to 1 only at health 1000. Opening the linked containers activates keys 2, 1, 4 and medicine 200. |
| 169 | RoofTopThunderHandler1 | 34 | At health 1000 subtracts behavior ticks from signed word 36. Strictly below zero, plays its configured effect at full volume/source 601, activates word-34's group and clears behavior. |
| 182 | DestroyableRoof | 30 | At health 1000 selects animation 5/frame 4, retires overlapping objects, replaces terrain selector 28 with byte 160, emits the native explosion/smoke and clears behavior. |
| 183 | RoofTopThunderHandler2 | 36 | Below health 1001 chooses two distinct random frames 1..4 and display 21; activation at exactly 1000 installs a 20-tick lifetime. |

The pole fits switch 33, enabling ordinary switch activation of group 3.
Controller 34 starts with a 150-tick delay and activates group 1, which contains
roof 30 and strike 36. The roof has already had its turn in that object pass,
so its destruction follows one pass after the strike appears. The blast changes
each overlapping object's health to 20 and collision mask to zero, creates
16 selector-7/8 projectiles at headings `i*32` and speeds `Random(5)`, then
seven smoke particles at vertical offsets +20 through -40, with alternating
rise factors 1/2. Cached X/Z listener distance strictly below 200 depletes
player life. Effect channels are stopped before effect 103/source 602 plays.
The DOS render-table-16 flash uses the existing warm, local light-flash hook,
as with the machinery explosion; ambient rain is not stopped.

Collision 121 (`SarcophagusWithBones`, retained name) now opens containers
59, 64, 67 and 92 through held interaction. Each call plays the configured
effect and advances the lid phase by `velocityX * frameTickCount`, not behavior
ticks. Only an overshoot above 100 activates the linked group through ordinary
switch handling, sets phase 100, clears horizontal speed and disables container
collision. Landing exactly on 100 does not yet reveal the reward.
The content's next behavior dispatch makes it pickable. This is a shared
interaction, not a level-36 override.

**Intentionally irrelevant to the modern renderer:** native sky/moon visibility
toggles (including behavior 100 on rooftop slot 6). Interior geometry naturally
occludes the sky, unlike the DOS renderer's limited visible range. These are
not outstanding gameplay work and are not implemented as native visibility
controllers.

Already supported are rain emitter 4, lightning/thunder generator 5, ordinary
doors, teleporters, the pole and its switch, grouped switches, floor spears,
bats, rolling rock, ladder, walkable planks and the exit. Behavior 184 on slot 3
is implemented despite its old `RoofTopThunderHandler3` name: it toggles player
map collisions while overlapping a volume, not thunder audio.

`RooftopTests.cpp` exercises all four original containers and reward pickups,
the pole-to-switch activation chain, the zero/negative countdown boundary,
object-pass ordering, 23 emitted particles, terrain mutation, near/far blast
damage, strike expiry and native saves before/after detonation. Renderer tests
resolve the original broken roof, repeatedly changing strike meshes and all
four opening lid morphs.

### Indoor rain presentation

Rain ambience (`LEVELS.INF` selector 1) now follows the existing teleporter
destination's `velocityZ > 0` / `playerIndoors` flag (original global byte at
DS:`D503`, formerly named `field_D503`). This is teleporter-authored state,
not a geometric indoor test or a new heap allocation. GameCore sends
`AudioHandler::SetAmbientIndoor` on rainy-level initialization and teleportation.
There is no level-36 hardcode; the same path covers the rain in level 10.

The XAudio2 host sets the **ambient voice only** to 10% volume and applies its
built-in 400-Hz low-pass indoors. Outside it restores unity gain and bypasses
the filter. The voice uses `XAUDIO2_VOICE_USEFILTER`; no effect plugin or
custom DSP is needed. The buffered loop is neither rebuilt nor restarted.
Positional thunder and other effect voices, underwater audio, and music keep
their own settings. Ambient rebuilds and music creation clear stale indoor
state. These are modern presentation enhancements, not recovered DOS filtering.

Core tests exercise the original rooftop entrance and indoor destinations,
level-10's exterior return, fresh-level reset and non-rain exclusion. Audio
tests query the live voice filter/gain, verify unchanged effect gain and
continued looping, and check music resets. Native save files do not persist
`playerIndoors`; this change does not add a new indoor-state save format.

### Mansion, sewer oil and tower bucket (level 33)

Evidence: [native behavior dispatch](level33-dispatch-evidence.txt),
[ceiling-blade, sliding-blade and projectile helpers](level33-helper-evidence.txt),
and [player contact and wheel interaction](player-collision-evidence.txt).

All six previously missing authored behavior types now have recovered contracts:

| ID | Behavior | Native slots | Operation |
| --- | --- | --- | --- |
| 58 | KeyInBucket | 129 | Enables collision only at inclusive Y intervals 60..80, -140..-120 and -340..-320, beside the tower windows. |
| 162 | KnightsCrossbow | 83 | Activation fires one original arrow using item selector 1 and speed word 46, clears behavior, and selects secondary frame 3. |
| 172 | CeilingBladesComingDown | 43..45, 49..65, 68..72 | Moves down in signed 8-bit-fraction increments, requests forced crouching on player contact, stops against the coffin, and becomes harmless at the terrain floor. |
| 173 | PortableCoffin | 32 | Rests at terrain plus half its height, tips toward angle 128, and supplies the shared DS:2B0E obstruction signal when touching descending blades. It can be picked up, held and placed again. |
| 174 | BladesFromSide | 78, 79, 81, 82 | Slides along its authored fixed-point direction with gravity/bouncing. A blocking map pixel enters harmless falling state 2000, eventually becoming a stationary Pillar. |
| 178 | DistanceSkyToggle | 36 | Recovered and renamed; deliberately empty in the modern implementation, as approved by the author. |

Wheel 139 uses collision 58: each interaction turns toward its signed limit by
at most seven units and moves linked rope 140 by two Y units. Reaching a limit
reverses both signs on the next interaction. Key 129 attaches to rope polygon
23. Its window gate uses the resolved attachment Y. Collision retains the
authored window-side X/Z pickup proxy (852, 3875), following only the bucket's
height: the rendered bucket anchor is outside the wall near Z=3944 and cannot
be reached by the player's body. Native save coordinates are not rewritten.
This collision resolution is restricted to bucket keys; other placement-20
presentation extras retain their previous collision behavior. Tests stand on
the actual window floor rather than teleporting into the exterior bucket.

Rope 140 also runs `RopeSwitch` (52): phase advances by three angle units per
behavior tick and a sine drives its morph weight through 0..100. Its packed
target 27 means animation 4/frame 2, starting from animation 6/frame 5.
Native `1E48:9D57..9D7D` applies packed-target decoding to every vector model,
not only enemies: for a selector above ten, the one-based animation is
`(selector - 1) / 5 - 1` and frame is `(selector - 1) % 5 + 1`.
Both the game-data renderer bridge and core attachment sampling honor this
rule, so the rope and key sway together without changing native save positions
or the window-side X/Z pickup proxy.

The coffin's first-person Z offset is 10 rather than the other placeables'
35 native units, pulling it twenty-five units toward the player without changing
its world pose or trap-blocking dimensions. Knight 83 is a one-shot floor
trap, not an approaching-player AI: original trigger 124 at (450, -121, 1974)
activates group 35. A public gameplay tick from the actual floor position
now verifies trigger consumption, arrow creation and the spent frame.

Touching either knight torch (119/120, collision 56) changes a live held item's
word 46 from 20 to 21 and selects frame 5, without requiring the interaction
key. The original wooden stick is VEKT54 animation 4, frame 1/5. Its burning
frame already contains four FACKEL sprites; transient first-person materials
now use the scene's existing animated texture bank, without registering
short-lived instances in the scene. The largest sprite's authored vertex 24
anchors a warm, flickering, 180-DOS-unit light with specularity and no duplicate
corona. Hiding or dropping the held stick removes this light immediately.

Dropped burning sticks ignite intersecting oil before becoming unlit frame 1,
word 46 = 20, and emitting smoke. **Author-requested difference:** DOS only
extinguished the world stick when the collision-map material's low three bits
were nonzero; the modern game extinguishes it on any ground, including dry
floor. All overlapping oil contacts are checked, so an earlier unrelated
collision does not swallow ignition. Grounded poles query terrain from their
own Y instead of the player's eye + 40; changing player height can otherwise
make a dropped stick jump between repeated storeys.

The sewer's original VEKT54 animation 5 frames 1/2 contain thirteen positions
and **zero polygons**: they are flame-emitter clouds, not visible puddle
surfaces. The ordinary surface-validity check previously discarded them.
Burning vertex-only models now retain position-derived bounds and enter the
existing generic additive flame pass and light collection without fabricated
triangles or an oil-specific renderer workaround. WARP covers the actual host
floor-correction path, original stick placement, normal visibility collection,
and visible flame pixels, not just the display-state flag.

Behavior 178 compares horizontal distance with 400 and restores DS:D4C4 from
DS:D4C6 nearby, otherwise zeroing it. The saved value originates from the loaded
sky image height (`0000:0905`, `0D26..0D29`); the frame loop conditionally calls
the sky updater at `E73D..E744`. This confirms a sky-region switch, not stairs,
teleportation or foil effects. Avoiding sky work away from the windowed tower
is consistent with an optimization, though the author's original motive cannot
be proven from that flag alone. Modern sky precedes opaque geometry and is
occluded by walls, so the distance optimization is not reproduced.

`mansion-gameplay` covers original-record wheel reversal, all three window
height bands, moving-key collision/pickup, coffin pickup/placement and blade
blocking, blade landing/sliding/wall impact, the one-shot knight, torch contact,
oil ignition/extinguishing, the sky no-op, and dormant/activated full-level
dispatch. WARP checks original burning/unlit geometry and distinct FACKEL
frames at landscape, widescreen and portrait sizes, quarter-pixel light-anchor
alignment, flicker, packed specularity and light removal.

### Machinery and fish puzzle (level 31)

Evidence: [native dispatch](level31-dispatch-evidence.txt),
[machinery/drainage helpers](level31-helpers-evidence.txt),
[fish movement and stranded continuation](level31-fish-evidence.txt),
and [explosion support](level31-explosion-support-evidence.txt).
Particle selectors 7/8 reuse the native emitter recipes in
[projectile initialization](level-fifteen-trap-spawn-evidence.txt).

All eight previously missing authored behavior types are implemented:

| ID | Behavior | Native slots | Recovered operation |
| --- | --- | --- | --- |
| 56 | RotatingSwitch (formerly Switch4) | 29, 78, 108, 112 | Adds signed rate times ticks to roll, copies the phase before clamping, reverses at the authored limit, stops at zero, and supports the byte-52 latch. Uses ordinary switch activation. |
| 153 | FlushingFishes | 101 | Publishes velocity Z as surface-1 depth, then probabilistically advances it toward word 36. Authored depth 430 drains to 478; dormant state restores the controller's initial value 430. |
| 154 | SomethingWithTheFishes | 103, 104 | Once activated, replaces the tile's matching low-five-bit surface selector with word 36's low byte, then clears its behavior. Both original gates remove selector 1. |
| 166 | PaterNosterLift | 2..7, 11, 12 | Shared `10AC:C7C5` oscillator writes Y = velocity Y + sine(phase) times signed amplitude. |
| 167 | SqueezingMachine | 66, 68..74 | The same oscillator writes X instead; phase advances modulo 512 by velocity X times ticks. |
| 175 | ExplodingMachine | 75 | Counts down word 44, plays warning effect 94 below 80, and on the next dispatch after expiry activates group 51, stops sounds, plays effect 32 and spawns twenty selector-7/8 particles. |
| 177 | PressureIndicator | 107 | At health 1000, approaches its velocity-Z roll target by the behavior tick count. |
| 180 | LargeFish | 105, 106 | Uses the same per-tick wandering helper as the anaconda head, then clamps below surface 1 by twenty units. If the drained surface puts it below terrain+5, enters stranded animation 2. |

Both oscillator cases run only at health 1000, play the configured positional
sound, and select supporting collision 47 when object Y+20 is strictly below
the player eye; otherwise they use collision 9. Native mode word 46 = 1 narrows
the horizontal radius to twenty. Existing player support, contact damage,
door activation and collision-map helpers remain authoritative.

The required runtime continuations are also implemented and renamed with author
approval: **ExplodedMachineFade (176)** approaches blend zero by eight units per
tick without deleting the wreck; **StrandedFish (181)** clears the collision
mask, probabilistically resets its flopping timer/rate, approaches roll 50 by
one unit per dispatch and retains signed modulo-200 morph cycling.

The drain writes native DS:D494 before advancing its controller, preserving the
one-dispatch publication delay and RNG ordering, including zero-tick updates.
Its additional DS:2DE7 zero write has no executable readers. Save records retain
the controller depth and continuation states; the active controller republishes
the water height after restore. Core surface metadata drives the visible water
plane through the host's normal geometry synchronization. Existing GPU buffers
are translated rather than regenerated every depth step; culling bounds and
mirror planes follow. Removing a water gate can rebuild its affected batch at
the current depth without applying that translation twice.

As with meteor impact, the DOS render-table-16 explosion request also uses the
renderer-independent light-flash hook (warm light, 0.75-second fade, radius 400)
instead of relying on the unsupported DOS palette-table visual effect.

`machine-level-gameplay` covers original-record activation groups, switch
overshoot/latches, every lift/press, player support and lethal side contact,
pressure/countdown/explosion particles and lifecycle hooks, physical drainage,
both water gates, swimming/stranded fish, native saves, pause and a sixty-frame
all-objects coverage run. WARP checks the original level-31 water batches,
unchanged GPU buffers, lowered bounds/mirror heights and post-drain gate removal.
The original machine's `VEKT66.3DA` animation-3 display (frame 3) uses a
2-DOS-unit material depth offset, and the separate pressure pointer (frame 5)
uses 4 units so it remains above the face. The casing, front housing and wreck
(frames 1, 4 and 2) keep exactly zero primitive/material bias. Real-asset GPU
tests cover the attached display and rotating pointer at two viewing distances.

### Submarine gameplay and porthole glass (level 32)

The original level contains 140 live authored records (native slots 2..141).
All four previously missing authored behavior types are now implemented, on 25 objects:

| ID | Behavior | Native slots |
| --- | --- | --- |
| 55 | UnderwaterTextureNoise | 36 |
| 67 | DecoFish | 9, 51, 52, 54, 55, 66, 67, 85, 86, 111..114, 123..128, 135..137 |
| 141 | Submarine | 16 |
| 144 | CrackingSubmarineWindow | 60 |

Other authored types already have handlers: None, Pillar, Door, IdleAnimation,
RollingRock, Switch1, RopeSwitch, UnderwaterPlants, RotatingSwitch, MetalPole,
Crab and AnancondaHead.

The original pole at slot 49 now appears in first person after pickup. Native
selector 6 draws the inventory model directly (`0000:BEE5..BF5C`); it never
sets the unrelated weapon sprite frame. Held-object recipes therefore bypass
that sprite-frame gate, while sprite-backed weapons retain it. Consumed or
dropped inventory objects no longer leave stale geometry in the hand.

Evidence: [dispatch](level32-dispatch-evidence.txt),
[fish helper](level32-helper-evidence.txt),
[submarine controller](level32-vehicle-evidence.txt),
[object rendering](level32-window-render-evidence.txt), and
[primitive-prefix selection](level32-window-primitives-evidence.txt).

- **UnderwaterTextureNoise (55), `0000:21FF`:** while underwater, performs
  the signed low-word product of word 40 and behavior ticks as random pixel
  copies. Each copy samples a random column from the source texture's first
  row, then a random destination pixel. Slot 36 uses 30 copies/tick from
  texture slot 9 (`TUR29`) into slot 8 (`TUR28`), saving the destination
  offset in velocity X. GameCore owns palette-indexed pixels; the renderer
  uploads changed revisions into a level-local texture, preserving cached
  source assets and retrying failed uploads.
- **DecoFish (67), `0000:259C` / `10AC:B6B2`:** per-tick phase-dependent
  speed, signed fixed-point swimming, collision-map avoidance and random
  accelerating/damped turns. Authored height and collision mask survive.
- **Submarine (141), `0000:4041` / `10AC:A467`:** the behavior registers the
  boarded vehicle; the separate player-frame controller handles movement,
  initial hatch closing, heading/steering pulses, map impacts, hull stress,
  contact damage-byte consumption, bubbles/particles, sound and the 7x7
  headlamp. The shared controlled-vehicle path copies the cabin camera
  without gravity or ordinary underwater oxygen consumption. Native riding
  saves restore the controlled submarine, and the level-exit contact widens
  the exit trigger and releases control. While aboard, the interaction key
  targets the submarine directly so overlapping world objects cannot intercept
  its steering pulse after an impact; hatch timing and pulse decay are unchanged.
- **CrackingSubmarineWindow (144), `0000:41AE`:** word 42 advances toward
  hull stress without healing, with effect 99; stress above 100 forces
  failure even at zero behavior ticks. At the authored threshold 54 the
  handler selects broken-pane frame 2, clears its behavior/morph, drains
  player life through the shared damage helper and requests effects 76/81/32.
  Native secondary frame **255** is not a morph target: `1E48:9C62` clamps
  the number of authored primitives to word 42. Stable batching preserves
  their order within each material, and a compact per-triangle source index
  translates that limit into material draw-count overrides. Phases 0..54
  progressively expose the original frame's 54 crack lines using its existing
  GPU buffers; no prefix models or per-phase geometry uploads are created.
  Invisible records consume native indices without triangles; model-reference
  primitives gate their attached subinstances at the same limit.

The modern-only navigation guide (behavior **213**, not recovered DOS code)
uses one object in fresh level 32's slot 142, leaving twenty-two ordinary slots.
Fresh loads start it at route index 3, about 495 units ahead of the moored
submarine rather than alongside the cabin. Save loads retain existing progress.
Its finer waypoint polyline lives in `GameContext.cpp`, not in native object
records. The route follows the annotated reference curve, adjusted for native
hull clearance. The first stretch steers west into the wider opening before
the buoy pair; subsequent points cross north of the southern buoy, follow the
eastern passage, cross the hidden tunnel switch and loop west before heading
north through the final gate.

The cyan light/corona waits at the next waypoint. When the controlled submarine
is within 500 DOS units, it flies along a straight segment at up to 18 units per
behavior tick, then waits again. Closely spaced points let it continue ahead
until it is outside that radius; only the final point requires approaching
within 120 units. Waypoint Y is floor +45;
the guide is nonblocking and has no visible mesh. It retires through
`SetObjectHealth` only after the final point. The saved 512-step phase advances
four units per behavior tick (about 3.88 seconds per pulse).
Presentation makes it an underwater fairy: a 12-unit corona, gentle brightness
pulsing with faster flicker, and local sway/bobbing bounded by 12/10/8 units in
render X/Y/Z. Both light and corona share the offset. These visual offsets use
the saved phase, freeze when paused and never alter route coordinates or reach
checks.

Byte 52 is guide-format version 2; word 34 is the current/target waypoint index.
Word 36 is zero while waiting, otherwise elapsed leg ticks +1. Together with
position and pulse phase, these ordinary save fields preserve mid-flight
continuation without serializing the waypoint array. Saves without a guide
receive none. Older stationary-light saves consolidate their existing lights
in place to one guide nearest the first surviving light, without reviving
consumed lights. Version-1 moving guides rebase to the nearest point of the
corrected route rather than reusing obsolete waypoint indices.
The modern submarine replaces its forward gravity dust with
`UnderwaterMistParticle` (214). It reuses model 39, animation 3, frame 2 or 3,
with both frame selectors equal: point positions do not morph. Clouds spawn
90..160 units ahead of the cabin view in a narrow cone, above the floor and
outside blocking map cells. They remain suspended in world space so vehicle
motion carries the view past them. Age is saved in word 36; word 42 is opacity
in percent. Over 90 behavior ticks, opacity fades in for 36 ticks, holds at
20%, then fades out over the final 24 ticks before `SetObjectHealth(..., 0)`.
The presentation context renders all cloud materials unlit, alpha-blends them and clamps them to
20% independently of model morph weights. Both mist and ordinary submarine
bubbles skip emission when slots 2..164 are full, even without a guide; they
never overwrite the non-updating fallback slot 165. Native impact/debris
particles elsewhere retain their original gravity and morphing.

`submarine-gameplay` covers original records, exact noise writes/RNG ordering,
all 22 fish in batched and individual ticks, real boarding, steering, pressure,
exit/save restoration, oxygen/headlamp behavior, cracking/death, and full-level
dispatch coverage. WARP checks original crack-prefix GPU endpoints/counts,
attachment render-state updates, the shattered frame, palette-exact texture
uploads, asset isolation and retryable upload failures. Count-override tests
also cover interleaved materials, skipped markers, two-sided geometry,
submodels, zero/oversized counts, reset on the same primary frame, shared GPU
buffer identity and actual partial-draw pixels.

Modern first-person presentation intentionally differs from DOS sorting:
while riding, the submarine and its placement-20 attachments render after
the world with fresh depth, preserving mutual hull/window occlusion without
nearby world geometry protruding through the cabin. They remain ordinary
world objects outside the vehicle or in free-camera view. The submarine-only
blue player light uses multiplier **4.5** and radius **1600 DOS units**,
retaining its six-second +/-30% pulse and specular contribution. Ordinary
underwater blue (6/220) and above-water white (1.5/600) remain unchanged.
WARP tests verify foreground/world depth separation and restoration, local
occlusion, boarding/exit/free-camera light selection and uninterrupted pulsing.

The twelve porthole walls around the starting room use `VEKT52.3DA`,
animation 2/frame 1. Primitive 24 is a textured-wall record with material
selector 36; the previous converter replaced it with an opaque white point
texture. That selector now uses unlit pale-blue `(180,220,255)` glass at
**5% opacity**. Wall surfaces, metal rims and reveals remain opaque, and the
other transparent-wall selectors retain their existing handling. The original
DOS fill remapped the underlying framebuffer pixels through a selected color
table (including blue, red and very dark tables, per the author); this
five-percent blue blend is a modern approximation, **not** an implementation
of those native color tables. GPU tests
check the original pane over two backgrounds (95% background transmission)
and verify that glass changes the actual starting-room scenery by no more
than 13/255 per RGB channel.

### Park gameplay (level 30, excluding Moon)

Evidence: [park native code](park-gameplay-evidence.txt),
[bucket attack](weapon-trigger-evidence.txt) at `0000:B0F6`,
and [bucket animation/model recipe](weapon-sequence-evidence.txt) at
`0000:C376`.

- **Bull (129), slot 45:** `0000:3A36` calls `10AC:C52E(slot,35)` once
  per behavior tick. At health 1000, state -1 turns toward the nearby
  listener (<800); state 0 checks the player sight line; state 1 commits
  heading/speed 8; state 2 charges without retargeting. Charging uses
  animation 2, blend/phase increments 31, a sine-based six-unit nod and
  damage parameter 10. A blocking map pixel fifty units ahead resets
  state -1, stops **sample** 89, and requests effect 93. Effects 90/89
  are the probabilistic idle/charge sounds. The existing native collision-9
  pushing/lethal-contact policy is retained, not replaced with invented
  bull combat or a death sequence.
- **Cows (142), slots 33/34/35/50/75:** `0000:405C` computes the
  frame blend as `50 + highword(Cosine(generalPurpose2)*50)`. Random
  targets 0/256 and rates 2..8 animate grazing without translating the
  body. Unlike the bull, this is a once-per-dispatch random update with a
  tick-scaled phase step, including the native zero-tick RNG behavior.
- **Bucket selector 9, slot 53:** can be equipped even when empty. The
  original **9** hotkey selects it from either hand/backpack; normal
  inventory hand selection also works. Contents are the existing saved
  `weaponAmounts[9]` (DS:`DD48`), clamped to 0..20. Negative animation
  sentinels -4..-1 become phase 30 and approach zero by frame ticks.
  The first-person model is level slot 3 / animation 3 / frames 1 and 2,
  blend `contents*5`, position `(0,25+abs(bob)/4+phase,35)`, pitch
  `-4*phase`, projection center = player look height, focal length 120.
- **Spring:** the authored activation group 5 starts emitter slot 41
  (`ShootArrows`, projectile selector 11) and applies slot 55's existing
  collision-105 floor replacement. Its emitted **collision-130 water
  drops**, not direct contact with the fountain model, fill one unit per
  contact while the bucket is selected and clear their collision mask
  to prevent repeated filling. This is native `0000:D5EE`; the
  `DamageObject(WaterRecharge)` floor update remains a separate action.
- **Pouring/washing (143):** `0000:B0F6` empties all remaining units in
  one input event (native recursive attacks, represented by a bounded
  per-unit loop), requests effect 92/source 501/limit 1, and allocates one
  model-33/animation-4/frames-1-and-2 water object per unit, at terrain
  floor -3. Random radius-30 offsets and facing-vector/4 place the spill
  ahead of the player. `0000:40ED` randomly advances the morph using
  velocity X as the rate; material 0 or blend >100 removes it through
  lifecycle hooks. Mask-4 contact starts the same morph on `WashableMud`
  and sets its primary frame to 1. This covers all nine authored mud
  patches. `Behavior_143` was renamed **WashingWater** with user approval.

**Presentation adaptations:**

- The held bucket is lowered by ten DOS units relative to its native recipe,
  cropping it at the bottom edge instead of displaying a floating bucket.
  Its moving water surface uses the same mirror-receiver shader, normal maps
  and reflection target as world puddles. When a reflected puddle is visible,
  its plane and scrolling parameters are reused; otherwise the renderer
  generates the reflection at the terrain height below the player. Ordinary
  inventory model pictures retain the opaque vertex-tint approximation.
- Spring drops (collision 130) use alpha blending at fifteen percent of their
  authored sprite opacity. This is renderer-only and does not change refill
  collisions or lifetime.
- Cow heads are embedded polygon-type-10 models, separate from the
  polygon-type-9 links to other world objects. Their anchor vertices now
  interpolate with the parent morph, including parent scale and transform.
  Target vertices are addressed by native vertex index, not child ordinal:
  the tree's two morph frames have different attachment lists.
- The tree exit door is embedded geometry with a level-texture binding.
  Reapplying an unchanged primary frame preserves its child instances and
  materials instead of discarding the door's texture overrides each update.
- The high key's separate knothole is object 20 (`VEKT60`, animation 3,
  frame 2), beside key object 19. Its six recessed side quads use priority 1,
  the six rim quads priority 2, but the two dark backing quads (primitives
  14/15) use priority zero. Increasing the global priority multiplier therefore
  cannot reveal its backing through the uncut tree wall. This model explicitly
  retains scale 1.0 (25 DOS units per priority step); ordinary models now
  default to scale 0.00002 (0.0005-unit epsilon steps). A level-30,
  slot-and-model-guarded presentation context adds 25 DOS world units of
  material depth offset to both the knothole and its key, preserving their
  relative depths, authored priority differences and native gameplay/save
  coordinates. WARP checks the actual pair against the original level's static
  trunk at two distances; removing only the local offset reproduces occlusion.
- **F** toggles a gravity-free camera at the current view without moving the
  player. **WASD** flies, **Q/E** moves down/up and **Shift** accelerates.
  Pressing **F** again returns to the player camera; held weapons are hidden
  while the free camera is active.

`park-gameplay` tests the real park records, autonomous charging and wall
recovery/audio isolation, batched bull ticks, all cows and mud patches,
empty-bucket input, fountain-drop refill, capacity, pouring, pause and SPL
persistence. Activating and stepping all authored park objects (including
runtime fountain drops) leaves no failed/unimplemented handler except Moon.
Existing original-key tests still exercise all seven locks from all fourteen
inventory slots. WARP checks original bucket geometry, GPU morph weights and
visibly different empty/raised/full water surfaces at three aspect ratios.
Additional WARP checks cover bottom-edge cropping, actual reflection-texture
sampling, reflection generation without a visible puddle, every cow's
interpolated head transform, persistent tree-door textures and visible door
pixels, fountain opacity across sprite recreation, and gravity-free movement.

### Castle sliding tiles, combination wheels and clock (level 35)

The original records and native routines are preserved in
`level35-native-evidence.txt`, `level35-helper-evidence.txt`,
`level35-book-evidence.txt` and `level35-book-image-evidence.txt`.
All eight formerly missing authored handlers are implemented, together with
the runtime tile-motion continuation, behavior 146.

- **Sliding tiles (145/146/147):** `itemValue` is the current cell, 1..16;
  `doorLockOrGroupBitmask` is the tile's required cell/number, 1..15.
  The native global at DS:05D6 is a short string of sixteen occupancy marks:
  `0` empty, `1` wrong/moving, `2` correctly placed. The modern implementation
  derives this state from the authoritative object records when queried,
  including both the moving tile's destination and its source in
  `generalPurpose1`. This preserves in-flight SPL saves without a second,
  unsaved puzzle-state array. Interaction chooses an adjacent gap, reserves it,
  and transitions to **PuzzleGameTileMoving (146)**. X/Z motion is 100 DOS
  units at eight units per behavior tick, with exact endpoint clamping and the
  original sliding sound. Further interactions during motion are consumed.
  The completion controller requires fifteen consecutive correct marks,
  activates group 21 through the existing switch helper and removes itself.
  One intentional correction to the native linear-index neighbor check:
  horizontal moves cannot wrap between rows of the 4x4 grid.
- **Numbered-tile triggers (148):** the two small trigger volumes at slots
  69/71 temporarily query collision mask 1. Only a tile whose required number
  matches the trigger's word 46 activates its authored group (22/20).
  They then disable their behavior/collision exactly once. With the author's
  approval, the former `Behavior_148` is named **PuzzleTileTrigger**.
- **Combination wheels (149):** slots 38/74/75/76 each accept one 64-angle
  turn while idle. The wheel rotates toward its new position by five angle
  units per dispatch; repeated input while moving does not queue more turns.
  The native target angles are 320/192/448/0. Each wheel clears or sets its
  own bit(s), 1/2/4/248, in switch-mask byte 1; all correct positions release
  the existing door at slot 55. Positions, pending rotation and masks already
  use the native save layout.
- **Clock (155..157):** slot 33 advances its native counters at 35 ticks per
  second, 60 seconds per minute and 720 minutes per dial revolution.
  Interaction advances its subsecond counter by the authored 2098 units.
  Hands at 34/35 derive roll from the parent clock's minute count divided by
  60/720; the pendulum at 36 uses the native clamped sine, phase speed 11
  and amplitude 16. Tick/tock and quarter-, half- and full-hour chimes retain
  the original sound selection and latch. At twelve, the clock activates
  matching health-tagged objects, including the clock doors and knights.
  Chimes occur once at :15/:45, twice at :30, and once per hour number on
  full hours (twelve at noon/midnight); advancing the clock through interaction
  crosses the same chime thresholds.
  Both hands attach to the same dial-center vertex through parent polygons
  17/18. Their geometry is coplanar with the dial, and native-coordinate
  rounding can put the pivot just behind its surface. The existing model
  override gives only `VEKT57.3DA` animation 2/frames 2..3 one DOS unit of
  depth clearance, preserving the pivot, angles and saved object coordinates.
  WARP checks compare complete hand pixels against the unobstructed models
  at four clock times, two distances and centered/side views; removing the
  bias must reproduce dial occlusion.
- **Rotating knights (159):** slot 60 rotates only at health 1000, two
  angle units per tick, emitting its original mechanism sound. Its first
  countdown is 511 ticks; later activations reset to 512. Expiry returns it
  to health 1001, so the existing lever can restart it.
- **Code book (collision 252):** slot 98 selects section 101 of
  `LEVEL\TEXTE.TXT`. The `FE 4E` inline-picture command selects image 14
  (zero-based frame 13) from the original 3x5 `ANIMS\TXTBILD.AN2` bank:
  the 153x127 combination drawing. The reader implements the picture-only
  section's native spacing/line controls, not the full narrative-text
  interpreter. Unsupported controls, missing sections and missing pictures
  report errors rather than opening an empty successful page.
  Illustration pixels retain their raw darkening indices, not game-palette
  colors: zero leaves the paper untouched and seven produces full ink.
  Software composition multiplies each parchment RGB channel by
  `(7-index)/7`, clips at page edges and uploads one unique 360x240 texture,
  cached until the artwork/placement changes. The composer accepts the
  application's preceding full-canvas clear, which the opaque parchment
  replaces. Raw `SCHRIFT*.AN2` glyphs use
  the same indexed-frame reader and retain their pixels for future software
  text composition; the narrative-text interpreter remains deferred.
- **Knight crossbow (162):** native `0000:4856` passes GP1 to projectile
  helper `10AC:4106`. Slot 67 has GP1=1 (crossbow bolt), while itemValue=0;
  replacing the selector with itemValue incorrectly rejected every shot
  before the one-shot behavior could disable itself, repeating its sound.
- **Furniture contacts:** shelves' own collision-9 records have factor zero.
  Flame-tracked decorations at slots 22/27 reuse byte 52 for their animation
  period, but native push contacts also interpret that byte as damage and
  residual lethality. An author-approved modern correction makes
  `TrackFireAnimation` push contacts harmless without removing their physical
  separation. Other push/crushing contacts and actual fire hazards retain
  their damage/depletion paths.
- **Placement/depth corrections:** only fresh level-35 loads raise bookshelf
  key slot 80 by one DOS unit (-154 to -153). SPL restoration never reapplies
  this correction. All initial world-object placement corrections live in
  `Level::CorrectInitialObjectPlacement`, including this exception alongside
  generic ground-key, wall-map and puddle clearance. The DX11 fresh-load hook
  supplies zero-based OBJPOS indices and copies corrected XYZ into GameCore;
  the legacy renderer uses the same policy. GameCore's object decoder does
  not contain presentation-specific placement patches.
  The existing per-model override table disables sorting
  depth bias throughout furniture bank `VEKT59.3DA` and for the foil/book table
  in `VEKT30.3DA` animation 2/frame 2; no renderer capability or global
  priority scale changes.
  A host-only `CodeBook` modal pauses gameplay, draws the original parchment
  and illustration, and closes with Enter/Escape without consuming the book.
  This uses only application UI drawing; no core-renderer additions.

`castle-puzzles` tests exercise original records, legal/blocked/row-edge moves,
both reserved cells during movement and after native save/load, actual
completion and numbered-trigger door activation, wheel input/door masks,
clock adjustment/chimes/hands/pendulum, knight timeout/restart, and the original
book section's modal input/pause behavior. WARP UI regressions render the
actual illustration and the full core-generated book recipe, including its
leading clear, at three aspect ratios, and verify that parchment remains
visible around the ink.
The foil's held hand/sheet presentation and geometry-derived fire reveal
are supported. The Part-1 outro uses the recorded crystal-ball ending below.

### Story introductions and 3D book playback

`Scaffold/StoryBook.cpp` ports the story reader at `0EF0:1797..1BAC`.
Evidence is in `level35-book-evidence.txt`, `story-page-turn-evidence.txt`
and `story-glyph-width-evidence.txt`; the localization format is documented in
[Localization.md](../../Docs/Localization.md).

`LEVELS.INF` byte 103 selects an `@number` section of `LEVEL/TEXTE.TXT`;
it is not necessarily the map number. A new Crystal Ball game plays selector
29's section **80**, the castle still image, then playable map 30's section **30**. Rescue of
Grant begins with selector 9's section **81**; map 10 has no separate story.
New games collect these selector introductions before loading the first
playable map. Normal progression shows the destination story. Save restores,
direct/developer loads and Tab navigation bypass stories. The entire HERZ
order, including selector entries, remains unchanged for save compatibility.

Layout uses the native 300-pixel text column at X=20 on 360x240 parchment.
The baseline starts at 5, advances 16 before each emitted line, and turns
the page after a baseline above 210. Each `+` adds six pixels. Glyph advances
come from the original `SCHRIFT0..2.AN2` frame widths and signed X offsets;
space advances eight pixels. `#` flushes a line, `=` supplies discretionary
hyphenation, `_` forces a new page, and `FEh` plus a selector positions the
original `TXTBILD.AN2` illustration alongside buffered text. CR becomes a
space, LF is ignored, and full-line localization comments are omitted.
Untaken `=` characters disappear; a taken one becomes `-`. Invalid assets,
missing sections/glyphs and unbreakable overlong words fail explicitly.

The host-driven `StoryBook` page freezes simulation; its visual clock/light
does not consume gameplay RNG. Page sounds retain normal sample variation.
Any fresh keyboard press advances, including Escape; held keys do not repeat
and presses during the turn are not queued. The host supplies unbound-key
edges through `InputHandler::WasAnyKeyPressed`; mapped-key edges also work.
The last-page press resumes gameplay with the normal transition input gate,
or finishes the game when the last page is the closed ending cover.
The closed cover automatically exits after five seconds, with a fresh key
allowing an earlier exit; the timer starts after the rigid cover lands.
Native effect **51** (`33h`, page presenter `0EF0:1552`) plays at the start
of each modern turn. The 1.2-second eased rotation and sound-start timing
are modern presentation choices, not a reconstruction of DOS frame timing.
Legacy `^`, `~`, backslash and `*digit` presentation/autorun/unlock
annotations are consumed without enabling DOS autorun or chapter gating.
FCh is the closing-cover marker (`0EF0:1946..1955`): it ends the text layout
with a separate original `BACKGR4.256`/`BACKGR4.PAL` cover. After level 95's
630-tick epilogue, section **95** now plays before returning to the main menu.
Music continues through the book and is stopped with the final cleanup.

DX11's game-local `BookScene` creates an otherwise empty scene, perspective
camera and warm flickering light from the right, shading the inward-facing
curl. At rest only the left page is visible;
the incoming right sheet curls around the spine onto it. The two-sided sheet
has 40 vertical strips with smooth per-vertex normals. The first half bends
the sheet into a semicylinder. The second half rolls that curl toward the
outer edge, progressively laying the new page flat behind it; the remaining
curled portion keeps its semicircular shape while its radius shrinks. The
landing uses a stronger nonlinear ease-out, matching the initial roll speed
and reaching zero speed and acceleration at the end of the 1.2-second turn.
Arc-length placement preserves sheet width, and fixed nonuniform UV samples
concentrate strips near the shrinking outer curl without sliding the text.
The spine stays pinned, the sheet stays above the underlying page, and both
endpoints are flat. Forty-nine eased poses
share one immutable GPU buffer and use existing model-position interpolation
between frames, so turning allocates no new GPU geometry. Normals are stored
per pose, using the renderer's native inward-facing convention.
Text and ornaments software-darken original parchment using the native
0..7 ink shades. Two registered texture objects are reused ping-pong;
composition/uploads occur only when their generation/page keys change,
and replacing a slot releases its old GPU runtime. The reverse side uses
the shared blank parchment. No core-renderer or shader additions are needed.
Only the closing cover uses a stiff four-corner quad with cached hinged
rotation poses; it never uses the rolling paper mesh. Its reverse is blank
parchment, and the closed book retains the same rigid mesh and cover artwork.
`StartEndingBookPreview` loads scene 95 but suppresses its cutscene, starting
on the final paper page as an optional inspection helper: press a key to close
the cover; it then exits automatically. DX11 normally starts with `StartMuseumIntro`.
The preview also supports deferred level loading.
Its standalone load explicitly starts non-looping `MUSIC1`, since scene 96
has not run to supply the track normally reused by scene 95. Ordinary
selector-102 music reuse still requires an already loaded track.

`LevelProgressionTests.cpp` lays out every authored level story, checks native
wrapping/paragraphs/hyphenation/comments and exercises new-game ordering,
page turns, Escape/held/unbound input, paused simulation, save bypass and
normal progression. WARP tests verify original-size ink alignment, visible
paper, intermediate poses, landing, flickering illumination, two-slot GPU
lifetime and wide/portrait framing.

### Chapter still images and screen fades

The castle is not selected by a hardcoded part number. HERZ entry **29** has
`LEVELS.INF` byte 103 = **80** and byte 102 = **26**. The introduction queue
retains that image after its story section, before the next playable map's
story. Native `0000:EA01..EA15` dispatches page 26 to `A41D(5,-1)`;
the image is `GRAFIK/BACKGR6.256` with its own palette. The former placeholder
`Presentation26` is now `CastleIntroduction`, with author approval.
The original still-image helper at `A41D..A4F0` derives a negative timeout
from load timing, adds 70 native ticks, and accepts a fresh key. The modern
presentation instead holds for five seconds or a fresh key. It maps the
360x480 double-scan image to the 360x240 logical canvas, just like menu art.
It does not curl, compose onto parchment, or play the paper-turn sample.

Interactive DX11 enables `GameContext::screenTransitionsEnabled`; headless
and native recovery drivers retain immediate flow by default. Core-owned
transitions hold the outgoing screen while fading out, apply the change
only at black, wait at black for deferred loading, and fade the destination in.
Book/level and chapter-image boundaries take **0.6 seconds per direction**;
inventory/menu boundaries take **0.15 seconds per direction**. The final
closed cover takes **4 seconds to fade out**, followed by the normal
**0.15-second main-menu fade-in**. Smoothstep
color interpolation reaches exact black/white endpoints. World simulation
freezes during fade-out and loading. Incoming gameplay executes one native
tick under a fully black mask, followed by object/scene/camera synchronization
and rendering, before fade-in advances. Gameplay and cutscene clocks then
run throughout fade-in, including automatic slope movement; fractional native
ticks are retained. Loading stalls do not become warm-up simulation time.
Book clocks and navigation remain frozen during transitions, and input
pressed during a fade is consumed rather than replayed. Gameplay-triggered
screen changes during fade-in are deferred until it finishes, not discarded.
Load failures still propagate
and clear the black mask; they are not converted into successful loads.
On death, the camera's native fall continues while the screen darkens over
**2.5 seconds** to RGB **(96,5,5)**, then fades to black over **1 second**.
The core cleans up the game at black and fades the menu in over **0.15 seconds**.
Ambient/music gain follows outgoing and incoming fades, including the complete
3.5-second death sequence; quick inventory/menu fades retain the current audio.
Gain multiplies the rain's indoor attenuation, without changing its low-pass,
restarting the voice or affecting sound-effect/underwater channels.

Destination environmental ambience starts only when gameplay is selected, not
while its book pages are shown. Presentation-only HERZ entries retain their own
music selectors: Part 1's entry 29 selects **120 / MUSIC20**, retained through
section 80 and the castle picture; the following park story is silent.
Returning from the museum, death or a finished part selects **MUSIC14 once**,
not the museum's looping **MUSIC1**. Native `0000:A67A..A688` guards against
reloading track 14 and calls `1E48:C379(14)`.
[Native audio selection evidence](screen-audio-evidence.txt), `0000:06AA..0709`,
confirms selectors 100/101 -> MUSIC1, 102 -> reuse, and 103..150 -> track
selector minus 100. MUSIC1's native loop point is **215000 PCM bytes/frames**
(`0x000347D8`, **19.501 seconds** at 11025 Hz): `1E48:C3C6..C3CC` writes
DS:`F6D2/F6D4`, and `1E48:BBD5..BBDF` restores the stream cursor there at the
endpoint. Selector 100 plays from zero and repeats after the steps/door opening.
In the modern museum intro, that section repeats only once, then stops rather
than relying on camera-path completion to terminate an infinite music loop.
Selector 101 copies that loop point into the initial cursor, then sets the loop
point to -1 (`0000:06CC..06E0`). Consequently scenes 91 and 96 both start
non-looping MUSIC1 at 19.501 seconds; 95 preserves 96's track. No MUSIC2 asset
is requested. DX11 uses distinct XAudio2 play/loop positions without trimming PCM.

The earlier fade-in visibility issue was not mask depth writing: scene-time freezing
left the camera-following player light at its initial position. First-person
view synchronization positions that light with zero elapsed time before
visibility collection, independently of the gameplay/scene tick.

Shared DX11 renderer `SetVignette(texture, tint)` / `RenderVignette(stats)`
is a final, reusable fullscreen RGB-multiplication pass, after world, weapons,
HUD, book and menus. A null texture means plain white. Exact white RGB
disables the pass completely, even with a nonwhite mask: no draw or mask
allocation occurs. Other values multiply destination RGB by sampled texture
RGB and tint; framebuffer alpha is preserved. The pass reuses the existing
textured-quad shaders, caches geometry, handles resizing and restores blend,
depth and rasterizer state. No HLSL or built-in shader regeneration is needed.
Core and real-audio ending tests cover fade timing, held-input gating, loading
and failure paths, book/level boundaries, death cleanup and the cover timeout.
WARP checks full-frame multiplication, textured masks, alpha preservation,
white no-op draw counts, native castle pixels and resizing.

### Part-1 coverage audit and modern defaults

The original `GRAFIK/HERZ.256` orders part 1 as **29, 30, 31, 32, 33,
36, 34, 35**. Entry 29 is a presentation selector; the first playable map is
**30**, the park. DX11 now starts through `StartNewGame(2)` rather than loading
training map 50 directly. This uses the normal HERZ selection and fresh-game
reset path. With the existing host cheat mode enabled, part-1 membership also
grants the collected-map flag after fresh loads and save restores, making the
normal corner map visible. Training/part 2 still require their map pickup;
part-1 weapon cheats remain disabled.

The eight formerly outstanding authored world-behavior handlers in the seven
playable maps are now recovered with the castle puzzles above, together with
runtime continuation 146. Native sky/moon visibility controllers remain
deliberately excluded. This is an authored-record coverage inventory, not a
claim that every possible configuration or runtime-generated behavior works.

`ShootArrows` (40) has an unimplemented fallback for other configurations, but
park slot 41 uses supported `generalPurpose1=11`; it is not an authored-map gap.
This list does not imply the remaining gameplay is complete: interactions,
held-tool state machines, runtime-generated variants and renderer effects are
separate coverage surfaces.

The park's bull, cows and held bucket are now recovered; see below. Moon remains
deliberately excluded. Additional confirmed part-1 gaps:

- **Foil (attack selector 23):** map 35 slot 79 supports pickup and its passive
  held-tool presentation. Hidden fires are revealed only within the projected
  sheet's conservative inner rectangle.
- **Other tools:** selector-6 metal poles, portable coffin, bones, mirror and
  vase are supported.
- **BookWithCode (252):** supported by the picture-only code-book modal above.
  Light sensors (94) are activated by mercury rays, not player contact.
- **Introduction:** HERZ entry 29 supplies story section 80 before map 30;
  it remains excluded from playable-map loading.
- **Part-1 outro:** completing map 35 plays the recorded crystal-ball ending
  in scene 91 before returning to the menu; see below.

The park's seven ordinary locked doors use lock IDs **1..7**, and its authored
keys have matching `itemValue` IDs **1..7**. Original-asset regressions exercise
pickup and unlocking from each of fourteen inventory slots, with all other
slots holding nonmatching keys. No key-ID matching defect was found; later
keys can still be unreachable because their containing puzzle is unimplemented.

The scythe's native poses and combat remain unchanged. DX11 lowers only its
first-person model by **8 DOS units**, retaining the complete VEKT67 2/2 asset.
GPU checks project the shaft's rear endpoint below the weapon viewport and
keep the blade tip inside it for both idle poses, the lowest projection center,
and walking-bob extrema.

### Part-1 crystal-ball ending (level 91)

Completing castle level 35 now loads scene 91, plays all 1,458 frames of
`LEVEL/DEMO7.KOO`, and finishes the part at the main menu. `DEMO10.KOO` is
byte-identical. This is recorded playback, not the timed-cutscene countdown
(scene 91's `LEVELS.INF` duration byte is zero). Scene 91's audio selector
101 selects non-looping `MUSIC1`; the native playback wrapper's argument 2
is not a music-file number.

Native `0000:C558` reads six-byte `(signed X, signed Z, heading byte, action)`
records. The heading byte selects twice that value in the 512-angle system.
Action `0x20` lowers target look height by 10 when above 50; `0x10` raises it
by 10 when below 130; `0x40` invokes ordinary interaction against the current
collision target. The modern playback runs one neutral gameplay tick, replays
these cues, then installs the recorded horizontal pose and target heading.
See [recorded action evidence](recorded-cutscene-actions-evidence.txt).
Other action bits are rejected explicitly rather than silently ignored.

DEMO7 contains four look-down cues, beginning at zero-based frame 962, taking
target look height from 110 to 70. Nineteen use cues begin at frame 1167.
They operate authored invisible switch **slot 34**, whose `itemValue=1`
activates group 1 and changes the skull from health **1001** to **1000**.
There is no invented elapsed-time activation trigger. Pausing and zero ticks
do not advance playback, live gameplay input is ignored, and batched updates
preserve every intermediate simulation/RNG/action step.

The central table is **slot 21**, `CrystalBallTableInCutScene` (211),
`VEKT71.3DA` animation/frame 1/1, at `(1000,-1,3499)`. Its sprite primitive
uses reserved texture slot **14**; the model has no embedded texture there.
`FACKEL6.AN2` supplies twenty 33-by-33 masks in a 4-by-5 animation. Their
palette indices 0..7 encode red-channel mask strength, so the existing
electricity sphere shader can use the original palette without a grayscale
override or a new shader.

Authored **slot 6** retains the FACKEL6 tracker parameters (`itemValue=6`,
target selector 2, period 2), but its behavior is disabled in OBJPOS91.
Fresh scene-91 object loading explicitly enables `TrackFireAnimation` on
this validated record before loading tracked-texture metadata. This is a
modern recovery normalization; the exact native initializer enabling that
marker has not been recovered. Save records are not rewritten. The DX11 host
synchronizes FACKEL6 to core-selected frames instead of independent render
timing.

**Slot 18** uses `ANIM14.AN2`, `SkullInCutScene` (212). Native
`10AC:D78E..D824` clears its opacity unless health equals 1000. When active,
it advances word 38 by `Random(ticks * velocityZ)`, masks the phase to 511,
and clamps `3 + signed_high_word(6 * Sine(phase))` to **0..5**. Its original
speed is 4. See [skull routine evidence](crystal-ball-playback-evidence.txt).
The presentation adapter maps inactive/zero opacity to fully invisible.
Existing placement-20 attachment resolution follows parent slot **21** and
one-based polygon **13**, putting the skull at the table's raised anchor
without altering its native coordinates or link words. Behavior 211 does
not require an additional per-frame table controller.

The VEKT71 asset profile tags its slot-14 draw as a generic
`DrawCallMaterial::m_distortedSphere` material. Unrelated sprites with similar
primitive bytes are not reclassified. Animated binding preserves its
alpha-pass classification, while auxiliary light sprites sharing the same
tracked texture retain their ordinary additive presentation.
DX11 captures the current scene and uses the
existing sphere helper, restoring shader/atlas/sampler/blend/depth state.
Transparent lenses retain world depth testing but do not write depth, so the
attached skull can subsequently blend over the ball. Mirror passes omit this
main-framebuffer lens; OpenGL explicitly reports the unsupported effect.

`timed-meteor-cutscene` now also exercises the original scene through the
complete recording, native switch activation, attachment, animated masks,
pulsing opacity, input isolation, pause, batching and final unload.
`level-progression` covers the new 35-to-91 request while preserving the
26-to-96 ending. WARP tests compare material-driven refraction with the
existing direct helper, test world-depth occlusion, render all twenty
original mask frames, and verify that the activated skull changes real
pixels after the refractive table pass.

### Native DS:D500 simulation gate: initialization and cutscene hypothesis

`field_D500` is an unresolved physical-simulation gate, not a confirmed
cutscene flag. A whole-file scan of the original executable for the literal
operand `D500` found 26 occurrences: the byte store at `0000:03B4` sets it
to **1**, and the other 25 are byte comparisons against zero. No direct
clear, toggle, or literal address-taking reference was found. Examining
neighboring flag operands also found no word store at `D4FF` overlapping
this byte. The nearby save-file read into `D4FB` is only one byte.

The alternate presentation/demo loop `0000:E589` does not assign D500;
it explicitly enables the separate `DS:04CD` gate at `E598` and continues
calling the player updater and object behaviors. Its application dispatcher
at `0000:E8C4` likewise has no direct D500 assignment. These observations do
not support a normal enter-cutscene/leave-cutscene toggle of D500 in this
executable.

Known consumers cover selected physical movement/collision paths,
temporary-object lifetime countdowns, buried-item handling and the unarmed
weapon updater. A retained development/debug switch is a plausible
interpretation, but its original purpose is not established. The static
literal-reference scan cannot exclude a computed-pointer/bulk write or
external runtime modification; no such disabling path has been recovered.
Do not rename it to a cutscene flag or infer cutscene policy from it.

Evidence: [initialization and alternate loop](physical-world-gate-evidence.txt),
[application dispatcher](ui-evidence.txt), and
[native save reads](savegame-format-evidence.txt).

### First-sewer dogs and krakens

The original first sewer is level 21: four dogs, eight kraken heads and
56 independently damageable tentacles. Six heads have seven tentacles;
the last two have six and eight. Each head's word 40 starts at its actual
surviving-arm count. These are reusable behaviors in
[EnemyBehaviors.cpp](Scaffold/EnemyBehaviors.cpp), not level-specific logic.

- `Dog` (68), dispatch `0000:25CA`, runs `10AC:93E9` once per tick.
  It recovers idle barking, alert/chase, collision-map-constrained 25-unit
  route planning, turning, leap/contact damage and the persistent death pose.
  `BonesToGrab` (83), `0000:299A`, pacifies the colliding dog using the
  existing idle-animation behavior. The separate `DogLeash` (69) behavior
  used in level 19 is documented below; level 21 does not contain it.
- `KrakenHead` (89), dispatch `0000:2B76`, calls `10AC:84AA` once per
  behavior update, using the native sine-modulated speed. Words 18/22
  store one-based destination tile indices, not X/Z velocities. The head
  follows clear neighboring surface selectors 0/1, prefers the dominant
  player-facing axis, bobs above terrain and inflicts close-range damage.
- `AttachableDamageObject` (88), dispatch `0000:2B63`, calls `10AC:8799`.
  Word 46 identifies the parent slot. Each live tentacle follows its
  parent's world position/yaw with its own orbital offset and animation.
  This is not placement-20 polygon anchoring or a combined monster mesh.
  The shared handler also preserves its other modes: colliding rotating
  blades, variable-speed animation and advancing orbital phase.
- The existing damage dispatcher gives every arm its own strength
  (10 in level 21). A lethal hit changes only that arm to health 2000,
  removes its collision, chooses corpse frame 5 and subtracts its word-40
  contribution from its own parent's surviving-arm count exactly once.
  Other arms retain their own damage state; there is no shared health pool.
  Below three surviving arms, an updating head takes 100 damage per
  update. Its original strength 150 therefore depletes in two updates.
  The head uses corpse frame 2; surviving arms then detect its depleted
  strength and enter their own death transitions. Dead parts settle
  toward the terrain and retain separate corpse objects.

The native head search loops forever if every neighboring tile is blocked.
The host instead reports this malformed/enclosed state explicitly after
checking all four directions. Navigation outside the native 50x40 surface
grid is likewise reported, rather than reading arbitrary DOS memory.

Evidence: [dispatch and bones](sewer-enemy-dispatch-evidence.txt),
[head/attachment/dog routines](sewer-enemy-routines-evidence.txt),
[dog route/gait/steering helpers](sewer-enemy-helpers-evidence.txt), and
[signed absolute-value helper](sewer-enemy-arithmetic-evidence.txt).
These are bounded linear disassemblies; unrelated trailing bytes are not
claimed as recovered code. The leash's Pascal floating-point sequences
were subsequently decoded with the level-19 recovery.

`sewer-enemies` tests dog states, tick batching, bones, all four attachment
modes, head navigation and explicit enclosed-tile failure. Original level-21
fixtures verify every parent/count link, independently damaged/killed arms,
head depletion and remaining-arm death. Each of the eight original heads
also runs 600 active motion updates with its own tentacles, followed by a
separate 300-frame full-gameplay fixture with no missing behavior handlers.

### Second-sewer scorpions and rotating machinery

Level 22's remaining authored behavior stubs are recovered:

- `Scorpion` (43), `0000:1E66..1E90`, calls the **same**
  `10AC:6567..6BB2` state machine as `SpiderLarge` (36). The scorpion
  wrapper supplies fixed displacement speed 2 and floor offset 0; the
  spider wrapper supplies `abs(velocityY)` and offset 10. Both now share
  one private implementation in
  [EnemyBehaviors.cpp](Scaffold/EnemyBehaviors.cpp), preserving the
  native random-call order, wall steering, body-mode movement gate,
  gait, contact retreat, release/fall states and corpse progression.
  The shared routine's projectile path also remains intact; all four
  authored level-22 scorpions have word 46 = -1, disabling that path.
  Their collision type is 36, so existing spider contact damage and
  weapon-hit/death setup apply. The death pose finishes after blend
  advances from -100 through 0 to 1, settling at terrain height rather
  than the spider's ten-unit offset.
- `RotatingMachineCenter` (140), `0000:3FE0..403B`, is implemented in
  [BehaviorHandlers.cpp](Scaffold/BehaviorHandlers.cpp). Only health
  1000 plays its configured positional sound (instance limit 1) and
  advances yaw by `velocityY*ticks` and pitch by `velocityX*ticks`,
  each masked to 0..511. This is one call per update, not a tick loop:
  even zero ticks request sound, without changing angles.
- Original center 10 and parts 11/12 begin in activation group 11
  (health 1011); center 13 and parts 14/15 begin in group 16 (health
  1016). The existing group activation path wakes each center together
  with its two parts. Both centers have yaw rate 2. Their attached
  mode-1 parts use radius 80, opposite phases and independent pitch
  rate 4, retaining their lethal collision-9 player contact. No renderer
  or special-case level logic is required.

Evidence: [wrapper and rotating center](sewer-second-dispatch-evidence.txt),
[scorpion call and loop](sewer-second-scorpion-call-evidence.txt),
[shared state machine](spider-large-evidence.txt), and
[spider wrapper for comparison](four-enemy-dispatch-evidence.txt).

`sewer-enemies` now verifies scorpion fixed speed/height, dormant gates,
material masking, blocked-object handling, contact damage and exact corpse
timing. Machinery tests cover signed rates/wrapping, dormant/dead gates,
zero-tick sound and per-source sound admission. Original level-22 fixtures
activate both machine groups and verify all four orbiting parts, lethal
contact and all four scorpion deaths. Both sewers run 300 full gameplay
frames without missing handlers, with level-22 machinery activated during
the run. Existing enemy batching tests also include scorpions and continue
to cover unchanged spider behavior and projectile-allocation aliasing.

### Sewer tentacle contact damage

The native player-contact cascade at `0000:DB36..DB42` routes collision
88 (`AttachableDamageObject`) to the same direct-damage branch as
rats/snakes (13) and flies (16). `PlayerInteraction.cpp` now includes
that selector, retaining `HandleDamageObjectContact`'s authored byte-52
damage, player-life suppression/clamping and hit-effect behavior.
No interaction key is required; continued overlap can hurt again on
the next update. Head proximity damage and machinery collision 9 remain
separate.

The original assets make an important distinction: all **56 level-21
tentacles have damage byte 0**, whereas all **35 level-22 tentacles have
damage byte 1**. Thus this fix makes the second sewer's tentacles hurt;
it deliberately does not make the first sewer's harmless tentacles hurt.
[RatSnakeTests.cpp](Scaffold/RatSnakeTests.cpp) covers all 256 damage-byte
values, suppression/depletion and collision gates, plus all 91 original
tentacles, 34 rats/snakes and two flies across the audited levels.

### Timed meteor cutscene after the swamp

The HERZ sequence is **24 -> 97 -> 25**. Level 97 uses the ordinary level
loader and a **timed, behavior-driven camera**, not a KOO recording.
`LEVELS.INF` byte 104 is 20. Native `0000:07E0..07E8` multiplies this byte
by 35 and stores the result in player word 34 (`itemValue`). After world
simulation, `0000:C9E0..CA18` discards keyboard events and approaches zero
by the behavior tick count; reaching zero calls `CE0F`, the normal level-end
routine. Thus the original scene lasts **700 ticks**, not 498 frames.

The previous implementation incorrectly bound `DEMO6.KOO` to this scene.
Its header byte 96 really selects **asset level 96**: `E589` adds one to
make a native level ordinal, but disables HERZ remapping, and `0427`
subtracts one again at `04E4..0508` before loading resources. The KOO
alignment itself was correct: three header bytes and six bytes per frame.
Its recorded X/Z movement belongs to a different presentation. It must not
be applied to meteor level 97; automatic KOO playback is not currently exposed
by GameCore.

`Scaffold/Cutscene.cpp` retains the ordinary authored spawn:
eye position **(1750, -111, 3250)**. Neutral input leaves this camera stationary
on the windmill while meteor behavior supplies target heading and look height.
The normal controller uses **six-unit** heading smoothing (`E3B0`), rather
than the alternate demo loop's two-unit smoothing. Every intermediate world
update runs at the existing 33 Hz application clock, including during catch-up.
Timer expiration calls `EndLevel()` and discards leftover catch-up work rather
than ticking level 25.

Inventory, held weapon, map/gold overlays, health meters and item previews
remain hidden or disabled. Modern menu pausing/resuming retains the timer.
Saving during playback remains disabled, and native level-97 save loading
remains explicitly unsupported. The countdown is a native player-record word,
not an absent KOO cursor; no save-format extension was introduced.

**Meteor (135), `0000:3C8B`:** original slot 2 starts at `(4030,1730,12184)`
with velocity `(-10,-7,-33)`. Every dispatch moves by velocity * behavior ticks,
sets vertical collision radius 200, emits a fully initialized smoke particle
ten velocity steps behind it (scale 80..159, no upward velocity), targets look
height 300 and aims toward the meteor. Outside X=0..5000/Z=0..4000 it uses
floor -500 and sound 60; inside it uses terrain height and sound 65. It adds
25 randomized lighting-cache contributions. Below floor it becomes hidden,
stops, selects render table 16 and requests sounds 32/25. DX11's replacement
for the DOS table flash uses the existing `OnLightFlash` presentation hook.
The native horizon target remains 300. Its former perspective approximation
pitched up by about 62 degrees, missing the meteor. The camera snapshot now
supplies the meteor's actual rise/run as a presentation-only elevation override,
retaining native horizontal heading smoothing, player state and timed flow.
The modern tile visibility pass treats bounds wholly outside the physical
grid as unclassified rather than invisible. The original starting meteor
therefore remains visible before entering map coverage, while ordinary
camera-frustum and depth culling still apply; no native actor coordinates change.

**MeteorImpact (136), `0000:3E89` -> `10AC:B5F4`:** the impact aftermath accumulates
word 36 and advances word 46 while elapsed > byte 52, subtracting byte 52 + 1
each time. Its ten-frame SCHUSS1 animation updates native bank 6, animation 3
(model texture slot 15). The renderer binds that animation and consumes the
core's tracked frame instead of advancing it independently. Each dispatch also
uses the native collision-list helper and applies one damage through the
existing general damage handler.

**DormantMeteorDebris (137) / MeteorFireWave (138):** `0000:3E9C` refreshes health to `Random(50)+70`
on every dispatch. The 43 authored level-97 records (slots 35..77) are hidden
debris with collision type 138 and word 46 = 41. Damage activates the existing
FlyingArrow handler, not selector 138. `0000:3EB8` moves all three coordinates
by velocity * ticks with word wrapping, requests sound 22 at full volume,
and with probability 1/5 creates smoke at `(x,y,z-10)`, radius 20, rise 2,
placement 130. A next-step collision-map bit 8 kills it; otherwise
`10AC:B2C8` replaces surface selector 0 with the whole byte 29, clearing
the upper lighting bits. The helper rejects outside native cells rather
than clamping and leaves other selectors, floor models and collision data intact.

The native tile renderer (`0000:5DFB..5E93`) does **not** select a new mesh:
surface 29 supplies render-table argument 80 from DS:0472; 30/31 supply 15.
The modern renderer reuses its burning-model tint/fire overlay for 29 and
charred/oil tint for 30/31, including saved geometry and live surface updates.
Static model/GPU buffers are retained; changed upper bits refresh the lightmap.
These remain RGB/fire-shader approximations of DOS indexed-color rendering.
The activation chain is authored separately: level-97 slots 5..34 start
with behavior 0, health 1000, collision type 138, word 46 = 138 and hidden
display. All thirty share `(1050,-329,2150)` with radial X/Z velocities
and zero Y velocity. MeteorImpact's collision-list damage activates these
through the existing damage helper, revealing their sprites and assigning
behavior 138. Slots 35..77 independently become FlyingArrow debris.
The original-fixture test verifies all thirty wave activations and 250 actual
selector-0 -> 29 terrain writes. No modern radial spawn or speculative
137 -> 138 transition is introduced.

Evidence: `cutscene-path-evidence.txt`, `cutscene-runtime-evidence.txt`,
`cutscene-camera-evidence.txt`, `cutscene-impact-evidence.txt`,
`cutscene-crater-evidence.txt`, `cutscene-palette-evidence.txt`,
`cutscene-start-evidence.txt`, `cutscene-script-evidence.txt`,
`meteor-fire-spread-evidence.txt` and
`weapon-selection-tail-evidence.txt`; the established
`flame-binding-evidence.txt` identifies tracked texture bank/slot addressing.
`Scaffold/CutsceneTests.cpp` verifies the original stationary windmill eye
position throughout all 699 pre-expiry ticks, meteor-driven heading,
six-unit stepping, the 700-tick timer, zero-tick frames, input suppression,
33 Hz timing, pause/load cleanup, save policy, batched simulation/RNG,
the original meteor trail/impact, aftermath timing and actual 24 -> 97 -> 25
progression with carried inventory and gold. Its host rejects all KOO reads.

### Level 23 mine behaviors

The positive-health original `OBJPOS23.DAT` records contain nine behavior
types recovered in the mine implementation (all now execute):

| Selector | Behavior | Original slots |
|---|---|---|
| 27 | VerticalConcreteSlab | 29 |
| 52 | RopeSwitch | 40 |
| 78 | Lorry | 50 |
| 119 | BurriedVerticalDoor | 10 |
| 122 | DirtFromAbove | 16 |
| 123 | DirtFromAboveShutter | 18 |
| 124 | CeilingConcreteSlab | 21, 25 |
| 126 | CeilingConcreteSlabStake | 22, 24 |
| 164 | RotatingBlades | 102, 103 |

These are twelve objects, not twelve distinct behaviors.
[Dispatch evidence](mine-dispatch-evidence.txt),
[support/cart/blade evidence](mine-support-evidence.txt) and
[fixed-point movement evidence](mine-cart-movement-evidence.txt) provide
the native routines behind the implementation:

- **Vertical slab (27):** word 38 accelerates its signed word-34 accumulator;
  roll is `128 - word34/200`. It writes a three-pixel barrier value 16,
  then value 2 and its landing sound when roll becomes negative. Existing
  collision-26 damage releases its word-36 limit. Map writes use the
  upload-dirty helpers.
- **Rope (52):** advances its sine phase by velocityX times behavior ticks,
  maps it to word 42 around 50, and overrides that value to zero while
  contacted. Its existing generic collision-4 switch remains in use.
- **Buried exit (119):** waits for the linked object's *behavior*, not
  health, to become zero; then installs Teleporter (120), mask 3 and
  word 40 = 100. Digging the original linked earth therefore exposes
  the existing teleporter path.
- **Dirt (122):** only starts at health exactly 1000, falls with signed
  half-velocity steps, changes placement near the camera and applies
  authored word-44 damage to overlapping objects. Landing disables
  collision before collecting contacts, clears its sound and eventually
  caps morph at 100 and retires the behavior.
- **Shutter (123):** the same health gate precedes its damped target-roll
  oscillator. Its signed half-steps are preserved: the original -128
  target settles with velocity one, so its harmless active behavior is
  not forcibly retired.
- **Ceiling slab (124):** changes to its authored itemValue behavior
  (122) once support collision disappears. **Stake (126)** instead
  releases when word 44 becomes negative or the player overlaps it;
  it does *not* perform the slab's support check. Both honor DS:D500.
- **Blades (164):** rotate by velocityZ times behavior ticks and derive
  speed from the change in native Manhattan player distance, clamped
  to 1..100. Contact applies `-29491 * speed * speed` to player life.
  Collision 103 also uses the shared direct-contact damage-byte route,
  with suppression, clamping and death handled centrally.

**Lorry (78) includes the complete separate movement path**, not just
registration. Enter boards state 0; Enter while rolling sets brake morph
100 and plays the authored sound. The registered cart advances on
**player-frame ticks**, independently of object behavior ticks:
speed approaches 4000 (or 1500 while braking) by 60, preserving native
8-bit X/Z movement fractions. The camera follows cart position plus
player body height. Track fires receive `DamageObject(-1)`; collision-9
obstacles are removed through lifecycle hooks and start the crash.
Crash states 2/3 apply gravity, halve speed on landing, select frame 3,
roll to 256 and finally clear behavior/collision and release the player.
Rolling and landing sounds preserve their native source/instance limits.

Modern integration validates linked/vehicle slots rather than indexing
outside the object array. The transient DS:05CC vehicle registration is
rebuilt from positive-health Lorry records with positive word 46 after
fresh/save loading; this does not rewrite saved object records or add
fields to the original save format.

[MineTests.cpp](Scaffold/MineTests.cpp) audits all live original mine
selectors and tests all twelve recovered objects, native arithmetic and
gates, original support collapse/dirt/shutter/digging chains, both blade
damage paths, boarding/braking, frame-clock batching, fire extinguishing,
crash/lifecycle completion and exact saved-cart continuation.

**Fireplace texture tracking is restored.** There is no additional
live unknown behavior selector corresponding to it in this table. The
two authored TrackFireAnimation (202) markers, slots 4 and 101, both
select FACKEL1 and bank-6 destinations 1 and 2 (renderer slots 13 and 14),
with periods 2 and 3. The native
[source loader](fire-animation-source-loader-evidence.txt) confirms that
the FACKEL metadata array is indexed by the one-based filename number;
these are not secretly FACKEL2 markers.

Level 23 additionally loads ANIM8 into sprite bank 3 and static TUR23/24
into texture slots 13/14. These assignments alone do not prove which is
the fireplace source or destination. The renderer previously only bound
tracked animations to materials with a null texture. At the author's
request it now also replaces already-resolved model textures when their
slot has a registered animation. `DrawCallMaterial::m_textureSlotSource`
keeps model/sprite slots separate from flat level-texture slots: walls,
floors (including mutable variants) and ceilings retain their static TUR
textures even when their numeric slots match a tracker. Registering a marker rechecks existing
scene instances, so geometry-before-marker and marker-before-geometry
loading both work. Unregistered static slots and shared asset materials
remain unchanged; the marker retains its existing additive/non-additive
policy. Regression tests use level 23's original markers and static
textures, selected frames, material refreshes, removal and converted
terrain. Batching preserves the source namespace, and stale animation
bindings cannot overwrite a refreshed level-texture material.

The author confirmed in-game that this restores the missing fireplace
animation. The cause was the renderer binding gap, not a missing behavior
or source asset. Native sprite bank 6 and ordinary texture slots must
still not be assumed equivalent solely from their numeric indices.

### Level 19 church bell: PeriodicGlobalSound (158)

The author identified behavior 158 as the church bell. It is now named
`PeriodicGlobalSound` in both core and renderer enums, retaining numeric
value 158. It is not tree animation or a gameplay trigger. Its complete
`0000:4738..4779` case adds the behavior tick count to word 34, compares
that signed counter against signed word 36, and, strictly above the limit,
resets the counter to zero and requests the effect in byte 5. The call
uses `GetSoundVolume(0)` (255), the object slot as source and instance
limit 1. It does not use position-based attenuation, move the object,
change collision state or activate anything. Overshoot is discarded;
there is at most one request per update.

The only authored instance is level 19 slot 42: counter 1921, limit
2000, sound effect **0**. At single-tick updates its first request is
after 80 ticks, then every 2001 ticks. Native effect resolution
`1E48:D086` maps out-of-range effect 0 to sample 0, and playback
`1E48:D15C` rejects that sample, so this serialized zero-effect configuration
would not produce sound. A separate initialization override has not been traced.
Its assignment to scenery does not imply an animation responsibility.

Evidence: [complete case](behavior-158-evidence.txt) and
[effect resolution/playback guards](sound-evidence.txt).
The C++ handler now implements the timer, preserving the authored zero-effect
no-op. The shared sound API also accepts zero as the no-sound sentinel,
returning `NoSample` without variant RNG or backend access; nonzero effects
retain normal API validation.

### Levels 19 and 20: digging, leash, ghosts and conditional pickups

The remaining gameplay selectors in these levels are implemented in the
general behavior handlers and [EnemyBehaviors.cpp](Scaffold/EnemyBehaviors.cpp).
`Moon` (100) and `UnderwaterColorAnim` (104) intentionally remain outside this
recovery: their presentation is already provided by the level loader.

- `DiggableGround` (63), `0000:2516` / `10AC:9117`, sets collision type 63
  and mask 131, initializes a zero byte-52 increment to 21, and moves blend
  toward accumulated word-34 progress by `4*ticks`. At blend >= 100 it
  clamps to 100 and clears behavior and collision mask, retaining the object.
  The existing damage dispatcher accepts precisely damage amount 5, adds
  byte 52 to progress, plays effect 54 and applies shovel recoil when the
  shovel is selected. The four original sites use increment 23, requiring
  five hits. There is no invented shovel-only gate on the native damage
  response.
- `Buried` (64), `0000:2529` / `10AC:AEE0`, runs only in native body mode
  (`field_D500`). It queries collision before changing presentation, using
  velocity Y as its reveal threshold (default 100). A selected dig site
  hides the item, preserving its display byte in word 46 and using mask
  128. On later updates, a site at/above the threshold clears that mask.
  No selected object restores the saved display, mask 1 and ordinary
  behavior. A selected non-dig object does not reveal the item. These
  rules cover all ten authored buried objects, not just the two keys.
- Level-19 presentation leaves the four digging sites (slots 67/68/76/77)
  at geometric depth: biasing the holes makes them show through fences.
  Only their ten buried contents (69/70/78/79/80/81/86/88/93/94) receive
  a small 10-DOS-unit material offset against the uncut terrain.
  Level/slot/model/pose guards keep this local; it persists after digging and
  burial behaviors clear, without changing coordinates, collisions or saves.
  The deeper key in slot 86 receives a renderer-only 20-DOS-unit lift of
  its origin to the hole's surface, just 3 DOS units above ground. Its depth
  offset remains 10 units; bounding-box clearance must not set its height.
  The height correction is recomputed from the native position, never
  accumulated, and leaves pickup/collision coordinates and saves unchanged.
  Hidden contents remain hidden. GPU tests render all four original groups
  against actual ground geometry, compare visibility with presentation corrections removed,
  and verify that both keys contribute visible pixels, including the second
  key at 10/25/45/75-degree viewing angles.
- `DogLeash` (69), `0000:25FE` / `10AC:984B`, links the dog through word 34
  (original leash 96 links dog 90). For an active dog it computes wrapped
  X/Z displacement, heading and Euclidean distance using Pascal Real48
  rounding. The embedded float32 constants at `10AC:9843` and `9847` are
  85 (`00 00 AA 42`) and 100 (`00 00 C8 42`). Above distance 85 the dog's
  destination coordinates move toward the anchor by 20 and its temporary
  route override becomes 12. Leash blend stores nearest-even rounded
  distance capped at 100. This runs once per update, including zero ticks.
  The dog corpse switches the leash's second frame to 3; once the dog's
  behavior finishes, the leash finishes too. Invalid linked slots are
  reported instead of reading arbitrary memory.
- `Ghost` (72), `0000:2669` / `10AC:9F31`, runs once per tick at health
  1000. It bobs above terrain, leads player movement by half of the player
  X/Z step, and switches between chase, clockwise/counterclockwise orbit,
  waiting and frozen modes. Cached distance selects next-tick speeds
  4/2/1 at inclusive thresholds 60/100. Word 46 approaches 100 strictly
  inside distance 70..180, otherwise zero; normal blend is its unsigned
  value divided by eight. Visible ghosts inside distance 90 drain
  `4*29491` signed 16.16 player life through the shared life-delta API.
  Collision-map movement preserves the native sequential X/Z probes and
  mask 0x38; ending inside a wall removes the ghost.
- `LightRayKillsGhost` (73), `0000:2697`, contributes 250 through the shared
  lighting cache. Its authored collision type 73/mask 64 is independently
  selected by the ghost's temporary mask-64 query. It does not kill nearby
  ghosts by distance or by scanning the world. The ghost then plays effect
  59, freezes and dissolves, spawns five separately allocated `SmokeFading`
  fragments, and completes its own fade. Signed shifts, random-call order,
  fragment lifetimes/frames and fallback-slot source aliasing are retained.
  All deletion/replacement uses the existing object lifecycle APIs.
- `TriggerObject` (205), `0000:4F84..4FE5`, is a one-time pickup filter.
  A weapon is removed if its indexed inventory-slot word is positive;
  ammo is removed when its indexed signed amount reaches word 40.
  Otherwise it clears its own behavior and leaves an ordinary pickup.
  Original level-20 crossbow slot 26 uses weapon index 3; ammo slot 45
  uses the same index with threshold 6. Invalid indices are reported.

Evidence: [dispatch wrappers and pickup filter](level-nineteen-twenty-dispatch-evidence.txt),
[dig/buried/leash/ghost routines](level-nineteen-twenty-routines-evidence.txt),
and [floating-point square root and map predicate](level-nineteen-twenty-support-evidence.txt).
Pascal floating-point emulator interrupts must not be interpreted as the
linear disassembler's apparent unrelated integer instructions.

`level-nineteen-twenty` tests digging/reveal/pickup, the body-mode gate and
burial query order, leash boundaries, bell timing/zero effects, both pickup
filters, ghost motion/damage/dormancy, complete light death and five
fragments, tick batching and full-world fallback aliasing. Original assets
verify digging up and collecting the level-19 key and 300 full gameplay
frames in each level, activating level-20 ghost group 40 during the run.
Only the two explicitly loader-owned presentation selectors are excluded
from the missing-handler assertion.

### Cave levels 17 and 18

The original live `OBJPOS17.DAT` and `OBJPOS18.DAT` selectors, including the
anaconda entrance trigger and spawned fire-jet projectiles, now run without
unimplemented handlers. The missing pieces were:

| Level | Previously missing | Native implementation |
|---|---|---|
| 17 | Shark contact damage | Collision 65 uses byte 52 times signed 16.16 life delta -29491; the shark's existing attack animation controls whether its collision mask is active. |
| 17 | Gorilla physical contact | Collision 35 stops the enemy's X/Z velocity and repels the player one unit on each overlapping axis per movement substep. |
| 18 | Indoor bat and anaconda contact damage | Collisions 14, 33 and 34 use that same direct-contact response, without Enter. |
| 18 | Lift behavior and player support | Selector/collision 76 raises an occupied lift by one unit per behavior tick, lowers an empty lift by two, clamps to terrain, and centers/carries the player with grounded support. |
| 18 | Electricity pedestal | Selector 77 charges only selected weapon 7 within Manhattan distance 80..120, adds `2*ticks+2` below charge 360, then invokes the ordinary electricity attack/beam. The limit test precedes the addition; temporary overshoot is native. Physical contact with collision 77 inflicts byte-52 shock damage per movement substep. |
| 18 | Fire jets and their projectile dependency | Selector 81 counts down word 36, emits on odd phases at/below word 44, and reloads from word 34. Factory variant 7 uses byte 52 as speed; the resulting `FlyingArrow` flame has native growth, upward acceleration, fade/frame transition, expiry, and one-shot contact damage. |
| 18 | Anaconda head, body and death state | Selectors 85/86 implement head steering, terrain-relative pitch, hit recoil, linked segment following and death propagation. Selector 87 is now named `AnacondaHeadDying` (numeric value unchanged). |

These are reusable object behaviors, not level-specific logic.
Implementation: [BehaviorHandlers.cpp](Scaffold/BehaviorHandlers.cpp), shared emitter
factory in [GameContext.cpp](Scaffold/GameContext.cpp), flame updates
in [EnemyBehaviors.cpp](Scaffold/EnemyBehaviors.cpp), and the existing player
movement/contact paths. No cave-specific renderer workaround is needed.

The authored anaconda is head slot 11 followed by slots
36, 37, 49, 50, 51, 56, 57, 58, 59, 60. Each segment's word 46 points to its
predecessor, not necessarily the preceding numeric slot. Original trigger 61
activates health group 1010. A live segment copies predecessor health after
following; health 2000 disables contact and settles the corpse. Head motion and
tail following use the native DS:D500 body-mode gate, not the unrelated map
collision switch. All continuation state remains in native object/save fields.

Evidence:
[dispatcher](cave-dispatch-evidence.txt),
[head/tail and shared helpers](cave-helpers-evidence.txt),
[death, projectile initialization and view helpers](cave-support-evidence.txt),
[complete fire recipe](cave-flame-evidence.txt),
[projectile updates](cave-projectile-evidence.txt), and
[player contacts/lift support](player-collision-evidence.txt), plus
[pedestal shock/gorilla repulsion](cave-contact-support-evidence.txt).
The tail's embedded extended-precision constant at `10AC:8192` is 2.56;
the emulator interrupt sequence multiplies blend phase by it before rounding
to an integer sine-table angle.

`cave-levels` uses both original levels for full gameplay ticks and checks the
activated anaconda encounter, contact damage, lift riding/return, recharge
boundaries and beam cost, pedestal shock, gorilla repulsion,
fire cadence/projectile lifecycle, chain death and
native SPL continuation (with an equal RNG stream). Adjacent bridge support,
crab/gorilla/spider behavior and cave-17 shark motion retain their existing
focused regression suites.

### Witch shop (level 90)

All live behavior selectors in original `OBJPOS90.DAT` now have recovered
implementations. Evidence:
[witch dispatcher/head](witch-level-evidence.txt),
[head/transaction helpers](witch-shop-helpers-evidence.txt),
[tracked texture frame normalization](witch-texture-decoder-evidence.txt),
[shop update](flame-tracking-evidence.txt), and
[player collision branches](player-collision-evidence.txt).

- `BuyItem` (208, `10AC:D3A3`) is a **proxy**, not the item itself.
  Word 34 links another world slot; word 46 is its signed gold price;
  word 36 indexes `LEVEL/BEZEICH.TXT`. Byte 52 optionally hides a unique
  weapon already present in `weaponInventorySlots`. Hide the proxy when
  its linked stock no longer has health 1000, and restrict its collision
  mask by the native view-angle sectors (0..3 and 29..31).
- Collision 17 calls `0EF0:0994` before recursively performing the linked
  item's ordinary interaction. Positive prices are deducted immediately;
  nonpositive prices are free. The linked collision mask becomes 255.
  `09BE` removes the proxy **even when the inventory is full**; in that
  case the paid-for stock remains available in the world. Stacking,
  ammunition, poison and duplicate-weapon handling reuse ordinary pickups.
  The port additionally reports insufficient funds with the localized
  `shop_insufficient_gold` message (English: `Not enough gold`);
  the native affordability helper itself only returns false.
- `WitchHead` (207, `10AC:CF64..D1D8`) tracks the player when its nodding
  pose permits rotation, tilts toward any selected contact, and randomly
  runs its blink/morph cycle. Native selection formats the first `=`
  in its description with the price and plays its original byte-5 sample
  at full volume, source 514, limit 1. The DOS format preserves physical
  blank lines in `BEZEICH.TXT`, a leading metadata character, and a
  50-character description limit. The modern port instead resolves
  `item_XX` from the same one-based object word 36, substitutes `{price}`
  from JSON, and allows longer text without the DOS style prefix/length
  restriction; sound and cooldown behavior are unchanged.
  Word 40 becomes 40 on description;
  it only counts down while the proxy's Manhattan player distance exceeds
  50, preventing speech from repeatedly restarting while selecting it.
- Behavior 209 is now `WitchMouthAnimation`, not another fire emitter:
  **`FACKEL7.AN2` contains five mouth frames**. It chooses randomized phases
  during bottom-anchored speech, otherwise phase 1, and reuses the tracked
  texture helper of behavior 202. Native elapsed/period/remainder words
  and one-based frame wrapping are retained. The renderer binds reserved
  slot 13 non-additively and uses core-produced frames, not an independent
  always-talking animation. `IsBottomUserMessageActive()` lets the host
  expose the relevant message state while retaining ownership of prompts.
- Behavior 206 is now `ForceWeaponSelection`; it assigns both requested
  and selected weapon bytes from word 34. In the witch room this is
  `WeaponType::ShopGold` (10), not an ordinary weapon:
  [native weapon branch](weapon-sequence-evidence.txt) `0000:C41D..C479`
  sets the phase to 100 and draws the gold counter instead of a weapon.
  The port displays a top-left `Gold: <balance>` text HUD (rather than
  reproducing the native bitmap backing), suppresses attacks, and never
  sends selector 10 to the first-person weapon renderer.
- `UnderwaterPlants` (54) is also used for the witch petting the dog
  (identified by the author, not inferred from the animation code):
  sine-weighted morphs, a signed phase advancing by velocity X, and a
  nonrepeating random target allowed by the word-34 mask.
- The arm (slot 14, behavior 54) and dog (slot 15, `IdleAnimation` 15)
  use **render placement 20**, not their stored editor positions.
  Word 46 names parent slot 9; word 40 names the parent's one-based
  **polygon**, not a vertex. Body polygons 30 and 31 are type-9 links
  to vertices 31 and 34. Native `0000:5301..53AB` patches the polygon's
  last byte with the child slot; `1E48:8133..827D` draws that child at
  the transformed parent vertex and adds child velocity Y to parent yaw.
  See [native attachment evidence](witch-model-attachments-evidence.txt).
  `GetObjectRenderState` resolves these poses from current parent geometry
  without modifying native world/save coordinates. Hosts must compare
  this resolved state, so parent-only movement refreshes children too.
- The mouth quad lies slightly **behind** the base face. Native painter
  ordering overlays it; modern depth testing previously hid it despite
  a correctly bound texture. The general authored per-primitive sorting
  priority now supplies its depth bias, with a head-only `VEKT68.3DA`
  animation-1 profile of 0.5 DOS units per priority step; the temporary half-DOS-unit mouth
  material offset is no longer needed. See
  [primitive priority recovery](Findings.md#per-primitive-painter-sorting-bias).
  Regenerate embedded DX11
  shader bytecode after changing the shader, as described in
  [the generator instructions](../NewRenderer/GenerateBuiltInCpps/readme.md).
- `CurtainOpens` (134) interpolates word 42 toward signed word 36, stepping
  by word 40 times behavior ticks. Collision 11 automatically clears the
  mask, copies velocity Z into the rate, and requests the authored sound
  with native random attenuation. No interaction key is required and the
  cleared mask prevents repeated triggering. Both original curtains end
  at morph weight 95.

`WitchLevelTests.cpp` exercises every live original behavior, all ten
offerings, insufficient/exact/free purchases, full/stacked inventory,
duplicate blades, fireball ammunition, ownership suppression, localized
speech and sample routing, distance-gated cooldown, both curtains,
dog-petting/head/mouth animation and native save continuation. WARP tests
load the original witch head and confirm its actual slot-13 material
tracks selected mouth frames and remains opaque through pose refreshes.
They also render the complete room with normal visibility/depth: removing
the resolved arm or dog changes over 1,700 pixels each, both morphs visibly
animate, and switching mouth frames in the speaking head pose changes 35
pixels. Disabling only its authored GPU primitive priority reproduces zero changed mouth
pixels. Core tests check linkage, parent transforms/movement, dead-parent
suppression, and unchanged native save bytes after pose resolution.

### Third-part push contacts, crabs and oil

[Dispatcher evidence](crab-oil-dispatch-evidence.txt) and
[helper evidence](crab-oil-helper-evidence.txt) recover crab behavior 66 at
`0000:256E -> 10AC:3BBD`, oil behavior 125 at `0000:38B5 -> 10AC:9DE1`,
and player radial separation at `0000:D2D9..D4F1`.
[Support evidence](crab-oil-support-evidence.txt) includes crab 8.8 movement
and oil's all-contact collector. These are now implemented in
[BehaviorHandlers.cpp](Scaffold/BehaviorHandlers.cpp),
[GameContext.cpp](Scaffold/GameContext.cpp) and
[PlayerInteraction.cpp](Scaffold/PlayerInteraction.cpp).

- PushPlayer (collision 9) and TriggerDebris (collision 70) share radial
  separation during controller steps: radius is
  `((3*(playerRadius+objectRadius)) arithmetic-shifted right 1)+5`.
  Only expanded live, mask-compatible contacts enter this branch.
  Normalize the X/Z offset and round scaled coordinates to nearest/even,
  matching the recovered x87 conversion; coincident centers use distance 1
  without inventing a direction. Resolve walls with step 2/mask `18h`.
  As with ordinary movement, bound native unbounded wall retries and reject
  unresolved positions. Damage factors above 1 apply `-29491*factor`;
  residual collision-9 contacts with any nonzero factor deplete player life.
  Host damage suppression/cheats remain authoritative. Level 10's two
  authored push colliders have factor 0.
- Crabs run only at health exactly 1000. Each tick snaps Y to terrain,
  independently randomizes speed (1/30, range 60..259), stops (1/50), and
  perturbs yaw (1/20, signed radius 20). Clamped-sine displacement is 8.8
  fixed point, with unsigned X/Z fractional remainders in velocityX/Z.
  Probe 30 units along each movement sign: `(mapPixel & 63)` must equal
  the low byte of generalPurpose1. Otherwise turn `11*sign(speed)` without
  moving. Animation advances by signed `speed/20`, modulo 200.
  Enabled contacts kill via DamageObject(1) when absolute forward speed
  exceeds 1; slower contacts use the damage factor and hit feedback.
  Level 12's three original crabs retain mask 0/material 1.
- Oil's helper runs only for display 41..114, after the existing shared
  burning prefix. Add `Random(40)` corner light, increment age toward 100
  by `Random(2)`, set damage to `5-age/20` unless an authored factor is >=7,
  and warm the display by one when `Random(5)<2`.
  Collect overlapping objects **before** shrinking radius below 31 to
  `(110-age)/4`. The native collector uses DS:D500, includes slot 165,
  and does not use the separate object-collision gate.
  Damage overlapping vector objects by 200 and ignite them at display 120
  if their display is below 20 or invisible, excluding Weapon collision 21.
  Burnout display 22 destroys oil through SetObjectHealth.
  Existing fireball/activation ignition, shared burning sound and player
  damage remain shared paths. The native oil helper emits light, not
  additional flame-particle objects.

[ThirdPartBehaviorTests.cpp](Scaffold/ThirdPartBehaviorTests.cpp) checks
radial/camera/wall/cheat behavior, seeded byte-exact crab updates, contact
responses, oil thresholds/spreading/burnout and every corresponding original
level-10/12/13 object. Renderer wall removal is implemented as described below;
PictureMap interactions are implemented by the modal flow described below.

### Level-15 arrow emitters and floor spears

`ShootArrows` (40, `0000:1E07` -> `10AC:8A15`) and
`SpearOnGroundTrap` (44, `0000:1E98` -> `10AC:8AD3`) are now implemented,
including the original level-15 slot-3 emitter and all six floor-spear records.
The recovered shared projectile initializer and latched player-contact damage
live in [GameContext.cpp](Scaffold/GameContext.cpp), not renderer-side simulation.
The emitted ordinary `FlyingArrow` path is implemented alongside the existing
dragon-debris variant. The shared emitter's fountain variant is covered too;
unsupported synthetic selectors remain explicit failures rather than silently
spawning a guessed projectile.

See [dispatch evidence](level-fifteen-traps-evidence.txt),
[spawn evidence](level-fifteen-trap-spawn-evidence.txt), and
[helper evidence](level-fifteen-trap-helpers-evidence.txt).
`level-fifteen-traps` tests original fixtures, emitter/projectile execution and
floor-spear contact alongside the existing dragon, enemy, damage and particle
regressions.

### Level-16/17 outdoor and cave behaviors

The authored `Frog` (12), `BatOutdoor` (17), `LavaSmoke` (200),
`RollingRockSlope` (34) and `Shark` (65) paths are now implemented from the
[native dispatch and helper evidence](level-sixteen-seventeen-evidence.txt),
[support evidence](level-sixteen-seventeen-support-evidence.txt), and
[lifecycle evidence](level-sixteen-seventeen-lifecycle-evidence.txt).
They remain core-owned simulation rather than renderer-side object behaviors.
`ExtinguishLava` (130) and its mutable riverbed presentation are now implemented
as described below; the separate final-level `FloodingWater` (131) remains
unrecovered.

Native entries are `10AC:8BC4` (frog), `10AC:5BE7` (outdoor bat),
`10AC:38D6` (shark), `0000:1CA6` (sloped rock), and `0000:4EFB` (lava
smoke). Required swimming-frog and ordinary rolling-rock dependencies are
implemented too. The native level timer advances at the end of the gameplay
tick, after weapons, and resets on level installation and teleportation; it
does not advance while modal gameplay is paused.

The original frog at X=97 also requires native terrain-row aliasing at the
one-based grid boundary rather than rejecting that authored position.
`level-sixteen-seventeen-behaviors` tests this boundary, navigation/lifecycle
paths and timer reset/wrap/order, 52 original authored fixtures over up to
10,000 updates each, and 5,120 outdoor-bat phases. A longer run reproduced
the forest frog in original slot 24 reaching X=1268, Z=199 at update 1470:
the previous four-samples-in-one-plane guard threw and repeatedly aborted
the rest of the gameplay update. Boundary queries now use bounded native
cross-plane reads; 49,152 boundary coordinate pairs are compared against
an independent DS-byte-image reference.

### Forest river flooding and lava extinguishing

[Native flooding evidence](forest-flooding-evidence.txt) recovers
`ExtinguishLava` at `0000:3A69..3BEF`. Level 16 has four dormant health-1001
fronts with model 32, animation 5, frames 4/5. Existing switch-group activation
sets their health to 1000; no renderer-owned simulation or new trigger is needed.
Their lengths are 23, 22, 41 and 41 tiles (127 total).

At health other than 1000, the handler sets Y to interpolated terrain minus
four, even with zero simulation ticks. At health 1000, each behavior substep:

1. Selects sound effect 10 or 43 with `Random(2)`, using the dispatch's initial
   positional volume and the ordinary one-instance-per-source sound limit.
2. Adds `abs(velocityX) + abs(velocityZ)` to the signed-word morph weight.
3. While the weight is **greater than 100**, subtracts 100 and decrements
   `itemValue`, the remaining-tile count. A count below one clears health
   through `SetObjectHealth`, but does not skip the final commit or stop the
   current native batch.
4. With DS:`D500` enabled, replaces the current floor byte with
   `(oldFloor & 0xE0) | (behaviorParameter & 31)`. This is a **model-frame
   replacement**, preserving rotation/bank bits, not a surface-flags change.
   The native one-based tile uses `posX/100`, `41-posZ/100` and stride 50.
   `10AC:01D6` changes collision pixels to 2 only where `(pixel & 128)==128`,
   over inclusive X/Z offsets -3..1 at the world-to-map coordinate. Bounds
   clip each pixel individually. Runtime writes use the map dirty-tracking helper.
5. Advances X/Z by `sign(velocityX/Z)*100`, not by the velocity magnitudes.

The renderer scans live raw fronts and their remaining paths before building
terrain. Only affected floors receive original/replacement variants; static
model variants share the original model buffers, and textured-quad variants
share the island buffers. Normal material batching is unchanged elsewhere.
The low five bits select the completed frame (11 or 13 in level 16), while
the moving object supplies the partial-tile morph through the existing
`ApplyRenderProperties` frame pair and weight. There is no generic quad added
on top of the original shoreline/lava mesh; native model materials continue
through the existing per-range water passes.

`SyncGameObjects` calls `Level::SynchronizeFloorTiles` on the full native plane.
Each registered tile accepts only its prepared original/replacement values.
The renderer updates the grid byte and switches instance visibility, without
rebuilding/uploading buffers. Missing/conflicting variants and invalid paths
fail explicitly. No front means no floor splitting or per-tile flood polling.
Floor changes increment core `geometryRevision` and invalidate map presentation.
The DX11 game continues to use core collision rather than renderer physics.

Fresh loads consume the saved floor plane and object records. Completed tiles
are already final; each live front prepares only its remaining path, and its
saved frame pair/progress restores the partial tile. Dead fronts need no replay.
The [native save/load flow](#native-savegames-and-herz-part-data) also restores these wall bytes.

`level-sixteen-seventeen-behaviors` checks every original front tick against an
independent full-record/floor/collision/RNG reference, plus strict completion
thresholds, signed wrap, batched terminal ordering, activation, dormant height,
body-mode suppression, dirty tracking and clipped collision footprints.
`ApplicationUiTests` completes all 127 tiles with stable instance/buffer identity,
continues a midway-loaded river, exercises textured/empty variants and stride,
and compares actual WARP pixels for partial morphs and partial/completed saves.

### Native special-surface geometry

[Surface generation evidence](water-surface-generation-evidence.txt) separates
surface selection from geometry occupancy. `1E48:1AF9..1B42` masks the FELD
surface selector with **31**, accepts **1..4**, and reads the corresponding
mode/depth pair from LEVELS.INF bytes **108..115**. Depth is the unsigned
height byte multiplied by ten. `0000:6040..60D7` submits these surfaces through
`0000:5993`, which returns immediately for **zero depth** or **mode 255**
(`5997..59A4`). Mode 255 therefore deliberately suppresses the generic flat
quad; it must not be changed into ordinary reflecting water to fill gaps.

The renderer now retains all four pairs, uses the five-bit selector and mirrors
both suppression rules. Previously it kept only three definitions, masked four
bits (incorrectly aliasing selectors 17..19 to 1..3), and emitted zero-depth
surfaces. The fourth pair preserves the native 124-byte record layout rather
than consuming/reinterpreting the following repeat-floor settings.

Original level 17 alternates **63 selector-2 tiles** (mode 255, depth 300)
with **38 selector-3 tiles** (mode 32, depth 300). The former have authored
shoreline floor models, not missing generic quads: model bank 3 is VEKT9,
frames 12/13 zero-based, rotated by the floor byte. Their type-3 reflection
triangles occupy the irregular water portions beside the textured shore.
Their local Y=-120 becomes +0.06 renderer units above terrain depth 312,
joining the flat depth-300 water plane. Filling these tiles with full quads
would incorrectly cover the authored shoreline.

The actual shoreline presentation defect was the assumption that one model
has one water pass: VEKT9 frame 13 contains both reflection and refraction
triangles. Whichever material sorted first selected the pass for **all** its
water triangles, so an entire shoreline patch could refract instead of reflect.
Refraction materials also lacked their local plane height and were grouped at
the terrain plane rather than the adjoining water plane.

Visibility now registers each water draw range independently, preserving its
reflection/refraction mode and transformed plane height. Water rendering draws
only that range in its assigned pass; regular opaque/transparent batching is
unchanged. Both kinds of model water material carry the source triangle's
local height, including instance scale and rotation when transformed to world
space. Below the surface, each reflecting range independently switches to
refraction, preserving the existing underwater policy.

WARP tests check all 63 modelled shoreline cells and 38 generic flat cells in
original level 17, the physical plane of each shoreline water range, and
exactly-once submission to the appropriate reflection/refraction group.
A two-triangle mixed-material render verifies that each pass draws only its
own triangle and their combined coverage matches the original mesh.

### Destructible wall presentation

The renderer scans live `WallDestruction` (collision 8) raw objects before
building level geometry. Their native tile coordinates are zero-based
`column = posX / 100 - 1`, `row = 40 - posZ / 100`. Original level 11's slots
49 and 50 target column 19, rows 8 and 9. Duplicate targets are coalesced.
Only those tiles' wall faces are excluded from ordinary material merging;
each complete tile becomes one independently visible render instance, sharing
the island's immutable vertex/index buffers. Floors, ceilings and water retain
their normal static batching. No whole-level rebuild or GPU upload occurs
when a wall disappears.

`SyncGameObjects` calls `Level::SynchronizeWallTiles` with GameCore's current
wall plane and its native 50-byte row stride. A zero tile hides its range;
the original byte restores it. A different nonzero replacement is rejected
explicitly because this mechanism supports removal/restoration, not arbitrary
geometry edits. The renderer's corresponding grid wall byte is updated too.
Bindings are captured at build time, never recomputed from object coordinates:
the native destruction handler kills the trigger and repurposes its position.
GameCore remains responsible for collision-map clearing and geometry revision;
the existing map-texture refresh therefore also reflects the missing walls.

Fresh builds use the stored wall plane, including headerless 50x40 savegame
planes: already-cleared tiles generate no wall faces, and dead/moved triggers
do not require event replay. The [native save/load flow](#native-savegames-and-herz-part-data)
rebuilds these ranges from the saved wall plane.
Visibility islands depend on floor/ceiling/water occupancy rather than wall
separation, so no island rebuild is needed. Renderer-side physics is unchanged
and unused by the core-driven DX11 game.

`ApplicationUiTests` exercises both original triggers through core damage,
selective visibility and stable shared GPU objects, then compares actual WARP
pixels against a fresh build of the saved wall/object state. It also checks
unchanged static geometry, duplicate targets, all seven wall shapes, padded
row strides and islands containing only mutable wall geometry.

### Native padded rendering grid

The renderer retains the original fixed **50x40 backing grid**, separately
from each FELD file's authored width and height. File rows are copied using
native stride 50. Unwritten cells retain native initialization: raw floor
255, room height 50, all other geometry planes zero. Headerless saved
geometry already contains all seven complete 50x40 planes and uses the
same reader and mesh generation. Truncated or oversized inputs fail.
Visibility and lightmaps use the backing grid; desktop overview framing
uses the preserved authored extent. Live wall synchronization passes the
full native backing dimensions, not the smaller file rectangle.

Every native tile can contribute walls, floors, ceilings, water or static
models, including the final row/column. Original tutorial `FELD50.256` is
36x31: byte 49
at zero-based column 9, row 30 defines a shape-1 wall with reversed facing,
using vertices (9,30) and (10,30). The former `size-1` loops omitted this
wall; merely admitting two-endpoint walls still incorrectly dropped
authored boundary floor/ceiling/water/model entries.

The native tile guard `0000:61C7..61DD` admits one-based coordinates
1..50 and 1..40. The vertex helper `1E48:34E4..3559` tests the same physical
grid, **not** the file dimensions. Inside it, world floor Y is
`-2*floorByte` and ceiling Y is `2*(roomByte-floorByte)`. Outside it,
the helper explicitly supplies world floor **0** and ceiling **80**.
Thus full edge quads can use a 51st vertex column or 41st vertex row
without C++ out-of-bounds reads or clamping.

This render-only outside-grid rule is deliberately different from native
gameplay height-query cross-plane aliases. Water vertices always retain
their configured surface plane. Static floor/ceiling models retain the
four-corner extrema placement (`1E48:3059..31CB`), including padded and
outside-grid corners. Mutable faces still use independently hideable
ranges, with no geometry rebuild on destruction.

WARP tests isolate the original tutorial wall and check its exact bounds,
two triangles, visible pixels and one-sided culling. Four original level
files and their saved-plane equivalents verify every native cell and
vertex, including padding and the outside-grid ring. Synthetic fixtures
cover all seven wall shapes and both facings at authored and physical
edges/corners, complete floor/ceiling/water footprints, static models and
malformed data. Original level 11 renders identically from compact FELD
data and saved native planes; selective wall removal remains immediate.
Evidence: [render grid and loading](renderer-grid-boundary-evidence.txt),
[native tile bounds](renderer-grid-tiles-evidence.txt), and
[model corner-height selection](renderer-grid-placement-evidence.txt).

[GameContext.h](Scaffold/GameContext.h) now owns the `GameContext` class,
formerly the `GameState` struct embedded in the dispatch header. Existing
context-owned operations remain member functions: sound, random numbers,
collision/height queries, object allocation, and prompts. Gameplay definitions
and the original blocking application dispatcher live in
[GameContext.cpp](Scaffold/GameContext.cpp). The cohesive nonblocking
application controller and its drawing recipes live in
[ApplicationFlow.cpp](Scaffold/ApplicationFlow.cpp), avoiding further growth
of the gameplay implementation. Public gameplay state remains
directly accessible. There is no compatibility alias for the old type name.
The gameplay free-function and behavior-handler APIs still receive
`GameContext&`; converting all of them to members is deliberately out of scope.

### Owned and wall map presentation

[Native evidence](map-presentation-evidence.txt) identifies two separate paths:

- `PickableMap` (collision 45) grants `hasMap`. Native `0000:6833` gates the
  corner display on DS:D4FB. Its drawing helper `1E48:CB6A` binds the collision
  map and derives orientation from the player heading DS:D4D0, not a free-running
  animation. The modern view stays clipped in the lower-right corner, centered
  on the player and rotating with their heading.
- `PictureMap` (collision 46) writes application state 11 at `0EF0:1009`.
  The dispatcher calls `0000:70A5` for this state. It remains a persistent world
  object and does not grant ownership of the corner map. State 11 is now named
  `MenuPage::Map`. The modern host replaces only its preview material with the
  generated level map, leaving the model geometry and wooden frame unchanged.

The interactive core handles Enter contact, opens the map and suspends world
updates, animation time and random-number consumption. A fresh Enter or Escape
returns to gameplay; the opening/closing held key cannot immediately close or
reopen it. The host only draws the core's `UiMap` recipe. The modal uses original
`GRAFIK\BACKGR3.256` with `BACKGR3.PAL` on the original 360x240 logical canvas.
The older blocking dispatcher still delegates this page
to its `ShowUnrecoveredPage` hook; the implemented path is `UpdateApplication`.

The [complete modal geometry export](map-modal-geometry-evidence.txt) confirms
that native `0000:70A5..7470` does not use collision pixels:

1. `0000:6FF7` scans the wall-texture plane (biased displacement DS:329D,
   actual base DS:32D0) to identify the first contiguous group of occupied rows.
   `0000:70CA..7116` chooses an integer scale from that row span; the coordinate
   helpers are `0000:6FAE` and `0000:6FCF`.
2. `0000:7153..71BA` shades covered tiles. Its presence test is the
   **ceiling-object plane**, not floorObjects: DS:423D + 50*row + column
   with one-based indices addresses actual base DS:4270. This corrects the
   earlier description of DS:423D as floor occupancy.
   `surfaceFlags & 31` in 1..4 selects remap 1; other values select remap 0.
   The tile rectangle ends at the next tile boundary **minus one pixel** on
   both axes, so neighbouring tile fills do not overlap.
3. `0000:7036` reads each source background pixel through `1E48:0E34`,
   remaps it using DS:0A00 + 256*selector + pixel, and writes the result
   through `1E48:23CF`. This preserves parchment texture rather than replacing
   it with a flat material colour. The modal selects remap bank 12 through
   `1E48:B74C`; the exact backing-file/active-palette combination is not
   established by this export.
4. `0000:71F4..73F8` reads the **wall-texture plane**, not surfaceFlags or
   collisionMaterials. Only records with `(wallTextures & 15) != 0` draw.
   `wallTextures >> 5` selects the segments below, passed to the line primitive
   `1E48:26C5` with palette index 0. Types 6 and 7 have no modal drawing case.

| Wall shape | Segments on the tile |
| --- | --- |
| 0 | Left |
| 1 | Top |
| 2 | Right |
| 3 | Bottom |
| 4 | Top and bottom |
| 5 | Left and right |

**Modern implementation:** `ApplicationUi::UploadGeometryMap` now generates a
separate parchment texture using the geometry shading/line passes above.
The modal's full-canvas `UiMap` command displays it; the corner map retains its
independent collision texture. Collision construction is unchanged, since
changing it to fix modal appearance would change physics.
The collision builder deliberately draws inclusive 5x5 tiles at four-pixel
spacing, overwriting shared material edges and applying collision-specific wall
icons; magnifying those pixels exposes spill and thick blockers absent from the
native modal. See [CollisionMap.cpp](Scaffold/CollisionMap.cpp).

The generated map follows the native row-span scaling, ceiling-presence test,
surface-flag selection, half-open tile fills and one-pixel wall segments.
Paper shading remains an explicit RGB approximation: ordinary covered tiles
darken the parchment, alternate tiles apply a blue tint while retaining grain,
and wall ink is dark brown. This does not claim byte-exact native remap colours.
The texture is cached by level source, loaded level number and `geometryRevision`;
collision-only writes and modal navigation do not regenerate it. Geometry
changes refresh the same texture object and all existing model aliases.

The original PictureMap objects are level 11 slot 78, level 12 slot 3 and
level 14 slot 51. All use model 31, bank 3, frame 1, resolving to VEKT14.
Its six frame quads use embedded texture 4; the map panel uses embedded texture 5.
`ApplyMapMaterial` overrides only the latter through the existing per-instance
material vector. Atlas batching now retains source texture-slot boundaries,
so those two materials cannot be merged. No shared model asset is modified.
The preview alias undoes the original packed atlas scale/offset using the existing
texture transform and `CloneTextureRuntime`; it shares the modal's GPU texture/SRV
without another pixel upload. Native textured-wall UVs transpose the picture,
so the unique upload is stored as 240x360 and the modal quad reverses that
transpose to present the upright 360x240 canvas. Both views have the same orientation.
Clear world instances before clearing the UI's level texture cache.

The corner-map upload expands a 256-entry material palette to RGBA: low three bits select
floor colours, and any `0x38` blocker bits select light gray walls. Water is blue,
wood brown; these are RGB approximations, not recovered byte-exact native map
lookup tables. Zero-valued pixels inside the geometry's floor footprint remain
visible; zero outside it is transparent. A transparent one-pixel texture border
avoids edge smearing when the clipped corner map extends beyond the level.

`GameContext::collisionmapUploadDirty` starts true and is set by level installation
and floor-footprint changes. All runtime pixel, door-span, barrier-span and
destroyed-wall writes pass through `WriteCollisionMapByte`, retaining native
wrapped/header-write semantics while invalidating only changed bytes.
Do not introduce direct runtime collision-map writes. `ApplicationUi` coalesces
edits into one upload when the corner map is actually visible, also checking source and
geometry revision. It clears the flag only after successful texture creation.
Movement and heading only change quad UVs, not the uploaded texture. The binary
`CollisionMap` layout remains unchanged; dirty state belongs to the context.

[ApplicationUpdateTests.cpp](Scaffold/ApplicationUpdateTests.cpp) covers ownership,
contact, modal input edges, frozen simulation and every map-mutation family.
[ApplicationUiTests.cpp](../NewRenderer/DesperabisGame-DX11/ApplicationUiTests.cpp)
checks independent lazy uploads, live rendered edits, clipping/rotation,
nonoverlapping tile boundaries, all eight native wall selectors and parchment
at normal, wide and portrait aspect ratios. It also checks the level-11 pickup,
all three original wall maps, actual 3D panel pixels/orientation, unchanged frame
materials, shared GPU resources and automatic alias refresh after geometry changes.

### Application controller

[ApplicationFlow.h](Scaffold/ApplicationFlow.h) defines `MenuPage`, retaining
the original application-state numbers, and `MainMenuAction`. The recovered
outer state machine lives in
[GameContext.cpp](Scaffold/GameContext.cpp), implemented as
`GameContext` member functions:

- `RunApplication()` dispatches modal pages until Quit; `RunApplicationStep()`
  performs one blocking page invocation for the recovery harness.
- `UpdateApplication(elapsedSeconds, input)` is the nonblocking host entry:
  it owns F1/F2/Escape edges, UI navigation, gameplay timing and page transitions.
  `GetApplicationPresentation()` produces a renderer-independent drawing recipe.
- `SelectMainMenuAction()` routes to chapter selection, load/save, settings,
  configuration, resumed gameplay, or Quit. Configuration remains a legacy
  blocking-harness route but is omitted from the nonblocking menu.
  It returns false for a disabled
  choice without changing pages. Resume/save use `hasActiveGame` together with
  the original shared suppression gate. Escape retains its distinct native gate.
  In the nonblocking menu, Load requires a readable occupied save
  slot; save is disabled during cutscenes. Unavailable entries are greyed out.
  Resume is an additional row above New Game when resuming is available.
  The crypt menu has no added title; labels use native X=85 (`0000:A568`).
  Main-menu rows are centered vertically. New Game has no heading: its three
  choices match the original screenshot at X=75 and Y=68/92/116, with the
  sword following those rows. Save/load use a common Y=16 heading and center
  their lists in the 52..220 content band. The Settings placeholder is centered on its own.
  Its rotating sword approaches the selected row continuously using the UI clock.
  Escape during gameplay opens the main menu; Escape during a book skips the
  whole book, even mid-turn, using its normal outgoing fade.
  Crypt-menu page transitions fade only foreground text/cursor alpha, leaving
  the background fully visible. BACKGR2 is uploaded fully opaque, including
  palette index zero; sprite-style transparency is inappropriate for this
  full-screen art. It needs no black-matte workaround to hide stale framebuffer
  pixels. World/inventory transitions retain full-screen fades.
  Settings currently has a heading and Escape return; its options remain future work.
- `OpenInventory()` represents the gated gameplay-to-F2 transition.
  The focused inventory item displays its localized `item_XX` name at native
  X=20/Y=161 in prompt-orange RGB(255,192,128). Selection follows `1E48:0B03`'s collision/subtype/placement rules,
  not weapon attack IDs; empty slots, action cells and unnamed rows clear the line.
- `StartNewGame(chapter)` validates parts 1..3 and rejects an outstanding load
  before invoking `InitializeNewGame(chapter)`. The default initializer clears
  inventory, gold, poison and maps; restores life/oxygen and native weapon
  resource/animation defaults; clears death suppression and pause; and calls
  `StartLevel` for the first playable entry of the selected HERZ part (50/30/10
  with original data). Host debug/audio preferences
  are preserved. The original selector calls
  `0000:0D30(1, chapter)`; cancellation returns to the main menu without loading.
  See [chapter-selection evidence](ui-chapter-evidence.txt) and
  [new-game reset evidence](new-game-initialization-evidence.txt).
  Deferred loads remain `Loading` until completion and do not claim a new
  active game prematurely. Synchronous failures stay on the selector and
  propagate explicit errors. Like native initialization, progress is reset
  before loading: a failed accepted New Game is not a rollback to old progress.

The blocking recovery page bodies are protected virtual member functions,
operating on their own context rather than receiving another context reference.
They are not the extension points used by the nonblocking host.
Ordinary pages return their next `MenuPage`; the main menu returns an action,
and chapter selection returns an optional chapter number. Settings/load/save
and inventory outcomes are supplied by their page bodies, not guessed by the
outer dispatcher. Unknown presentation bodies have an explicit shared hook;
verified forced outer transitions are still applied after those bodies return.

**The legacy blocking driver remains an executable skeleton.** Default page hooks,
the complete gameplay frame loop, and a missing host level loader throw descriptive
`std::logic_error` exceptions. No page silently succeeds, loads resources,
or substitutes a partial object update for a gameplay loop.
`InitializeNewGame` now implements the recovered reset subset and uses normal
host resource loading and decoded HERZ metadata; story introductions use the
nonblocking book page above. Native chapter unlocking remains unported.
The existing console remains a behavior probe; it does
not call the unimplemented application loop.

[ApplicationFlowTests.cpp](Scaffold/ApplicationFlowTests.cpp) exercises all
65,536 state words against the recovered routing table, menu availability,
chapter acceptance/cancellation/failure, inventory entry, and a complete scripted
main-menu/submenu/new-game/gameplay/inventory/quit sequence.

### Native savegames and HERZ part data

[SaveGame.cpp](Scaffold/SaveGame.cpp) decodes both formats without renderer
dependencies. `PackingTool/Texture.cpp::FromMissionText` is the authoritative
HERZ builder, fed by localized `MissionsMenu.txt`. The normal 4-byte image
header gives width/height minus one. Alternating rows hold a Pascal part name
and a counted byte list of level resource indices. An optional uncounted `96`
immediately after the list marks END/credits. Original lists are:

- Training: `50`.
- Crystal Ball: `29,30,31,32,33,36,34,35`.
- Rescue of Grant: `9,10,11,12,13,14,15,16,17,18,90,19,20,21,22,23,24,97,25,26,END`.

Names come verbatim from HERZ, not translated constants. New Game and EndLevel
follow these lists rather than numeric addition or a compiled table.
Entries with `LEVELS.INF` byte 100 >= 100 are presentation selectors rather
than playable maps: original 9 and 29. New games queue their story sections
before the first playable map. The full sequence is still saved, so level
10/30 has ordinal 2.
Level 97 has selector 2 and is not skipped.

The original writer at `0000:96E9` and loader at `0000:99B6` establish the
following little-endian layout; see [bounded native instructions](savegame-format-evidence.txt).

| Offset | Bytes | Content |
|---|---:|---|
| 0 | 21 | Pascal save name, at most 20 DOS bytes |
| 21 | 2 | Version 38 (`0x26`) |
| 23 | 64 | Part level count, full sequence, optional END 96 |
| 87 | 16 | Opaque DS:EC92 runtime block |
| 103 | 124 | Native level-info/resource record |
| 227 | 2 | **1-based ordinal into the saved sequence** |
| 229 | 2 | Player heading |
| 231 | 6 | Working camera X/Y/Z words |
| 237 | 2 | Body height |
| 239 | 4 | Opaque DS:D508 state |
| 243 | 2 | Object count, 165 |
| 245 | 8910 | 165 complete 54-byte records, native slots 1..165 |
| 9155 | 810 | 15 inventory records; core exposes 14, preserves the last |
| 9965 | 49 | Native meters/state including fixed-point life and oxygen |
| 10014 | 64 | 32 weapon amount words |
| 10078 | 64 | 32 weapon/inventory registry words |
| 10142 | 16 | Weapon selection, hand and animation state |
| 10158 | 5 | Switch-group masks |
| 10163 | 1 | Player render table |
| 10164 | 14000 | Seven native 50x40 geometry planes |
| 24164 | 4+W*H | Collision map: dimensions minus one, then exact pixels |
| after map | 1 | hasMap |
| last 4 | 4 | **32-bit unsigned sum of every preceding byte** |

Plane order is walls, floor objects, ceiling objects, floor heights, room
heights, surface flags, collision materials. Resolve the actual level as
`bytes[23 + ordinal]`: level-info byte 103 is a story index, not a reliable
resource number. The old renderer's guessed index/remapping and mutating
16-bit checksum are removed, as is its unintended save write during reads.

`NativeSaveGame::Decode` checks version, sizes, counts, ordinal, map dimensions
(at most 200x200), and checksum before any level request. `LoadGame` uses the
normal deferred-load contract, but core helpers populate from the saved
geometry/map/objects/info and do not select a new player marker. The renderer
loads a privately owned `Level` into `LevelScene`, not AssetManager's normal
level cache. Completion restores inventory, resources, meters, heading/body,
weapon animation, switch masks, map flag and saved progression. Installation
does not recompute model attachments or apply a host cheat loadout, which
would mutate the original object snapshot before its first simulation tick.
Unknown prefix fields and the unused inventory record survive resaving.
Fresh saves seed the three integer display-meter words from current life,
gold and oxygen; imported saves retain their native display/smoothing state.
The meter initializer `1E48:D4F7` writes the display word at descriptor+8;
see [initializer instructions](skeleton-fragment-tail-evidence.txt).
No incompatible modern-only RNG/timer extensions are appended.

The nonblocking F1 menu provides Load Game and Save Game pages with ten
original slots, editable 20-byte names, explicit errors and normal transition
input gates. `QueueTextInput` accepts DOS bytes/backspace; the Windows host
converts WM_CHAR to CP437 and rejects unsupported characters. Host hooks read
and atomically replace `Bin/SaveGames/STAND1.SPL` through `STAND10.SPL`, shared
by Debug and Release. Save confirmation first enters editing; the second Enter
overwrites, and Escape cancels editing without changing the slot. Loading
never substitutes a normal level file for a snapshot.

The menu family (main/alternate main, part selection, load and save) shares
`BACKGR2.256` with `BACKGR2.PAL`, the torch/sword/crystal-ball backdrop.
Its full 360x480 image maps to the 360x240 logical canvas; menu glyphs and
the sword likewise use half-height geometry, without changing inventory
font metrics. The selection indicator uses all ten `CURSOR.AN2` frames
(2x5, font grayscale palette and the same gold tint as text), including
each frame's native anchor. UI animation clocks run while simulation is
paused and do not consume gameplay ticks/RNG.

Load/save rows are unnumbered and unused slots draw no label. Editing replaces
the selected row, with a blinking caret positioned from actual font extents,
including an entirely erased name. Enter saves directly without an overwrite
question; an empty submitted name reports a validation error. The native
editor checks length against `0x14` at `0000:A2A0`, and places rows at X=85,
Y=35*slot+35 in the 480-line space. See
[menu/editor instructions](save-menu-layout-evidence.txt). The modern recipe
retains that 17.5-pixel row spacing and the 20-byte Pascal-name capacity.
Empty/whitespace/glyphless text legitimately has no GPU runtime; the shared
DX11 text renderer skips invalid empty meshes before accessing native batches.

[SaveGameTests.cpp](Scaffold/SaveGameTests.cpp) validates all 55 supplied original
saves through actual core installation and demands byte-identical same-name
resaves. It also checks custom HERZ order, fresh saves, malformed input,
deferred installation, mutable geometry and continuing a partial flood.
[ApplicationUpdateTests.cpp](Scaffold/ApplicationUpdateTests.cpp) checks
name editing/cancellation/limits, disk errors, empty/corrupt slots, same-level
restore and paused/transition timing. WARP covers saved geometry, resource
indices, owned scene installation and slot recipes. This is format/round-trip
verification; it is not a claim of testing the resulting files inside DOSBox.

## Existing object knowledge

The author identifies the renderer's behavior/collision values as original
in-game values, and describes logical object number 0 as the player.
Sources:

- [RawGameObjectData](../NewRenderer/SharedSource/base/Asset/RawGameObject.h).
- [BehaviorType, CollisionType, and accessors](../NewRenderer/SharedSource/base/GamePlay/GamePlay.h).
- [Accessor implementations](../NewRenderer/SharedSource/base/GamePlay/GamePlay.cpp).

The game code does not include those renderer headers: they bring in unrelated
renderer dependencies. [GameEnums.h](Scaffold/GameEnums.h) brings over the
renderer `BehaviorType`, `CollisionType`, `DisplayType`, and `WeaponType`
definitions and comments without those dependencies. The generator preserves
their values and augments `BehaviorType` with additional executable selectors.
Names whose meanings remain unknown use identifiers such as `Behavior_6`
and `Behavior_300`; these are proper enum members, not raw IDs in dispatch.
The recovered object is a standalone type, not a replacement renderer ABI.

`BehaviorType` uses `uint16_t` to preserve the original full-word selector.
`CollisionType`, `DisplayType`, and `WeaponType` use `uint8_t`; all imported
values fit their original byte storage. The behavior, collision, and display
members of `RawGameObject` have those enum types directly, without changing
the record's size or offsets. Item value remains a signed word because it is
overloaded across behaviors, not universally a `WeaponType`.

Runtime dispatch results contain a `BehaviorType`, not a handwritten string.
Descriptors use that same enum and derive display names from catalog tokens.
Strings are only for console name input/output. Numeric conversion belongs
at binary/CLI boundaries and in evidence, not in gameplay decisions. An
unnamed full-word selector still retains its exact value and follows the
original common path. `CollisionType` describes the object's collision byte;
it is distinct from the collision-map raster's provisional blocking-wall value.
Renderer-only `VisibilityFilter` flags remain in the renderer.

### Fixed-layout RawGameObject

[GameContext.h](Scaffold/GameContext.h) defines `RawGameObject` as
the canonical 54-byte struct with explicit members matching the author's Excel
table and renderer property accessors. Dispatch and every handler receive
`RawGameObject&` directly; there is no wrapper, field snapshot, or `ReadFields`
step. For example, the recovered Pillar case calls:

```cpp
context.SetCollisionMapPixelAtWorldXZ(
    object.posX, object.posZ, CollisionMapValue_BlockingWall);
```

Size and every named member offset are checked at compile time, without
compiler-specific anonymous structs. The layout is immutable; the field values
are mutable. All members default to zero. The struct is standard-layout and
trivially copyable, so binary I/O reads the original 54 bytes directly into it.
The original little-endian layout is required; configuration rejects
big-endian hosts.
Unknown fields retain hexadecimal offset names. The former packed
`field_04` is split into byte `renderPlacementMode` at offset 4 and byte
`soundEffectId` at offset 5. The former `candidate_tileAssignment` word at
offset 48 is now signed `renderSortKey`: its render-list sorting role is
confirmed, rather than a literal tile index.
Signedness follows existing accessors where known; otherwise an unsigned raw
word is only storage, not a claim about the original Pascal type.

`RawGameObject` is plain data with no raw-access methods. Gameplay uses named
members directly; binary I/O reads/writes the trivially copyable 54-byte struct.
Tests keep byte/word snapshots local to the test file for layout and mutation
checks. The former union, raw-access API, and field-copy indirection have
been removed.

Comparison with the renderer clarified byte 2 as the second model **frame**
(`GetModelFrame2`), while `GetModelAnim2` reuses byte 1. `winX/Y/Z` match
the Euler accessors but remain behavior-dependent, and player velocity words
also serve as view direction. Group/lock interpretations at 44/46 come from
the specialized accessors. The behavior field stays a full 16-bit word even
though the renderer accessor reads only its low byte.

### Common 54-byte layout

Offsets are byte offsets, hexadecimal. Words are little-endian. These meanings
come from the existing accessors and author, not independent proof that every
behavior uses every field this way.

| Offset | Width | Existing interpretation / caveat |
| --- | --- | --- |
| `00` | byte | Model ID |
| `01` | byte | Animation number, accessor subtracts 1 |
| `02` | byte | `modelFrame2`: second model frame, accessor subtracts 1; table's "Anim2?" |
| `03` | byte | Model frame, accessor subtracts 1 |
| `04` | byte | `renderPlacementMode`: common placement/culling selector; individual mode meanings remain provisional |
| `05` | byte | `soundEffectId`: configured sound-effect ID, not a sample reference or volume |
| `06` | byte | Collision type |
| `07` | byte | `collisionMask`: an overlap candidate needs at least one bit in common with the source |
| `08..09` | word | Original dispatch discriminator; renderer accessor reads only byte `08` |
| `0A` | signed word | Health; can also encode a door's switch lock |
| `0C`, `0E`, `10` | signed words | Position X, Y, Z |
| `12`, `14`, `16` | signed words | Velocity-like values; player accessor interprets these as view direction |
| `18`, `1A` | signed words | Collision radii XZ and Y |
| `1C`, `1E`, `20` | signed words | Euler/sprite-dependent values; yaw low bit also controls sprite flipping |
| `22` | word / bytes | Behavior-dependent parameter; item amount, key/switch index, weapon type, etc. |
| `24`, `26`, `28` | word each | `generalPurpose1`, `generalPurpose2`, `generalPurpose3`: behavior-specific counters, rates, subtypes, links or other parameters; no universal common meaning |
| `2A` | signed word | Animation blend/transparency parameter |
| `2C` | word / bytes | Group index or behavior-dependent parameter |
| `2E` | word | Key lock / group bitmask / behavior-dependent parameter |
| `30..31` | signed word | `renderSortKey`: overwritten by original render-list postprocessing and used for signed descending sort |
| `32` | byte | `pickupType`: byte-sized `PickupType` enum; values other than `None` enable generic inventory pickup and participate in player collision selection; individual positive meanings remain unresolved |
| `33` | byte | Display type |
| `34` | byte | `behaviorParameter`: contact-damage factor, door occupancy, switch latch, or other behavior-specific value |
| `35` | byte | `spriteScale`: independently initialized and grown by sprite behaviors |

`PickupType::None` is zero. Positive constants used by recovered code currently
have numeric placeholders (`Type_1`, `Type_3`, `Type_4`, `Type_40`, `Type_63`);
these are not claims about their eventual semantic names. Add or refine entries
as evidence becomes available. Other raw byte values remain valid and are
preserved during decoding/encoding rather than rejected or mapped to `None`.

These final two bytes have independent native byte accesses: contact damage
reads `34h` at `0000:DB56`, smoke creation writes `35h` at `10AC:04EA`,
and smoke growth compares/adds to `35h` at `0000:1AE7/1AFB`.
The scaffold names them separately while preserving the 54-byte binary layout.
This does not prove the original Pascal declaration used two byte members.
The existing renderer's `PropertyAccessorBase::GetScale` still reads both bytes
as a little-endian word and divides by `64 * 256`; that calculation is unchanged
pending verification of the original rendering consumer.

Byte `04` configures assignment/visibility; it is not general-purpose object
scratch. Word `30h` is render-owned scratch, not free behavior storage:
`0000:511D` overwrites it after case dispatch, and the list inserter at
`0000:100B` orders objects by signed comparisons of this word. Object links
are stored separately in DS:`D3DD + slot`, not in a second field of the
54-byte object. A tile-corner cache record holds the list head at offset
`17h`. These render-list operations are documented but remain outside the
gameplay-only update implementation. See
[render-list findings](Findings.md#render-owned-object-values-and-tile-list-links)
and [object-render-list-evidence.txt](object-render-list-evidence.txt).

The original loop processes only objects with **signed health > 0**. The
renderer accessor's `Isvalid()` tests `!= 0`; these predicates differ for
negative values. The scaffold follows the executable, without changing the
renderer.

### Coordinates and numbering

- Author recollection: Y is up; 100 raw units define a tile and are about a
  meter. Y-up and 100-unit tiles are supported by renderer code.
- Current renderer `DespToFloat` defaults to `0.005`, so 100 raw units become
  0.5 renderer units, not 1. Its physical-meter interpretation is not assumed.
- [Level::DespToPos](../NewRenderer/SharedSource/base/Asset/Level.cpp) offsets
  X and Z and reverses the raw Z direction. Keep recovered simulation in
  integer DOS coordinates; do not insert renderer transforms into movement.
- Logical player object 0 is consistent with DS:`8272`. The original routine's
  internal index 1 addresses that slot; index 2 addresses DS:`82A8`, the first
  non-player object. Do not confuse the Pascal loop index with logical numbering.
- The author recalls up to 140 objects, matching the bridge's copy count. The
  binary still iterates internal indices 2..164. The purpose of the extra
  slots is unresolved, not overridden by the remembered count.

## Recovered dispatch skeleton

[BehaviorCases.inc](Scaffold/BehaviorCases.inc) records the enum member and
original case entry, without repeating its numeric ID.
[BehaviorHandlers.cpp](Scaffold/BehaviorHandlers.cpp)
contains a separate, editable `Function_<Name>` for every specific case.
[BehaviorDispatch.cpp](Scaffold/BehaviorDispatch.cpp) routes the object to it.

For example, the generated catalog contains:

```cpp
BEHAVIOR_CASE(BatIndoor, 0x161D)
BEHAVIOR_CASE(BatOutdoor, 0x16A3)
```

The dispatcher expands those entries into calls equivalent to:

```cpp
case BehaviorType::BatIndoor:
    return Function_BatIndoor(object, context);
```

Recovered handlers return `ExecutedCase`, including the level-15/16/17
emitters, traps, outdoor/cave enemies and lava smoke described above.
Remaining unrecovered stubs return `UnimplementedHandler` without moving
objects or writing globals. Every handler returns its enum identity, for example:

```cpp
return { DispatchStatus::ExecutedCase, BehaviorType::MercuryLamp, 0x1E53 };
```

### Coverage and word-sized behavior values

The full comparison spine has **186 non-sentinel cases plus `FFFF`**:

- 185 cases fit in a byte.
- **Behavior 300**, absent from the renderer enum, has a case at `0000:5108`
  that calls `10AC:29F5`.
- **`FFFF`** has a distinct path at `0000:1156`, not an ordinary byte behavior.
  Its path clears health; this write is now implemented.
- The renderer enum's `None`, `Behavior_201`, and
  `CrystalBallTableInCutScene` have no specialized case in this cascade.
  They still reach shared postprocessing in the original.

Together these give 190 named/numeric catalog entries. The scaffold reads the
**full word** at `08`, preserving byte `09`; `0x010E` must not become BatIndoor.
The behavior enum is ordered numerically, including recovered selectors;
the generator preserves this ordering and the renderer's inline comments.
Renderer enum values remain useful 1:1 identifiers for their named values,
but its byte accessor does not represent all runtime discriminator values.

## BatIndoor: indoor flight, roosting and death

Selector `14`, comparison `0000:1618`, body `0000:161D`, and helper
`10AC:3391..37E3` are implemented. See [native instructions](bat-indoor-evidence.txt)
and [distance, wall-query and RNG helpers](bat-indoor-support-evidence.txt).
The wrapper calls the helper once per behavior tick, supplying `itemValue` as
horizontal speed, `generalPurpose1` as the animation increment, a floor-relative
height cap of 10000, and a flag that is true only on the first substep.
The original records contain 50 indoor bats, normally with speed 4 and animation
increment 47. `generalPurpose2` is the target heading; `doorLockOrGroupBitmask`
stores the fractional Y remainder used by `AddFixedPoint8`.

* **Flying (`health == 1000`):** restore collision type 14 and turn a hidden
  display into `VectorNormal`. Move X/Z by the previous velocity and integrate
  Y as signed 8.8 motion. Pitch approaches zero at 23 angle units per tick.
  At random intervals choose vertical drift, or, for nonzero `behaviorParameter`,
  sometimes approach player eye Y plus half body height. Target heading wanders
  randomly; visual yaw follows it by at most 18 units per tick.
* **Walls:** calculate clamped-sine horizontal velocity, then require five clear
  map samples at 3, 6, 9, 12 and 15 times that velocity, testing mask `0x38`.
  Turn the target heading by a randomly chosen -20 or +20 until clear. The
  original has no retry bound; the port exhausts the 128 reachable headings,
  then uses the existing explicit `HandleBlockedObject` diagnostic/discard policy
  instead of hanging on a fully enclosed or malformed placement.
* **Floor/ceiling:** below floor+15, set upward fixed-point velocity to 150 times
  the shortfall. Ceiling Y is room height plus the terrain floor, not the flat
  surface shortcut. Above ceiling-20, a bat farther than 350 units roosts at
  ceiling Y; otherwise it descends with velocity -400.
* **Roosting (`health == 3000`):** blend toward frame 3 by 9 per tick, with the
  native possible overshoot past 100, and pitch toward 128. Distance strictly
  below 300 wakes it, restoring health/state 1000 and blend target frame 2.
* **Dying (`health == 2000`):** the existing lethal-damage route clears collision,
  starts vertical velocity at 2 and blend at -100. Gravity and pitch toward 256
  continue until it lands and the blend reaches zero. The behavior then becomes
  `None`, retaining the corpse and its state word rather than deleting it.

Flying animation advances by the signed-word increment modulo 200 **only on
the first movement substep**, not once per tick. Distance is recomputed before
each substep. The configured sound is probabilistic with range
`2 * (distance + 1)` and doubled-distance volume attenuation; sample selection
uses the existing sound dispatcher and shared RNG.

The renderer's existing object-state bridge consumes the resulting position,
angles and frame blend without a separate renderer behavior. `bat-indoor-behavior`
checks 4096 full-record/RNG reference cases, original collision maps for all
50 asset records, wall lookahead, stuck diagnostics/lifecycle hooks, wake/sleep
thresholds, weapon death, audio, runtime tick clocks and player eye-height tracking.
BatOutdoor is recovered separately (`0000:16A3`, helper `10AC:5BE7`); see the
[level-16/17 implementation](#level-1617-outdoor-and-cave-behaviors).

## Mummie and MummieGuard

Ordinary mummy selector `35`, body `0000:1CE2`, calls the common mummy/gorilla
helper `10AC:5FE0..6564` once per behavior tick, but only when signed `health`
is below 1001. Its parameters are speed 3, animation increment 8, terrain-relative
height 30, fading death enabled and random pausing enabled. See
[native helper and wrappers](mummy-evidence.txt). Gorilla reuses this implementation;
its parameter differences are documented below.

* **Alive (`generalPurpose1 == 0`):** restore hidden models and collision mask
  254; snap Y to the interpolated terrain floor plus 30. Toggle `spriteScale`
  between 0 and 1 as a movement gate, not a vector-model scale. Actual movement
  additionally requires `field_D500`; close-range attacks suppress translation.
  Preserve the native random pause, pursuit and wandering draws even when a
  distance/negative-heading condition independently selects the same branch.
* **Contact:** strictly below Manhattan listener distance 70, apply
  `-29491 * behaviorParameter` to signed 16.16 player life through the shared
  suppression/clamping/depletion and health-callback API. Always set hit ticks
  to 8, including zero/suppressed damage. Pursuit is forced below distance 150.
* **Walls:** query a 3x3 collision neighborhood at position plus velocity,
  mask `0x38`, correction step 3. Turn by -64 or +64 and apply twice the
  correction. Retry through at most 11 queries, stopping when corrections clear
  or the **masked** center is positive. Use the existing diagnostic/discard
  policy after exhausting the attempts, then preserve native postprocessing.
  Initial velocities use the clamped sine table; collision turns use the ordinary
  table. Normalize both yaw words and steer the actual yaw by at most 9.
* **Animation:** advance by 8 when horizontal velocity is nonzero, but restore
  the old blend on an even, physically stalled, nonattacking substep. Frame
  crossings are strictly above 100. Encoded targets above 10 use frame `% 5`
  and one-based animation bank `/ 5 - 1`. The target bank latch becomes 16 below
  distance 180, otherwise 11, **after** constructing the next target.
* **Collapse (`generalPurpose1 == 1`):** existing collision-type-35 damage
  handling clears collision and selects animation 3. Blend accelerates by an
  incrementing `itemValue`; the intermediate pose pauses for 20 ticks. The final
  pose becomes frame 3 with no target frame, health 250 and phase 2.
* **Disappearance (`generalPurpose1 == 2`):** the shared once-per-frame lifetime
  countdown removes the corpse. Per behavior tick, select display mode
  `max(35 - health / 6, 30)`, consume a random radial displacement, and emit
  floor-level smoke every fourth substep once the mode exceeds 30. Smoke uses
  the existing initializer and creation hooks. If the allocator reuses this
  just-expired source itself, stop instead of reading its cleared coordinates
  or resurrecting it; this is an intentional terminal-lifetime safety correction.

There are nine ordinary original records: eight in level 12 and one in level 20.
Three level-12 records have health 1001; the level-20 record has health 1002.
All four remain paused until activation. Ordinary switch/group activation alone
does not wake collision type 35, but automatic activation volumes use a different
helper that explicitly forces state 1000 after zero-damage dispatch.

**Automatic activation (`0000:DA21..DA39`, helper `10AC:3D30..3DAA`):**
player contact with collision type 7 (`TriggerActivation`) or 12 (`DeadBullHead`)
calls `HandleActivationTriggerContact` when `behaviorDispatchEnabled` is true,
without requiring an interaction key or positive behavior-tick count. See
[contact dispatch](player-collision-evidence.txt) and
[native activation helper](mummy-trigger-evidence.txt).
The helper caches wrapped `itemValue + 1000`, then consumes an ordinary trigger
through `SetObjectHealth(source, 0)`. Type 12 instead remains alive and changes
its collision type to `None`, making activation one-shot without removing the
visible head. For matching-health targets in inclusive slots **2..140**, call
`DamageObject(target, 0)` first, then unconditionally
`SetObjectHealth(target, 1000)`. Preserve that order and the difference from
`ActivateObjectGroup`; otherwise ordinary mummies remain frozen.

Level 12's hidden slot **22**, at `(2050, -75, 3050)`, has `itemValue == 1`.
It wakes the three health-1001 mummies in slots **13, 19 and 21**. Level 20
also has a hidden group-2 activation volume in slot 92 for its health-1002
mummy. Do not remove the native mummy gate or wake enemies at level load.

The two final-level guards use selector `79`, body `0000:27CC`, **once per frame**.
While `itemValue` is positive, enabled player overlap subtracts the behavior-tick
count. A later frame starting below 1 clears collision, requests the configured
sound at full volume, and approaches blend 100 by wrapped `ticks * 17`. On
completion, select the target frame and set behavior `None`. Zero-tick opening
frames still request sound.

The renderer bridge decodes packed target bank/frame selectors for all models and uses
that bank for both initial creation and live model blending, matching native
`1E48:9D57..9D7D` (including bank-ending selectors divisible by five). Display modes **30..36**
are now named `VectorBrightness0..VectorBrightness6` in both core and renderer enums.
The [native model-display export](model-fade-display-evidence.txt) confirms
that `1E48:A660` maps these modes to shade arguments 7..13; the model draw
routine subtracts one, and `1E48:4C1C` selects the eight 256-entry palette
maps starting at DS:`0A00`. Thus modes 30..36 select maps 0..6. Mode 37 is
not part of this family and retains its separate renderer treatment.

Both families ultimately use indexed-colour lookup tables: 30..36 are
consecutive brightness/shade levels, whereas 20..25 choose distinct
water/fire/oil/identity/blue-white/red material remaps. Their exact file-row
ordering and the cathedral/museum triangle selector are documented in
[model-colour-remap-evidence.txt](model-colour-remap-evidence.txt).
Modes 20..25 are named `VectorWaterTint`, `VectorLavaTint`, `VectorOilTint`,
`VectorFullbright`, `VectorBlueTint` and `VectorRedLavaTint`. They reuse the
existing material RGB approximations, with alpha forced opaque; WARP checks
all six on the same real mesh. Unrecovered modes 26/27 retain their former
RGB approximations under `Type26`/`Type27`, and fire-overlay rendering retains
its previous base tint and intensity independently of the brightness family.

`GamePlay::IsVectorDisplayType` uses `TintColorForBrightness` to supply progressively darker RGB tints
for that range instead of white for every stage. This approximates the eight
palette shades with `(8 - stage) / 8` modulation of the model's existing
lighting, not an exact indexed-color remap. Alpha stays opaque; death timing,
geometry and smoke emission are unchanged. Ordinary mummies use stages 0..5
before removal, while other fading model particles can reach stage 6.
WARP renders a real level-12 corpse through all six core-driven stages,
asserts decreasing pixel brightness with an unchanged mesh, verifies smoke
and terminal removal, and checks the seventh shade and mode-37 boundary.

`mummy-behavior` covers 4096 full-record/RNG/player-life reference cases,
all nine ordinary objects and both guards on real level geometry/collision maps,
damage/depletion/suppression and HUD callbacks, staged death, smoke lifecycle,
batched terminal expiration, raw-material masking, dormant gates, guard timing,
signed-word arithmetic, zero-tick opening sound and host runtime tick clocks.
Activation tests additionally cover disabled contact/dispatch, strict overlap,
one-shot trigger removal, persistent bull-head activation, exact group/slot
bounds, damage-before-wake ordering, wrapped group arithmetic and lifecycle
callbacks. The actual level-12 object table verifies slot 22 waking all three
original dormant mummies; a host-driven zero-tick frame verifies automatic
activation before the subsequent movement frame.

## SpiderLarge, Harvestman, Devil and Gorilla

Selectors **36..39** are recovered from the
[dispatch wrappers](four-enemy-dispatch-evidence.txt), using one native helper
substep per behavior tick. Mutable state stays in each 54-byte object; RNG,
player life, terrain, collision maps and audio belong to `GameContext`. There
are no new mutable process globals or cross-context enemy caches.

* **SpiderLarge (36):** [helper `10AC:6567..6BB0`](spider-large-evidence.txt)
  runs only at health/state exactly 1000. Ground mode 0 uses the absolute
  **pre-substep** `velocityY` as horizontal speed, terrain +10, random pauses,
  wandering/pursuit, steering by 10..19, and a three-frame walk cycle. Wall
  avoidance retries up to 16 neighborhood queries (mask `0x38`, correction
  step 2), turning by 64 at speed 6; exhaustion uses `HandleBlockedObject`.
  An aligned heading (signed difference /10 equals zero), zero cooldown and
  `Random(30)==0` spawn slime and set cooldown 50. Heading within /20 accelerates
  the next substep's speed; otherwise it decays toward 1. Contact stops X/Z,
  installs the original negative retreat heading, and applies byte-52 damage
  with hit ticks 8. Death mode 1 falls/rolls into its permanent corpse.
  White ceiling spiders retain release modes 2/3 and falling mode 4 before
  entering ground movement; dormant health >1000 is not force-woken.
* **Harvestman (37):** [helper `10AC:6BB3..7146`](harvestman-evidence.txt)
  uses speed 2, terrain +9, radii 8/5, random distinct walk targets 1..4,
  pursuit draws and 16-query wall avoidance (step 4), then steering by 16.
  Mode 2 keeps the ceiling pose oscillating until listener distance <140;
  mode 3 falls, unfolds and settles, and mode 10 restores the walking bank.
  Other nonstandard live modes release below distance 130. Contact shares
  the large-spider retreat/damage path. Mode 1 collapses to a permanent corpse.
  Unlike SpiderLarge/Gorilla, this wrapper has no health-1000 activation gate.
* **Devil (38):** [helper `10AC:7149..7761`](devil-evidence.txt) and
  [its final instructions/support](enemy-attack-support-evidence.txt) preserve
  the full mode sequence: aim/idle (0), preparation (2/3), attack sound/pose
  (4), accelerating windup (5), ballistic leap (6), landing recovery (7/8),
  optional retreat/run (11), and line-of-sight release (10).
  Aim steers by 17; floor height is +23. Windup sets upward velocity 14;
  the leap decrements it and adds its arithmetic half to Y. Walls reverse
  the relevant velocity to minus its sign and set a 10..29 retreat timer.
  Distance <70 during the leap stops translation/ascent and applies byte-52
  life damage with hit ticks 6; ordinary selected contact uses hit ticks 8.
  Mode 10 uses the [native 2..30 /32 samples](enemy-sight-evidence.txt)
  with wrapped word products and collision mask `0x38`. Death mode 1 settles
  and fades the collapse blend to a permanent corpse.
* **Gorilla (39):** shares `10AC:5FE0` with Mummie, with speed **5**,
  animation increment **13**, floor offset **30**, and both random pausing
  and death disappearance disabled. It retains the signed health <1001 gate,
  alternating movement, pursuit, wall correction, distance-based attacks and
  packed bank/frame targets 11/16. Death completes the shared bank-3 collapse,
  then sets behavior `None`; health stays 1000 and no fading smoke is created.

### Spider slime flight and puddle

The [factory](enemy-attack-support-evidence.txt), `10AC:4106` variant 3,
uses the existing **FlyingArrow (41)** behavior/collider, not a new selector.
It copies the source model ID, selects one-based animation bank **2**, frame 1,
sets life 100, collision mask 1, radii 7/7, upward velocity 7, horizontal speed
7 from the clamped direction table, placement 1, byte-52 damage **95**, and
`itemValue=3`. Spawn Y is at least interpolated terrain +8. The lowest-health
allocator and `ReplaceWorldObject` preserve immediate renderer notifications;
if fallback slot 165 aliases the source, stop the spider substep after replacement
instead of overwriting the initialized projectile.

[Flight helper `10AC:47BA..4D7A`](slime-flight-evidence.txt), reached through
the [projectile wrapper](slime-projectile-dispatch-evidence.txt), moves X/Y/Z
every substep and subtracts gravity **every second substep**. Wall contact
stops horizontal movement and makes vertical velocity downward. Strictly below
the floor, clamp Y, clear all velocities, set `itemValue=103`, and morph
bank-2 frame **3 toward 2**. Dissolving advances blend by 6 per substep and
removes the object on a later substep starting at blend >=100.
Player overlap applies damage once, sets hit ticks 10 for nonzero strength,
and clears byte 52; a puddle cannot continuously damage the player.
Removal uses `SetObjectHealth` so its renderer instance disappears immediately.
Other FlyingArrow factory variants remain explicitly unrecovered.

`four-enemy-behaviors` covers all **37 large spiders, 7 harvestmen, 6 devils
and 14 gorillas** from original object tables, activated/dormant dispatch,
120 substeps per activated fixture on its actual terrain/collision map,
zero/batched ticks, isolated contexts/RNG, contact/death, ceiling release,
devil windup/leap/recovery, native Gorilla parameters, slime factory fields,
independent half-rate-gravity reference, puddle morph/damage/expiration,
creation/destruction hooks and fallback-source aliasing.
DX11 UI tests resolve actual Gorilla target-bank and slime/puddle meshes.
The existing full-record/RNG mummy regression tests remain unchanged.

## Tutorial positional sound and underwater lighting markers

[Native dispatch evidence](tutorial-ambient-underwater-evidence.txt) covers
`AmbientSoundPosition` (190), `0000:4EAF..4EF3`, and `UnderwaterColorAnim` (104),
`0000:3064..3193`. Level 50 contains two sound markers, native slots **100/101**,
and three underwater markers, slots **132..134**.

### AmbientSoundPosition (implemented)

This is a positional **effect-channel** sound source, independent of the
preconstructed environmental ambient loop.

* Once per active-object dispatch, including **zero-tick** frames, test
  DS:`F6BF`. The [native sound-toggle path](weapon-selection-tail-evidence.txt),
  `0000:CB30..CB40`, flips this byte and mirrors it into settings byte DS:`311F`.
  It is the effects-enable setting, modeled by existing `GameContext::soundEnabled`,
  not a new global timer or an independent ambient setting.
* When enabled, consume exactly one `Random(1000)` and play only when the
  **signed** word at offset 40 (`generalPurpose3`) is strictly greater than it.
  Zero/negative values still consume the draw but never attempt playback;
  1000..32767 always attempt playback. Disabling sound consumes no marker RNG.
* The four native playback arguments are sound-effect ID from byte **5**,
  cached positional volume DS:`05D0`, source **slot**, and signed word at
  offset **46** (`doorLockOrGroupBitmask`) as the per-source instance limit.
  Reuse `GetSoundVolumeAt` and `PlaySoundEffect` without new mutable state.
  This preserves random sample selection, inaudible requests and channel limits.
  The modern no-backend case retains RNG when sound is enabled and reports
  audio unavailability through the existing playback API.
* There is no cooldown, movement, lifetime reset or per-behavior-tick loop.
  The original two records use sound IDs **87/88**, probability **9/1000**
  per enabled update, and instance limit **2**, at `(1750,-87,2050)` and
  `(1760,-87,2050)`.

`ambient-sound` now also verifies both original markers against independent
LCG probability/sample draws across signed thresholds and zero/single/batched
tick counts. Tests cover exact source IDs, native attenuation, admission limits,
muting, inactive/disabled dispatch, unavailable audio and explicit invalid-ID errors.

### UnderwaterColorAnim (discovered only; deliberately not implemented)

The native routine animates **moving brightness patches**, not object glyphs,
texture frames or direct per-vertex colour writes:

1. Each behavior substep checks `(collisionPixel & 0x3F) == 1` at candidate
   `(posX + velocityX, posZ)`. If rejected, negate X velocity without moving;
   otherwise advance X. Then do the same for Z, using the updated X.
2. If both horizontal velocities are zero, initialize each with `RandomSigned(3)`.
   The existing native signed RNG replaces zero with +3.
3. On the **last substep only**, when DS:`D4FC` (`playerUnderwater`) is nonzero
   and the **pre-update cached** listener distance DS:`05D2` is **greater than
   100**, invoke `10AC:0000(x,z,1)` for all 25 X/Z sample positions with offsets
   `-60,-30,0,30,60`. Zero-tick dispatch does not move or add lighting.

The [shared light helper](lighting-evidence.txt), `10AC:0000`, rounds those
world samples to 100-unit tile corners and accumulates dynamic brightness.
Its gameplay word is represented by `LightingCache::AddAtWorldXZ`; the native
helper also updates the corner's renderer-side fixed-point shade accumulator.
The 25 calls are **world samples**, not necessarily 25 distinct tiles.

All three level-50 records are hidden helper objects, with initial X/Z velocities
`(-2,2)`, `(-1,1)` and `(-3,1)`. Their Y coordinates and model animation fields
are not updated by this handler. No process-global wind/color phase is involved;
dependencies are the context-owned underwater flag, cached distance, map and
per-frame lighting cache.

A future port needs a renderer path that makes these corner-light contributions
visible as underwater brightness/caustic-like modulation, in addition to the
object-local motion. Per the requested boundary, selector **104 remains an
unchanged `UnimplementedHandler`**, with no movement, RNG or lighting side effects.
Tests verify that boundary on the three original fixtures.

## Level-10 wind, leaves, rain and lightning

The six selectors below are implemented in
[WeatherBehaviors.cpp](Scaffold/WeatherBehaviors.cpp), with the user-approved
names shared by core, renderer catalog and dependency metadata. The previous
`RoofDoorHandler` name was misleading: selector 113 is rain emission, and
selector 102 is lightning, not another door controller.

| Selector | Name | Native entry | Role |
| --- | --- | --- | --- |
| 102 | `LightningGenerator` | `0000:2ED3` | Flash-band timer and later thunder |
| 108 | `WindController` | `0000:3250` | Shared wind approaching random targets |
| 109 | `AirborneLeaf` | `0000:32B4`, helper `10AC:9B99` | Tumbling, bouncing and obstacle response |
| 112 | `GroundLeaf` | `0000:32E5` | Ground skittering, then airborne transition |
| 113 | `RainEmitter` | `0000:350D` | Fixed-point pooled drop emission |
| 114 | `RainDrop` | `0000:35AB`, initializer `10AC:D682` | Falling drop and short-lived splash |

Evidence: [dispatch](level-ten-weather-dispatch-evidence.txt),
[helpers and recursive lightning](level-ten-weather-helpers-evidence.txt),
[rain admission](level-ten-raindrop-tail-evidence.txt),
[render-table request](level-ten-weather-flash-rain-tail-evidence.txt),
[load-time wind/sky/viewport state](level-ten-weather-context-evidence.txt),
and [masked collision lookup](level-ten-weather-map-query-evidence.txt).
`1E48:CF8B` uses the same world-to-map conversion as the existing pixel helper
and returns `(pixel & mask) == value`.

### Wind and the two leaf modes

`GameContext::windX/windZ` own DS:`2B0E/2B10`, reset to zero on level install
and unload. Wind runs once per dispatched object batch, including zero-tick
batches: `Random(30)==0` replaces the object's target X/Z velocities with
`RandomSigned(8)`, then `Random(5)==0` approaches both targets one signed step.

Airborne leaves run per tick. They sample terrain before vertical movement,
bounce upward at the floor, tumble their X/Z angles above it, and probabilistically
approach shared wind. Material mask 7/value 1 changes them to ground leaves
with a 100-tick grace counter. Blocking mask 56 causes retreat/reflected
horizontal velocity and shortens persistent leaves to health 100.

Ground leaves snap to the effective floor, occasionally take wind's signs as
horizontal velocity, and independently move X/Z one quarter of the time on
the matching material. Leaving that material counts down `itemValue`, then
switches to airborne mode. Both cases preserve the native RNG and remaining
substeps after frame-based death or a mid-batch behavior change.

### Individual raindrops and splashes

Emission is batched: low-word `itemValue*ticks + generalPurpose1`, with one
drop per 256 units and the remainder retained. Original level-10 slot 79 uses
rate 2000 and remainder 168 (roughly 7-8 drops per tick). Its first allocator
call merely clears a slot; the second usually selects that same unreserved
slot. Both calls and fallback-165 lifecycle behavior are preserved.

Drops spawn 100-349 units around the listener, biased by player heading, at
eye Y + 100 + `Random(70)`. The factory uses health 60, sprite model 1/bank 4/
frame 1, scale 29, display 13, blend 4, vertical velocity -19..-15, signed
wind/3 horizontally and random Y orientation. Spawn mask 8 rejects rain.
Separately, a ceiling over the **player's** tile rejects it while player-map
collisions are enabled; it is not a spawn-tile ceiling test.

Each drop is a native pooled object, not an emitter-only renderer particle.
Vertical movement is multiplied by tick count; horizontal movement happens
once per batch, even with zero ticks. Floor impact changes it to frame 2,
behavior None and health `Random(4)+1`; common lifetime processing removes
the splash. No rain contact-damage behavior was added.
Renderer display mode 13 was missing from sprite classification, initially
making both drops and splashes invisible despite successful simulation.
It is now presented through the existing unlit sprite path using the original
bank-4 frames and scale 29/64. Exact DOS mode-13 shading remains unrecovered;
this does not claim to reproduce its palette-table treatment.

### Native lightning geometry and later thunder

The native sky gate is loaded from the sky bitmap (height plus one); normal
successful asset loading is represented by `Level::hasSky` from `LEVELS.INF`
byte 96. Level 10 selects `GRAFIK\TUR60.256`. `GameContext::skyEnabled`
owns the gate. The unrelated distance-based sky toggle (178) is recovered above
and intentionally omitted from the modern renderer.
No sky freezes selector 102's timer and RNG. A player-tile ceiling suppresses
flash geometry after the native admission draw.

The generator decrements signed `generalPurpose2` each tick. At resulting
81/83/85/87/89, `Random(2)==0` may flash. At 2..80, `Random(3)==0`
decrements the timer an extra step. When the timer is already nonpositive,
the next tick resets it to `Random(1000)+200`, picks screen X
`Random(400)-80`, and requests sound effect 102 with randomized native volume
and per-source limit 2. Its original samples are 102, 25 and 103.
Thus thunder follows the preceding flash band and accelerated tail; this is
not a fresh independent delayed-sound timer. Original slot 82 starts at 461.

`10AC:BBD2` generates **screen-space**, not world-space, lightning:
next X = wrapped X + `RandomSigned(20)`, next Y = Y + 6 + `Random(15)`.
An endpoint below the player's screen horizon stops the call after both RNG
draws. Otherwise it emits palette-250 line X/Y -> next X/Y, recurses from
the endpoint, then draws `Random(5)` and may recurse into a second branch.
The implementation uses an explicit DFS stack, retaining complete line order
and postorder branch RNG without arbitrary geometry caps. Horizons that
would wrap native vertical coordinates fail explicitly.

`GetLightningFlashes()` exposes all native unclipped segments in the normal
360x240 viewport, plus palette index 250 and render-table request 16.
Native palette/light-table application is not implemented; DX11 now supplies
a deliberately enhanced textured 3D bolt and distant dynamic light instead.
The list clears at the next `UpdateObjects` batch and on load/unload; modal or
paused presentation retains the last world-frame snapshot. Multiple flashes
within catch-up ticks remain separate records.

`OnLightningShown(const LightningFlash&)` notifies the host after each flash
has been added to that snapshot. `OnLightningHidden()` fires once after clearing
a nonempty batch, including immediate clearing at load request and unload.
Several flashes can therefore receive separate show callbacks before one
hide-all callback. No hide is emitted while gameplay is paused/modal.
The show argument is borrowed for the callback; retained geometry must be copied.
`sourceSlot` and optional native `sourcePosition` identify the generator,
not a recovered physical strike. Direct standalone geometry has no source.

The DX11 `GameAppContext` forwards show/hide to `LightningPresentation` to create
and remove textured 3D bolt instances and distant dynamic lights.
Host callback failures propagate rather than being silently swallowed.
Core tests cover callback ordering, batched flashes, source metadata, pause,
deferred loading, duplicate hides and part unload; DX11 WARP tests verify actual
visible rain/splash billboard pixels from the original level-10 assets.

Per-line `thickness1/thickness2` are a user-requested non-native enhancement:
full screen-pixel widths begin at 2, decrease toward the horizon, and use 55%
of the parent's branch weight on secondary recursion. Terminal segments have
exactly zero endpoint width. Child counts are tracked by recursion parent,
not inferred from possibly overlapping screen coordinates. No additional random
draws or altered native endpoints/branch ordering are introduced.

The host projects these lines into a camera-oriented plane 1800 native units
away, using existing `SetTexturedLine` vertex stretching, an additive glow
texture, and 128-segment chunks to respect byte-addressed second vertices.
A radius-3000, intensity-60 cool-white light at the bolt's distant lower region
brightens remote surfaces and reaches the player. This
placement is an artistic approximation, not recovered world-space lightning.
Models and lights are removed in hide, including loading, unload and shutdown;
only the reusable glow texture remains cached. WARP tests verify visible strips,
actual distant and foreground illumination, chunk completeness and
multi-flash cleanup.

### Locked building entrance and validation

Original slots 37/38 are existing collision-120 teleporters, paired via IDs
1/2. Entrance slot 37 requires key 99 (original slot 63), consumes that key
through ordinary unlocking, and teleports to slot 38 on the next manual
interaction. Destination velocity Z enables its interior presentation mode
and its arrival cooldown resets. Ordinary door 85 requires key 1, so key 99
is not a master key. No new teleporter path was necessary.

[WeatherTests.cpp](Scaffold/WeatherTests.cpp) checks independent wind/leaf and
recursive-lightning references across many seeds, exact RNG order and line
shape, thunder timing/sample/source/volume, roof/sky admission, rain rate and
overflow, slot lifecycle, floor splashes, zero-tick differences, snapshot
reset/freeze behavior, and the original level-10 weather and locked entrance.

## Level-24 swamp audit and fog clouds

The original `OBJPOS24.DAT` has 29 active `FogParticle` objects.
Their handler at `0000:3405` is recovered in
[swamp-fog-evidence.txt](swamp-fog-evidence.txt). The native object loop caches
the X/Z listener distance from `10AC:202A` in DS:`05D2` before dispatch.

- Field 42 becomes the arithmetic signed-word shift `(distance - 50) >> 6`.
  Transparent sprites render `min(field42 + 1, 6) / 6`: clouds disappear
  below 50 native units, fade through six bands, and regain full opacity at
  370 units. This is X/Z distance, not a renderer camera-to-sprite 3D length.
- Field 38 advances by the old velocity Z and wraps to 0..511 **once per
  dispatch**, even for zero ticks; it is not multiplied by tick count.
- `Random(40) == 0` changes velocity Z using the existing `RandomSigned(4)`
  helper, including its zero-to-positive-radius substitution.
- Y becomes native floor height plus 6 plus the signed high word of
  `Sine(phase) * 5`. The sine is the original clamped table; negative
  products round downward. X/Z remain fixed.

**Intentional modern override:** the fog handler now stores
`clamp(distance - 50, 0, 320)` in field 42, retaining every distance unit
instead of the native coarse transparency bands. Fog sprite opacity is
`clamp(field42 / 320, 0, 1) * 0.4`: transparent at/below 50 units,
linearly fading to a maximum **40%** at 370 units. The altered field-42
meaning is specific to fog; other sprite behaviors keep their native bands.
This visual deviation is commented in both the handler and renderer
property accessor. Native bobbing, RNG and update timing remain unchanged.

The old renderer-only `FogParticleObject` also faded near the camera, but
that animation is not the GameCore path. Restoring the native handler
lets the existing sprite-property synchronization carry proximity opacity
to the renderer; no new renderer fog policy is needed.

[FogParticleTests.cpp](Scaffold/FogParticleTests.cpp) covers every fade-distance unit,
positive/negative bobbing, phase wrap, zero/multiple ticks, independent RNG
references and repeated near/far updates of all 29 authored clouds.
Renderer tests verify the 28 visible clouds' actual alpha-blended material
opacity, strict per-unit progression and the 40% cap. The remaining authored fog object
is a zero-size, normal-display dummy, not an extra visible cloud.

Authored native-handler status:

| Behavior | Active original objects | Status |
| --- | ---: | --- |
| FireFly | 6 | Implemented, including activation and shared flight |
| Switch3 | 2 | Implemented, including ordinary switch-to-door interaction |
| UnreachableKey | 1 | Implemented, including automatic weapon-contact pickup |
| Moon | 1 | Native handler unrecovered; renderer moon placement already exists |

The other authored selectors have recovered handlers or intentionally use
shared/no-specific-case processing. This audit concerns authored object
dispatch coverage, not proof that every level puzzle or presentation path
has been exhaustively recovered.

### Fireflies, rotating switches and the hut key

[Native dispatch](swamp-behaviors-evidence.txt) and
[support evidence](swamp-support-evidence.txt) recover these three handlers.

- **FireFly (19), slots 82..84 and 87..89:** each behavior tick has a
  one-in-20 chance to add `RandomSigned(1)` to word-34 speed, then clamps
  speed to 0..4 and draws `Random(200)` for the animation step. It invokes
  the same `10AC:3391` flight helper as indoor bats, with a height limit of
  floor +45 instead of +10000. Only the first tick of a dispatch advances
  the animation phase, but every tick consumes its phase RNG draw.
  The shared implementation preserves fixed-point vertical movement,
  obstacle avoidance, native ceiling/death states and sound behavior.
  Initial health 1010/1011 means the original fireflies wait for activation
  groups 10/11; the wrapper still updates its speed/RNG while dormant.
- **Switch3 (53), slots 60 and 65:** `winY` approaches the target stored in
  `velocityY` by `abs(wrap16(word38 * behaviorTicks))`. This is a linear
  signed angle, not a shortest-path circular rotation. On exact arrival,
  collision type and behavior become zero, leaving the collision mask
  untouched. The ordinary switch interaction installs rate 6 and activates
  authored groups 4/3, opening doors 59/24. Both original switches turn
  from 128 to -30 in 27 one-tick updates.
- **UnreachableKey (127), slot 17:** once per dispatch, even with zero
  behavior ticks, temporarily sets mask 2, finds the first overlapping
  object, then clears its mask to zero. Only behavior 2
  (`WeaponDamageCollider`) with damage byte 5 calls the existing pickup
  path. A real shovel swing generates that contact; the handler does not
  inspect selected weapon or require Enter. It stores the complete key
  in the first empty inventory slot and removes the world object through
  lifecycle hooks. Full inventory leaves the key available for retry;
  a nonqualifying first hit masks later contacts, as in the native query.

[SwampTests.cpp](Scaffold/SwampTests.cpp) covers all nine authored objects,
switch arithmetic/wrapping and door activation, all 256 contact damage
values, collision/ordering/inventory gates and actual shovel-animation
pickup of the original hut key. Original fireflies run on real swamp
geometry and retain all object bytes across native save/load. Subsequent
continuation is compared using matching RNG streams; the original save
format does not serialize the RNG seed.
[BatIndoorTests.cpp](Scaffold/BatIndoorTests.cpp) additionally compares
8192 bat/firefly cases against an independent full-record arithmetic/RNG
reference, protecting existing bat behavior during shared-helper extraction.

## Globals and dependencies

[BehaviorMap.json](Scaffold/BehaviorMap.json) records, for every catalog entry:

- Original case entry.
- Whether a specific branch exists.
- Reachable instruction count inside that case.
- Absolute DS addresses referenced directly.
- Direct near/far calls, using module-relative addresses.

These are dependency leads, not assigned variable meanings. The traversal
follows case-local branches/loops but **does not enter callees**, and stops
before shared postprocessing at `5110`. Register-indexed memory and segment-
overridden memory are not claimed as absolute DS globals.

Thus BatIndoor's direct-global list is empty even though its now-recovered
movement helper uses listener coordinates, player eye/body height, terrain,
collision-map memory, sound dispatch and the shared RNG. Shared globals are
modeled once, not independently inside each handler.

The scaffold models the existing DS:`04CD` behavior-enable gate as an explicit
context input. It does not reconstruct all preconditions/global state.
The shared gameplay prefix and slot iteration are implemented by `UpdateObject`
and `UpdateObjects` below. Render-list postprocessing, player movement,
platform input polling, rendering, and hardware audio mixing remain unimplemented.
Sound-effect selection, its shared random-seed update, and backend dispatch
are implemented below. There is no
integration into the renderer yet.

### Shared object updates and allocation

`UpdateObjects(context)` processes original slots **2..164** sequentially,
in place, returning 163 `DispatchResult` values in slot order. Slot 1 is the
player; slots 0 and 165 are excluded. Later slots observe changes from earlier
handlers, including any future spawns. `UpdateObject(object, context)` exposes
the same recovered gameplay prefix for one object. The console now uses this
loop. `DispatchObjectCase` remains the lower-level, isolated case API, so it
does not apply the shared prefix a second time.

Native order, from `0000:1094`:

1. Skip objects whose signed health is <= 0 at entry.
2. For display values **50..120 inclusive**, request effect 62 (`Burning`),
   at distance scale 3, shared source 451, concurrency limit 2.
   Subtract `Random(frameTickCount + 1)` from the display value; a result
   below 50 becomes `VectorOilTint` (22).
3. When `objectCollisionsEnabled` (DS:`D500`) is true and health is < 1000,
   approach zero by `tickCount`, without overshooting.
4. Respect `behaviorDispatchEnabled` (DS:`04CD`), then execute the case.
   **Do not recheck health here:** an object expiring in step 3 still gets its
   last behavior update. A handler can set health back to 1000.

`frameTickCount` is the separate DS:`D4CA` snapshot used by burning;
`tickCount` is the object routine's argument. Hosts normally set both to the
frame's pending ticks, as the console does with `--ticks`. Keeping them
distinct preserves the native helper's actual source. `GameContext::Random`
shares the existing Turbo Pascal seed/update with sound variant selection.

There is **no unconditional position/velocity or angular-speed integration**
in this prefix or the shared suffix. Motion remains in the individual
behaviors/helpers: moving WaterDrop or SmokeFading again here would double
their movement. The suffix at `5110` works on distance/scene-list assignment,
not a universal physics update; it is not implemented in the renderer-free
library. The loop now resets DS:`D4FF` before dispatch; an opened activated
ladder can set it for the following movement frame.

Two context methods reproduce the allocators, including their side effects:

| API | Native address | Selection |
| --- | --- | --- |
| `FindFreeObjectIndex()` | `1E48:2049` | First slot 2..164 whose health is exactly zero; otherwise 165 |
| `FindFreeOrLowestHealthObjectIndex()` | `1E48:2085` | First zero-health slot; if none, first strict minimum health below 1000; otherwise 165 |

**Both clear all 54 bytes of the selected record before returning.** Neither
marks it occupied; the caller must initialize it immediately. Negative health
is not free for the first allocator, but participates in the second allocator's
signed minimum. Equal minima keep the first slot. Slot 165 is a native scratch
fallback, not an exception, null result, or additional updated world object.
An exhausted allocation can therefore overwrite an earlier scratch result.

Evidence: [object-update-evidence.txt](object-update-evidence.txt). Tests cover
all signed health words at representative ticks and both countdown gates,
expiry ordering, unchanged positions/angles, allocation bounds/clearing,
burning bounds and audio admission, and all seven independent input actions.

### Host-driven runtime integration

The renderer-independent `GameContext` can now serve as the game manager.
Its host-driven lifecycle is separate from the older, modal
`RunApplication` / `RunApplicationStep` recovery harness. Do not run both loops
on the same live context. The nonblocking controller is implemented in
[ApplicationFlow.cpp](Scaffold/ApplicationFlow.cpp); behavior implementations
remain in their free handlers.

#### Loading and ownership

The host subclasses `GameContext` and implements one service hook:

```cpp
class RendererGame final : public Desperabis::GameContext
{
protected:
    void LoadLevel(const Desperabis::LevelLoadRequest& request) override;
};
```

`StartLevel(levelNumber)` calls this hook exactly once and enters `Loading`.
The hook may complete immediately or start asynchronous asset loading.
Marshal completion back to the game thread; the context is not thread-safe.
Keep the context alive until host jobs are cancelled or joined, and do not
move it while jobs or renderer references target it.

Construct a `LevelLoadData` containing:

- An owned `Level`, including its mutable collision map, decoded geometry,
  and recovered surface metadata needed by the chosen level's behaviors.
- The 166-slot object array in **native indexing**: reserved 0, player 1,
  ordinary objects 2..164, fallback 165. Do not assume the renderer's vector
  indices match these slots.
- The level's `floorRepeatHeight`, when applicable.
- For a fresh level, call `InitializeLevelPlayerSpawn(data, viewDirection)` after
  loading geometry, or explicitly supply `playerSpawn = PlayerCamera{eyePosition, viewDirection}`
  for a recovery fixture.
  `GameContext::InitializeLevelPlayer`, called by `CompleteLevelLoad`, replaces
  slot 1 with a clean normal player (health 1000, mask 3, radii 15/23) and converts
  eye Y to object-center Y. Normal play supplies direction only, not
  gameplay constants. If `playerSpawn` is absent, the supplied slot-1 record is
  preserved unchanged for explicit player-state restoration and recovery fixtures.

For fresh levels, the host's current `LoadLevel` override calls
`LoadLevelGeometry(request.levelNumber, data)`, then
`LoadLevelObjects(request.levelNumber, data)` and
`InitializeLevelPlayerSpawn(data, viewDirection)` before completing the load.
This GameContext helper constructs `LEVEL\OBJPOS<n>.DAT` and calls the protected
virtual `LoadFile(std::string_view)`, returning `std::vector<std::uint8_t>`.
The host implements byte retrieval only; file failures must throw (the default
implementation throws an explicit missing-service error). Names are logical
ASCII asset paths, not host filesystem paths.

**Modern depth-buffer clearance (fresh loads only):** the optional
`OnFreshLevelLoaded` host callback runs after object installation but before
publishing the ready state, resolving attachments and sending creation events.
The DX11 host places static ground keys at the floor under their origin plus
four DOS units; polygonal oil/puddle objects and near-floor thin decoration
use two units. Native object Y uses the nearest integer DOS floor height plus
the corresponding clearance, regardless
of its previous Y. Animation/model bounds can be oversized, so neither their
bottom nor footprint corners determine this height. Bounds only identify thin
decoration; explicit keys and oil/puddle objects do not require model bounds.
World objects with water/mirror-receiver materials are also recognized as
puddles independently of native behavior/collision fields. Level 10's reflective
puddles also occur as grid-spawned model instances, not ordinary native object
records; these retain their grid-floor anchor rather than using object clearance.
Some have 7.9-unit bounds height because of raised details, so the whole model's
height is not a reliable way to identify its ground surface.
Static map frames still use converted model bounds to move away from their nearest
authored grid wall, retaining their original mounting side and clearing it
by two units. Only native XYZ changes; inactive objects, sprites and attached
objects are excluded. Floor objects reset to the same fixed height on fresh
loads, while already clear wall frames stay put. Corrections are idempotent.

Grid-instantiated models, including puddles and controlled river-floor variants,
retain their authored terrain anchor in fresh and saved scenes. At model load,
only near-zero textured quads spanning the full tile footprint are snapped to
local Y=0; puddle triangles and other details keep their authored heights.
Model water receivers use a 0.5-DOS-unit material depth offset against coplanar
ground; backing ground geometry and reflection planes remain unchanged.
The object clearance
policy is an intentional departure from the depth-buffer-free native painter's
renderer, not recovered native positioning logic.
Both original and deferred save restoration bypass the callback; the renderer's
SPL load also disables raw-object corrections. Saved positions
are never normalized. Regressions cover the original tutorial keys, level-11
map frame, level-10 polygonal floor decals, physical/padded edges, water planes,
idempotence and byte-preserving save loads.
Renderer-driven `PopulateScene` creation applies the same policy to per-object
copies, never mutating cached authored records.

GameCore validates complete 54-byte records and a maximum of 163 objects,
then decodes ordinary slots 2..164, clearing unused slots and preserving
reserved slot 0, player slot 1 and fallback slot 165. An empty, successfully
read file represents zero objects, not a missing file. Invalid sizes are
rejected before changing the destination. Record `i` maps to slot `i+2`,
retaining the existing integration mapping; native initialization is not fully
traced. File/parsing exceptions propagate through `StartLevel` into the existing
load-failure state, leaving the previous world intact.

`LoadLevelGeometry` reads `LEVEL\FELD<n>.256`, decodes its planes and calls
`Level::BuildCollisionMap` before objects run. The host supplies only level
number and initial view direction, not geometry bytes, spawn position, or gameplay object records.
The default `LoadLevel` does not yet load a complete level; other metadata,
surface-height tables, sound configuration and presentation assets remain separate.

#### Normal map start and one-shot LevelStartOverride

[player-start-evidence.txt](player-start-evidence.txt) traces normal selection
at `1E48:1CC6`, its fresh-load call with argument 1 at `0000:05D3`, and
the behavior-121 case at `0000:37DD`.

`InitializeLevelPlayerSpawn` scans the native wall-texture plane for the
**exact byte `0xE1`**. Columns are scanned outermost, rows innermost; the last
matching tile wins. Other shape-7 bytes such as `0xEF` are not normal starts.
For zero-based column `c`, row `r`, eye X/Z are `150+100*c`, `4050-100*r`.
Eye Y is the pending level's native `GetTerrainFloorHeight(X, 0, Z) + 45`,
including its repeat-height setting, not a renderer float height or a query
against the previous installed level. View direction is preserved.

The original helper retains existing coordinates when no marker matches.
For a fresh GameCore load, missing markers instead fail explicitly rather than
silently inheriting a previous level's position. All 36 complete original FELD
fixtures have a normal marker. Missing geometry and invalid terrain corners
also fail before assigning the spawn. Explicit player records and recovery
spawn overrides remain supported; save restoration does not reselect a marker.

`Function_LevelStartOverride` uses the existing native `OverlapsPlayer` helper:
collision gating enabled, matching masks, and strict XYZ overlap. Only health
**exactly 1000** activates it. It copies just the object's six XYZ bytes into
slot 1's **object-center** position and consumes itself by setting health to 0.
It does not change direction, movement speeds, inventory, sound, or RNG state,
and does not require the interaction key or positive player health.
The loader does not unconditionally use every behavior-121 object as a spawn.

Tests cover all complete original level markers, duplicate scan priority,
pending-level terrain interpolation, eye/center conversion, error atomicity,
the exact contact/health gates, and both original behavior-121 records.
In level 17, the actual map start overlaps the health-1000 object at
`(1095,66,3392)`: its first behavior update puts the eye at Y=91, then gravity
begins the drop without retriggering. Level 23's initial health-2000 record
correctly does not fire unless other gameplay changes its state to pass the gate.

Call `CompleteLevelLoad(request.id, std::move(data))`. Validation occurs before
replacing the current world, including validation of lighting-center coordinate
division. The context takes level ownership and installs its internal
geometry/collision views. It resets per-level messages, group masks, collision
selection, light contributions, and the shade-noise accumulator, then selects
`Gameplay`. Inventory, gold, weapon state, RNG, and host service settings survive
level transitions. **This is a direct level start, not recovered full new-game
initialization.** Initial spawn coordinates/direction and level-specific data
still come from the host; normal player-state construction belongs to GameContext.
Stop previous-level audio voices in the host as part of loading.

Only one load may be pending. Every request has a new ID, so duplicate or stale
completions/failures throw rather than install the wrong world.
`FailLevelLoad(id, message)` records `LoadFailed` and an inspectable error string;
an exception from the synchronous hook is also recorded and rethrown.
Invalid completion data throws without partially installing it; the host can
report failure or retry completion with valid data. During loading/failure,
the previous world remains available for display, but simulation does not
silently resume. `StartLevel` can retry after failure with a fresh request ID.

Contexts are noncopyable because they own mutable level state. Move support
retains the recovery harness's reset-by-temporary idiom; it is not a mechanism
for relocating a running async host. The existing public state and borrowed
`level` / `collisionMap` fields remain for low-level recovery tests. Host-driven
code must not replace those installed pointers; `Tick` checks them.

#### Tick, input, presentation, and timing

Interactive hosts advance the application once per frame, even when gameplay
does not advance:

```cpp
const auto frame = game.UpdateApplication(elapsedSeconds, input);
if (frame.tick && frame.tick->status == Desperabis::GameTickStatus::Advanced)
{
    // Inspect frame.tick and synchronize renderer instances.
}
// Advance world animation/shader clocks only by frame.worldDeltaSeconds.
// Execute game.GetApplicationPresentation(), without interpreting input/layout.
```

The host sets `MainMenuKey` (F1), `InventoryKey` (F2), the four UI arrow states,
`UiConfirmKey` (Enter) and `UiCancelKey` (Escape), just like movement keys.
GameCore samples each key once, handles page-key/confirm/cancel rising edges,
and supplies navigation repeat (350 ms initial delay, then 100 ms; at most
one repeated step per frame). F1 opens the main menu; F2 opens inventory
only with a ready level and the native shared gate enabled. The main menu
supports Resume/New Game/Load Game/Save Game/Quit; the part selector supports Up/Down, Enter and
Escape, sharing the same navigation repeat and transition input gates.
New Game is disabled during an outstanding load. All three parts are exposed
for development rather than emulating the native DS:`3131` availability gate.
The selector uses a static text recipe, not the native animated carousel.
Escape resumes only when a loaded game and the native gate
allow it. Quit is a core state, translated into window shutdown by the host.
Unsupported nonblocking pages throw rather than invoking a blocking callback.

The core accumulates gameplay at 33 Hz with a one-second catch-up cap.
Entering/leaving a page, explicit pause, loading and load completion discard
modal/fractional catch-up. Transition frames do not simulate. Keys held at a
page transition are blocked from gameplay until released; Enter cannot close
a page and interact with the world in the same press.

Inventory implements the recovered 4x4 nonwrapping navigation, separate focus
and source, full-record move/swap/self-swap, Back, Escape, and selected-medicine
Use. Hand slots accept nonweapons. Swaps share the weapon-selection helper,
including weapon-6 hand tracking and registry refresh. Medicine uses
`ApplyPlayerLifeDelta(29491)` and preserves the native final-dose refund,
inclusive maximum clamp, suppression and empty-record cleanup.

The recipe contains fills, aligned text, bitmap references, the native health
meter and model pictures, with explicit placement, palette states, model
frames/pose/depth and the original **360x240** canvas.
It contains no renderer handles. UI model pictures retain the byte-50
`2*value+50` depth; sprites and associated model textures remain distinct.
The DX11 executor is local to the game app; no shared renderer fields or
virtual hooks were added. It caches 2D meshes, retains aspect ratio and
letterboxes the canvas. It never mutates inventory or shared world materials.

Inventory now uses original artwork rather than placeholder frames/buttons:
`AMA_ANI.AN2` supplies the grid, mirrored hands, Back and Use; level sprite
slot 1 supplies the resource pictures (`ANIM4.AN2` or part 2's `ANIM12.AN2`).
Bitmaps retain native pixel sizes and metadata
anchors. `OPSET10.256` supplies the original focus, source-pulse and unavailable
palette remaps, applied privately by the game-local executor. The health meter
uses the original 90-pixel gradient and two-stage horizontal/vertical palette
lookups, not a stretched generic bar. See the
[recovered inventory layout](HighLevelStructure.md#original-inventory-artwork-and-placement).

This still does **not** claim pixel-identical DOS rendering: model projection,
model centering and the disabled electricity model's tint use the modern
adapter; the per-item description/animation path is not yet ported.
The main menu and part selector remain functional text presentations. Advancing source phase
by 17 at 33 Hz is a port timing policy, not a measured native inventory-loop
frequency.
Story introductions and recorded cutscenes now use nonblocking playback.
Native chapter artwork/unlock metadata, settings and save/load page UI remain
unimplemented and can be added as further nonblocking page handlers.
The host's Tab level navigation remains a development shortcut, not game flow.

`ApplicationUpdateTests.cpp` tests routing, gates, timing, input leakage,
navigation/repeat, all three new-game starts/resets/failures, cancellation,
same-part reloads, Tab reachability to level 16, all pulse phases, record swaps, hand references, native potion
boundaries and recipe contents. DX11's `ApplicationUiTests.vcxproj` renders
original items through D3D11 WARP at native/wide/portrait sizes, verifies cache
stability/material isolation, and rejects D3D11 errors.

Low-level recovery callers can still advance an explicitly timed tick:

```cpp
const auto result = game.Tick({ behaviorTicks, frameTicks }, input);
if (result.status == Desperabis::GameTickStatus::Advanced)
{
    // Inspect result.interaction and each entry of result.objects.
    // Synchronize renderer instances from game.GetWorldObjects().
}
```

`InputHandler` and `AudioHandler` remain the narrow input/audio service
interfaces. Neither entry invokes the old modal UI virtuals. `SetPaused(true)`
or a menu page other than `Gameplay` suspends gameplay; `UpdateApplication`
continues processing page input without advancing the world.
The loading lifecycle is independent of native numeric `MenuPage` values.
A partial basic horizontal controller is
now wired into `Tick`, with its exact scope documented below.

An advanced tick runs in this host-integration order:

1. Install the explicit behavior/frame counts; run basic player movement when
   enabled, then refresh listener X/Z from player slot 1.
2. Clear dynamic lighting once around that position, preserving the selected
   active radius, and clear `field_DC34` once.
3. Resolve player contact and interaction input, including the door occupancy
   marker needed by the following object updates.
4. Run the recovered sequential object loop. Prompt storage and countdown belong
   to the app; the DX11 app advances its timer once after an advanced tick.

This orchestration is a host-facing integration policy, not proof that the
complete original frame loop has been recovered. Rendering, native player
movement/contact damage, menus, and many behaviors are still incomplete.
`GameTickResult` exposes the interaction result and all 163 dispatch results,
including `UnimplementedHandler` and `NoSpecificCase`; hosts must not interpret
an advanced tick as a claim of complete gameplay.

For direct `Tick` callers, the host owns wall-clock conversion and scheduling.
Both explicit counts must be nonnegative signed words; `Tick` adds no clock
or catch-up cap. `UpdateApplication` instead supplies the 33 Hz timing policy
described above. One call with ten ticks is not necessarily equivalent
to ten calls with one tick, because several behaviors consume RNG once per
call. A **zero-count tick still updates**. Do not call it as a render-only
poll: render the last world state instead. `UpdateApplication` never invokes
a zero-count `Tick`. Loading/paused/failed ticks consume
no input/RNG and do not clear lighting or age prompts.

The game world is authoritative. Use the const `GetWorldObjects`, `GetLevel`,
and `GetLightingCache` views to synchronize renderer-owned presentations by
stable native slot. Handle allocation, disappearance, and changed model/display
fields; do not cache an assumption that a slot always represents the same
object. Disable duplicate renderer-side simulation for game-controlled objects.
The actual renderer synchronization and visual-lighting adapter are not
implemented in this step.

`GetPlayerCamera()` returns a value snapshot based on player slot 1: `position`
contains DOS eye X/Y/Z, and `direction` contains the raw view-vector
words (`velocityX/Y/Z`), **not** the player's Euler fields. The renderer can use
`Level::DespToPos` for position and normalize `(-direction[0], direction[1],
direction[2])` for its forward vector, matching the existing player accessor.
For an installed world, eye Y is reconstructed as
`posY + collisionRadiusY + 2`, with native word wrapping: `E1F4..E210`
stores the object center by subtracting those values from working/view Y.
**Do not add a further renderer-side eye offset.** No hover-camera adjustment,
projection parameters, or renderer dependency is added. A zero direction remains
zero: the host must not normalize it as a valid orientation.
The getter always reads the current record, even when paused or during a level
transition/failure; use `GetLoadedLevelNumber()` to establish whether a world
has been installed. Before a level is installed it exposes the initial
zero-filled player record, not a fabricated valid camera.

#### Duplicate enums and the 54-byte boundary

Do **not** `reinterpret_cast` the unrelated renderer/game object types.
The renderer's `RawGameObject` wrapper is larger than 54 bytes: it also contains
level/index metadata. Even two equal-size structs are not automatically legal
aliases under C++ object-lifetime and strict-aliasing rules.

Copy just the native payload using the checked boundary:

```cpp
static_assert(sizeof(rendererObject.m_rawBytes) == sizeof(Desperabis::RawGameObject));
const auto object = Desperabis::DecodeGameObject(
    rendererObject.m_rawBytes, sizeof(rendererObject.m_rawBytes));
Desperabis::EncodeGameObject(object,
    rendererObject.m_rawBytes, sizeof(rendererObject.m_rawBytes));
```

Both functions require a non-null, exactly 54-byte buffer. Game-side size,
offsets, and trivial-copyability remain compile-time checked; renderer payload
size is also asserted. Renderer wrapper metadata is not copied or overwritten.
This preserves behavior as a 16-bit ID, `behaviorParameter` at 52, and the
independent `spriteScale` byte at 53. The renderer's existing combined-word scale
accessor is intentionally unchanged pending native rendering verification.

Enum **numeric IDs** are the interoperability contract, not their C++ storage
sizes or current names. The `game-runtime` test compares every renderer entry
in `BehaviorType`, `CollisionType`, `DisplayType`, and `WeaponType` against the
game header, including implicit enum increments. The intentional behavior-name
alias `SwimmingParticles` -> `FloatingDebris` preserves ID 117. Game-only recovered
entries are allowed. A negative test verifies that changing an existing ID fails.
The long-term direction is one shared canonical definition, but consolidating
enums or renderer accessors is not required for this byte-copy bridge.

### Gameplay lighting cache

`GameContext::lightingCache` owns a **21x21 signed-word contribution grid**.
It represents only the dynamic-light word at offset `10h` in the original
24-byte corner records, not their projection or render-list fields.
[Lighting.cpp](Scaffold/Lighting.cpp) implements the gameplay portion of
`10AC:0000`: source X/Z are rounded using wrapped `coordinate + 50`, divided
by 100 with the native signed-byte quotient limits, then made relative to
the center's truncated tile coordinates. Contributions add with signed-word
wrapping, including negative values; no brightness clamp is invented.

```cpp
context.lightingCache.Reset(playerX, playerZ);
context.soundListenerX = playerX;
context.soundListenerZ = playerZ;
UpdateObjects(context); // LightSource objects contribute automatically.
// Optional additional contributions during the same frame:
context.lightingCache.AddAtWorldXZ(lightX, lightZ, contribution);
const auto value = context.lightingCache.contributions[10][10];
```

Storage is `[relativeX + 10][relativeZ + 10]`, with **positive world Z** in
the second index (not the reversed row order of the level planes).
`Reset` clears every contribution and captures the frame's center. Its
optional radius models DS:`3117` and defaults to 10; only 0..10 fits the
native cache. `AddAtWorldXZ` returns false when culled by that radius,
otherwise true. Invalid radii and signed-byte division overflow throw before
changing the cache, rather than allowing DOS-style out-of-bounds writes.

Reset **once per frame before collecting lights**, not per object. It is an
explicit frame operation, just as the native cache clear is outside
`0000:1094`; `UpdateObject`, `UpdateObjects`, and direct case dispatch do not
clear it. This lets multiple update passes contribute to the same frame.
Moving the center requires another reset, since stored indices are relative.

`LightSource` (`0000:1488`) now populates this cache during ordinary
object updates and isolated case dispatch. It preserves the native order:

1. If the signed, wrapped Manhattan listener distance is in **0..300**,
   add `Random(0xEFFF)` to `GameContext::field_DC34` with word wrapping.
2. Add **`Random(30) + 5`** to the object's nearest X/Z cache corner.
3. Draw `Random(100)` even when the light was outside the cache window.
   If `tickCount` is strictly greater, play `soundEffectId` at object byte 5
   as the sound-effect ID, using attenuated object volume, the object's
   world slot, and instance limit **2**. Effect byte zero means no sound.

The same shared distance calculation is exposed by `GetSoundDistanceAt`;
DS:`D4FA` suppression forces distance 10000 for both the near-light test and
sound attenuation, but does not disable lighting. The object's own 54-byte
record is unchanged by its light case.

The legacy-named `field_DC34` preserves the observed accumulation.
A subsequent trace found that the timer passes it to the RNG and stores
the result in DS:`DC36`; a shade-selection helper adds that unsigned word
before discarding a fixed-point fraction. This supports **shade dithering**,
not a large thunder flash. The timer and shading consumer are not ported.
The original clears DS:`DC34` each frame (`0000:E345` / `E6EB`), but
`LightingCache::Reset` does not clear this separate context field; frame
integration must reset it separately. See
[the follow-up findings](Findings.md#light-noise-versus-a-lightning-flash)
and [lighting-shade-evidence.txt](lighting-shade-evidence.txt).

Static brightness remains packed in `Level::surfaceFlags`. No textures,
interpolation, projection-field updates, rendering, or renderer integration
are included. `PulsatingLight` is also implemented below; other unrecovered
light-emitting cases remain explicit placeholders.

Evidence and full DOS record details:
[lighting findings](Findings.md#static-brightness-and-dynamic-tile-corner-lighting)
and [lighting-evidence.txt](lighting-evidence.txt). Tests cover all 65,536
source-coordinate words on both axes against independent arithmetic,
negative/edge centers, active-window culling, full-grid indexing, clearing,
accumulation/wraparound, validation, and context isolation. LightSource tests
add all 65,536 low-word seeds at near/far distances and both strict sound
threshold outcomes, configured sample selection and source limits, signed
distance/suppression boundaries, unchanged object records, multi-light
world-loop accumulation, culled-light RNG, dispatch gates, and successive
frames with explicit resets.

### PulsatingLight: randomized pulse speed and one-corner lighting

Behavior **23**, `Function_PulsatingLight`, implements the complete case at
`0000:19CD..1A94`. Evidence is preserved in
[pulsating-light-evidence.txt](pulsating-light-evidence.txt), including its
existing `GetStepToward` and clamped `Sine` dependencies.

The native order matters:

1. Advance phase `generalPurpose2` using the **old** `velocityZ`:
   `(generalPurpose2 + velocityZ * ticks) & 511`.
2. Draw `Random(15)` once per call. On zero, set `velocityX` to
   `8 + Random(10)`, the target pulse speed.
3. Move `velocityZ` toward `velocityX` using `GetStepToward` with `ticks`,
   preserving signed-word subtraction, absolute-value, and addition wrapping.
4. Read the **clamped** 16.16 sine table at the new phase. Set `generalPurpose3` to
   `800 + floor(750 * sine / 65536)`, in **50..1550**. The downstream meaning
   of this object field is not established by this case.
5. Add `30 - floor(25 * sine / 65536)`, in **5..55**, to the single local
   lighting-grid corner selected by the object's X/Z, using the existing
   `LightingCache::AddAtWorldXZ`.

Negative products round down, not toward zero. At zero ticks, target selection,
phase masking, both pulse outputs, and the grid write still occur. Culling the
corner does not skip object updates or RNG. The case does not move the object,
play audio, allocate objects, or write `field_DC34`. Grid clearing remains the
caller's once-per-frame responsibility. No rendering changes are made.

Tests compare all 54 object bytes, RNG state, and the complete grid across
65,536 fixtures, including extreme speed/tick values, conditional draws,
culled corners, and contribution overflow. Additional checks cover all 512
phases in zero-tick world updates, clamped extrema, multiple sources, and dispatch/inactivity
gates. Run `--behavior PulsatingLight --ticks 3` for pulse-state and light-total
diagnostics.

### Basic horizontal player controller

`GameContext::Tick` now calls the private `UpdateBasicPlayerMovement` before
refreshing listener/light-grid centers, contact selection, and object behaviors.
`basicPlayerMovementEnabled` defaults to **true**. Set it to false if the host
already controls the player, or for a stationary recovery fixture.
`GameTickResult::playerMovement` is present when the basic controller is enabled;
it reports `simulatedTicks` and `blockedTicks`. Loading/paused/failed ticks have
no movement result. Inactive players and zero frame ticks simulate zero steps
and do not query movement keys.

This is a **partial normal walking/posture controller**, not the complete native controller.
It uses the existing [player-movement-evidence.txt](player-movement-evidence.txt)
and reusable math/collision helpers:

- Sample the six horizontal movement keys, jump/crouch and look once per advanced host tick with
  positive `frameTicks`, in native keyboard order. Add/subtract 4 to forward
  and sideways speeds, add/subtract 7 to turn speed, then reduce each speed
  toward zero by 1 (`C603..C679`, `C74E..C774`, keyboard mode zero).
  Jump/raise precedes crouch (`C679..C69F`); neither input is edge-triggered.
- Normal keyboard look (`C69F..C6E8`) changes `playerTargetLookHeight`
  (DS:`D4B6`): down subtracts 10 if above 50, up adds 10 if below 170,
  then center requests 110. These are pre-change guards, not clamps; release
  retains the target. Each frame substep samples terrain at the proposed
  pre-wall-correction position and one full 100-scale direction ahead
  (`D7FC..D82A`). The effective target is manual target plus ahead floor
  minus current floor. Approach it with `GetStepToward(..., 5)`, then clear
  the horizon's low bit (`DD58..DD94`). From an even horizon this gives
  upward +4 and downward -6 until close enough to settle. Terrain adjustment
  is not limited to the manual 50..170 range.
  Evidence: [player-look-evidence.txt](player-look-evidence.txt).
- Run one normal horizontal substep per **frame tick**, not per behavior tick,
  matching the normal loop's repeated `D060(6)` calls at `E39A..E3BC`.
  `Tick({0, 3}, input)` therefore moves the player three substeps while leaving
  the separate object behavior argument at zero. No wall-clock frequency is
  inferred.
- Clamp straight speed to 5, diagonal axes to 3 (native `2*5/3`), and turn
  speed to +/-6. Approach target heading using the existing native angle-pair
  normalization and `GetStepToward(..., 6)`, wrapping phase to 0..511.
  Crouched height below 45 limits speed to 2 when `behaviorDispatchEnabled`
  (DS:`04CD`); underwater overrides that with 3. Diagonal limits use `2*limit/3`.
  Other special speed gates and the alternate loop's approach step 2 remain deferred.
- Compute the 100-scale horizontal direction from the **ordinary**, not
  clamped, sine/cosine table (`D699..D6D2`). Integrate local forward/sideways
  speeds with the word-product/truncating-division formulas at `D763..D79C`.
  The normal speed bounds keep the signed-byte quotient in range.
- With `objectCollisionsEnabled`, use the existing 3x3 collision query at the
  proposed X/Z with **step 5 and mask `18h`**, reducing forward speed by one
  toward zero per correction (`DD97..DE08`). No radius-based capsule or
  renderer physics is substituted.
- Decrement physical vertical speed by one per frame tick (`D6F6`), integrate
  working/view Y (`D79D`), and clamp it from below to interpolated terrain plus
  the current body height, normally **45** (`E8E4`, `D844..D8AE`). Landing clears falling
  speed. Convert working/view Y back to object-center Y by subtracting the
  vertical radius and 2 (`E1F4..E210`). Uphill movement lifts the player onto
  terrain; downhill movement falls onto the lower support. Terrain support uses
  `GetTerrainFloorHeight`, not the special flat-depth shortcut in `GetFloorHeight`.

Explicit host policies, not recovered native initialization/fallbacks:

- Level installation resets all controller speeds and derives initial heading
  from the supplied player's horizontal view vector. A zero X/Z direction
  starts at heading 0 (+Z). No record Euler field is assumed to be player yaw.
  Walking phase and surface speed cap reset to 0/5. Body height/request reset
  to 45/0, grounded/submerged flags to false, as at
  native `0DD4..0DF2`. Both look horizons reset to 110. Complete restoration
  of posture/look from a save is not implemented.
- Each positive substep writes horizontal direction at the native 100 scale to
  player `velocityX/Z`, so `GetPlayerCamera` reflects yaw. The supplied
  `velocityY` view component remains untouched. Falling speed is a separate
  private controller word, reset to zero on level installation, rather than
  reinterpreting the host's view Y as the native physical velocity at DS:8286.
  The host should start with a level forward vector (`velocityY == 0`);
  preserving arbitrary camera
  pitch across the native 100-scale rewrite is not implemented.
  `PlayerCamera::lookHeight` separately exposes the applied native horizon;
  it does not overwrite the supplied direction Y or physical vertical speed.
  The DX11 host presents this screen displacement as a perspective pitch:
  add `(110 - lookHeight) * horizontalDirectionLength / 100` to its camera
  basis Y before normalization (that camera looks along negative forward).
  This is an explicit modern presentation approximation, not a recovered
  native Euler angle. Weapon factories retain their original horizon-based
  arithmetic, including the crossbow's ballistic elevation offsets.
- The DOS renderer's conditional upper viewport clamp (`DD6E..DD8B`,
  DS:`D4A8 + D4C4 - 1`) is not applied: GameCore has no DOS viewport.
  The original also bypasses this clamp when its viewport height is zero.
  The horizon still receives the native even-word quantization.
- Terrain support is sampled at the final map-corrected X/Z, including on
  horizontally blocked steps. This keeps the normal host controller grounded;
  it does not reproduce the original ordering around special contact modes.
  The native walking bob is included; the unrelated DS:2B12 shake offset is
  still omitted. Initial position is
  retained until the first simulated substep, so an airborne start falls rather
  than silently snapping during loading.
- The native map-correction loop is unbounded. The host preview attempts at
  most **16 queries per substep**, then rejects unresolved X/Z and reports a
  blocked tick. A blocked center also rejects motion when symmetric neighboring
  contributions cancel; it must not silently allow walking through a solid
  map cell. Valid corrections can move the player away from a wall even with
  no pressed movement key.
- Keyboard input is accumulated once per host call. Multiple substeps do not
  reapply key acceleration or damping. Different frame batching can therefore
  yield different acceleration, as it can in the recovered input/frame split.

TODOs are placed beside the partial implementation in
[GameContext.cpp](Scaffold/GameContext.cpp):

1. Load the actual working camera position, applied/target headings, and speed
   state from native level/save initialization.
2. Recover the remaining view-vector pipeline and
   attached-object/vehicle modes. Normal terrain slopes, collision-47 bridges
   and walking bobbing are implemented below; this does not generalize to
   arbitrary renderer colliders or other native contact modes.
3. Add mouse controls and remaining special speed/contact states.
4. Finish automatic contact/environmental damage and radial push separation.
   Teleporters, ladder vertical mode, the player word-42 drag counter and
   DS:`2DDC` map gating are now implemented below. No separate native stuck
   recovery was found: the native map-correction loop is unbounded; the host
   deliberately retains its bounded rollback policy.

Fresh levels loaded through `LoadLevelGeometry` have a real static FELD-derived
collision map. Explicit dummy fixtures still have no walls unless populated.
No renderer-scene collision is invented.

#### Terrain slopes, bridge support and footsteps

Evidence: [native support, cadence and bridge cases](player-support-footsteps-evidence.txt).

- `QueryTerrainSupport` ports `1E48:3621`: return center terrain height and
  inspect a 3x3 neighborhood at 30-unit spacing. A signed-word absolute height
  difference **greater than 16** contributes `Sign(center-neighbor)*dx/dz`.
  The normal body-mode gate enables these X/Z corrections. The host applies
  them before its bounded wall-map correction, then samples final-position
  terrain support, preserving its existing no-through-walls policy.
- Before integration, body mode scans slots 2..164 in order, retaining the
  first 50 contacts with health >999 and a shared collision-mask bit.
  Horizontal overlap uses `SAR1(low16(3*(playerRadius+objectRadius)))`;
  vertical overlap uses the ordinary summed radii. All comparisons are strict.
  Collision type **47**, `WalkablePlanks`, supplies support only when word 42
  is zero and working eye Y is above object Y. Visibility does not gate this:
  unrevealed level-34 bridge pieces remain walkable.
- Each eligible bridge moves eye Y toward `objectY+bodyHeight+bob` by at most
  four, sets physical vertical speed to one before gravity, marks grounded,
  excites that object's `itemValue` to seven, and supplies byte 5 as its
  footstep effect. Terrain slope pushing and terrain-look adjustment are
  suppressed while supported. Leaving the contact restores gravity; this is
  the native center-overlap test, not a swept/top-face physics collider.
- `playerWalkPhase` is DS:DC6C. Before advancing it, bob is
  `ABS(highWord(6*Sine(phase)))`, using the clamped sine table. Non-submerged
  movement with `ABS(forward)+ABS(side)>1` adds three times that speed each
  substep. **Strictly above 256**, subtract 256 once and request a footstep.
  Landing with vertical speed below -4 also requests a step and resets phase.
  The native cadence does not have an extra grounded-only gate.
- Unless a bridge supplied an effect, map byte `&7` indexes initialized
  DS:0386: **[1,10,26,10,26,97,10,105]**. Category 4 sets the following
  substep's speed cap to two and draws `Random(5)` even when idle; zero
  replaces the effect with 52. Category 6 sets cap three; otherwise cap five.
  Submersion cancels footsteps and adds `Random(6)+2` to the phase.
  Each actual step draws distance `430+Random(150)`, passes it through
  `GetSoundVolume`, and uses the existing variant/channel system with
  **source -6, instance limit 2**. Muting still preserves these RNG draws.
- Behavior 47 excites/decays planks: when amplitude is positive,
  `Random(18/ticks+1)==0` decrements it once; word **38**
  (`generalPurpose2`) advances by `11*ticks`, and `winZ` receives the signed
  high word of `amplitude*Sine(phase)`. Host zero-tick updates are no-ops,
  explicitly avoiding the DOS divide-by-zero.
- Behavior 49 only opens after activation makes health exactly 1000.
  Word 42 approaches zero with step `low16(velocityZ*ticks)`, playing byte 5's
  positional effect with limit two while the resulting word remains positive.
  At zero it becomes collision-47 walkable support. The renderer already
  consumes the updated transform/animation words.

The `player-support` tests cover exact threshold-16 versus representable
threshold-18 slopes, wall rejection, bridge gates/widened overlap/contact cap,
material/bridge footsteps, exact RNG ordering, channel admission, underwater
suppression, landings, batching, both bridge behaviors, and original level
23/34 bridge records. No DOS/modern auditory comparison has been performed.

#### Teleporters, ladders and collision-bypass volumes

Evidence: [transfer and movement cases](player-special-movement-evidence.txt),
[mode drivers](player-special-mode-drivers-evidence.txt), and
[manual interaction, full ladder helper and render-table transfer](player-special-context-evidence.txt).

- `0EF0:0896` visits **every** destination in slots **2..141** with health
  exactly 1000, collision 120 and `itemValue == destination ID`; behavior 120
  is not required. The last matching record determines the final position.
  X/Z come from the destination. `velocityY == 0` selects interpolated terrain
  plus body height, using the working eye Y for stacked-floor selection;
  otherwise `posY` is already eye height. Nonnegative `winY` replaces target
  heading; applied heading follows it even when `winY` is negative.
  Destination word 40 is cleared. Physical and horizontal speeds are retained.
- The host immediately updates camera direction, listener and lighting-cache
  origin after transfer, avoiding a stale listener during following behaviors.
  Missing destinations throw an explicit data error instead of DOS's silent
  no-transfer path. The DOS helper also clears unported render/input/tick
  globals D504/D506/2B0A/DC52; this is not a request to discard host frame ticks.
- Enter first unlocks a positive word-46 lock through the shared door-key
  helper, consuming the matching key but **not** transferring on that Enter.
  With no positive lock, nonzero `velocityX` advances word 42 by
  `low16(velocityX*frameTicks)` with byte-5 sound, limit one. Only overshooting
  100 clamps it and clears `velocityX`; transfer waits for another Enter.
  With `velocityX == 0`, signed word 40 must be **greater than 10**.
- Automatic selected contact instead requires **word 46 > 10 and word 44 == 0**.
  It does not use manual cooldown. These genuinely different native gates
  must not be conflated. Behavior 120 increments signed word 40 below 20
  once per dispatch while outside player overlap, and always assigns collision 120.
- Arrival byte 52 selects a 2048-byte DOS render lookup table through
  `1E48:B74C`; positive `velocityZ` sets DS:`D503`, used by DOS lighting/render
  consumers. `playerRenderTable` and `playerIndoors` preserve the recovered state,
  but the modern renderer does **not** yet reproduce either presentation
  effect. Nonzero selectors occur in playable levels 19/24/33/36.
- Activated ladder behavior **75**, health exactly 1000, adds ticks to word 38,
  then adds `SAR2(low16(word38*ticks))` to word 42. Overshooting 100 clamps
  angle, clears word 38 and replaces a nonzero sound with effect 54.
  It plays its nonzero positional effect with limit one. At angle 100 it
  writes map byte 8 at `(X+25,Z)`, clears its sound, temporarily uses collision
  mask 3 to test player overlap, sets DS:`D4FF` on overlap, then clears mask.
  The flag is reset at world-pass start; movement therefore uses the previous
  pass's result, matching the native frame boundary.
- DS:`D4FF` sets vertical speed to `Sign(verticalSpeed + postureDelta)` and
  marks support instead of applying gravity. It is **ladder movement, not
  free swimming**. Climbable ladder behavior **133** only approaches word 42
  toward 100 by ticks. Its collision **48**, health 1000, suppresses terrain
  pushing/look without independently grounding the player.
- Behavior **184**, currently named `RoofTopThunderHandler3`, actually sets
  DS:`2DDC = !OverlapsPlayer` using temporary mask 1, then clears its mask.
  Map correction needs both DS:`D500` and DS:`2DDC`, in addition to the host's
  existing `objectCollisionsEnabled` switch. The old name is retained.
- Player word 42 above 10 reduces forward speed to its sign; positive values
  decay once per movement substep.

`player-support` tests cover both entry paths, key rejection/consumption,
opening/cooldown boundaries, duplicate/excluded destinations, terrain versus
explicit eye height, heading, retained momentum, render-state capture,
same-frame listener updates, original level 10/23/36 records, ladder state and
frame timing, drag, and independent map gates.

Lorry 78 and Submarine 141 now have separate native vehicle controllers; see
the vehicle and level-32 recovery sections rather than treating boarding as
merely copying vehicle position.
**Remaining boundaries:** Radial contact separation, several other
contact/hazard responses remain unported. Oxygen depletion, bubbles and
underwater audio are now implemented below. Behavior **178**, now
`DistanceSkyToggle`, switches the DOS sky region by distance; it does not
move the player. Its modern handler is intentionally empty; see level 33 above.

#### Jumping, crouching and water-forced posture

Evidence: [posture helpers/controller](player-posture-evidence.txt),
[input/initialization/context](player-posture-context-evidence.txt), and
[water forcing and eye/center conversion](player-posture-tail-evidence.txt).

- `playerBodyHeight` is DS:`D4B2`, normally 45 standing and 28 crouched.
  `playerPostureDelta` is DS:`D4B4`, **not a dedicated death-state word**
  (correcting the earlier `playerDeathState` interpretation). Life depletion
  still writes -1 to this word; keyboard death gating now checks the actual
  fixed-point player-life meter, not a posture request.
- `RequestPlayerJump` (`10AC:CF23`) does nothing when player `generalPurpose3` is
  nonzero. Otherwise, body height exactly 45 plus `playerGrounded` (DS:`05D4`)
  sets physical vertical speed to 7. All other cases request raising with +6.
  A crouched player stands first; another input sample can jump once standing.
- `RequestPlayerCrouch` (`10AC:CF4B`) requests -6 and cancels positive physical
  vertical speed. Releasing it leaves the stance unchanged; jump/raise stands up.
- Each simulation substep applies `GetStepToward(height, height+request, 3)`,
  including word wrapping. With player `itemValue == 0` and `field_D500`,
  overshooting 28/45 clamps height and clears the request; equality alone
  does not clear it (`D1AE..D1FE`).
- Query relative room height at `X/Z + (directionX/Z SAR 3)`. Below 96 cancels
  ascent; below 65 additionally approaches height 28 at step 8 (`D6FA..D745`).
  These are the native clearance gates, not a generic absolute-ceiling clamp.
- Landing uses a strict `supportY > eyeY` comparison. Normal gravity clears
  grounded when not clamped, including exact equality (`D88C..D8BE`).
  Vertical radius is `(height SAR 1)+1`: 23 standing, 15 crouched. Camera and
  collision center remain related by `objectY = eyeY-radiusY-2`.
- The **collision-map byte**, not FELD `surfaceFlags`, selects water contact.
  If it is not exactly 1 and player `generalPurpose3 == 1`, clear that latch and
  invoke jump/raise (`DE45..DE5B`). For low-three-bit category 1 or 3 with
  `eyeY-supportY < 5`, request crouch and set that latch to 1 (`DE61..DE86`).
  The full-byte exit comparison is intentionally preserved, including category 3.
  Contact can force crouching while the head is still above water.
- On that contact path, `GetHeightSurfaceDepth` reads the current tile's full
  FELD surface byte; `eyeY+depth < 0` sets `playerUnderwater` (`DE87..DEBD`).
  Normal controller substeps recompute the flag. Hosts disabling the controller
  must maintain their own posture/environment state.
  `LoadLevelGeometry` also loads all four surface pairs from `LEVELS.INF`;
  omitting them previously threw mid-substep on water contact, leaving the
  camera direction stale while heading/position had already changed.
  `game-runtime` now checks turning and forward motion in/under water in original
  levels 12, 17, 20 and 22, as well as metadata decoding and invalid-file handling.

The author confirms underwater play is **walking/crouching along the bottom**,
not free swimming; normal terrain gravity still applies. DS:`D4FF` is now
identified and implemented as ladder control, not underwater buoyancy.
Oxygen, underwater sound/bubbles and the global underwater view are now implemented
(see [underwater recovery](#underwater-oxygen-audio-and-bubbles)).
Some other environmental damage modes remain unported.
The death camera is a separate branch, described below. `player-posture` tests cover the jump arc, input
ordering/batching, posture boundaries, camera/radius coherence, clearance and
speed thresholds, water forcing/exit/submersion, and lifecycle gates.

The existing low-level `UpdateObjects`/`DispatchObjectCase` APIs still do not
move the player; this controller is specific to the host-driven `Tick`.

Tests cover all 64 movement-key combinations at four cardinal initial headings,
held acceleration, released-key damping, opposing keys, yaw wrapping, diagonal
limits, multiple substeps, zero ticks, separate clocks, collision masks, bounded
rollback, walls, movement-before-contact, same-frame listener/light updates,
load-reset, pause/disable/inactive gates, and unchanged player Y/unrelated bytes.

### First implemented case: Pillar

[Function_Pillar](Scaffold/BehaviorHandlers.cpp) reads the original signed
X/Z words and calls `GameContext::SetCollisionMapPixelAtWorldXZ(x, z, value)`
with `CollisionMapValue_BlockingWall` (`0x38`).
[GameContext.cpp](Scaffold/GameContext.cpp) implements the helper at
module-relative `10AC:387B`, retaining the three word-shaped arguments,
signed divisions, 16-bit wrapping, header-derived stride, and low-byte store.

Supply `GameContext::collisionMap` with a `CollisionMap*` directly.
The struct contains both header words and inline byte data, not a data pointer
or a field-copy view. Missing map state throws.
The original has no coordinate bounds check, so the helper does not clamp
to the header dimensions. A completed case reports `ExecutedCase`, which
does not claim shared pre/postprocessing or the entire object update is done.

`CollisionMap` directly contains the stored words `widthMinusOne` and
`heightMinusOne`, followed by `std::uint8_t data[VARIABLE_SIZE]` at offset 4.
There is no separate header structure or container in this layout.
Its temporary capacity is 40000 pixels, matching the current dummy dimensions.
`Level` owns a `std::unique_ptr<CollisionMap>`; the map is not embedded in the
level. `CreateDummyLevel()` allocates exactly `width * height + 4` bytes
(40004), then initializes the struct in that allocation. The owning pointer
releases it automatically. Compile-time checks ensure the declared inline
array fits this allocation. The writer retains 16-bit address wrapping with
the header normalized to offset zero, but throws if the computed address
falls outside the actual allocation. Importing
a physical segment capture with a nonzero map offset requires rotating its
bytes first; that import path is not implemented. See
[Pillar](Pillar.md#first-identified-shared-global) for details.

`CreateDummyLevel()` in [CollisionMap.cpp](Scaffold/CollisionMap.cpp) returns
a `Level` with a zero-filled **200x200** collision map. Its header
stores `199, 199`, with 40000 pixel bytes and no extra backing capacity.
This is an explicit test level, not a recovered level loader. Variable-sized
levels, geometry, and real object population will follow later.

### Switches: local animation, indexed activation, and group masks

Evidence: [switch-evidence.txt](switch-evidence.txt). `Switch1` and
`SwitchGrouped` per-frame handlers are implemented in
[BehaviorHandlers.cpp](Scaffold/BehaviorHandlers.cpp), with shared group masks
in `GameContext`. Ordinary-switch interaction now uses the complete shared
damage/activation dispatcher for indexed targets; other switch variants remain partial.

**Ordinary switch (`Switch1`, 50, `0000:1FDD`):** its per-frame case is
object-local. Byte offset 42 is an animation phase, offset 38 its signed rate,
and offset 36 the return speed (initialized to 10 if zero). It adds
`low16(rate * ticks)` to the phase, preserving word wrapping and signed tests:

- Below zero: stop the rate and clamp phase to zero.
- Above 100: clamp phase to 100 and set rate to the negation of offset 36.
- At phase 100, a nonzero byte at offset 52 stops the rate, latching the switch.

Thus ordinary auto-return is in this case, but there is no separate countdown
here. Offset 52 is `behaviorParameter`; for this behavior it is a latch flag.
The separate `spriteScale` byte at offset 53 is preserved.

**Index-based target activation:** the renderer's switch index at offset 34
is confirmed by the interaction paths `10AC:194C` and `10AC:2094`, which
call `10AC:2060`. That helper takes one word index (`RETF 2`), adds 1000
with word wrapping, scans internal object slots **2..140 inclusive**, and
calls `10AC:10F5(slot, 0)` for each object whose signed health word equals
that encoded value. It does not operate on a global switch-bit mask.
This includes doors but is not limited to them. The 2..140 bound is separate
from the main update's previously observed 2..164 bound.

**Ordinary switch interaction (`0EF0:0F04`, `10AC:2094`):** implemented by
`HandleSwitchInteraction` in [Door.cpp](Scaffold/Door.cpp), alongside the shared
general `GameContext::ActivateObjectGroup` helper it reuses. Only phase **zero** accepts a pull.
The switch copies return speed `generalPurpose1` into animation rate `generalPurpose2` even
when its index is nonpositive or its positive health is not exactly 1000.
No independent rate-zero guard is added. Only positive index plus health 1000
dispatches targets and requests the switch's configured sound (instance limit 1).
The original `10AC:20F3..211B` passes byte 5 directly, with no fallback assignment.
`1E48:D086` rejects effect zero before playback, so silent ordinary levers are
native behavior; only grouped-switch activation supplies the recovered default
effect 2. See [switch evidence](switch-evidence.txt) and
[sound evidence](sound-evidence.txt). No universal lever fallback is added.
This branch returns directly, never falling into inventory pickup.

Matching door targets reuse the recovered `10AC:1312..1370` door activation:
positive key locks still refuse opening, negative switch locks allow it, phase
below 100 starts rate +3, and the configured closing delay is refreshed.
Encoded target health is preserved: the `10AC:1132..1196` normalization prefix
does **not** include doors. Doors continue animating and writing collision-map
state through their existing behavior. The common epilogue has no extra effects.
Additional bounded evidence is in
[simple-switch-activation-evidence.txt](simple-switch-activation-evidence.txt).

The complete `10AC:10F5` target cascade is now implemented by `DamageObject`.
The former non-door preflight has been removed: targets execute sequentially
in native slot order, including their activation, destruction and secondary
effects. See [weapon damage and shared activation](#weapon-damage-and-shared-activation).

**Grouped switch (`SwitchGrouped`, 51):** the case at `0000:2065` passes
object slot then ticks to `10AC:CAEC` (`RETF 4`). The helper sets collision
type to `CollisionType::GroupedSwitch` and updates/clamps the phase at 0..100.
It uses these additional object fields:

| Byte offset | Named member | Observed grouped-switch role |
| --- | --- | --- |
| 34 | `itemValue` | Configured return delay, copied to offset 36 on interaction; must be signed-positive to enable countdown |
| 36 | `generalPurpose1` | Signed countdown, decremented by ticks while fully active |
| 38 | `generalPurpose2` | Signed animation rate |
| 42 | `blendWeightOrSpriteOpacity` | Signed animation phase |
| 44 | `groupIndexOrLock` | Index into the shared group-mask byte array |
| 46 | `doorLockOrGroupBitmask` | Bit mask; only the low byte persists in shared storage |

At phase 100 it clears its bits from `DS:EC70 + groupIndex`; at phase zero
it ORs those bits back. At phase 100, if both offsets 34 and 36 are positive,
it subtracts ticks from offset 36. When the signed countdown drops below 1,
it sets it to zero, sets animation rate to -10, and restores its mask bits
**immediately**, before the return animation completes.

The separate object-interaction dispatcher at `0EF0:09F8` supplies the missing
timer setup. Its `CollisionType::GroupedSwitch` case at `0EF0:0F52` only enters
the activation body when the animation rate at offset 38 is zero. Phase 100
sets rate to -10; phase zero sets rate to +10. It then copies the configured
delay at offset 34 into the countdown at offset 36 (`0EF0:0F9D`). Thus the timer
is armed/rearmed on interaction but only counts down while fully active.
This case does not write the group masks itself. These instructions are in
[player collision evidence](player-collision-evidence.txt). Both the per-frame
helper and this gameplay interaction are now implemented; the original
audio/UI helpers are not.

**Shared state is five bytes, not one mask.** Initialization at `0000:048E`
and `1E48:211C` fills exactly five bytes starting at DS:`EC70` with `FFh`.
The called byte-fill helper at `2CE4:1B8C` is included in the evidence.
The corresponding `GameContext` member is:

```cpp
std::uint8_t switchGroupMasks[5] = { 0xff, 0xff, 0xff, 0xff, 0xff };
```

The ordinary door helper at `10AC:3F56` uses its offset-44 group index to
read the same array. If that byte equals zero, it calls `10AC:10F5(slot, 0)`.
The latter's door-collision case at `10AC:1312` starts opening when unlocked
and copies the configured delay into the door's timer. This establishes a
shared switch/door dependency, not the complete door or interaction system.
The host grouped-switch handler rejects indices outside the recovered
five-byte array before changing object or group state, rather than imitating
unchecked DOS addressing. Inactive objects and disabled dispatch still skip
the handler, including this check.

The per-frame handlers do not need access to other objects: the ordinary case
only updates its own animation, and the grouped case updates its own animation
and shared masks. Index-based activation now scans the shared object collection
at slots 2..140 and calls the recovered `10AC:10F5` target cascade. Ordinary doors
are implemented below; the automatic player-contact cascade and other explicit
interaction cases remain separate. Explicit grouped-switch interaction and
timer arming/rearming are implemented separately from per-frame dispatch.

**Unlocking subsequently traced:** `10AC:3DCE` checks movement state and the
signed lock word, searches all fourteen inventory slots for a live Key with
matching `itemValue`, consumes the first match by zeroing its health, clears
the object's lock, and calls `10AC:10F5(slot, 0)`. Negative locks refuse key
unlocking; zero locks activate without a key. The complete routine and its
failure/hand-slot details are documented in
[door-unlocking findings](Findings.md#door-unlocking-and-inventory-keys) and
[door-unlock-evidence.txt](door-unlock-evidence.txt). This closes the
key-matching/consumption uncertainty; ordinary-door unlocking is now implemented.

Tests cover every 16-bit phase, rate, and countdown/return-speed value at
representative ticks, latch low-byte semantics, signed timer guards, masked
byte writes, object-field isolation, multiple switches sharing a group,
immediate restoration on expiry, independent contexts, invalid indices, and
health/dispatch gates. Console output shows phase, raw rate/timer words, and
the selected group mask, offers explicit grouped-switch interaction through
`--interact`, and supports ordinary-switch interaction with indexed door targets.
Runtime tests also exercise both target-scan endpoints, unmatched/out-of-range
targets, wrapped health links, key locks, inactive and moving/latched switches,
unsupported-target atomicity, configured sound selection, and Enter-driven
level-11 switch-to-door animation using original OBJPOS records.

**Other variants:** `RopeSwitch` (52) generates a periodic phase through
`1E48:0051`, with a special object-slot comparison against DS:`DC60`;
`Switch3` (53) moves `winY` toward `velocityY` through `GetStepToward` and
disables its collision/behavior on arrival; `RotatingSwitch` (56) updates rotation
word `winZ`, copies it to phase before clamping, returns at its configured
limit in `velocityZ`, and also supports the offset-52 latch flag. These cases
do not by themselves establish the entire corresponding interaction paths.

### Player collision and object interaction

The executable has both a player-contact cascade and a separate object
interaction dispatcher. Both select on the **collision byte at offset 6**,
not the behavior word at offset 8. The following names describe our findings;
they are not surviving Pascal symbols.

| Original address | Role / suggested name | Observed contract |
| --- | --- | --- |
| `1E48:2B33` | `FindCollidingObject` | One word source slot; candidate slot or zero in AX; `RETF 2` |
| `0000:CE9E` | `FindPlayerCollision` | No explicit arguments; selected slot in AX; near return |
| `0000:D8FC`, inside `0000:D060` | Player-contact collision-type cascade | A block within the player update, not a separate function |
| `0EF0:09F8` | `HandlePlayerObjectInteraction` | One word object slot; `RETF 2`; return-value contract not established |

**Overlap query.** `1E48:2B33` returns zero when DS:`D500` is zero. Otherwise,
it scans slots 2 through 164 inclusive, excluding the source and objects with
signed health <= 0. Source and candidate byte-7 masks must have a nonzero AND.
It returns the first candidate satisfying all three strict bounding-box tests:

```text
abs(source.posX - candidate.posX) < source.radiusXZ + candidate.radiusXZ
abs(source.posY - candidate.posY) < source.radiusY  + candidate.radiusY
abs(source.posZ - candidate.posZ) < source.radiusXZ + candidate.radiusXZ
```

This is conceptual geometry, not exact host arithmetic: the original
differences, sums, and absolute-value operations are 16-bit, including the
signed `-32768` absolute-value overflow. Equality rejects the candidate, so
boxes merely touching at a face do not collide.

**Player selection.** `0000:CE9E` first calls the generic query with slot 1,
the player at DS:`8272`. If a candidate exists, it searches later slots for
an overlapping candidate with signed health > 999 and nonzero byte 50,
applying the same mask and radius tests. The first such later candidate
replaces the original; otherwise the original remains. This selects one
object, not the nearest object or every overlapping object.
The loop tests its upper bound after incrementing and examining a candidate:
normally it ends at slot 164, but an initial hit at 164 causes a single read
of slot 165. The role of that adjacent record is not established. The host
reserves storage for it rather than reading past its object array.

**Contact response.** Inside `0000:D060`, the block at `D8CB` clears
DS:`DC60`, conditionally queries `CE9E`, and stores the selected slot there.
`D8FC` loads its collision byte; the comparison cascade begins at `D900`.
Confirmed branches include `LevelEnd`, `TriggerTextPrompt`, `PushPlayer`,
enemy contacts, `Door`, `BurnableOilPuddle`, `Teleporter`, `DestroyOnCollide`,
`CurtainOpens`, `PickableTorchlight`, and `LiftUp`. For example, the door
branch at `DB06` sets the contacted object's byte 52 to 1. Ordinary and
grouped switch activation are not branches of this contact cascade.

**Separate interaction.** `0EF0:09F8` has another collision-type cascade,
loading byte 6 at `0A67`. The ordinary `Switch` branch at `0F04` calls
`10AC:2094(slot)`; `GroupedSwitch` at `0F52` starts return/activation animation
and arms the timer as described above. The author confirms that interaction requires explicit user input, normally
ENTER, including medicine/gold pickup. Input gates at `0000:C5A5` and `C6E8`
conditionally call the dispatcher only with a positive selected slot;
complete input mapping and polling are not implemented. Merely touching a
switch does not activate it.
Encoded far calls at `0000:0FF6`, `0000:C5B9`, and `0000:C701` confirm the
dispatcher address and segment. Its module-linear address also aliases
`0000:F8F8`, but its actual encoded target is `0EF0:09F8`.

All eight bounded ranges in [the instruction evidence](player-collision-evidence.txt)
decode completely, including both overlap functions and the complete
`0EF0:09F8` dispatcher through its return at `1178`. Both geometry queries
and the collision-to-input-to-interaction path are now implemented. The
automatic player-contact cascade is only partially implemented: door keep-open,
cockroach contact and activation volumes are recovered; other responses remain
unimplemented.

### Per-update player interaction

[GameContext.cpp](Scaffold/GameContext.cpp) implements
`GameContext::FindCollidingObject` and `GameContext::FindPlayerCollision`.
[PlayerInteraction.cpp](Scaffold/PlayerInteraction.cpp) implements the
host frame hook `UpdatePlayerInteraction(GameContext&, InputHandler&)`.
The input interface has virtual `IsKeyPressed(InputKey)` and a virtual
destructor. Its actions are `ForwardKey`, `BackwardKey`, `StrafeLeftKey`,
`StrafeRightKey`, `TurnLeftKey`, `TurnRightKey`, and `InteractionKey`.
A renderer/platform implementation supplies the actual bindings and input;
no movement simulation is triggered just by querying a key. Unconfirmed
jump/crouch actions are not guessed into the movement implementation.

Populate `context.worldObjects[1]` with the player and slots 2..164 with the
original world records. Slot 0 is reserved. The fixed array has 166 records
so the original slot-165 boundary read also has valid host storage; slot 165
is not an additional generic collision candidate or an inventory slot.
`objectCollisionsEnabled` models the DS:`D500` query gate. Enabled queries
reject source indices outside allocated storage explicitly.

Call once per game update:

```cpp
const auto result = UpdatePlayerInteraction(context, input);
```

It recomputes `playerCollisionSlot` (original DS:`DC60`), then calls
`IsKeyPressed(InputKey::InteractionKey)` only if a target was selected. A true result
invokes `HandlePlayerObjectInteraction` on that world record. No target or
no input returns `NoEffect`; the handler's other statuses, including inventory
full and unsupported interactions, propagate unchanged. Consumed objects are
excluded on the next update, which clears stale selection.
The ordinary duplicate-weapon branch explicitly clears DS:`DC60` immediately;
it now clears `playerCollisionSlot` as well as disabling that world pickup.

The hook adds no key-edge detection, debounce, or repeat policy: those belong
to the supplied input handler. It is independent of the behavior-dispatch
enable flag. It preserves strict axis boundaries, wrapped signed-word
coordinate differences/radius sums, and the original signed ABS overflow.

This is not a lift of all of `0000:D060` or a complete game loop.
`Tick` now supplies player movement and recovered teleporter responses;
several automatic damage/contact paths remain incomplete.
The ordinary door contact branch is implemented: the selected door's occupancy
byte is set even without interaction input. World-object updates and recovered
audio requests are available separately; drawing remains outside this port.

The console supports `--object target54.bin --player player54.bin --interact`
to exercise the full implemented path. Omit `--interact` to test selection
without pressing the key. Without `--player`, the existing `--interact` mode
continues to test only the handler on the explicitly supplied object.
Tests cover all 65,536 position words on each axis, all XZ radius-sum words,
mask/health filters, priority selection, both end slots, absent/disabled
collisions, input call counts, and input-driven pickups.

GameContext's normal level-player initialization uses a save-derived collision
shape, not placeholder radii: all 52 original `Data/SaveGames` player records at byte
245 have mask **3** and horizontal radius **15**; 50 have vertical radius **23**
and two have **15** (alternate state not assigned here). The normal initializer uses
23, giving object-center Y `floor + 20` at standing eye height 45. The former
10-unit vertical radius put the center at `floor + 33`, preventing overlap with
floor medicine even though Enter reached the interaction path correctly.
For a concrete fixture, `Data/SaveGames/Nice/STAND4.SPL` stores the mask at
`245 + 7 = 252`, horizontal radius word at `245 + 24 = 269`, and vertical radius
word at `245 + 26 = 271` (little endian). The existing renderer save reader also
locates this record as `299 - 54`. These observations establish saved normal
player state; **the corresponding EXE initializer has not yet been traced**.
`InitializeLevelPlayer` is a conservative gameplay-owned initialization policy,
not a claim that the original initializer has been fully recovered.
The runtime suite uses a direct `GameContext` subclass with original level assets
and checks level-11 medicine pickup, unlocked-door activation, and linked-switch
animation. The playable app displays interaction
outcomes in its window title; it does not silently discard the result.

### Native inventory cleanup on level progression

[Level-transition evidence](level-inventory-cleanup-evidence.txt) identifies
`0000:CE0F` as the progression routine called by the ordinary level-exit
contact path at `0000:D923`, as well as `0000:CA15`, `0000:6FA7`, and
`0000:EA0D`. Before selecting/loading the next level, `CE13..CE56` iterates
native inventory indices **0..14**, including preview scratch slot zero:

```cpp
if (item.collisionType == CollisionType::Weapon &&
    item.doorLockOrGroupBitmask > 10) // Signed word at record offset 46.
{
    item.health = 0;
    selectedWeapon = WeaponType::None; // DS:DDB6.
    requestedWeapon = WeaponType::None; // DS:DDB7.
}
```

There is no health gate, no full-record clearing, and no removal based directly
on the weapon ID at offset 34. Original assets confirm the distinction:

| Weapon ID | Example original record | Offset-46 value | Removed by this loop |
| --- | --- | --- | --- |
| 8 (shovel) | `OBJPOS19.DAT`, slot 75 | 10 | No |
| 9 (bucket) | `OBJPOS30.DAT`, slot 53 | 16 | Yes |
| 20 (Lentils) | `OBJPOS34.DAT`, slot 44 | 15 | Yes |
| 23 | `OBJPOS35.DAT`, slot 79 | 12 | Yes |
| 24 (scythe) | `OBJPOS30.DAT`, slot 94 | 18 | Yes |

These are original object-table values; later item mutation or pickup conversion
can change the field. Rechecking the original level-19 shovel (slot 75)
also finds placement mode 0. The native pickup conversion at
`0EF0:10C6..10E4` replaces word 46 with byte 53 only for placement mode 20,
so that conversion does not change this shovel's value 10 to its scale 64.
See [pickup-copy evidence](player-collision-evidence.txt). The author has now
confirmed by testing the original game that the shovel **is kept in inventory
across the level transition**, correcting the earlier recollection of removal.
This agrees with the recovered cleanup condition and the port's current
behavior. Keys have collision type 6, so this weapon-only loop does not remove them.
The author's subsequent original-game test confirms that an unused level-10
key survives into the next level, where doors report "wrong key". Thus at least
this transition does not discard all keys; do not introduce a blanket key purge
as supposedly recovered native behavior.

The confirmed key-removal path is **successful door unlocking**:
`10AC:3EAA..3EB0` clears the matching inventory slot's health, as documented in
[door-unlock evidence](door-unlock-evidence.txt). Thus a key used to open the
exit route is already consumed, but that alone does not establish a policy for
unused keys. Original assets also need to be distinguished from remembered key
identities: `OBJPOS10.DAT` slot 63 is a key with ID **99**, whereas that level's
positively locked door (slot 85) requires **1**; the level-11 key (slot 29) and
locked door (slot 5) both use **1**. The door helper compares exact IDs, with no
99-as-master-key exception. This is consistent with the author's observed
cross-level "wrong key" behavior. Other transition paths remain separate
recovery questions; the reported shovel carry-over is now original-game confirmed.

The level-loading routine at `0000:0427` separately clears `hasMap` and removes
inventory records with collision type 45 (`PickableMap`) at `04AA..04E2`, only
when the requested level differs from DS:D4BE. This is not a key filter.
`EndLevel` now applies the weapon-only cleanup to the fourteen modeled usable
inventory records. The native preview scratch record is not stored persistently
by this port. When progressing to a different level, it also clears `hasMap` and
map inventory records. Unused keys, ordinary weapons, ammo, gold and player life
are retained. Explicit `StartLevel`/`CompleteLevelLoad` still preserve inventory;
this keeps asset installation/save restoration distinct from progression.

### Core-owned level progression and LevelEnd

`ApplicationFlow.cpp` now owns the playable resource order formerly in the
DX11 host: training `50`, then `30,31,32,33,36,34,35`, then
`10,11,12,13,14,15,16,17,18,90,19,20,21,22,23,24,25,26`.
This preserves the project's verified DesktopPlayer menu/resource ordering,
including nonnumeric transitions; it is not a claim that native `CE0F` adds
one to those resource IDs. The native routine increments its logical level
and tests the chapter's final-level bound.

The DX11 all-weapons cheat is restricted by
`GameContext::CanApplyWeaponCheatLoadout` to HERZ's training and second game
part. First-part levels keep their ordinary weapon inventory; their asset
banks do not support the extra weapons. Eligibility uses the destination
level's part membership, including nonnumeric transitions, and saved-game
loads still never apply the cheat.

`HandleLevelEndContact` implements the collision-100 branches in
[the contact and interaction evidence](player-collision-evidence.txt):

* Contact with signed word **44 = 1000** is a terminal-part exit, regardless
  of word 46. Training returns to the main menu; the first and second parts
  start their recovered ending presentations.
* Otherwise, contact advances only when signed word **46 = 0**.
* Explicit interaction with **46 > 0** invokes the existing key-unlock helper
  `10AC:3DCE`; a matching key is consumed and the lock cleared. Subsequent
  automatic contact advances. Nonzero/negative gates do not become invented
  automatic exits.

`EndLevel` selects the next resource level within the current part; finishing
`50` unloads gameplay and selects `MainMenu`, with no active/resumable
game and no wrap into another part. Completing `35` starts recorded `91`,
then unloads to `MainMenu`. Completing `26` starts recorded `96`,
then timed village epilogue `95`, then unloads to `MainMenu`.
`StartNextGamePart` is a separate development
operation. Tab/Shift+Tab are sampled by `UpdateApplication`, with a single
navigation edge even if Shift changes while Tab is held.

The host's `LoadLevel(request)` hook constructs renderer assets and supplies
owned `LevelLoadData` for that exact request; it no longer decides destinations
or recursively starts a load while servicing one. Loading begins before the
hook is invoked, stops effects/any active core-owned ambient loop, and freezes
simulation until matching completion. Errors remain `LoadFailed` with a message;
stale completion IDs are rejected. Effect-only audio providers are not forced
to implement ambient operations when no ambient loop has been started.

After contact changes the runtime/page or starts a new request, `Tick` returns
`LevelEnded` immediately, without object or weapon updates. The application's
transition frame has zero world delta/timing, discards fractional catch-up and
blocks held inputs across completion. In-progress weapon animation is canceled
so an old attack cannot execute in the newly installed world. These are explicit
modern application-boundary policies, not additional claimed native instructions.
Part unloading uses immediate world-object destruction hooks before releasing
owned geometry. A renderer may retain its frozen scene as the opaque menu's
background, but cannot resume or simulate it.

`level-progression` tests every destination/part boundary, original level-10
exit contact loading actual level-11 assets, key/terminal gates, zero/batched
ticks, input edges, session cleanup, lifecycle unload, synchronous/deferred
loading, explicit failures and retries. `ambient-sound` also verifies stopping
the old loop at request time rather than waiting for completion.

### Final boss, collapsing floor and ending

[Bounded native evidence](final-level-native-evidence.txt) records the dispatch,
boss helpers, floor trap, dam/flood, projectile variants and ending presentation
against the executable hash above. Native slots below include the two reserved
records before OBJPOS data; behavior IDs come from the dispatch, not nearby enum
names.

In asset **26**, entrance trigger **60** activates group **20**. Boss root
**23** (`TriggerDebris`, 70, helper `10AC:B833`) follows the player with map and
object collision correction. Its animated parts are head **28** (91), legs
**31/32** (92), feelers **30/33** (93), and body **26** (94). Leg frame transitions
drive stride/hopping; head phase drives vertical motion and the root's firing
counter selects head frame 4 and the large subtype-nine flame. This emitter uses
the existing `FlyingArrow` item-7 flame update, with scale 21, XZ/Y radii 40/32,
damage byte 30 and a 14..18-tick lifetime.

Slabs **34..45** use `BreakableGround` (95) and collision 47. Central slabs
**40/41** have strength **20**, versus 1000 for the others. Each actual boss
support contact subtracts **2**. Exhaustion changes the slab to
`FallingGroundFragment` (96), removes its collision mask, and gives it 30 ticks
of falling lifetime. Collapse propagates through temporary mask-80 contacts and
random strength loss. The root's signed-half vertical movement, per-tick gravity,
terrain support and leg impulses remain active after its support disappears.
These are dynamic slab models over an already-authored pit: removing the slabs
exposes the original geometry rather than replacing static terrain.

Hidden controller **46**, `BossPitTrap` (97, `10AC:CC18`), kills colliding weapon/
ammo objects. Boss contact starts the isolated falling-boss presentation
`1E48:B2FE(300,47)`. Only after playback does it kill the root, invoke
zero-damage activation for health **1002** records in slots 2..140, and clear short-lived effects. This
opens the rescue route and activates falling debris. Native doors are opened
through their hinge fields; their activation does not necessarily normalize
health to 1000. The magician is terminal collision-100 object **19**.

The authored falling rocks **58,63..81** are `FlyingArrow` (41), **not**
`MercuryLamp` (42). Item 8 waits until `Random(5000) < 500 - soundDistance`,
then changes to item 9. Item 9 applies gravity, bounces with quarter-speed
rebound, plays impact sound 37, derives its damage byte from vertical speed,
and becomes inert when rebound is below 4. Floors deeper than -300 use the
native -1000 debris support clamp.

Dam **9** is `BreakableStoneWallFloodingWater` (48), **not** drawbridge 49.
A weapon hit starts its ten-unit hinge velocity and activates group 1.
`FloodingWater` (131) front **6** moves at X velocity -6, patches matching dry
collision pixels to water, changes surface selector 0 to byte **225**, converts
mask-80 contacts to floating debris, and emits a drifting ripple each tick.
Wall contact ends the front; its freed slot may immediately become that final
ripple. Map writes use the core upload-dirty helpers and surface changes advance
the geometry revision.

The ending route is **26 -> 96 -> 95 -> menu**. Native presentation 33 loads
`DEMO6.KOO` with asset 96 before the logical-loader decrement selects village
epilogue 95. The recording is a three-byte header (level byte plus uint16 payload
size), followed by **498 six-byte frames**: int16 X, int16 Z, uint8 heading,
uint8 action bits. Heading is doubled into the existing target-yaw smoothing;
there are no Y/pitch triples. World simulation precedes each recorded pose
override, as in native `C558`. Pause and zero ticks do not consume frames;
batched playback preserves per-tick simulation. Nonzero action bits and malformed
frames are explicit load failures. Meteor 97 remains a separate, stationary,
700-tick camera scene and never consumes DEMO6.

`ObjectPoseSequence` (170, `10AC:BCAE`) drives the ending's linear XYZ/angle/frame
interpolation and template replacements. `RandomAttachmentYaw` (161) drives its
attached actor. Epilogue `EndingSequenceTrigger` (111) applies wind, delayed group
activation and camera heading. Its LEVELS.INF timer is **18 * 35 = 630 ticks**.
`LightningGenerator` (102) reuses the existing weather implementation.

Native object draw entry `1E48:A6D8` tests collision byte 6 at `A6ED` and
skips drawing collision type **110**. This field is therefore also a presentation
marker, not merely a collision response. The ending's health-1000 slots
**4, 6..10, 12..15, 23** are pose templates. Live actor **11** follows
`11 -> 4 -> 15 -> 7 -> 8 -> 9 -> 10 -> 12 -> 13 -> 14 -> 6 -> 23`;
`ObjectPoseSequence` copies the next template into slot 11 and clears its
collision type to None, leaving the source template intact. The renderer
suppresses type 110 in initial scene population and runtime mesh/sprite updates,
including attached presentation effects, without changing simulation validity or
template health. Collision type 110 is named `RenderSuppressed`; it is distinct
from `BehaviorType::CutSceneCloud` (171).

The village epilogue uses two authored camera markers, both behavior 111.
Slot **56** selects the storm view on the first tick: working/view position
**(1515, -152, 3767)**, heading **367**. Slot **16** selects the sun reveal
at tick **230**: working/view position **(950, -142, 3150)**, heading **0**,
disables the ordinary sky and activates health group **1001**. Native
`349A..34DE` selects the marker via DS:`05CC`; movement `D65E..D680` copies
its X/Z and adds body height to marker Y for working/view Y. The port retains
this selection separately from transient player-contact selection, bypasses
ordinary movement/gravity while anchored, and applies newly selected markers
after each timed cutscene step. Beginning another scene or completing the ending clears the anchor.
The host honors `skyEnabled` through `LevelScene` sky presentation. In level 95
only, the sky-off cue hides the authored storm sky and shows an unlit,
camera-centered cube with a procedural constant **RGB (135,206,235)** texture.
This explicit modern daytime-blue choice is not a recovered DOS palette update.
The opening clouds and sun remain ordinary foreground object meshes.

The static background starts with `LEVELS.INF` record byte **94**,
`clearColorIdx`, indexing `GRAFIK/BACKGR1.PAL`. Level 95 specifies index **214**
(RGB **60,36,85** with the currently loaded default palette). `Level::PopulateScene`
blends that color with its fog color; the DX11 application's
`GetWorldRenderSettings` then overrides the clear color with **(0.015,0.015,0.015)**.
That dark clear remains unchanged to mask ground cracks elsewhere. The blue
skybox is drawn separately, independent of fog, lighting and clear-color policy,
and does not re-enable the old storm texture or alter the core sky flag.

The opening clouds are live pose actors **25/26**, copying model-35/bank-2
templates **23 -> 27 -> 24** and **3 -> 22 -> 21**, respectively. Their
positions/angles animate apart; slot **2**, model 35/bank 1, becomes drawable
on the tick after activation. These are object meshes, not skybox animation.
The missing reveal was a camera-location bug: the port applied marker yaw and
group activation but omitted its XYZ selection, leaving the reveal behind the
old village camera. Core regressions cover both marker transitions, pause,
batched timing and a stable view through tick 629. Isolated WARP rendering from
the native reveal camera, with homogeneous direction W=0, measures **5535**
reference sun pixels, **2623** uncovered with closed clouds and **4751** after
the original clouds open. A separate background-only check verifies exact blue
in all **86400** pixels for each of six camera directions, storm restoration,
scene cleanup and no blue fallback outside level 95.

Music selector **101** decodes mono unsigned 8-bit, 11025-Hz `MUSIC1.WAV` as a
non-looping track starting at PCM frame **215000** (19.501 seconds);
selector **102** preserves it across 96 -> 95 without restart.
The RIFF parser walks chunk lengths/padding (the original has an extended fmt
and fact chunk), validates format and data, and submits only owned PCM.
The DX11 sample embedding generator includes all shipped music tracks
(1, 6, 10, 11, 14 and 20), so production playback
does not depend on mounting MUSIC.DAT or finding loose source assets.

The pit presentation uses authored staged root **47** and linked parts **48..57**,
not the live boss or a downward rotation of the player's camera. Ordinary
simulation and gameplay input stop while the staged rig animates. Its depth
starts at -100 with velocity 1 and acceleration 0.25 per tick; yaw is elapsed+100.
Native post-draw termination compares depth-1500 against 940 (tick 140 for
single-tick steps), with 300 as an upper time limit. The subtraction is a
termination test, not a camera offset: `0D9A` projects against actual vertex depth.
The lava shaft uses model **36**, bank 1, frames 1/2, plus five rotating frame-3
strips from DS:`0366/0370/037A`; the strip multiplier is an 80-bit **1.2** constant,
not a double. Behavior-52 morphs advance explicitly during this modal loop.
The root is an anchor-only rig and is not itself a drawable mesh. The DX11
application draws the assembly in a separate shared-depth view; native world
records, player position and player camera remain unchanged. Pause and zero ticks
freeze playback, and completion removes the live boss and linked emitters before
opening the rescue route. Palette and near-plane rasterization remain modern
renderer adaptations, not pixel-exact DOS reproduction.
At modal entry, native `1E48:B359` stops the four effect channels (`D20C`);
`B382..B390` starts effect **42**, distance **0** (volume **255**), source **-1**,
instance limit **1**. The original effect table maps it directly to sample **42**.
`BeginBossFall` performs the same one-shot stop/start, named `BossFallRoar`,
without restarting it during pause, zero-tick frames or modal animation ticks.

Other modern presentation adaptations remain explicit. The
DOS projected-muzzle sentinel is replaced by model-anchor resolution, so attack
simulation is not camera-visibility-gated. Player pit contact uses the existing
core depletion/death path rather than unloading mid-object-update.
`CutSceneCloud` (171) overrides native depth attenuation, not cloud-scroll speed;
the application approximates it with a temporary fog-falloff multiplier and
restores ordinary fog on expiry. No game-state policy is added to the renderer.

`final-level-and-ending` exercises original-asset dispatch, activation, exact
weak-slab thresholds, the native-spawn chase and gravity/collapse-to-pit defeat
without a forced impact teleport, flames, dam/flood/debris, rescue, all 498 camera frames, pause,
batching, malformed inputs, music reuse and all 630 epilogue ticks. DX11 audio
tests verify byte-exact embedded music, owned PCM and real non-looping completion.
Release WARP tests exercise original dam/prison/ripple morph pixels, scene-bound
boss-head subtexture preservation, next-frame GPU light removal after actual gold
pickup, and visible isolated-fall animation. Ending visibility regressions use
the original level-96 templates, initial scene population, hide/show transitions,
sprite overrides, and 1000 ticks of the complete live pose chain, requiring
unchanged source records and visible attachment/lightning meshes. These tests do
not yet reproduce the reported persistent pickup light and must not be interpreted
as a fix for that report.

The head corruption was reproduced specifically across animation-frame changes.
Native head helper `10AC:BAC9..BBCE` updates its phase, vertical attachment offset,
and frame **3** (rest) or **4** (fire); it does not rewrite model geometry or change
display modes. Both converted frames contain five genuine sprite quads alongside
the mesh. A reused render instance incorrectly retained the previous frame's
material overrides: a draw-call slot that previously bound the complete model
atlas could now belong to a sprite requiring an owned subtexture. `ApplyRenderProperties`
now discards those overrides only when the primary model/frame changes, then
rebuilds texture bindings; same-frame overrides remain intact. The remote viewer
also rebinds tracked animations after updates, matching the game client.
Release WARP regressions start in fire frame 4, repeatedly switch 4/3, and require
pixel-identical rendering to a fresh instance of each frame, not just unchanged
texture pointers within one frame.

### Inventory and explicit interaction

`HandlePlayerObjectInteraction` in [ObjectInteraction.cpp](Scaffold/ObjectInteraction.cpp)
is a separate action, never implicitly invoked by `DispatchObjectCase`.
The host passes the selected world object by reference, as the behavior
handlers do; the original dispatcher receives its word slot instead.
The renderer/game input layer should call it on an interaction request.
The console's `--interact` option models one ENTER request instead of a
per-frame behavior update.

The relevant state is owned directly by `GameContext`:

| Original DS address | Host member | Evidence / meaning |
| --- | --- | --- |
| `2E22` | `inventory[14]` | Original slots 1..14: two hands and twelve backpack slots |
| `2DCA` | `gold` | Signed word; gold pickup adds object word 34 |
| `2DE5` | `arrowPoison` | Signed word; poison pickup takes the signed maximum with object word 34 |
| `D4FB` | `hasMap` | Set by `PickableMap` |
| `DD36` | `weaponAmounts[32]` | 32 word ammunition/condition/resource entries |
| `DD76` | `weaponInventorySlots[32]` | 32 word references: zero or an original 1-based inventory slot |

The author explains that poison is applied to arrows, causing a struck enemy
to lose health over subsequent frames; it is not poison applied to the player.
The counter pickup is implemented, but projectile application and the precise
damage/time units are not recovered here.

Initialization at `0000:0E15` clears 810 bytes: fifteen complete 54-byte
records. Slot zero at DS:`2DEC` is a preview/scratch object, not a fifteenth
usable inventory slot. The host uses a local snapshot instead of storing this
UI scratch record in the inventory. The original world-to-preview copy is
confirmed at `0000:0FDA` and `0000:DCF1`; the memory-copy helper is
`2CE4:0E00`. Inventory numbering in results and weapon references remains
1..14, while the host array uses indices 0..13.

Confirmed gameplay implemented:

- **Generic pickup, including keys:** byte 50 must be nonzero. Choose the
  lowest numbered slot with health exactly zero, copy all 54 bytes of the
  snapshot, and clear only the world object's health. Negative inventory
  health still occupies a slot. Full inventory leaves the pickup in place.
- **Medicine:** first stack into the lowest numbered medicine slot whose
  health is exactly 1000, adding word 34 with 16-bit wrapping. This succeeds
  even with full inventory or a zero pickup flag. Otherwise use generic
  pickup. Picking up medicine does not heal the player.
- **Gold, poison, map:** update their global counter/flag and clear world
  health without needing any inventory space. Gold and medicine additions
  wrap rather than saturate; poison uses signed comparison.
- **Ammo:** nonzero byte 50 enables the pickup. Word 34 indexes the full
  32-entry amount table; word 44 is the signed amount, defaulted to one when
  zero. Add with wrapping and clear world health.
- **Weapons:** newly stored weapons register their inventory slot. Fireball
  amount comes from word 36; dagger, sword, and weapon IDs Stone through
  Showel get 360. Other entries retain their previous amount.
  Duplicate fireball weapons merge word-36 charges into an existing
  health-1000 weapon and update the counter. Stones and traps/poles allow
  separate duplicate objects. Other matching duplicates remain in the
  world with unchanged health but have collision type, byte 7, and byte 50
  cleared; they do not consume another slot.
- **Grouped switches:** stationary switches start forward/return movement,
  reload their countdown, and default byte 5 to 2 if it was zero. The
  existing per-frame behavior handles masks and timed return. No direct mask
  change is made by the interaction itself.
- **Object-local interactions:** puzzle tiles set word 40 to one; puzzle
  spools set velocity X to one; grandfather-clock items add word 36 to
  velocity X with word wrapping.

**Preserved but not yet understood:** generic inventory copying changes
byte 4 from 20 to 1 and copies byte 53 into word 46 when that original
byte-4 value is 20. No semantic field name is guessed for this conversion.
The 32-entry amount table starts with index 8 = 100, 20 = 1000, and 23 = 100,
all others zero. Index 8 corresponds to Showel; the author does not yet
identify indices 20 and 23. Their values are retained without speculative
resource names.

The gameplay branches for books, purchasing, rope wheels, vases/mirrors,
level exits, sarcophagi, picture maps,
and lorries explicitly return `UnimplementedHandler` without mutating the
object or inventory. Other collision values follow the original generic
pickup tail. Door prompts and sound requests are implemented; the playable DX11
host now renders messages with the original font assets and shows the selected
pickable contact in a bottom-right HUD preview. That preview is renderer-only:
3D assets rotate in an independent orthographic view; sprites remain flat.
The host validates the current slot/health each render rather than retaining
the native scratch record. Native message placement, preview refresh timing,
inventory-item use, and platform keyboard polling are not recovered. Input
interface polling and collision-driven interaction are implemented by the
frame hook above. The local snapshot
does not reproduce the original UI's possibly older preview copy.
As in the original, local case effects can precede a failed generic pickup:
for example a pickable grouped switch can start moving even when inventory
is full. Invalid amount/table indices throw before accessing host memory.

See [inventory initialization, cleanup, and input evidence](inventory-evidence.txt)
and [complete interaction dispatch](player-collision-evidence.txt). Debug and
Release tests cover original capacities/defaults, all word values for
gold/poison/medicine arithmetic, all 32 ammo indices, duplicate weapons,
inventory exhaustion, exact copies/conversions, explicit-input separation,
and grouped-switch activation through automatic return.

### Ordinary doors and key unlocking

`Function_Door` implements the wrapper at `0000:14FF` and helper at
`10AC:3F56`. Activation is the ordinary Door branch of `10AC:10F5`, not a
partial stand-in for that general dispatcher. See
[switch/door evidence](switch-evidence.txt),
[unlock evidence](door-unlock-evidence.txt), and
[door integration and message evidence](door-message-evidence.txt).

Door-specific uses of shared object fields:

| Member | Ordinary-door meaning |
| --- | --- |
| `blendWeightOrSpriteOpacity` | Opening progress, normally 0..100 |
| `generalPurpose2` | Signed motion rate; opening +3, closing -3, stopped 0 |
| `generalPurpose1` | Configured automatic-close delay; signed positive enables it |
| `itemValue` | Remaining close-delay ticks |
| `behaviorParameter` | Previous contact/overlap slot; `spriteScale` is preserved |
| `velocityY` | Saved collision-map value restored when fully open, not movement |
| `groupIndexOrLock` | Shared switch-group index 0..4 |
| `doorLockOrGroupBitmask` | Signed key lock |

The handler first sets the collision radius to 54 for health exactly 1000,
otherwise 10. A zero group mask requests activation. Positive locks block
group activation; negative locks do not. Activation starts opening below
progress 100, hides the object when `modelFrame2` is zero, requests its
configured sound, and refreshes the timer. No common activation-prefix
health reset applies to ordinary doors.

Positive timers decrement without clamping. Recorded occupancy while progress
is positive refreshes the delay and reverses to +3. An expired timer at
progress 100 starts closing at -3. Movement uses low-word multiplication and
addition followed by signed comparisons. Overshoot above 100 clamps; exactly
zero configured delay additionally disables the behavior and object collision.
Landing exactly on 100 does not disable it. Negative progress clamps to zero
and requests `SoundEffect::DoorClosed` (8). Both endpoints stop motion.
Opening/closing uses the configured sound with source limit 1; the closed
effect uses limit 2. Configured sound zero is silent.

The native dedicated writer stamps nine bytes: three consecutive columns on
each of three rows. The starting column is `wrap16(x - 137) / 25`; each row
is `wrap16(162 - wrap16(z - 38) / 25 + offset)`, with offset -1..1.
The stride and destination offsets wrap as unsigned words. A fully open door
writes the low byte of `velocityY`; all other progress writes `0x38`.
This is not equivalent to shifting the point writer near signed-division
boundaries. Wrapped header access is preserved, including changes to the next
row's stride; each row is allocation-checked before writing. Invalid host
addresses and missing map memory throw explicitly.

The final object-overlap query excludes player slot 1 and stores the selected
slot in the occupancy low byte. `UpdatePlayerInteraction` supplies the separate
player-touch marker before polling the interaction key. The host must schedule
that contact hook before door updates when it wants same-frame reopening.

Manual interaction requires health exactly 1000 and zero motion rate. A
positive lock searches all fourteen inventory records for the first live
matching Key; success zeros only its health, clears the lock, and activates.
Negative locks and no-key cases store `"abgeschlossen"` for 60 ticks only if
no prompt is active. A wrong key overwrites any prompt for 90 ticks with the
original German wrong-key bytes (`0x81` for the umlaut). A selected key ID of zero
takes the no-key path. Nonstandard-health doors retain the original generic
pickup tail if explicitly flagged pickable.

The consumed-hand helper `1E48:CAFE` queues the held-item overlay index in both
drawing buffers' redraw lists, stored as short strings of index bytes; it does
not clear additional inventory/world records. That rendering housekeeping is
omitted. See the [UI architecture](HighLevelStructure.md#per-buffer-redraw-lists).
Specialized doors, general target activation, and the full player controller
are still outside the implemented scope.

Tests cover all 65,536 progress words at representative rates/ticks, extreme
word arithmetic, delay signs, one-shot endpoints, group locks, occupancy,
wrapped collision footprints, sound source limits, all fourteen key slots,
feedback gating, and exact inventory-byte preservation. The console provides
a valid opening-door fixture with `--behavior Door --ticks 3`.

### Gameplay user messages

`GameContext::PromptUserMessage(text, duration)` is an overridable app hook
corresponding to `1E48:2459`. The core passes borrowed original DOS-encoded bytes
and the native duration; it does not store text or maintain a countdown.
`IsUserMessageActive()` lets locked-door feedback respect the app's current
message. Hosts without a presenter can retain the default no-op prompt hook
and inactive result. Successful level completion sends an empty reset request.

The DX11 app's `GameAppContext` derives directly from `GameContext`. Its
`PromptUserMessage` override copies the complete message without transcoding
or the original Pascal string's 150-byte limit and stores the signed-word absolute duration,
including the original -32768 overflow edge case. Empty input clears both.
Its `UpdateUserMessage(ticks)` follows the countdown part of `1E48:3F2A`:
only a positive lifetime decrements, without clamping. The app advances
the timer once after an advanced tick using the separate frame count;
paused, loading, failed and standalone object updates do not advance it.
Negative timer updates are invalid.

The same override builds or replaces the text mesh directly; expiration removes
the mesh. There is no intermediate host adapter, forwarded callback, message
snapshot polling API or per-frame text callback. The app loads the same three
`SCHRIFT0/1/2.AN2` font animations as the desktop sample, keeps their assets alive
while text meshes reference them, and displays the current positive-lifetime
message in light orange (`RGB(255, 192, 128)`) at the viewport center. The font mapping
uses the original DOS byte values directly, including German glyphs. The final
letter frames in both case banks are **o-umlaut, u-umlaut, a-umlaut**, not
alphabetical a/o/u order. DX11 maps them to DOS bytes `94/81/84` and `99/9A/8E`;
the desktop sample uses Windows bytes `F6/FC/E4` and `D6/DC/C4`.
The locked-door string's original `81` byte was already correct.
Identical-text
refreshes reset the app-owned timer without rebuilding the mesh; no wall-clock fade extends expiry.
Reloads clear the mesh, and resize updates its center without rebuilding text.
Core integration tests trigger a locked-door message through a direct subclass,
checking hook dispatch, app-owned activity gating, identical refresh and load reset.
They do not instantiate the DX11 presenter.

Negative prompt durations originally selected alternate screen placement.
Their magnitude remains supported, but the screen-layout globals, calculated
pixel position, and text drawing are deliberately left to the host.
Core hook tests cover all duration arguments, byte preservation, replacement rules,
and the executable's wrong-key text. App-owned rendering and countdown remain
outside the headless core suite.

### Flies: randomized frame blending and buzzing

`Function_Flies` implements behavior 16, wrapper `0000:1690`, and the complete
helper `10AC:C9EC..CAEB` in
[behavior-candidates-evidence.txt](behavior-candidates-evidence.txt).
It uses existing object fields, context RNG, and positional audio; it introduces
no additional mutable state or rendering code.

Each update, in original order:

1. Display type `VectorOilTint` (22, the post-burning state) sets health
   to zero. The handler still finishes this update; subsequent dispatch skips
   the inactive object.
2. Draw `Random(5)` once. Add
   `(signed itemValue + randomValue) * tickCount` to the signed blend phase,
   retaining the low word before any comparisons.
3. Set `winX = (old winX + 5) & 511`, `winY = (new winX + 3) & 511`, and
   `winZ = (new winX + 7) & 511`. These are per-call changes, not tick-scaled
   angular velocity.
4. While the signed blend phase is **greater than 100**, subtract 100,
   copy `modelFrame2` to `animFrame`, and choose `Random(3) + 1` until the
   new `modelFrame2` differs from that previous frame. Large phase values
   can cross several times. Exactly 100 stays unchanged; negative phases
   are not clamped or normalized.
5. Request fixed effect **74**, `SoundEffect::Flies`, with the object's world
   slot and source-instance limit **1**. Attenuation uses twice the wrapped
   listener distance, not twice the computed volume. The object's configured
   `soundEffectId` is not read by this behavior.

There is no X/Y/Z translation. Zero-tick updates still draw the rate RNG,
change angles, process any preexisting phase crossings, and request sound.
Frame rejection and sound-variant draws share the context seed, so preserving
their order matters even when audio is muted, inaudible, or channel-limited.
As with other sound-producing handlers, standalone objects work without an
audio backend; a configured backend requires a source in `worldObjects`.

Tests compare complete object bytes and RNG state across all low-word seeds,
all phase/rate/X-angle words, representative extreme ticks, valid and unusual
starting frames, and every display byte. They also cover attenuation overflow
and suppression, unavailable/muted audio, sample selection, the one-instance
source limit, burning-prefix integration, and inactive/disabled dispatch.
The console reports blend phase, previous/current frames, and angles for
`--behavior Flies --ticks 3`; supplying the sound table enables sample logging
through the existing console audio backend.

### IdleAnimation: object-local blend phase

**Observed:** behavior 15 enters at module-relative `0000:1666`. Its entire
case is 13 instructions, with no helper calls or direct DS global accesses.
The case reads only two object words and the tick-count argument, and writes
only the word at byte offset 42:

| Byte offset | Named member | Role in this behavior |
| --- | --- | --- |
| 34 (`22h`) | `itemValue` | Per-tick blend-phase increment; animation-rate interpretation |
| 42 (`2Ah`) | `blendWeightOrSpriteOpacity` | Current/output animation blend phase |

Evidence is in [simple-behavior-evidence.txt](simple-behavior-evidence.txt).
The report includes the comparison/case through its jump to common
postprocessing at `0000:5110`, plus the common object-update entry.
These ranges can be reproduced with `InspectCode.java` using their report
headings. No instruction from another behavior is needed to explain this case.

Its exact arithmetic is:

```text
sumBits = low16(objectWord34 * tickCount + objectWord42 + 200)
sum     = interpret_as_signed16(sumBits)
objectWord42 = signed_remainder(sum, 200)
```

`MUL` is unsigned, but only its low word survives the subsequent additions
and `CWD`. `IDIV` then computes a signed remainder, which the `XCHG AX,DX`
moves into AX for the final store. Signed remainder follows truncation toward
zero; it is not an always-positive mathematical modulo. Preserve the 16-bit
wrap before interpreting the sum as signed when implementing it.

For ordinary values without overflow, this reads as:

```text
phase = (phase + rate * ticks + 200) % 200
```

Example: phase 195, rate 3, and four ticks produce phase 7.
The `+200` also supports modest negative increments before the remainder.
Unusual inputs or overflow can produce negative remainders, so do not
silently normalize these to 0..199.

**Repository connection:** `PropertyAccessorBase::GetAnimBlendWeight` in
[GamePlay.cpp](../NewRenderer/SharedSource/base/GamePlay/GamePlay.cpp) reads
that same signed word. For a normal phase cycle it converts 0..100 into
0..1, and 100..200 back into 1..0. This is a triangular/ping-pong vertex
animation blend, consistent with the renderer's `IdleAnimation` comment
mentioning a spider web. This case does not change animation-frame bytes,
position, velocity, collision data, or health.

The case is object-local, not the whole object update: shared preprocessing
and postprocessing still surround it and use global state.
[Function_IdleAnimation](Scaffold/BehaviorHandlers.cpp) now implements this
case using the named object fields and reports `ExecutedCase`. It performs
the low-word multiply/add before interpreting the result as signed and taking
the remainder; no extra globals or helper parameters are introduced.

Tests verify phase 195 + rate 3 * four ticks produces 7, negative increments,
zero ticks, signed overflow, and negative remainders. They exercise every
16-bit phase and every 16-bit rate at representative tick counts against an
independent modular-arithmetic oracle, compare all 54 object bytes to ensure
only the phase word can change, and check health/dispatch gates. The case is
implemented and host-tested, not DOS-runtime validated.

### BurningFireplace and FireParticle

For executable-wide allocation sites and other runtime-created behavior
leads, see [Object-allocation discovery](SpawnDiscovery.md). This separates
provenance-linked assignments from unresolved paths and does not implement
all newly indexed child behaviors. Behavior 18 and the crater smoke emitter
have subsequently been implemented as described below.

Implemented in [BehaviorHandlers.cpp](Scaffold/BehaviorHandlers.cpp):
`BurningFireplace` (22), entry `0000:18C6`, and `FireParticle` (21),
entry `0000:181E`. The latter is the recovered name for the former
`Behavior_21`, absent from the renderer's behavior enum.
[fireplace-evidence.txt](fireplace-evidence.txt) preserves both complete
wrappers, the fire branch of factory `10AC:091C`, its return, the signed
random helper, and the clearing allocator. Range headings are reproducible
`InspectCode.java` arguments.

The emitter's operation order is:

1. Draw `Random(20)`. If the signed word at offset 46,
   `doorLockOrGroupBitmask`, is **greater than or equal** to that result,
   request `SoundEffect::Burning` (62), distance scale 2, source object,
   instance limit -1. Sample selection can consume another random draw,
   even without audible playback, according to the existing sound policy.
2. Iterate X offsets -2..2, then Z offsets -2..2. Each of the 25 samples
   contributes `(5 - abs(x) - abs(z))^2 * Random(30) / 8` at the wrapped
   world position `(posX + 40*x, posZ + 40*z)`. This is a sample grid,
   not 25 distinct lighting tiles: several samples can accumulate in the
   same cache cell. All draws occur even outside the active cache window.
   Lighting is independent of emission intensity.
3. Draw `Random(100)`. Spawn **at most one** particle if the signed,
   low-word product `intensity * tickCount` is strictly greater than this
   result. This is not a per-tick spawn loop.
4. The spawn position is `(posX, low16(posY + collisionRadiusY), posZ)`.

`GameContext::SpawnFireParticle`, defined alongside every other context
member in [GameContext.cpp](Scaffold/GameContext.cpp), ports the native
factory's collision-49 (`DamageObj`) branch, not its other fragment types.
It uses the existing zero-health allocator, including cleared fallback
slot 165. Coordinates are captured before allocation; the source collision
type is read afterward. If allocation clears the source itself, its now-zero
collision byte produces no particle and consumes no initialization draws.
Other nonzero collision types are explicitly rejected by this fire-only API;
unrelated generic-factory fragment dispatch is not claimed as implemented.

Initialization leaves all unspecified bytes zero:

| Field | Initial value |
| --- | --- |
| Model / animation / second frame / frame | 39 / 3 / 2 / 5 |
| Renderer placement mode | 130, renderer-owned configuration |
| Blend/opacity word | 100 |
| Vertical velocity | `600 + Random(500)` |
| Behavior | `FireParticle` (21) |
| Angular velocity (`generalPurpose1`) | `Random(4)` |
| Lifetime (`health`) | `50 + Random(60)` |
| Initial display mode | 5 (`VectorUnlit`), not a sprite mode |
| Vertical acceleration (offset 46) | `clamp(-((RandomSigned(30) + velocityY/health) SAR 1), -30, 1)` |
| XZ / Y collision radii | 10 / 10 |
| X / Y angles | `Random(512)` / `Random(512)` |

The initialization draw order is 500, 4, 60, 61, 512, 512.
`RandomSigned(radius)`, recovered from `1E48:0AA0`, draws
`Random(2*radius+1)-radius` and replaces zero with **positive radius**;
it does not reroll. Its scaffold interface accepts radii 0..32767.

Each particle update:

1. Adds low-word `velocityY * ticks` to the fixed-point Y accumulator
   (`itemValue`), transferring the signed high byte into `posY`.
2. Moves the blend/opacity word toward zero by low-word
   `ticks * Random(3)`, using the recovered signed-step helper.
3. Adds low-word `acceleration * ticks` to vertical velocity.
4. Adds low-word `generalPurpose1 * ticks` to `winY`, without masking to 511.
5. Sets display mode to `clamp(37 - (health SAR 2), 30, 36)`.

There is no horizontal motion and no health decrement inside this handler.
The shared update prefix supplies lifetime countdown when object collisions
are enabled, including the final update at health zero. A newly spawned
particle in a later world slot updates during the same world pass; fallback
slot 165 does not. Physical up/down interpretation is not inferred merely
from these integer operations. Display modes 30..36 are the separately
recovered [model fade shades](#mummie-and-mummieguard).
This is distinct from behavior 24, `SmokeFading`.

All six extracted fireplace records corroborate the source collision type:
level 23 file records 3, 4, 6, 7 and 12 start with intensity **0**;
level 24 record 42 starts with intensity **7** (zero-based file indices,
not assumed world-slot indices). Zero intensity disables particle emission
but retains lighting and the inclusive 1-in-20 sound chance.
With seven and 15 ticks, the product is 105, so one spawn is guaranteed.

[FireplaceTests.cpp](Scaffold/FireplaceTests.cpp) compares full 54-byte records,
sound selection/admission, all lighting cells, RNG state, signed-word
arithmetic, zero/large ticks, allocation alias/fallback/negative-health
cases, same-pass updates, lifetime gates, and all six actual asset records.
Run the console's minimal synthetic swamp-style demo with
`--behavior BurningFireplace --ticks 15`; real object input is never replaced.
The code is host-tested against static instruction-derived expectations,
not validated against a running DOS capture.

### RatAndSnake: movement and separate contact damage

Behavior 13 is implemented directly in `Function_RatAndSnake` in
[BehaviorHandlers.cpp](Scaffold/BehaviorHandlers.cpp). The wrapper
`0000:15EF..1617` calls native `10AC:3058..3390` once per behavior tick,
including repeated calls after a helper changes behavior or health. Zero ticks
do nothing locally. [rat-snake-evidence.txt](rat-snake-evidence.txt) preserves
the complete wrapper and helper; supporting instructions and constants are in
[rat-snake-support-evidence.txt](rat-snake-support-evidence.txt).

The native health gates are exact, not general alive/dead tests:

- **Health 1000:** normal movement. When DS:`D500` is enabled and the proposed
  map pixel's low three bits are **not** 1, add whole-unit X/Z velocities.
  Otherwise turn `winY` by 16 modulo 512. The predicate is deliberately not
  inverted to a guessed "walkable" interpretation.
- A signed-positive `generalPurpose1` gives a `1/generalPurpose1` steering chance toward
  DS:`D4D2/D4D6` (the same position globals exposed as sound listener X/Z).
  Convert the wrapped difference to an angle, normalize the angle pair,
  turn by at most 13, and recalculate velocity with the clamped sine table.
  With probability 1/20 clear both horizontal velocities.
- Set Y to the terrain-only floor. `Random(generalPurpose3)==0` perturbs heading by
  `RandomSigned(20)`, calculates clamped-table velocity and sets `generalPurpose3=15`.
  Initial zero is intentional: **native Random(0) advances the seed and returns
  zero**, so it guarantees this first direction selection. This corrects the
  scaffold's earlier explicit rejection of zero bounds, including smoke radius 0.
- When moving, update animation phase to signed
  `wrap16(2*itemValue*itemValue + phase) % 200`.
- Draw one signed turn of 64 units; repeatedly sample the 3x3 map neighborhood
  at the proposed position with step `wrap16(itemValue+1)` and mask `38h`.
  Nonzero X/Z corrections cause another turn and an **ordinary-table**
  direction calculation. Retry at most 16 times. Reaching attempt 16 invokes
  the native fallback even if that attempt found no correction.
- Native `10AC:1F5A` uses DS:`D501`: true clears health; false disables behavior,
  sets phase -100, adds 50 to Y and shows `WC-Error Obj <slot>` for 50 ticks.
  `discardBlockedObjects` exposes this flag; the host default is diagnostic
  mode, not a claim that the native startup flag has been recovered.
  The port logs this diagnostic in both configurations but shows the gameplay
  prompt only in Debug; Release keeps diagnostic text out of the user prompt.
- Animation 1 has a 1/300 chance per tick to request sound effect 17 with
  source-object slot, limit 1 and the volume calculated before the tick loop.
- **Health >1100:** decrement vertical velocity, add it to Y, clamp to terrain
  and clear velocity on impact; increment phase and disable behavior when the
  signed phase becomes positive. Other health values perform no local work.
  The shared prefix still counts down health below 1000 before dispatch.

Reusable math now includes both direction-table variants, native angle-pair
normalization, and the vector-angle helper. The latter preserves the signed
ABS overflow at -32768, Pascal Real48 rounding between stages, the executable's
approximate constants `pi=3.1415927`, `pi/2=1.57079635` and `128/pi`, and
nearest-even final integer rounding. It does not simply replace the routine
with an unqualified `atan2`. Host libm is used for arctangent; bit-for-bit
equivalence to the DOS software transcendental implementation is not claimed.
The neighborhood reader shares the existing raw map reader, preserves in/out
corrections, wrapped arithmetic and center output, and is independent of the
object-collision gate.

#### Where player damage happens

It is **not in the movement helper**. The player-contact collision cascade at
`0000:DB1A` routes **collision type 13** to `0000:DB42..DB7A`, together with
several other damaging collision types. If the object's **`behaviorParameter` byte (offset 52)**
is positive, it multiplies that byte by the dword at DS:`0300`, passes the
low-dword product and player meter DS:`2DBA` to `1E48:D579`, and sets
DS:`D514` to 8. The four level-30 snake records have factor **3**; the
other 36 initial rat/snake records have factor **1**.

`1E48:D579` is a shared signed fixed-point meter update: the current value is
a dword at meter +4, with maximum at +2. For the player meter it suppresses
the incoming delta when DS:`2DDD` is nonzero, clamps the meter and can invoke
the shared player-death path on depletion. Subsequent skeleton recovery identified
DS:`0300` as the immutable signed dword **-29491** and implemented the player
meter update/depletion state; see [skeleton recovery](#skeleton-movement-combat-and-death).
`UpdatePlayerInteraction` now routes rat/snake collision type 13 through
`HandleDamageObjectContact`, alongside the existing damaging enemy contacts.
Fly collision type 16 joins the same native branch at `0000:DB3E` and uses
the same helper. Each selected overlapping object applies byte 52 times
-29491 once per interaction update, without Enter, and sets hit-effect ticks
to 8. Zero byte 52 remains harmless. The shared player-life API preserves
damage suppression, the collision cheat, clamping and depletion state.
Damage is not added to movement handlers or subtracted from the player's
object `health`, avoiding duplicate damage and the wrong storage.

[RatSnakeTests.cpp](Scaffold/RatSnakeTests.cpp) covers 65,536 seeded movement
fixtures, exact health gates, tick/RNG order, steering, zero bounds, both
direction tables, angle normalization, all 512 binary neighborhood patterns,
16-attempt diagnostics/discard, sound admission and **all 40 original records**.
Contact regressions cover both collision types for all 256 damage-byte values,
normal/suppressed/cheat states, lethal damage, collision/lifetime gates and
repeated overlap. Original records verify the 19 rats/snakes in levels
12/13/14/19 and both level-16 fly objects.
Asset checks use explicit dummy terrain/map, not native level reconstruction.
This is statically recovered and host-tested, not DOS-runtime validated.

### Cockroach: shared cockroach/brown-spider behavior

Behavior 31 dispatches `10AC:7764..7DA2` once per behavior tick from
`0000:1C17`. The complete local routine is implemented in
[BehaviorHandlers.cpp](Scaffold/BehaviorHandlers.cpp), with native
[dispatch](cockroach-dispatch-evidence.txt),
[movement](cockroach-movement-evidence.txt), and
[player-contact](cockroach-hit-evidence.txt) evidence.

Only health **exactly 1000** executes a substep. Each substep sets sound ID 3
and first adds all three velocities to position, including in dormant and death
phases. Signed-word wrapping and the original RNG order are preserved. The
shared prefix still handles lifetimes below 1000; encoded health above 1000 is
not guessed into an active state.

`itemValue` is the phase:

| Phase | Native action |
|---|---|
| -1 / 0 | Within distance strictly below 280 / 150, select walking phase 15 / waking phase 1 |
| 1 | A 1/30 roll starts phase 2 |
| 2 | Frames 3/4, blend -100, vertical velocity falls toward -5; land on terrain into phase 3, rolling toward 150 |
| 3 | Restore collision 31, randomized decaying yaw wobble and blend; a 1/40 roll starts phase 4 |
| 4 | Frames 1/2, blend -100, roll toward zero by 9; then select phase 5 |
| 5 / 15 | Ground walking: random stopping/wandering, probabilistic player steering, obstacle retries, terrain pitch; depleted strength requests native damage/death handling |
| 7 / 8 | Stop horizontal motion and select dying animation 2, retaining masks >=131; increment death blend toward 100 on 1/7 rolls |
| 10 / 11 | A 1/900 roll reveals a buried object with random heading; rise one unit until reaching terrain, then select phase 15 |
| 16 | Clear collision/mask, frames 4/3, stop velocities, roll toward 256 by 17 and finish the negative blend delay before disabling behavior |

Other phase values deliberately perform only the common position/sound update.
The native wrapper finishes all requested substeps even after behavior changes.
Walking uses the immutable initialized speed word **3** at DS:`02D4`
(executable file offset `319F4`, bytes `03 00`). Steering is limited to 14 angle
units and uses the clamped sine table. Wall probes use mask `38h`, step 5,
random +/-64 turns, the ordinary direction table on retries and the existing
16-attempt blocked-object policy. Terrain pitch samples eight velocity steps
ahead against the vector component -24. This local movement is not gated by
`objectCollisionsEnabled`.

Player contact is a separate native path at `0000:DA3C..DAB0`, now wired into
`UpdatePlayerInteraction` without requiring an interaction-key press. With
behavior dispatch enabled, absolute forward speed strictly above
`doorLockOrGroupBitmask` damages the creature by 1. Otherwise a positive
`behaviorParameter` stops its horizontal motion, applies
`-29491 * behaviorParameter` to the player's signed 16.16 life meter, and sets
the hit-effect timer to 8. This reuses `ApplyPlayerLifeDelta`, including damage
suppression and depletion; it never decrements the player object's health.
The hit-effect timer's presentation consumer and the rest of the general
player-contact cascade remain separate recovery work.

[CockroachTests.cpp](Scaffold/CockroachTests.cpp) covers 32,768 seeded full-record
phase/RNG oracles, all signed health words, zero/max ticks, native wake-up
thresholds, sloped terrain, obstacle exhaustion, death routes, all contact
damage factors and gates, forward/backward speed thresholds, and all **70**
original cockroach/brown-spider records. Original-record checks use explicit
dummy terrain rather than claiming native-level playback. The speed constant
is also checked against the executable. This is static recovery plus host
tests, not a DOS-runtime comparison.

### Skeleton: movement, combat and death

Behavior 30 dispatches `10AC:4DAB` once per behavior tick. The full local skeleton
routine is implemented in [BehaviorHandlers.cpp](Scaffold/BehaviorHandlers.cpp),
with supporting context operations in [GameContext.cpp](Scaffold/GameContext.cpp).
Evidence is split into the bounded exports
[dispatch](skeleton-dispatch-evidence.txt),
[movement](skeleton-movement-evidence.txt),
[animation/map predicates](skeleton-support-evidence.txt),
[combat and damage](skeleton-combat-evidence.txt),
[fragment creation](skeleton-fragments-evidence.txt),
[meter initialization and fragment physics](skeleton-lifecycle-evidence.txt),
[fragment tail](skeleton-fragment-tail-evidence.txt),
[water effects](skeleton-water-evidence.txt), and
[sinking transition](skeleton-sinking-evidence.txt).

**Movement and animation**

- Only health **1000** executes the live path. Health 1010, present in three
  original level-11 records, is deliberately not treated as an awake skeleton.
- Each substep samples terrain before moving and adds the object's vertical
  collision radius. State `itemValue == 0` adds the stored X/Z velocity even
  when the general object-collision-enable flag is off.
- At tile centers (`abs(position % 100 - 50) / 2 < 2` on both axes), select
  pursuit along the dominant player-relative axis, with Z winning ties.
  Probe 25, 50 and 75 units ahead against mask `0x38`.
- A blocked path, or a one-in-eight wander choice, scans four cardinal paths
  starting from a random index. **The last clear path wins**, not the first.
  Movement is two units along the chosen axis. The existing DS:`D4FA` flag
  suppresses pursuit as well as positional sound.
- Native signed-word arithmetic, angle normalization, randomized turn limits,
  frame-pair blending, and walking/attack facing rules are preserved.
  Walking sprite direction uses the existing applied player heading DS:`D4D0`.
- Distance and normal sound volume are cached once at dispatch entry, before
  all substeps. Footsteps (effect 106) use three times that cached distance;
  effect 19 accompanies attack frame three.

**Attacks and player life**

- Start an attack when cached distance is **38..60** and walking, or when
  `doorLockOrGroupBitmask > 0`. Choose animation 4 or 5, then clear the request.
- On an animation advance to frame four, hit if cached distance is **<72**.
  A sword selected at DS:`DDB6`, with weapon-animation position **30..40**
  (DS:`DDBD`), parries: set DS:`DDBB` to -4 and play effect 39 at full volume.
  Otherwise set hit-effect ticks DS:`D514` to 5 and update player life.
- EXE data at DS:`0300` is `CD 8C FF FF`, signed **-29491** (16.16 units).
  Multiply it by the object's `behaviorParameter` byte. This is not a
  subtraction from `worldObjects[1].health`.
- Native initialization `0000:0E64..0E71` calls `1E48:D4F7` with current and
  maximum **360**, type 1. `playerLife` retains the signed 16.16 dword;
  `playerLifeMaximum` retains the maximum word. These are context-owned,
  initialized once and preserved across ordinary level loads.
- `ApplyPlayerLifeDelta` implements the player-specific `1E48:D579` branch:
  wrap the dword sum, suppress the delta when DS:`2DDD` is nonzero, clamp,
  and install the `1E48:D544` depletion state once. This sets life to zero,
  hit-effect ticks to 1000, DS:`D4B4` to -1, DS:`D4FA` true, and slot-1
  `velocityZ` to 400. The partial keyboard controller stops accepting movement
  in this state rather than overwriting the native death view marker.
- The death-camera branch `0000:E3BF..E424`, preserved in
  [frame-loop evidence](weapon-trigger-evidence.txt), now runs instead of normal
  movement after life depletion. It accelerates the lowering request from -1,
  adds it to body height, and clamps height at **15** (standing 45, crouching 28).
  Eye Y becomes terrain support plus that height, without walking bob or bridge
  support. The existing collision radius is retained, matching the native
  `E1F4` eye-to-center conversion. Hit-effect ticks become 100.
  The native horizon approaches viewport-top + 10 at five units per tick;
  GameCore uses 10 with its viewport-independent horizon convention. The DX11
  perspective mapping presents this as approximately 45 degrees downward.
  The author selected this original look rather than a subtler modern tilt.
  The camera retains its pre-depletion direction independently of slot-1's
  `velocityZ = 400` marker, avoiding a spurious turn on death.
  Host frame batches use repeated single-tick death steps, like normal movement,
  rather than the DOS loop's batch-sized acceleration followed by one height
  addition. Acceleration saturates at the signed-word minimum to prevent a
  long-dead player rising after word wrap. Pauses, menus, loading, zero frame
  ticks and disabled basic movement do not animate it; level installation resets
  the retained death direction. Tests cover exact collapse/horizon steps,
  batching, long waits, terrain-relative height, lifecycle gates and a lethal
  terrain transition within a frame batch.
- Its final changed value immediately invokes the default-empty host hook
  `OnPlayerHealthChanged(previousLife, currentLife)`. Both values retain signed
  16.16 precision; notification follows clamping and the complete depletion state.
  Suppressed/no-op updates do not notify. Direct public-field assignments cannot
  be intercepted. The `player-health` suite checks this contract independently
  of renderer timing.
- The DX11 sample uses this callback to redraw a full-width bottom meter through
  the existing text shader. `AMA_ANI.AN2` row 2/frame 1 (zero-based `(1,0)`) is
  the original **90x2** strip: its first row goes red to green; the second has
  different colors. It uses `BACKGR1.PAL`, not the font's grayscale palette.
  The filled width and source UV width are both `playerLife/(65536*maximum)`,
  leaving a dark empty track and retaining only the red end at low life.
  The host uses one quarter of the texture-aspect height and anchors the track
  to the full viewport bottom. Quads sample RGBA rather than the font shader's
  red-channel coverage, with atlas UV transforms baked into vertices once.
  The fill uses only the first pixel row, with texel-center UV bounds to avoid
  interpolation into the different second row.
  This responsive presentation is not an exact DOS HUD port.

**Skeleton death and fragments**

- Health **3000..3050** calls the collision-type-30 branch of `10AC:10F5`
  with damage 1000. Health **3051..3900** counts down one per substep.
- `DamageSkeleton` subtracts damage from a positive `groupIndexOrLock`.
  A surviving skeleton plays effect 11 when damage exceeds one.
  Once the field falls below one, create eight fragments and clear source health.
  This is the recovered skeleton-specific damage branch, not a guessed general
  object-activation implementation.
- Factory `10AC:091C` receives part selectors **1,2,3,6,4,260,4,260**.
  Preserve the 260 angle bias before masking the animation selector to a byte.
  Part 6 is a **pickable sword** (collision type Weapon, item value 2), not a
  bone. Allocation follows the existing clear/free-slot/fallback-165 behavior.
- The model-ID >=30 fragment paths for subtype 8 (skeleton body parts)
  and subtype 0 (including the dropped sword) are implemented in behavior 1:
  gravity, bounce/damping, ceiling/wall reflection, rolling/blending, and settling.
  Other behavior-1 styles, including model-metadata-dependent vector fragments,
  still return `UnimplementedHandler` without mutation.
- Water contact creates the native `WaterImpact` (33) animation; ordinary
  water leaves a five-tick remnant, while effective-surface value 16 installs
  the native `SinkingObject` (118) path. Their update cases are implemented too.
  `SinkingObject` moves Y toward the terrain floor by at most `tickCount` per
  update; it does not itself remove the object. These names replace the numeric
  placeholders without changing the original behavior values.
  The native wall-bounce sound uses an uninitialized local source ID on these
  fragment paths; the port deliberately uses the actual fragment as source.

**Nonfatal sword-hit particle: identified separately**

The sword path (`0000:B8DB`, selected weapon 2) creates a temporary behavior-2
contact object through `10AC:0384` at `0000:B9C9..B9DB`.
See [sword contact evidence](skeleton-sword-contact-evidence.txt).
Its collision handler `0000:1198` finds another object and initially clears
the contact's health. For collision type **30 (Skeleton)** or 35, however,
`0000:11E3..11F8` calls `10AC:07F2` with **frame 2** and the target's X/Z,
then applies damage through `10AC:10F5`.
See [hit dispatch evidence](skeleton-hit-dispatch-evidence.txt).

That initializer is already recovered: it **reuses the contact object** as
behavior **18** (`DriftingParticle`),
model 39, animation 3, frame 2, second frame 1, blend 100 and health 50.
It preserves the contact Y and sets X/Z to the hit target's position, with
outward drift derived from the contact's former X/Z. This runs for a
nonfatal hit too; it is not the behavior-1 death-fragment factory.
Behavior 2 is now named `WeaponDamageCollider`; its collision path and the
shared damage/activation helper are implemented. The player sword driver
that creates these temporary contacts is now implemented below.

**Integration boundary:** no unknown global blocks the recovered skeleton
routine. Dagger/sword input, attack timing and automatic contact creation are
implemented in [the melee sequence](#player-melee-attack-sequence).
Remaining dormant-object activation drivers, the complete DOS meter HUD, damage-screen
effect and menu/restart flow are not implemented here.
The new weapon/parry fields and `DamageObject` expose their native contracts
for that separate work. Merely pressing Enter is still interaction, not attack.
The DOS death-path recording/string update is presentation-specific and is not
reproduced. This is a static recovery with host tests, not DOS-runtime validation.

[SkeletonTests.cpp](Scaffold/SkeletonTests.cpp) checks 65,536 independent
full-record/arithmetic/RNG fixtures, all four-direction obstacle combinations
at all three probe depths, strict distance/parry/frame gates, cached sound
distance, meter suppression/depletion, eight-part creation and settling,
fallback allocation, water animation, and all **15** original skeleton records
(models 37/38 in levels 0/11/13).

### FloatingDebris: floating underwater parts

Behavior 117, formerly `SwimmingParticles`, is named `FloatingDebris` at the
author's request: parts floating in the water near the large octopus, not smoke
or an emitter. The behavior name override survives scaffold regeneration;
the renderer's original name and collision enum are not changed.

The wrapper at `0000:372C` calls the complete movement helper
`10AC:AF92..B2C7` only when `objectCollisionsEnabled` (DS:`D500`) is true.
The helper's logic is implemented directly in `Function_FloatingDebris` in
[BehaviorHandlers.cpp](Scaffold/BehaviorHandlers.cpp), with reusable context
operations defined in [GameContext.cpp](Scaffold/GameContext.cpp) and
instruction evidence in
[floating-debris-movement-evidence.txt](floating-debris-movement-evidence.txt).
It allocates nothing and requests no sound:

1. Save the original `winX`. Object overlap, or player overlap if no object
   overlapped, sets `generalPurpose3 = 100 + Random(300)` and replaces vertical
   velocity with its wrapped absolute value. Player overlap ignores player
   health, shares the byte-7 mask, and uses strict signed-word axis bounds.
2. If `behaviorParameter` is nonzero, `Random(behaviorParameter) == 0` clears `generalPurpose3`.
   The separate `spriteScale` byte is not used for this probability.
3. Execute exactly `tickCount` iterations. Signed-positive `generalPurpose3` loses
   `Random(2)`; there is a 1/10 chance to perturb heading `generalPurpose1` by
   `RandomSigned(20)`, modulo 512. `winX` and `winY` advance by random amounts
   bounded by the post-decrement state shifted by four/five, plus one.
   A 1/50 chance chooses vertical velocity `Random(30)-12`; Y moves by its
   sign when its wrapped absolute value exceeds `Random(10)`.
   Nonpositive state instead moves `winX` toward 256 by one, decrements Y
   with probability 1/3, and with probability 1/300 selects `Random(100)`
   as the next state. High-bit-set state words therefore take the idle branch.
4. Once per call, including zero ticks, decrement Y with probability 1/3.
   Clamp it from below using **terrain interpolation**, not the flat-surface
   floor shortcut; add the Y radius except for collision type 20.
   Clamp from above to the wrapped negative depth of **surface slot 1**,
   independent of the local terrain's surface flags. That lookup updates
   `floorSurfaceValue`. If this upper clamp fires, replace `winX` with the
   original saved angle plus a step toward `256 + RandomSigned(8)`, bounded
   by the wrapped `6*ticks`; do not use the loop-modified angle here.
5. Calculate X/Z displacement from heading and signed `generalPurpose3`, using the
   ordinary 65536-scale sine table, not the clamped table used by `Sine()`.
   Native `1E48:2E0A` keeps the signed product's high word for X and negates
   the cosine product's high word for Z.
6. Probe three units along each displacement's sign, separately for X and Z,
   before moving either coordinate. A probe succeeds iff `(mapByte & 39) == 1`.
   Failure toggles heading bit 8 and negates that axis's displacement; two
   failures toggle it twice. Finally, native `10AC:37E4` applies fixed-point-8
   X/Z movement, using `velocityX` and `velocityZ` as fractional accumulators.
   Horizontal movement is once per call and has no additional tick multiplier.

The floor implementation now exposes its terrain-only path, reusing the existing
stacked/repeated-floor rules without duplicating interpolation. Missing geometry,
surface-slot metadata, or map memory fail explicitly. There is no guessed water
height or renderer dependency. Full rendering/postprocessing remains outside
this recovered handler.

[FloatingDebrisTests.cpp](Scaffold/FloatingDebrisTests.cpp) compares all 54 bytes
and RNG state against an instruction-derived oracle over 65,536 seed fixtures
and all 65,536 drift-state words. It covers all word angles at boundary speeds,
zero/max ticks, player/object contact, scale-byte probability, all map-byte
values, independent axis reflections, floor/radius/type-20 rules, surface side
effects, collision gating, missing inputs, and shared lifetime expiration.
All **24 original debris records** are also checked with explicit dummy
terrain, surface metadata, and map, not a reconstruction of their native level.
This is statically recovered and host-tested, not DOS-runtime validated.

The synthetic `--behavior FloatingDebris --ticks 3` console fixture explicitly
supplies demo surface-slot metadata. Real-object input still requires the host
to supply level information; geometry streams alone do not contain that table.

### Weapon damage and shared activation

Evidence: [complete damage cascade](damage-activation-evidence.txt),
[direct helpers](damage-support-evidence.txt),
[projectile subtype 8](damage-projectile-evidence.txt) and
[projectile floor clamp](damage-projectile-tail-evidence.txt), together with
the [weapon-contact case](skeleton-hit-dispatch-evidence.txt).
All addresses below use the original executable hash recorded in those files.

**WeaponDamageCollider (2, `0000:1198`):** the author confirms this is a
generic weapon-spawned damage collider. Once per dispatch, even with zero
behavior ticks, it calls `FindCollidingObject`. No hit leaves the record alone;
the query excludes player slot 1 and obeys the global object-collision gate.
A hit first clears the contact's health, then selects the following path:

| Target collision type | In-place particle frame | Damage |
| --- | --- | --- |
| 30 Skeleton, 35 PushingEnemy | 2 | byte 52 |
| 36 SpiderLarge, 38 Devil | 4 | byte 52 |
| 26 DestroyableBarrier, 126 CeilingConcreteSlabStake | 3 | byte 52 |
| 60 Dragon | None | byte 52 divided by 2 |
| Any other collision selector | None | byte 52 |

Particle conversion calls `InitializeDriftingParticle` before reading the
damage byte and invoking `DamageObject`. It allocates nothing, preserves Y
and byte 52, restores health to 50, and installs behavior 18. Without a
conversion, the consumed contact remains at health zero unless the target's
own secondary allocation reuses its slot. Damage is not multiplied by ticks.

**Shared `DamageObject` (`10AC:10F5..1F49`):** the complete native selector
cascade is ported in [GameContext.cpp](Scaffold/GameContext.cpp). Amounts are
signed words: positive values are damage, zero is also used for activation,
and -1 selects special destruction for some types. It caches target-local
audio volume and the old strength/group word, performs the exact zero-amount
activation prefix, then subtracts the amount only from positive strength.

For amount zero and health strictly between 1000 and 2000, collision types
0, 103, 67, 48, 88, 6, 2, 76, 47, 21 and 9 normalize health to 1000.
Collision 125 instead changes display byte 4 to 120; other display values
survive. This is a fixed native list, **not** a blanket wake-up for all enemies.
In particular, this prefix does not normalize skeleton health.

The target-specific branches are:

| Collision selector | Recovered effect after the common prefix |
| --- | --- |
| 126 | Keep the strength subtraction; no additional effect |
| 59 | Add amount to Y with word wrapping |
| 93 | Set X angle 128 only when amount >100 |
| 91 | Play configured sound, restore original strength |
| 92 | Below 200 restore strength; otherwise break when depleted, stop sound channels, optionally copy the broken shell and initialize a key in the original slot |
| 20, 21 | Only amount -1 clears the mask and sets lifetime 10; otherwise restore strength |
| 138 | Copy the complete offset-46 word into behavior, clear collision type, set display 1 |
| 5 | Amount zero and lock <1 start/refresh ordinary-door opening |
| 8 | Clear health, masked wall collision pixels, and the exact wall-texture cell; retain the native conversion of object X/Z into one-based tile coordinates |
| 105 | Clear collision type and write the low item-value byte into the floor-object plane, **not** the floor-height plane |
| 35 | Native death animation setup or sound/knockback for a surviving target and amount >1 |
| 36 | Native spider death setup and audio cancellation; paired hit/death sounds |
| 37 | Install the harvestman's final frame, counters and zero blend |
| 38 | Install devil death frames/counters, or hit sound above amount 1 |
| 30 | Existing skeleton damage and eight-part/sword factory |
| 60 | Enter behavior 61 once on depletion; otherwise thousand-bucket roar test and vertical reaction |
| 31 | Cockroach/spider phase transitions, special mask 131 retention and hidden-object deletion |
| 65 | Shark death setup at health 1000 and a water impact on every call |
| 66 | Stop crab behavior and install its final animation on depletion |
| 4 | Damage-activated switch group dispatch, strength latch 1 and animation rate 10 |
| 14 | Bat falling/death state |
| 13 | Rat/snake death state at health 1000, with model-animation-specific sound |
| 41 | Clear health only when it is exactly 1000 |
| 22 | Back up twice the horizontal velocities, play effect 37/source 467, emit nine fragments/smoke particles and clear health |
| 10 | Clear collision fields and increment the frame byte with wrapping |
| 26 | Add low-word `byte52*amount` to offset 36; compare its unsigned high byte to offset 46 and install 32000 on destruction |
| 63 | Only amount 5 digs; add byte 52 to the progress word, set DS:DDBF=2 for the shovel, and play effect 54; otherwise restore strength |
| 68 | Dog death setup, or change live attacking phase 1 to -2 |
| 34 | Anaconda-head death behavior 87, or live hit counter 10 |
| 33 | Anaconda-tail death health/animation |
| 88, 89 | Attached-part/head death behavior 88; type 88 also subtracts offset 40 from its parent object's offset 40 |
| 61 | At health 1000, depleted strength and amount >=200, emit exactly twenty subtype-8 projectiles and set lifetime 35; weaker damage restores strength |
| 49 | Amount -1 installs native behavior value **49**, swaps frame bytes, sets display 80, and emits five smoke particles |
| All other byte selectors | Restore the original strength/group word; activation-prefix effects remain |

Collision selectors 22 and 138 now have numeric placeholder enum members
`Type_22` and `Type_138`; their visual identities remain unassigned. Behavior 1
has deliberately **not** been renamed. Original behavior values 49, 87 and 88
are retained even where their existing author-derived names do not describe
every use of the shared updater.

The small spider sound-pair table starts at DS:`0482`: pair 0 is death/hit
16/13, pair 1 is 26/26, and the remaining pairs through DS:`04C1` are zero.
Its file offset is `0x2D40 + 0x2E9E*16 + 0x482`. Pair indices outside 0..31
are rejected instead of reading neighboring globals as a table.
Native `1E48:D20C` clears the four ten-byte channel records, so
`StopAllSoundEffects` calls `AudioHandler::StopAllSamples` and clears source
tracking. An attached backend must implement cancellation; the default throws
explicitly rather than pretending playback stopped. No audio backend is required
for headless recovery. Configured sound zero remains silent.

`ActivateObjectGroup(group)` ports `10AC:2060`: compare health against wrapped
`group+1000` and call `DamageObject(target,0)` in slot order **2..140**.
Ordinary switch interaction and ordinary door activation now reuse these
shared paths. Damage-activated switch rate 10 is distinct from explicit
interaction's `generalPurpose1` rate; both native entry points are preserved.

**Direct dependencies:** `ApplyObjectKnockback` retains low-word products,
Manhattan normalization, a 30-unit amount cap and the original correction-only
wall test. Symmetric obstacles can cancel corrections; no extra center-pixel
gate is invented. Native division-by-zero/overflow becomes an explicit host
exception. Collision-22 breakup preserves its three initial RNG draws even
when the record is subsequently overwritten by the smoke initializer.
All allocation occurs in native order, including fallback 165 and source
self-aliasing. Twenty activation projectiles use the reclaiming allocator;
the nine breakup particles and five smoke particles use the first-free allocator.
The existing sword-fragment and water-impact factories also now retain their
literal native display byte **4**, rather than the enum's differently valued
`VectorUnlit` name.

FELD plane 1 is retained in `Level::floorObjects`. Wall/floor-object writes
increment `Level::geometryRevision`, providing a host-visible invalidation
token. The DX11 sample still caches its static meshes and does **not** yet
consume that revision; these changes implement core geometry state, not a
renderer mesh-rebuild feature.

**Boundary:** dagger/sword input and contact creation have subsequently been
implemented below. Other weapon families, automatic player-contact damage,
and all downstream behavior updaters are not claimed
implemented by this shared routine. Transitions into unrecovered behaviors
remain visible through their normal `UnimplementedHandler` status. This work
recovers every target branch of the shared helper, not the rest of every
enemy or weapon system.

[DamageTests.cpp](Scaffold/DamageTests.cpp) covers all 256 selector values,
full-record death fixtures, all 65,536 damage-word patterns for subtraction/
rope/barrier arithmetic, activation gates, particle frames, damage ordering,
zero-tick contacts, lifetime-to-zero dispatch, dragon half damage/roar RNG,
knockback quirks/faults, geometry planes and masked writes, mixed activation
groups, audio cancellation, secondary factory counts/RNG, and fallback/self-alias
allocation. Existing particle/skeleton/runtime suites exercise the reused paths.
These are static-instruction-derived host tests, not DOS-runtime comparisons.

### Player melee attack sequence

The dagger/sword sequence is recovered from
[weapon input and gameplay order](weapon-trigger-evidence.txt),
[animation and contact initialization](weapon-sequence-evidence.txt),
[selection and inventory registration](weapon-selection-evidence.txt),
[selection request helper](weapon-selection-tail-evidence.txt), and
[environment gates/defaults](weapon-environment-evidence.txt).
There are no unresolved globals blocking these two attacks.

| Native location | Recovered responsibility |
| --- | --- |
| `0000:A8F7` | Attack-button action |
| `0000:B5E6` | Weapon update/draw dispatcher; gameplay state is ported, DOS drawing is not |
| `0000:B57A` | Commit requested weapon/hand, start drawing |
| `0000:C91E` | Weapon-number selection, inventory swap into hand 2 |
| `0000:793E` | Refresh weapon inventory references; last eligible duplicate wins |
| `0000:CD57` | Prefer eligible hand 2, otherwise hand 1; request type change |
| `1E48:CDD2` | Set requested type and holster command if the requested type changed |
| `10AC:0384` | Initialize a supplied temporary weapon-damage collider |

#### Recovered shared state

| Original DS address | Context member | Meaning |
| --- | --- | --- |
| `DDB6` / `DDB7` | `selectedWeapon` / `requestedWeapon` | Current/requested weapon type |
| `DDB8` | `weaponSpriteFrame` | Weapon image selection; melee uses 1, selection commit clears to 0 |
| `DDB9` / `DDBA` | `weaponHand` / `requestedWeaponHand` | Original one-based inventory slot |
| `DDBB` | `weaponAnimationSpeed` | Historical API name: actually a signed phase/countdown, **not** a constant speed |
| `DDBD` | `weaponAnimationPosition` | Weapon pose/animation position, also read by skeleton combat |
| `DDBF` | `weaponAnimationRecoil` | Existing digging recoil; neither melee branch needs it |
| `DDC5` | `weaponReady` | Resource/strike latch; not sufficient alone to permit attack |
| `DD36` / `DD76` | `weaponAmounts` / `weaponInventorySlots` | Existing 32-entry resource and one-based inventory-reference tables |
| `D4A4` | `playerLookHeight` | Screen horizon, initially 110; **not** a degree-valued pitch |
| `D4FC` | `playerUnderwater` | Blocks sword/other types above dagger at attack input |
| `D500` | `field_D500` | Existing native body-mode gate; controls the unarmed updater |
| `D502` | `debugWeaponColliders` | Optional native contact visualization bytes; initially false |
| `D4FA` | Existing `positionalSoundsSuppressed` | Also gates attack input and automatic hand selection |
| `8294` | `worldObjects[1].itemValue` | Positive values skip the entire weapon-animation update |

Negative phase commands are -1 holster, -2 draw, and -3 attack.
The sword also accepts -4 as a reset reaction. The native new-game initializer
clears selected/requested type, hand, pose and phase, sets ready true, and
clears the sprite selector. Ordinary level transitions retain these globals
and inventory; the host does not reset them on `StartLevel`.

#### Attack input and contacts

`AttackWithSelectedWeapon()` ports the supported branches of `A8F7`.
It requires phase exactly zero, the **old** ready latch true, and DS:D4FA false.
It refreshes readiness from the resource word; underwater sword input returns
before spending or allocation. Otherwise it decrements the word with wrapping,
refreshes the latch, invokes the **reclaiming** allocator even for a sword,
and writes the attack sentinel -3. The dagger immediately initializes that
allocation; the sword leaves it cleared for its later strike. This seemingly
redundant allocation is retained because a full pool can reclaim a live record.
The final inventory-registry refresh also preserves native hand preference.
The native stale-latch case can spend resource zero into -1; no extra gate is invented.

`InitializeWeaponCollider` does not clear or allocate a record. Its callers do.
It installs mask 254, behavior 2, the given lifetime/radii/damage byte, and:

```text
X = playerEyeX + signedByteDivide(low16(playerDirectionX * reach), 100)
Z = playerEyeZ + signedByteDivide(low16(playerDirectionZ * reach), 100)
Y = playerEyeY + yOffset + (low16(playerLookHeight - 90) SAR 2)
```

Coordinates wrap as words. The native signed-byte division can fault even
when a full-width host multiplication would look reasonable; host code
throws on that overflow. Player direction is the existing 100-scale vector,
not the heading angle. Native debug mode additionally assigns model/animation/
display 1 and placement 64. Normal contacts are invisible until converted into
an impact particle.

| Attack | Contact moment | Reach | Y offset | Damage | Radius XZ/Y | Lifetime |
| --- | --- | --- | --- | --- | --- | --- |
| Dagger | Immediately at input | 40 | -12 | 8 | 18/8 | 10 |
| Sword | Pose reaches exactly 32 | 45 | -10 | 20 | 22/12 | 10 |
| Unarmed transition branch | Countdown crosses 10 | 30 | -10 | 4 | 10/10 | 3 |

These are native constants, not weapon-record damage parameters.
No new line-of-sight/wall test is inserted; the existing behavior-2 collision
query performs target selection and forwards to `DamageObject`.

#### Dagger sequence

The dagger updater runs **once per call**, even for zero ticks. It restores
amount 100 and readiness true, selects sprite 1, then maps the old phase:

| Old phase | Before the final countdown decay |
| --- | --- |
| -3 | Phase 40, preserve pose |
| -1 | Phase 20, preserve pose |
| -2 | Pose 1, phase 6 |
| 0 | Pose 10 |
| 1..5 | Pose `10 - phase*5` |
| 15..20 | Pose `(phase-15)*5` |
| 21..30 | Phase 0 |
| 31..40 | Pose `(phase-31)*6 + 10` |
| Other | Pose 1; commit a changed requested type immediately |

Finally a positive phase approaches zero by the entire supplied tick count.
The common tail commits selection at phase zero if hand or type differs.
With one tick per call, drawing completes in six calls, holstering changes
type on the seventh, and an attack becomes ready again after eleven calls.
Batched dagger frames deliberately do **not** behave like repeated one-tick
animation calls; the native branch mapping only happens once.

#### Sword sequence

The sword runs exactly `ticks` substeps; zero ticks skips branch-local updates.
Each substep restores amount 100/readiness true and sprite 1, then handles:

- Phase 0: pose 20.
- -3: pose 21, phase 20.
- -2: pose 10, phase 10.
- -1: pose 0, phase 1010.
- -4: pose 0, phase 0.
- Phase 900..1000: commit a different requested type and return immediately.

Then decrement a positive phase and increment pose unless it is exactly 20.
At pose exactly 32 with readiness true, play sound effect 19 at full volume,
source -3, limit 2, allocate a **first-free** contact and clear readiness.
The next substep restores that latch, as in the EXE. Pose >=40 enters phase -2
and pose 10. All increments and comparisons preserve signed-word behavior.

With one-tick calls, a fresh attack strikes on call 11, enters recovery on
call 19, and returns to idle on call 29. Drawing takes ten substeps;
holstering commits the changed type on substep 11. A large batch cannot
skip the exact strike pose or repeat the hit during recovery. Existing
skeleton reactions continue to read/write the same shared phase and pose.

#### Runtime and demo integration

`Tick` retains existing pickup interaction, then updates hand selection,
world objects, weapon animation, weapon-number input, and finally held attack
input. Thus a newly created contact first runs in the **next** world pass;
the sword cannot damage a target in the object pass that precedes its strike.
The late animation/input order follows `E463`, `E4A4`, `E4A7`.
Existing host pickup interaction remains before the object pass, rather than
being moved with the still-incomplete native input dispatcher.
Held attack repeats when phase zero is reached; no release-edge requirement
is added. Pause/loading/menu frames neither sample weapon input nor animate.

`SelectWeapon` preserves native busy/current/missing/depleted gates, swaps the
registered inventory slot into hand 2, refreshes the registry, and requests
holstering. Automatic selection requires health **exactly 1000** and prefers
hand 2 over hand 1. Numeric selectors 1/2 correspond to dagger/sword; the DX11
sample maps held Ctrl or left mouse to attack. Those physical attack bindings
are sample choices, not a claim about the original configurable keyboard default
(native attack binding byte is DS:323D).

#### Original weapon-number bindings

[Number-key dispatch](weapon-selection-evidence.txt) at `0000:CC97..CCA8`
accepts ASCII `1` through `9`, subtracts `0x30`, and calls the selector
routine at `0000:C91E`. That routine indexes the inventory registry at
DS:`DD76` directly; the registry builder at `0000:793E..79C8` stores each
weapon under its complete item ID, without masking or subtype aliases.

| Key | Weapon ID | Weapon |
| --- | --- | --- |
| 1 | 1 | Dagger |
| 2 | 2 | Sword |
| 3 | 3 | Crossbow |
| 4 | 4 | Fireball |
| 5 | 5 | Stone |
| 6 | 6 | Placeable tool (including bear trap / metal pole) |
| 7 | 7 | Electricity |
| 8 | 8 | Shovel |
| 9 | 9 | Bucket |

Lentils (20) and scythe (24) have no number-key binding in this dispatcher,
nor aliases to 4 and 8: equip them through inventory hand selection.
The DX11 host follows these original 1..9 bindings. Its former added
9=scythe, 0=lentils and B=bucket shortcuts have been removed.

`GameTickResult::weapon` exposes animation and attack statuses.
The additional combat families are implemented below. Unnamed tool IDs and
unrecovered placeable behaviors report `UnimplementedWeapon` before consuming
resources or allocating a projectile. The renderer reports an attempted
unsupported attack in its window title.

**Presentation boundary:** `GetWeaponView()` now supplies the held-weapon
recipe described below. DX11 executes the bitmap and camera-space model paths.
The additional native weapon HUD and exact DOS environmental palette shading
remain outside this implementation.

[WeaponTests.cpp](Scaffold/WeaponTests.cpp) tests full contact records,
all 65,536 signed phase words for each weapon, dagger batching, sword strike/
recovery thresholds and maximum batches, direction/pitch arithmetic, sound
and RNG, native allocation side effects/fallbacks, inventory/hand priority,
hotkey swaps, blocked input, unsupported weapon status, and pickup-to-enemy-hit
sequences through `Tick`. These are static-instruction-derived host tests,
not DOS-runtime comparisons.

### Harmful terrain contact

`0000:DEFE..DF68` (see [controller evidence](player-support-footsteps-evidence.txt))
checks the collision-map byte's **upper two bits**, independently of the low
three-bit footstep/water category and FELD surface/light flags. With DS:`04CD`
enabled and signed eye height minus terrain/body/bob support height **less than 5**:

- Mode 0: no damage.
- Mode 1: subtract **58982** signed 16.16 life per controller step.
- Mode 2: subtract **117964** per step.
- Mode 3: native immediate death (`1E48:D544`); the host depletes life through
  the shared life API, retaining its suppression/debug protection and HUD callback.

The rates use native DS:`0300` = **-29491**, multiplied by 2 or 4.
This restores authored lava/burning-forest damage without hard-coded level or
material IDs. Airborne players and elevated bridges escape damage once their
eye/support gap reaches 5. Safe path bytes stop damage immediately.
`ApplyPlayerLifeDelta` handles life suppression, debug protection, clamping,
notifications and depletion state; the independent player object health is unchanged.
`player-underwater` tests all 256 collision byte combinations, contact boundary,
safe-path exit, gates and batched controller timing.

### Underwater oxygen, audio and bubbles

Evidence: [controller tail](player-underwater-evidence.txt),
[original meter initialization](weapon-selection-evidence.txt),
[signed fixed-point meter helper](inventory-hands-render-evidence.txt),
[bubble factory](spawn-initializer-evidence.txt), [bubble motion](underwater-bubble-behavior-evidence.txt)
and [surface-pop animation](underwater-bubble-pop-evidence.txt).

- `0000:0E76..0E84` initializes DS:`2DCE` with tag **200**, maximum **360**
  and current **360**. Its signed 16.16 current value is DS:`2DD2`.
  `DFB0..DFBA` subtracts **14625** per player-controller step, not per
  object-update call. At the host's 33 Hz this takes **1614 steps** to empty.
- `1E48:D614..D645` forwards an exhausted tag-2..200 meter's
  `delta*tag >> 6` to player life. Oxygen therefore applies **-45704**
  fixed-point life per step once empty, using `ApplyPlayerLifeDelta` so
  suppression, clamping, health callbacks and native death state still apply.
  Surfacing restores oxygen immediately; pauses/modal pages consume nothing.
- `DF83..DF91` plays water-entry effect **43**; `DF96..DFAB` repeatedly
  requests underwater effect **58** (original sample **58**, full volume).
  DX11 uses a dedicated infinite-loop voice rather than restarting a sample
  every controller call. It preserves level ambient audio and all four effect
  channels; pause, sound disable, menus, loading and part completion stop it.
- `DFC8..DFDA` emits when `Random((walkPhase & 127)+10) < 2`.
  Position is eye minus 20 vertically, plus a quarter of horizontal view
  direction and signed random jitter of radius 10. Native factory `10AC:056C`
  creates model **31**, animation/frame **3/3**, health **200**, vector display,
  random yaw and angular velocity, and 8.8 vertical speed **190..389**.
  Its occasional sound is effect **56** (samples **56/57**).
- Behavior **103**, now `Bubble`, accumulates angular motion and signed 8.8
  rise, retaining the fractional byte. On water category 1, strict crossing
  of surface slot 1 changes behavior to **105**, now `BubblePop`.
  Pop morphs original frames **4/5**, advances blend weight by `2*ticks`,
  fades through display types 30..36 and dies above weight 100. Creation,
  replacement, timeout and pop completion use normal lifecycle notifications.

`OnUnderwaterChanged` explicitly enables/disables the active gameplay view;
`OnPlayerOxygenChanged` reports fixed-point meter changes. Both are context-owned.
Loading/part completion reset oxygen, the underwater flag, fog and loop.
Disabling basic movement requires the host to maintain `playerUnderwater`;
the core still updates oxygen/audio/bubbles using frame-controller ticks.

The renderer's muted gray-green distance fog and compact blue/white oxygen HUD
are presentation adaptations, not an exact DOS palette recreation. Water
reflection buckets switch to refraction below each surface; receiver rendering
disables backface culling temporarily and restores it afterward. Above-water
reflection and explicitly refracting materials retain their previous behavior.
The separate moving brightness patches of behavior **104** remain deliberately
unimplemented. `player-underwater` and WARP tests cover meter thresholds,
drowning, audio/view lifecycle, real movement, native bubbles/pops, half-height
HUD bounds, depth-dependent fog pixels, dry restoration, viewport resizing and underside refraction.

### First-person weapon presentation

Evidence: [native update/draw cascade](weapon-sequence-evidence.txt),
[pose interpolation and bitmap selection](first-person-weapon-helper-evidence.txt),
[model transforms](first-person-weapon-transform-evidence.txt), and
[sprite placement/mirroring](first-person-sprite-position-evidence.txt).
`GetWeaponView()` is read-only and uses existing context-owned phase, pose,
hand, frame, walk phase and look height; it draws no RNG and changes no attack
timing. The electricity draw branch alone needs a context-owned latch, sampled
before its negative attack command is normalized to phase zero.

The walking term is the signed high word of
`5 * SineTable[(playerWalkPhase+128) & 511]` (native cosine helper
[`1E48:0027`](first-person-walk-table-evidence.txt) reads this ordinary table).
Model bounce and crossbow/stone bounce use its
absolute value. Dagger placement deliberately has no walking bob. Fist/casting
use `abs(2*bob)` in their bitmap offsets.

| Weapon | Native presentation |
|---|---|
| Fist (`None`) | WAFFEN linear frame 0, quarter-screen hand anchor, pose/bob offsets |
| Dagger | WAFFEN frame 1, opposite sprite mirror sense, offsets `-pose,-pose` |
| Sword | Model 31, animation 2/frame 1, five interpolated poses at DS:039E |
| Crossbow | WAFFEN frames 3/4 for unloaded/loaded, horizontally centered, reload slide and bounce |
| Fireball / Lentils | WAFFEN frames 6..8, casting hand sequence, look-height shift |
| Stone | Held level sprite/model bitmap at half scale, eighth-screen hand anchor and countdown slide |
| Trap / pole | Held object's own model/frame, fixed `10,30,0` orientation, depth `35+abs(bob)/2` |
| Electricity | Model 31, 2/3 charged/empty, 2/4 firing/sparking with blend target 5; WAFFEN frame 5 |
| Foil | Model 31, 5/4 sheet and hand sprite, WAFFEN frame 11; shared electric-pole draw/holster animation |
| Shovel (`Showel`) | Model 31, 2/2, DS:03DA pose table and WAFFEN frames 9/10 |
| Scythe | VEKT67, 2/2, DS:0416 pose table and forced mirrored transform |

The scythe selector retains the inspected executable's zero byte at
DS:`0452+24`; no speculative replacement picture is substituted for that native
bitmap base. Shovel recoil chooses its second bitmap using existing core state.
For modern first-person use in any chapter, the scythe explicitly selects
VEKT67's complete 14-vertex frame. The first-chapter slot-1 bank, VEKT14,
contains a shovel in frame 2/2; using that bank incorrectly omitted the scythe
blade. This presentation asset choice leaves native weapon IDs, pose and
combat behavior unchanged.
The model texture copy at DS:71F0 resolves to material slot **9** in the loaded
bank. DX11 binds the cached selected WAFFEN frame as an **instance material
override**; it never edits the shared level model or atlas.

Foil selector 23 joins selector 7 at `0000:BF5F..BF6A`; its held draw is
`0000:C16F..C1BD`. The executable's DS:`0452+23` byte is 11, selecting the
last WAFFEN frame. The native pose is `(handSign*3,220/7+abs(bob)+15-pose,
65+abs(bob),0,0,0)`, with projection center Y 90. Its original VEKT14 frame
5/4 has four rectangular sheet corners and one hand-sprite anchor; frame
5/5 remains the world/inventory pickup. DX11 replaces only the held instance's
special sheet-face materials (native selectors 101/105) with a near-black
(RGB 8), 85%-opaque overlay. Standard DX11 geometry now multiplies texture alpha,
instance tint alpha and material opacity directly, without deriving transparency
from RGB luminance. The existing per-material alpha-test flag controls the
texture cutoff separately. Native vertex-color alpha remains emissive strength,
not opacity; dedicated flame/corona shaders are unchanged. GPU regressions cover
black/gray/white at equal opacity, fractional texture alpha, instance/material
modulation and switching the cutout test on/off. DX11 lowers the
complete held model by 24 DOS units so its wrist continues below the screen;
native pose/save coordinates are unchanged. The hand retains its original
bitmap and color, and shared model materials remain unchanged. Attack input is
a non-consuming no-op. `weapon-sequences`, `castle-puzzles` and the WARP UI suite
cover draw/holster, original pickup/equipping, both hands, aspect ratios and
visible translucent sheet/hand pixels.

Foil-revealed sprites (native `SpriteScissorRect`, display 250) now carry the generic
`RenderOrder::Scissored` instance tag, including all 13 castle fires. Ordinary torches, fireballs and burning
objects retain normal rendering. The late group draws opaque, alpha-blended and
additive geometry after normal world transparency and before post-effects and
the held weapon/HUD. Attached meshes inherit their parent's tag. It retains
world depth and the original camera/viewport, and is omitted from ordinary
mirror passes to avoid revealing fires in reflections.

`RenderingSettings::scissorRect` supplies render-target pixel edges from the
top left, with exclusive right/bottom edges; an absent or empty rectangle hides
the tagged group. DX11 preserves the existing rasterizer description and
restores its state and scissor rectangles before post-effects/HUD. The OpenGL
context provides the equivalent top-left-to-bottom-left conversion and state
restoration. Before rendering the world, DX11 computes
`ApplicationUi::FoilRevealRect` from the held model's first four source vertices
(the fifth is its hand anchor). Drawing and reveal calculation share the model
object/transform, projection, held-foil vertical offset and bottom-anchored weapon
viewport setup, so the current hand, walking bob, draw/holster pose, focal length
and projection-center changes remain aligned without reading back GPU state.
The projected bounds contract into the quad's four inner edge half-planes with
a one-pixel inset, then round inward and intersect the weapon viewport. This
remains conservative for tilted sheets rather than exposing the corners of an
outer bounding box. Other held tools, free-camera views and offscreen sheets
have no reveal rectangle; a sheet crossing the camera/near/far plane also hides
the reveal conservatively. Only these hidden fires lose their coronas;
their flickering dynamic lights and ordinary fire coronas remain intact.
WARP regressions check exact clipping boundaries in landscape/portrait, all
three blend modes, attached meshes, world occlusion, late ordering, absent,
empty and moving rectangles, unclipped HUD pixels and exact state restoration.
Original castle records cover initial and runtime tags, retained lights and
corona suppression/restoration when switching display modes.
An additional 36-pose WARP regression reads the matrices actually bound for the
foil, checks the rectangle against all four projected edges, and compares real
clipped-fire pixels with an otherwise identical hidden-fire frame. It covers
both hands, bobbing, draw/holster displacement, tilt, changed focal length and
projection center, landscape/wide/portrait sizes and offset viewports, as well
as offscreen/behind-camera/far-plane sheets and other tools.

The loaded sword frame has six positions, all with local Y zero: it is two
mirrored textured half-planes. DX11 retains this exact shared geometry and
original bitmap, with no generated artwork, extrusion or added lighting.
At the user's request, its instance transform rotates only about the local
long axis (Z) so the plane faces the camera as directly as that axis permits.
The transverse basis is derived from the sword midpoint's camera ray and the
unchanged animated long axis; end-on views retain their original axial rotation.
The native pitch/yaw direction, depth, walking bob, projection and combat timing
are unchanged. A six-native-unit downward presentation offset hides the grip
end below the screen at rest, while retaining axial camera facing. The earlier
experimental beveled replacement and pitch/yaw offsets have been removed.
Other weapons and inventory pictures are unaffected.

The three tables contain five six-word poses `(x,y,z,pitch,yaw,roll)`.
`0000:B345` computes `segment=clamp(pose/10+1,1,4)`, a signed 16.16 fraction
`(pose%10)/10`, and the high word of the weighted neighboring poses. Sword
uses signed pose; shovel/scythe use `abs(pose)`. Mirroring negates X/yaw/roll,
not pitch; vertical bounce is added after interpolation. Sword projection
center is `max(95,210-lookHeight)`; shovel/scythe use `max(95,lookHeight)`.

Bitmap mirroring changes **both** UVs and offset X:
`offsetX = -(imageWidth-1)-offsetX`. The native helper clamps the sprite anchor
so its bottom reaches the viewport bottom; it does not center or fit the art.
The presenter keeps native proportions, scales against a 320x220 reference
view, and bottom-aligns on wide/portrait windows. This viewport adaptation and
the existing UI model pass's 128-pixel focal length are renderer choices,
not a claim of pixel-identical DOS rasterization. Pictures use original palette
colors; exact underwater/tile-dependent weapon shading is not reproduced.

Selection-commit/draw sentinels hide stale art. Late queued attack/holster
commands retain the current pose until the next simulation update. Menus and
the positive player-item gate suppress the weapon; pause repeats the same
recipe. World depth cannot clip it: sprites use the screen-space pass, and
models reuse the UI model pass with camera-space transforms and fresh depth.
Pickup preview state remains independent.

### Ranged weapons, shovel and placement

The remaining named combat weapons use the same `0000:A8F7` trigger and
`0000:B5E6` animation state as melee. Evidence:
[factories](weapon-trigger-evidence.txt),
[animation phases](weapon-sequence-evidence.txt),
[routes](weapon-projectile-routes-evidence.txt),
[projectile physics](ranged-weapon-physics-evidence.txt),
[support helpers](ranged-weapon-support-evidence.txt),
[support tails](ranged-weapon-support-tail-evidence.txt),
[resting/lava transitions](weapon-resting-evidence.txt),
[effect initialization](weapon-effect-initialization-evidence.txt),
[effect loader](weapon-effect-loader-evidence.txt), and
[Pascal rounding](weapon-square-root-evidence.txt).

| Weapon ID | Implemented gameplay |
|---|---|
| 3 Crossbow | Immediate model-31 bolt, effect 7, six muzzle wall probes; reload phases 50..0 |
| 4 Fireball | Item-local charges, player-following windup, effect 34, flight, light stencil, category-specific burning/damage and breakup |
| 5 Stone | Throw the complete held record; refill its hand with the first spare; spin, gravity, bounces, target damage and restored pickup identity |
| 6 TrapOrPole | Copy/place the held item, preserving its behavior; bear-trap closure/damage and metal-pole socket insertion |
| 7 Electricity | Continuous distance-shell targeting, tick-scaled energy cost, vector beam, impact light and shared damage |
| 8 Showel | Native swing/draw/holster, recoil sprite latch, effect 19 and a 5-damage/digging contact at pose 17 |
| 20 Lentils | Shared casting animation; seven scattered markers per normal burst, gravity/bounces, bridge-piece reveal and effect 101 |
| 24 Scythe | Shared shovel swing/contact; cuts original hedges through shared barrier damage and the recovered destruction/map-clear handler |

Behavior 3 is now `CrossbowBolt`; behavior 4 is `FireballProjectile`, with the
author's approval. Behavior 1 is now `BouncingObject`, also with the author's
approval: it is a shared physical controller, not solely a thrown-stone or
fireball behavior. Implemented submodes are 0/8 (fragments), 1 (bouncing flames),
6 (stones) and 7 (Lentils); other submodes still report unsupported. Numeric behavior 300 calls
`10AC:29F5`: clear behavior, restore item ID 5, set `pickupType=PickupType::Type_3` and radius 22.

**Crossbow:** each substep integrates the old velocities, decreases `winX` and
derives next `velocityY=winX/4` using signed truncation. Wall/floor/ceiling
reactions, water ripples, lava smoke/destruction, recoverable resting bolts and
floating transitions are ported. A normal target receives 49 damage, then carries
the attached bolt (`health=2000`, target slot in `generalPurpose1`). Attached poison
uses the captured `arrowPoison` chance and shared RNG; target deactivation releases
the bolt. Collision type 4 is a switch, not a door: its dedicated impact helper
copies its timer and activates its group before the ordinary damage call.

**Fireball asset dependency resolved:** startup loads `SCHUSS1.AN2` into DS:EB28
at `0000:F33F`; `0000:EF97` stores the product of its two header counts at
descriptor offset 2. The original resource is 2x5, so `1E48:C6BC` cycles **all ten**
frames, not five. The projectile advances that phase every other flight substep
and expires on wrapping. DX11 supplies the corresponding flattened image as a
sprite override, rather than expecting DOS's mutable model-6/animation-3/frame-1
texture buffer to exist. Windup exceeding 11 does not fly in that same dispatch.
Skeleton fire hits set display 80 and health 3250 below the native 2000 threshold;
they do not call generic 100-point skeleton damage.

**Fireball breakup:** terrain/wall/ceiling impacts create nine model-1,
animation-5, frame-1/2 flames with lifetime `50 + Random(50)`, restitution 75
and `BouncingObject` submode 1. They use the existing sprite-bottom-aware
gravity, bounce, wall reflection, damping and water handling. Native
`10AC:2C19..2C93` adds per-substep size flicker:
`min(byte(Random(unsignedHealth >> 3) + 6), 24)`, toggles `winY` bit zero,
and with `Random(word(100-health)) < 6` adds `Random(20)` dynamic light.
Preserve the byte truncation before the size clamp and this RNG order.
Settling switches behavior to **`FadingParticle` (5)**; its complete case
`0000:1369` sets opacity to `SAR2(health)` once per dispatch, even with zero
behavior ticks. Generic lifetime countdown remains responsible for removal.
Both numeric-placeholder renames were approved by the author.
See [native breakup update evidence](fireball-breakup-evidence.txt) and the
existing factory/physical-controller exports. Object impacts instead use the
already recovered linked-target smoke path. The sprite model is a **level slot**:
demo level 11 maps slot 1 to `ANIM4.AN2`, whose flame frames have native bottom
offsets 16 and 11; do not assume model 1 means file `ANIM1.AN2`.
`RangedWeaponTests.cpp` exercises all nine particles through settling/expiry,
these original sprite bounds, all 65,536 health words for flame RNG/lighting
and fading arithmetic, zero ticks, batched substeps and the motion gate.

**Stone asset dependency resolved:** sprite-model floor contact adds
`SAR6(lowword((offsetY + encodedImageHeight) * spriteScale))`. Encoded AN2 height
is pixel count minus one; the original stone's bottom is 8, not 9.
`GameContext::GetSpriteBottom` obtains that metadata from the asset owner; the
default throws explicitly when unavailable. DX11 reads its already-loaded level
sprite. No guessed sprite bounds are used. Muzzle X/Z divisions truncate toward
zero, whereas bounce damping and fireball tracking use arithmetic right shifts.

**Electricity:** among slots 2..165 with positive health, nonzero collision mask
and collision type above 8, choose the first smallest
`abs(word(ManhattanDistanceFromListener - 100)) < 21`. There is no aim, LOS or
vertical eligibility test in this routine. Common cost is one plus twice the
frame-tick count; absent a target restores the pre-trigger amount. Damage is
`frameTickCount+1`. The last single charge creates no beam. Beam pitch uses
target-minus-beam Y and a rounded square root of the native wrapped signed-word
horizontal square; an invalid negative square-root domain throws explicitly.

The first-person charged/firing models above remain native, but modern
presentation uses the complete charged idle model (2/3) when empty instead of
the native depleted frame (5/4), even if a firing or tip-spark latch remains.
Modern presentation holds both with a fixed 64-unit pitch instead
of applying the native firing-only pitch/yaw swing, so firing does not drop the
weapon out of view. Projection center Y stays 125 in charged and depleted states,
so running out of charge does not make the grip jump down.
The held model always uses the right-hand side at X +9 DOS units (three times
the old 3-unit offset), independently of which inventory slot owns it.
The charged sphere is an authored sprite, not a triangulated red mesh. Its red
shades encode DOS glass-distortion darkening, not a red light. Modern DX11
presentation retains that billboard and uses its texture as the mask for the
independent `DistortedSphere_PS` shader. It shows the full scene inverted in
both axes, centered on the scene image rather than the pixels immediately behind
the sphere. Reciprocal spherical thickness spreads samples outward with
increasing stretch toward the rim (capped at 10x to keep grazing-angle
displacement finite). Authored red is the centerness/transmission mask:
darkening is `1 - red`, so final scene RGB is multiplied by red. There is no
invented radial shading profile or additive white rim. The actual WAFFEN frame
is 21x21: its center has red 35/63, decreasing toward the edge (10/63 at 90%
radius), so the native mask supplies both substantial center attenuation and
a darker rim.
The mask lives inside the WAFFEN atlas. Its atlas scale/offset constant buffer
is bound to the pixel shader, which recovers 0..1 sphere-local UVs before
computing the radius. Treating atlas UVs as local coordinates had previously
offset the center and flattened the sphere's distortion/shading.
Scene sampling uses full-render-target coordinates and clamps at half-texel
borders, with no extra gamma pass over the already rendered scene.
The pass renders the opaque pole first, captures a fresh scene-color copy,
draws glass with depth testing, then draws transparent/additive tip sparks.
It shares the framebuffer-copy resource with refraction, not the water shader
or normal maps. `RenderContextDX11::RenderDistortedSphere(instance, drawCallIndex)`
is reusable for another radial-mask draw call, without electric-weapon knowledge
in the renderer. It restores the prior pixel shader, atlas buffer, scene binding, sampler,
blend and depth states; shared weapon materials are not modified.
Successful
shots use standard weapon-bank animation 6, choosing two different frames among
1..3 and morphing between their original line meshes. The renderer applies
additive, unlit instance materials without changing the shared assets.
DX11 presentation aligns each live bolt's local origin with the actual held
vertex-3 tip. An affine correction tapers to zero at the original model's far
Z extent, preserving its far endpoint and all native targeting/damage/save
coordinates. Alignment is rebuilt from the native transform each time so it
cannot accumulate drift.
While firing, a game-specific tip light flickers rapidly in electric blue,
with a 160-DOS-unit range and a large 40-unit corona. Its position uses the
existing projection of first-person vertex 3 from the renderer's loaded model,
not optional GameCore `modelAnchors` (which are loaded only for gameplay
attachments and dragon anchors). Firing therefore requires no extra geometry
load into GameCore. The light flickers in intensity,
not position. The original short-lived impact sprite owns one blue 140-unit
light at the struck point, rather than inheriting an ordinary flame's warm
color and vertical offset. No light is added per bolt segment. Expiry, slot
reuse and scene clearing remove the impact light; releasing fire or leaving
gameplay removes the held-tip light. No core renderer additions are required.
`ApplicationUiTests` exercises native attack creation, all three original bolt
frames in both chapter banks, visible/changing GPU flashes in darkness, blue
impact positioning, flame/impact slot reuse, tip flicker and large corona.
It also verifies identical empty/charged-idle pixels, including with stale
firing/spark latches, bottom-edge pixels and matching projection matrices,
visible firing tips, a stable firing/idle grip,
tip-root flash pixels and unchanged far endpoints across both chapter banks
and three aspect ratios. The held `MetalPole` model moves 8 DOS units right;
GPU centroids verify the shift without changing other placeable weapons.
Focused sphere GPU checks verify horizontal/vertical inversion of asymmetric
scene gradients, increasingly spread full-scene samples, authored red
transmission, identical atlas/standalone masks within one-byte GPU rounding,
circular clipping, foreground depth occlusion, fresh scene copies,
offset/aspect handling and blue-background glass in both original weapon banks.
Pressing the DX11 no-collision key N also restores charge entry 7 to 360 (100%),
on either toggle direction; it does not change native resource consumption.
An electric shot without an eligible target retains its native -4 sentinel and
charge refund, but no longer hides the first-person model. A separate transient
tip-spark latch selects the original firing frames without creating a ranged
beam. The tip light and corona both flicker at one quarter of successful-shot
intensity; releasing fire clears the latch. This state is reset on save loading
and New Game, not serialized. Repeated no-target fire is checked in
`ranged-weapons`, and GPU tests require miss-state pixels to match the
flickering-tip model at all tested aspect ratios.

**Scythe/hedge:** attack ID 24 shares `0000:C1D0..C373` with the shovel:
pose 17 creates the same 5-damage contact, with reach 55, Y offset -35,
radii 15/6 and lifetime 10. The shared animation writes amount entry **8**,
not 24, and sets readiness directly; the scythe's native zero-initialized
amount entry is not a finite charge supply. The core's programmatic scythe
selection therefore permits an owned scythe even when that entry is nonpositive.
The original number-key dispatcher has no scythe shortcut; use inventory.
There is no invented scythe-only hedge gate: native collision category 26
uses the existing shared damage dispatcher.

Barrier behavior 26 (`0000:1B64`, helper `10AC:8F1E`) was previously missing.
It accelerates word `0x26` toward the target deformation in word `0x24`,
updates `itemValue`, and presents its unsigned high byte as the blend weight.
It writes a three-pixel blocking line (value 16), choosing the axis from
`winY`. At blend 100 it clears its behavior and writes value 2 instead.
This second step is essential: clearing the object's collision mask alone
does not remove the collision-map obstacle. Original OBJPOS30 slots 100..104
have parameter 100 and threshold 1; one 5-damage contact starts their complete
cut animation.

**Lentils/bridge:** native `0000:B1F2..B33B` copies the held record without
consuming it. Each marker has behavior 1/submode 7, health 200, frame 2,
placement 6, radii 11/6, restitution 50 and resting behavior 0.
RNG order is signed angle scatter 20, horizontal speed `Random(5)+4`,
vertical speed `Random(3)+3`, signed X scatter 5, signed Z scatter 5.
Horizontal components use the clamped sine/cosine table; Y starts 20 below
the camera. Native recursive firing continues until amount 20 reaches 5,
yielding seven markers from the casting animation's reset value 12; the host
uses iteration to avoid stack growth for the native initial value 1000.
Only the last marker gets sound field 101. Zero per-object sounds are silent.
The casting animation remains shared with fireball and resets amount 20 to 12.

Submode 7 (`10AC:2EEF..2F7C`) temporarily sets mask 128 for the ordinary
overlap query, then clears it. On a hit it plays effect 101, increments the
target's word `0x24` with native wrapping and clamps it to 0..39, selects
frame `counter/10+1`, sets display to VectorNormal and consumes the marker.
It stops before further movement in that tick batch. There is no global
bridge reveal or explicit collision-type filter: original OBJPOS34 bridge
pieces are collision 47, mask 131, display Hidden and thus match this query.
This implements revealing the path. The separately recovered player support
at `0000:D573` now makes these pieces walkable even before they are revealed;
see [bridge support](#terrain-slopes-bridge-support-and-footsteps).

Evidence: [tool physics and barrier handler](scythe-lentils-physics-evidence.txt),
[barrier map orientation and damage](scythe-hedge-map-evidence.txt),
[map span bounds](scythe-resource-evidence.txt),
[bridge counter clamp](lentils-hit-clamp-evidence.txt), and the factory/animation
exports linked above. No numeric-placeholder behavior enum was renamed.

**Intentional boundaries:** ID 6 supports bear traps, poles, the portable
coffin, bones, mirrors and vases. Other unrecovered placement behaviors are
rejected before consuming the held item. Subsequent recovery of `BEZEICH.TXT` identifies IDs 9, 20, 23
and 24 as Eimer (bucket), Lentils, Folie (foil) and Sense (scythe), respectively;
Bucket and foil presentation are now supported; foil-only sprites are clipped
to the held sheet's projected interior. These labels come from each record's separate
name subtype, not from its attack ID. The author confirms that Lentils are
thrown over an invisible bridge to reveal the walkable path, while the scythe
destroys a blocking hedge in the first level of part 1. Both interactions
are now confirmed by the native routines and original asset records above.
See [indexed item names](Findings.md#indexed-item-names-and-shop-text-bezeichtxt).
No new unknown global blocks the named combat weapons. First-person weapon
overlays, broad swimming/underwater effects, and unrelated enemy AI remain
separate recoveries.

[RangedWeaponTests.cpp](Scaffold/RangedWeaponTests.cpp) covers factory records,
native arithmetic, reload/equip/casting phase thresholds, projectile attachment
and poison, resting ammo, stone sprite-floor bounds, spare-hand refill, fireball
windup/expiry/burning/light, electrical target ties/resource use, trap closure,
pole insertion, shovel/scythe contact timing, all signed scythe phase words,
Lentils burst records/RNG/audio, bridge reveal counters, barrier map axes and
word arithmetic, underwater gates and unsupported tools.
It checks the original OBJPOS30/34 records and two original AN2 resources
as well as synthetic gameplay fixtures.
These are static-recovery regressions, not a claim of DOS runtime equivalence.

### Drifting particles and shared smoke creation

The complete wrappers and supplied-object initializers are preserved in
[particle-spawn-evidence.txt](particle-spawn-evidence.txt). This batch adds
behavior 18 and `SpawnInCrater` (139), plus `GameContext` member initializers
in [GameContext.cpp](Scaffold/GameContext.cpp). Other discovered behaviors,
unidentified tool families remain outside this implementation. Shared damage,
contact behavior and the named combat weapons have subsequently been implemented above.

#### DriftingParticle (18): whole-unit drifting and fading

This replaces the tentative name `ExplosionSmokeCloud`. The same particle
serves weapon impacts and non-weapon emitters, so the name describes its
verified motion rather than assigning a smoke-only visual role.
Entry `0000:16E5` executes a loop
of exactly `tickCount` iterations; zero ticks make no object-local changes.
Each iteration:

1. Adds each velocity to its corresponding position, with signed-word wrap.
   Unlike `FireParticle` and `SmokeFading`, there is no fixed-point accumulator.
2. Decrements vertical velocity if bit zero of `itemValue` was set.
3. Subtracts five from the blend/fade word, wrapping to a signed word.
   Clears health only when that result is **negative**, not at exactly zero.
4. Toggles only bit zero of `itemValue`; the other bits are preserved.
5. Sets display mode to `clamp(37 - (fade SAR 3), 30, 36)`.

It does not stop the loop after clearing health. Its fade-based death works
even when the separate shared health countdown is disabled. It consumes no
random numbers and does not query collision, height, or audio.

`InitializeDriftingParticle(object, frame, x, z)` ports `10AC:07F2`
(`RETF 8`, native slot/frame/X/Z word arguments). It does **not** allocate or
clear the supplied record. It sets health 50, model 39, animation 3,
frame=`frame`, second frame 1, fade 100, display 30, behavior 18, collision
type zero, and vertical velocity 1.

Before replacing X/Z, it sets horizontal velocities to the sign of
`low16(oldX - x)` and `low16(oldZ - z)`. It then assigns X/Z and draws
`Random(512)` for each of the X and Y angles, in that order.
Y, the phase word, placement mode, scale, collision radii/mask, and all other
unwritten fields survive. In particular, callers can place this initializer
over an existing object, and can subsequently override behavior 18.

#### Supplied-object smoke initializer

`InitializeSmokeParticle(object, x, y, z, radiusXZ, riseFactor, placement)`
ports `10AC:044E` (`RETF 14`, native slot/X/Y/Z/radius/factor/placement words).
The renderer placement byte is configuration, not free particle scratch.
This initializer also neither allocates nor clears.

| Field | Assignment |
| --- | --- |
| Model / animation / frame | 1 / 2 / 3 |
| Behavior / display | `SmokeFading` (24) / `SpriteTransparent` (1) |
| Blend/opacity | 10 |
| Y angle | `Random(2)` |
| XZ / Y radii | supplied radius / 5 |
| Z velocity | 2, used by behavior 24 as scale growth rather than Z movement |
| Health/lifetime | signed low word of `riseFactor * 50 + Random(50)` |
| `spriteScale` byte | low byte of `Random(unsigned radiusXZ) + 10` |
| Y velocity | signed low word of `riseFactor * 200 + Random(130)` |
| Position / placement | supplied values |

The `behaviorParameter` byte and other unwritten fields, including the fractional
accumulator, second frame, X velocity and collision fields, survive.
The four draws are always ordered **2, 50, radius, 130**.
Finally it queries the existing floor-height helper and raises Y to that
signed floor value when Y is lower. This also preserves the floor helper's
surface-metadata side effects.

The radius is a word-sized unsigned RNG bound even though the object field
is signed; negative radius words are not silently clamped. Radius zero
advances the RNG seed and returns zero at that draw, matching the explicit
zero-bound branch in native `2CE4:170A`. Missing geometry, missing
required surface metadata and invalid floor coordinates also remain explicit
errors, not successful-looking fallback particles.

#### Complete smoke emitter: SpawnInCrater

Entry `0000:3F8A` draws `Random(1000)` and emits one particle if the signed
word at offset 46 is **strictly greater** than that result. There is no tick
multiplier or per-tick loop: zero ticks can still emit, and at most one
particle is emitted per update.

It calls the first-zero-health allocator, then reads the source's position
and Y radius, and initializes smoke at
`(sourceX, low16(sourceY + radiusY), sourceZ)` with XZ radius 5, factor 1,
and placement 1. The allocator clears the chosen slot, including fallback
165. Source reads occur **after allocation**; an expiring source can therefore
be cleared by its own allocation. In the scaffold, its resulting zero X/Z
are outside the supported heightfield and fail explicitly. Do not move the
coordinate reads before allocation to hide this edge case.

New particles in later ordinary slots update in the same world pass; earlier
slots wait, and fallback 165 is initialized but not normally updated.
The emitter itself does not otherwise change its source record.

All **28** initial `SpawnInCrater` records occur in `OBJPOS25.DAT`.
They have Y radius 17 and intensities 16, 36 or 46. They corroborate the
emission fields; tests use their original records with explicit dummy floor
geometry, not a claim to have loaded level 25's actual heightfield.

The renderer adds a deliberately modern **toxic-green pulsating crater glow** to
one persistent emitter: level 25, native slot 24, position `(1258,-104,2723)`.
The existing per-object presentation factory receives the level identity from
`LevelScene`, reuses `PulsatingLight` with RGB `(100,255,16)`, radius 250 DOS
units and twofold pulse intensity (multipliers 0.6..5.4), and places it five
units above the emitter without a corona. All other
crater emitters retain their normal presentation. Object removal/replacement
and scene cleanup use the existing context lifecycle; gameplay records and
smoke spawning are unchanged. `ApplicationUiTests.cpp` exercises the original
level assets, pulse color/variation, slot/level isolation and lifecycle cleanup.

Modern depth-buffer presentation corrections lift ground keys to at least
four DOS units above terrain, but never lower elevated authored keys. In
swamp level 24, active slot 41 remains at `(409,29,815)` inside the windmill;
the separate shovel-retrieved slot 17 is unaffected. Saved placements are
never patched. WitchHead's behavior maps its native nod phase to a 3..9-unit
pitch so its chin stays clear of the body. The original 3..57 pitch is derived
from that phase for yaw gating, preserving when she is allowed to turn.
Euler conversion contains no behavior-specific adjustment. The reduced angle
is now stored in the object and its saves, rather than patched by the renderer.
World-view clear color is near-black neutral gray `(0.015,0.015,0.015)`,
independent of fog, including underwater and reflection passes.

[ParticleTests.cpp](Scaffold/ParticleTests.cpp) checks complete 54-byte records,
all signed-word fade/phase patterns, maximum ticks and continued death-loop
processing, initializer retention, wrapped direction signs, RNG ordering,
scale-byte truncation, floor correction/surface metadata, explicit errors,
emission thresholds, zero ticks, allocation alias/fallback, same-pass
updates, and all 28 original emitter records.

Console examples:

```powershell
.\Source\Decompile\build\Debug\desperabis-recovery.exe --behavior DriftingParticle --ticks 3
.\Source\Decompile\build\Debug\desperabis-recovery.exe --behavior SpawnInCrater --ticks 3
```

The synthetic crater demo uses intensity 1000 to guarantee one particle;
object files keep their actual values. Both commands retain the intentional
partial-recovery exit code 2. These are static-instruction-derived host tests,
not DOS-runtime comparisons.

### SmokeFading: object-local rise, opacity, growth, and deceleration

Behavior 24 enters at module-relative `0000:1A9D`, calls two pure math
helpers, then jumps to common postprocessing at `0000:5110`. It has no direct
global accesses, and its helpers have no global accesses either.
[Function_SmokeFading](Scaffold/BehaviorHandlers.cpp) is implemented.
The exact case and all three math routines below are preserved in
[smoke-fading-evidence.txt](smoke-fading-evidence.txt); range headings provide
the `InspectCode.java` reproduction arguments.

The operation order is:

1. Multiply the **old** `velocityY` by ticks, keeping the low word.
   Add this to `itemValue`, which this behavior uses as an 8-bit fractional
   position accumulator. Add the signed high byte of the resulting word to
   `posY`, then keep only the accumulator's low byte.
2. Set `blendWeightOrSpriteOpacity` to `min(health SAR 2, 5)`.
   This is an arithmetic right shift, not truncating division for negative
   health. In normal dispatch health is positive.
3. If `spriteScale` is below 200, add the low byte of
   `velocityZ * ticks` to it. Preserve `behaviorParameter`.
   The test occurs **before** adding; the result is neither clamped to 200
   nor protected from byte wrap.
4. Add `GetStepToward(velocityY, 0, low16(2 * ticks))` to `velocityY`,
   keeping the low word. For ordinary values this decelerates toward zero.

Only Y, the fractional accumulator, opacity, the `spriteScale` byte, and vertical
velocity can change. Health itself, X/Z, horizontal velocity fields, animation
bytes, and all shared state remain untouched by this case.
The health-based opacity agrees with
`PropertyAccessorBase::GetSpriteTransparency` in
[GamePlay.cpp](../NewRenderer/SharedSource/base/GamePlay/GamePlay.cpp).
This does **not** identify where lifetime/health is decremented or expired;
that is outside this case, as are the unrecovered common pre/postprocessing.

Example with two ticks:

```text
posY 100, fraction 250, velocityY 300, health 40,
spriteScale C7h, behaviorParameter 34h, velocityZ 3
    -> posY 103, fraction 82, velocityY 296, opacity 5,
       spriteScale CDh, behaviorParameter 34h
```

#### Shared math helper names

[GameMath.h](Scaffold/GameMath.h) and [GameMath.cpp](Scaffold/GameMath.cpp)
provide reusable translations with the original explicit argument order:

| Module-relative entry | Name and parameters | Original ABI |
| --- | --- | --- |
| `10AC:384E` | `AddFixedPoint8(whole, fraction, increment)` | First two arguments by far reference, then one word; `RETF 10` |
| `1E48:0A6C` | `GetStepToward(current, target, step)` | Three words; returns a delta in AX; `RETF 6` |
| `1E48:0A25` | `SignWord(value)` | One signed word; returns -1/0/1 in AX; `RETF 2` |
| `1E48:0051` | `Sine(angle)` | One angle word; returns signed dword in DX:AX; `RETF 2` |
| `1E48:0078` | `Cosine(angle)` | One angle word; returns signed dword in DX:AX; `RETF 2` |

References become C++ `int16_t&`; word arguments remain 16-bit. The fixed-point
helper uses eight fraction bits and signed high-byte carry. The step helper
first wraps `target - current` and its absolute value to signed 16-bit words,
then compares that signed magnitude to the signed step. Preserve the original
edge behavior for `-32768` and wrapped negative steps instead of substituting
a modern clamp. Its sign helper is pure and shared. `WrapSignedWord` is a
host arithmetic utility, not a newly identified original function.

Tests verify the example, field-level isolation, health/dispatch gates,
fraction and coordinate wrapping, scale threshold/byte wrapping, signed
right shift, and deceleration extremes. They cover every vertical-velocity
word at representative tick counts with varied fraction, health, scale, and
growth values against a separate word/byte oracle. Shared-helper tests cover
every signed word, several target/step boundaries, and aliased fixed-point
arguments. These are host tests, not DOS runtime validation.

#### Rotation tables

The same math files expose two immutable `std::array<int32_t,513>` values:

- `SineTable`: original DS:`1B00`, amplitude 65536.
- `ClampedSineTable`: original DS:`2304`, amplitude 67000, clamped to
  -65536..65536 after integer rounding.

Each includes the original extra endpoint at index 512. Rotation is
512 units per turn. The original shared helpers `Sine(angle)` and
`Cosine(angle)` use **ClampedSineTable**, with indices `angle&511` and
`(angle+128)&511`. Use `SineTable` directly when the unboosted version is
needed; do not assume the two sets of coefficients are interchangeable.

```cpp
const auto ordinary = SineTable[static_cast<std::uint16_t>(angle) & 511u];
const auto gameplay = Sine(angle);
const auto perpendicular = Cosine(angle);
```

The original generates both tables at startup using its stored angular
constant and x87 round-to-nearest conversion. The port stores verified
integer quarter-turn values and expands them at compile time, avoiding
host rounding-mode or math-library dependencies. A native verification
program ported the original finite-input x87 sine path and compared all
513 entries of both tables before freezing them. Fingerprint regressions,
an independent formula check, cardinal directions, plateau boundaries,
and all word-angle lookups are covered by the portable test executable.
No extra game context or dynamic table allocation is needed.

See [rotation findings](Findings.md#rotation-lookup-tables-and-fixed-point-arithmetic),
[initialization/lookup evidence](rotation-evidence.txt), and
[runtime sine/rounding evidence](rotation-runtime-evidence.txt) for exact
constants, validation boundaries, and addresses. The clock-pendulum
behavior itself remains an unimplemented candidate.

### Level heights and WaterDrop

[GameContext.cpp](Scaffold/GameContext.cpp) implements the shared floor and
relative-room-height queries, using the native arithmetic rather than the
renderer's floating-point interpolation. Evidence is preserved in
[heightfield-evidence.txt](heightfield-evidence.txt).

`Level::LoadGeometry(data, size)` in [Heightfield.cpp](Scaffold/Heightfield.cpp)
reads an unpacked geometry stream prefix,
matching the renderer's `ReadLevelData(..., true)`: two little-endian words
containing width-minus-one and height-minus-one, then seven row-major byte
planes. Dimensions must fit **50 columns by 40 rows**; null pointers and
incomplete streams are errors. Each row is copied into the top-left of the
native stride-50 arrays, as at `1E48:1E12`. Outside-file defaults are floor
height 255, room height 50, and zero for the other retained planes.
The required prefix is `4 + 7*width*height` bytes; trailing data is not consumed. Headerless savegame blocks,
archive extraction, and other level records are not loaded by this method.

| Plane | Contents | Original first byte in DS | Retained here |
| --- | --- | --- | --- |
| 0 | Wall texture / exact player start marker | `32D0` | `wallTextures` |
| 1 | Floor texture/object | `3AA0` | `floorObjects` |
| 2 | Ceiling texture/object | `4270` | `ceilingObjects` |
| 3 | Floor height | `4A40` | `floorHeights` |
| 4 | Room height above floor | `5210` | `roomHeights` |
| 5 | Wall/surface flags | `59E0` | `surfaceFlags` |
| 6 | Material | `61B0` | `collisionMaterials` |

The two additional retained planes are needed for correct height queries:
zero ceiling-object bytes mean no ceiling, and the low five surface bits
select flat surfaces or stacked/repeated floors. Stream loading does not
modify the separate collision map or surface metadata.

### Static wall collision raster

`GameContext::LoadLevelGeometry` calls `Level::BuildCollisionMap` in
[CollisionMap.cpp](Scaffold/CollisionMap.cpp). Evidence:
[wall-collision-evidence.txt](wall-collision-evidence.txt), native builder
`1E48:594E`, icon loader `1E48:36DA`, transparent blitter `1E48:2877`,
and capture call `0000:07EB`. The builder:

- Fills inclusive 5x5 rectangles from plane 6, with a four-pixel tile stride,
  row first then column; later rectangles overwrite shared edges.
- Uses **plane 5 & 31**, not plane 0's visible texture/shape index.
  Selectors 9..27 choose AN2 frames `selector-8`.
- Draws in native priority order `16,17,18,19,27,9,10,11,12,13,14,15,20,21,22,23,24,25,26`.
  This is the table at DS:`0352` (EXE file offset `31A72`, main DS module `2E9E`).
  Zero pixels are transparent; nonzero pixels overwrite, not OR.
- Discards AN2 relative offsets, just like the native loader, and crops the
  screen rectangle `(4,3)..(4*(width-1)+5,4*(height-1)+5)`.
  Final dimensions are `(4*width-2)` by `(4*height-1)`, e.g. level 11 is 98x111.
  Zero-based tile `(column,row)` starts at map pixel `(4*column-1,4*row)`.

The immutable original wall AN2 frames 1..19 are embedded, including placeholder
patterns. Asset SHA-256:
`4186bf3a6bc137a4c003d82734e19bc3ec46ff1ddeab8ca91832e1b00d26290e`.
No runtime AN2 file service or Unicode filename is needed. Runtime tests independently
decode the original asset, verify every embedded icon through isolated tiles,
compare all complete original FELD maps against a screen-raster/crop oracle, exercise
priority/overlap/materials/borders/high bits, and walk the controller into a real
level-11 wall. The static map is not rebuilt during ticks, preserving door/pillar edits.
Original `FELD9.256` and `FELD29.256` are only 703 bytes, versus 732 required by
their 13x8 headers. They remain explicit loading errors rather than silently
defaulting the missing 29 material bytes.

The Pascal arrays are indexed `[1..40, 1..50]`. Instructions use bases biased
backwards by 51 bytes: for example `4A0D`, not the actual first floor byte
`4A40`. The one-based loops at `1E48:1CC6` and the seven 2,000-byte
initializers at `1E48:1D5B` establish that distinction.

Host integration:

```cpp
auto level = CreateDummyLevel();
level.LoadGeometry(bytes.data(), bytes.size());
level.BuildCollisionMap();
GameContext context;
context.level = &level;
context.collisionMap = level.collisionMap.get();
auto floorY = context.GetFloorHeight(object.posX, object.posY, object.posZ);
auto ceilingY = WrapSignedWord(floorY + context.GetRoomHeight(object.posX, object.posZ));
```

`WrapSignedWord` is declared in [GameMath.h](Scaffold/GameMath.h).
The context borrows the level; its owner must keep it alive.

**Native lookup contracts:**

- `GetFloorHeight(x,y,z)`, `1E48:1B45`, first reads the surface at native
  column `x/100`, row `41-z/100`, with signed truncating division. The DOS
  division has a signed-byte quotient; overflow is an explicit host error.
- Slots 1..4 use separately supplied `level.heightSurfaces[slot-1]`, each
  containing a signed `depth` word and a byte `value`. The negated depth is
  the flat floor unless it is below -900, which falls back to terrain.
  `context.floorSurfaceValue` models DS:`D4CC`: the configured byte, or -1
  for other flags. Missing required metadata throws; it is not silently
  treated as ordinary terrain.
- Those surface depths and bytes are **not in the seven geometry streams**.
  `LoadLevelGeometry` reads the requested zero-based 124-byte record from
  `LEVEL\LEVELS.INF` as well. Four byte pairs at offsets 108..115 supply
  `value` followed by unsigned `height`; depth is `height*10`
  (`0000:0840..086B`). This confirms the fourth native slot even though the
  renderer only presents three water slots. The full role of DS:`D4CC`
  remains under investigation.
  Offset 116 enables repeated floors; when nonzero, offset 117 times 5
  supplies `floorRepeatHeight` (`0000:0670..068B`), otherwise it resets to zero.
  Missing, truncated or incomplete records fail level loading, before the
  new geometry is installed, rather than failing during movement.
  Evidence: [level-surface-metadata-evidence.txt](level-surface-metadata-evidence.txt).
- Terrain helper `1E48:18CF` reads four floor samples. In host coordinates,
  the upper-left sample is `[40-z/100][x/100-1]`; its neighbors are column+1
  and row+1. X/Z fractions are `(coordinate%100)*661`; inverse fractions
  are `65535-fraction`. Each interpolation extracts the high word of an
  unsigned weighted sum. The Z blend runs from the lower to upper row.
  Result Y is the wrapped negative double of that interpolated height.
  Even a constant raw height 100 produces -196, not -200.
- Surface flag 28 subtracts room heights from the four floor corners.
  Depending on `-SAR(y,1)` versus the maximum adjusted corner minus five,
  it chooses that upper floor or restores the lower one. The unsigned
  multiplication of negative adjusted corner words is preserved.
- A positive `context.floorRepeatHeight` models DS:`D4CE`. For nonzero
  surface flags it applies helper `1E48:188B`: signed remainder, repeated
  addition of that spacing relative to the query height, then signed
  clamping to 0..255. Its level-loading source and intended level-wide
  meaning are not established; default zero disables the branch.
- `GetRoomHeight(x,z)`, `1E48:1BA6`, returns **relative** height. No ceiling
  returns 20000 immediately; otherwise the same interpolation of room
  bytes is doubled. Absolute ceiling Y is effective floor plus room height.
- Native reads are linear across row and plane boundaries. The contiguous
  DS planes are wall textures (`32D0`), floor objects (`3AA0`), ceiling objects
  (`4270`), floor heights (`4A40`), room heights (`5210`), surface flags
  (`59E0`), and collision materials (`61B0`), each 2,000 bytes. This order
  differs from the host structure and the FELD file. Boundary samples are
  explicitly redirected to the correct plane without out-of-bounds C++
  array access, clamping, or fabricated samples. In particular frogs wrap
  X/Z to 0..4095, so Z<200 legitimately reads room bytes as floor samples.
  Reads outside these modeled native planes and signed-byte division
  overflow still throw. Geometry-writing triggers retain their strict
  destination-plane bounds. Flat-surface and no-ceiling branches do not
  unnecessarily require unused neighboring samples.

`CreateDummyLevel()` now also creates flat raw floor 0, room height 50,
ceiling-object 1, and surface flags 0. Native interpolation therefore gives
floor Y=0 and room height=96. This is a usable **dummy room**, not the
original array initializer (floor 255, room 50, ceiling 0).

**WaterDrop (`BehaviorType::WaterDrop`, case `0000:2EBD`)** calls
`10AC:9A2C`. Its gameplay state changes are implemented:

1. Query effective floor using the **old** position.
2. Add `velocityY*ticks` to Y with word wrapping. Set transparent-sprite
   display and opacity 4.
3. If signed word `generalPurpose1` is positive, subtract ticks from that wait
   timer. Otherwise grow `spriteScale` until it exceeds signed word
   `doorLockOrGroupBitmask`; then subtract ticks from vertical velocity.
   Clamp velocity to -16 only in this non-waiting branch. `behaviorParameter`
   is preserved; growth and subtraction wrap exactly as in the executable.
4. Only `posY < floor` is impact. Clear `winX`, decrement `generalPurpose2` once
   **per update**, place Y at floor-1, stop velocity, and select frame 2.
5. Once signed `generalPurpose2 < 1`, select frame 1, restore that counter to 4,
   move to effective floor plus relative room height, set the wait timer
   from `itemValue`, clear `spriteScale`, and set `winX=1`.

Thus the splash lasts four impact updates after the counter is initialized
to four. An initial zero counter respawns immediately on first impact.
The native helper does not force an arbitrary freshly created object to
the ceiling: initial position/counters come from the object record, and
the ceiling placement occurs at reset. It never deletes the object or
changes its health.

The `winX==1` impact branch calls positional sound helpers `10AC:202A`,
`1E48:D001`, and `1E48:D15C`. It now requests `SoundEffect::Drop` through
the recovered sound API below; hardware playback requires an `AudioHandler`.
Shared object pre/postprocessing is still outside this recovered case.

Tests cover stream offsets and all retained cells, rejected input without
partial writes, all 10,000 fractional X/Z pairs, every constant byte
height, special-surface thresholds and metadata, stacked/repeated floors,
lookup bounds, no-ceiling behavior, byte/word wrapping, old-position floor
selection, zero-tick splash updates, and a complete 41-update drop cycle
with wait 20 and target scale 2. These remain host tests, not DOS-runtime
validation.

### Generated ambient sound loop

The original generates its environmental background at level load, rather
than loading a finished ambient recording. The author's recollection of XMS
read/modify/write mixing is confirmed by
[ambient-mixing-evidence.txt](ambient-mixing-evidence.txt).
The recovered environmental recipes are now implemented by GameCore, with
PCM construction and looping playback supplied by the DX11 audio backend.

**Entry points and level selection**

- `0000:06AA..07BD` reads DS:`32AC`, byte **100** of the 124-byte
  level-info row. This is already named `AmbientSound` in the renderer's
  [LevelInfo.h](../NewRenderer/SharedSource/base/Asset/LevelInfo.h).
- `1E48:D8B3(sampleId, gapChanceDenominator)` builds the base track.
- `1E48:DA0E(sampleId, occurrenceCount)` blends that sample into the
  generated track at random positions. These are **sample IDs**, not
  sound-effect IDs resolved through the variant table.
- Both generation helpers return immediately when DS:`F6C1` is zero.

The environment recipes are hardcoded in the level loader:

| Selector / existing name | Base sample | Random-gap parameter | Overlay sample : number of placements |
| --- | --- | --- | --- |
| 0 / DefaultInside (also other non-special values) | 46 | 0 | 5 : 50, then 38 : 50 |
| 1 / Rain | 30 | 0 | 31 : 20 |
| 2 / Forest | 28 | 13 | 82 : 100, then 29 : 10, then 40 : 4 |
| 3 / MorningCrows | 28 | 4 | 82 : 100, then 44 : 4, then 73 : 8 |
| 4 / BurningForest | 62 | 0 | 62 : 140, then 63 : 140, then 64 : 140 |

Thus indoor drops use both sample 5 and sample 38 explicitly, independently
of live WaterDrop objects and the effect-variant selector. Recipe ordering
matters because overlapping placements modify the previously mixed bytes.
Shipped level-row checks include training 50 = Inside, level 10 = Rain,
level 16 = Forest, level 30 = MorningCrows, and level 25 = BurningForest.

Selectors 100 and 101 instead call `1E48:C379(1)`; 101 additionally changes
the playback/loop-start cursors. Selector 102 skips the builder. Values
103..150 call `C379(selector-100)`. These are separate audio-loading/control
paths, not additional environmental recipes; their full contract is not
recovered here.

**Memory layout and base generation**

At `1E48:C19C`, the ambient XMS allocation request is **1,800,000 bytes**
(`001B:7740`); the separate sample-bank request is **2,000,000 bytes**
(`001E:8480`). The handles live at DS:`F6C6` and DS:`F6C8`, respectively.
The common allocator requests `floor(bytes/1024)+1` KiB.

The base constructor allocates **two conventional-memory buffers of
64,000 bytes each**, not the entire ambient track. It reads the selected
base sample from the XMS sample bank into one and fills the other with
unsigned-PCM silence **128**. It then repeatedly:

1. If the gap parameter is positive and `Random(parameter)==0`, append
   `4*Random(10000)` silent bytes (0..39,996, in multiples of four).
2. Append one complete base sample.
3. Continue until the write cursor reaches or exceeds DS:`0334`, whose
   initialized dword is **1,499,904** (`0016:E300`).

On termination it subtracts one base-sample length from the cursor and
stores that as the logical loop endpoint, DS:`F6CE/F6D0`. The last copied
sample therefore extends beyond the logical endpoint. This is not a
fixed-size 2 MB loop: allocation size, generation threshold, and logical
playback length are distinct.

Using the native sample lengths, the no-gap recipes produce:

| Recipe | Base PCM length | Logical loop bytes | Approximate duration at 11,025 Hz |
| --- | --- | --- | --- |
| Rain | 60,068 | 1,441,632 | 130.76 s |
| Inside | 20,040 | 1,482,960 | 134.51 s |
| BurningForest | 22,048 | 1,499,264 | 135.99 s |

The forest/crows lengths depend on the random gaps. The two playback-rate
call sites `1E48:B8EF` and `C307` request **11,025 Hz** through `B7CA`;
actual legacy DSP timing is quantized by its time-constant calculation.

**Random placement and exact integer blending**

For each overlay call, the source sample is read from the sample bank
once into a 64,000-byte conventional buffer. A second 64,000-byte buffer
holds the destination window. For every requested occurrence:

```text
position = NativeRealToInteger(
    RandomReal() * (logicalLoopBytes - sourceLength - 100))
position &= ~1
weight = 200 - Random(150)        // 51..200 inclusive
destination = ReadAmbientXms(position, sourceLength)
for i = 0 .. sourceLength-1:
    destination[i] =
        (destination[i]*weight + source[i]*(255-weight)) >> 8
WriteAmbientXms(position, destination)
```

`RandomReal` is the Pascal helper at `2CE4:173D`, using the shared RNG.
The inline software-floating-point bytes at `DAB2..DABD` encode a
signed-dword load, the real random call, and multiplication; the ordinary
x86 mnemonics printed there are misleading. `2CE4:16B0` performs the native
real-to-integer conversion. Its full floating-point environment has not
been reproduced for bit-exact generated-track comparison.

The byte blend at `DB4B..DB57` is fully integer-defined: two unsigned
8x8 multiplies, a word add, and retention of the high byte. It is
**not additive mixing with saturation**, and the denominator is **256,
not 255**. The weight belongs to the existing destination; the newly
inserted sample gets the complementary weight. Even two 128-valued bytes
produce 127, so replacing this with a normalized modern crossfade changes
the original output. There is no overlay wrapping: positions leave the
whole source inside the logical track, with an additional 100-byte margin
before conversion/alignment.

`1E48:03F1` reads XMS into conventional memory; `0397` writes it back,
using XMS move function `0Bh`. The generation loop performs exactly the
sample-sized read/mix/write described by the author. Both buffers are
freed at the end of each builder/overlay call.

**Streaming and sample-loader boundary**

The runtime mixer at `1E48:BAF3` reads ambient data from handle `F6C6`
using playback cursor DS:`F6CA/F6CC`, normally in **512-byte** blocks
(256 when DS:`F6C3` is set), alongside the four live effect channels.
After a read advances beyond the endpoint, it resets the cursor to
DS:`F6D2/F6D4` when that loop-start value is nonnegative, otherwise it
disables ambient playback. Generated recipes initialize that loop start
to zero. This confirms playback from the prepared XMS loop, not fresh
random overlay construction during gameplay.

Native sample lengths above come from `1E48:D297`: it reads the first
two file bytes separately and stores `(fileSize-2)&~1` PCM bytes in the
sample bank, with additional endpoint processing. This native preprocessing
is **not** a change to the modern loader's explicitly chosen entire-file
PCM policy. No sample-format or smoothing changes were made in this recovery.
The arithmetic, assets, and byte counts were checked statically; no DOS
memory capture or auditory comparison of a reconstructed ambient loop has
been performed.

**Modern implementation**

`GameContext::CreateAmbientLoop` owns the recipes, base/gap sequencing,
overlay order, random offsets and weights. `RandomReal` reproduces the
`2CE4:173D` signed-seed absolute-value scaling by `2^-31`, using the same
seed as integer `Random`. Offset conversion uses nearest-integer rounding
under the default rounding environment, followed by even alignment.

The extended `AudioHandler` contract exposes sample lengths and
`BeginAmbientLoopCreation(capacityFrames)`, `CopyAmbient(sample, offset)`,
`MixAmbient(sample, offset, existingWeight)`,
`EndAmbientLoopCreation(loopLengthFrames)`, `StartAmbientPlayback`, and
`StopAmbientPlayback`. It never exposes asset buffers to GameCore.
Effect-only hosts inherit explicit unsupported-operation errors for these
methods, rather than silently pretending to construct/play ambient sound.

`LoadLevelGeometry` carries byte 100 into `LevelLoadData::ambientSound`.
With that metadata and an attached audio handler, `CompleteLevelLoad`
stops the old loop, generates/finalizes the replacement, then starts it.
Disabled sound stops the old loop without generation or RNG draws.
Missing metadata deliberately leaves ambient control to the host (for
existing save/recovery fixtures). Backend failures propagate through the
normal level-load failure path; they cannot report a successful level
load with silently missing ambient audio.

The XAudio2 `AudioPlayer` owns a silence-initialized **1,800,000-byte**
buffer, applies the recovered byte blend, and uses a separate infinitely
looping source voice. It retains the full allocation but submits only the
logical playback length. Rebuilding synchronously destroys the old voice
before replacing its buffer. Ambient and effect stop operations are
independent; the game explicitly stops both on level transitions/shutdown.

Construction uses the existing **prepared playback PCM**, including the
configured onset/end fades and the entire-file loading policy. Therefore modern
sample/loop lengths differ slightly from the native table above, and PCM
is not claimed to be DOS-bit-exact. No additional fade is applied to the
finished ambient loop's seam.
Music/cutscene selectors 100..150 are explicitly unsupported, not replaced
with an indoor recipe; all currently playable menu levels use 0..4.

`Scaffold/AmbientTests.cpp` checks all five recipes against original assets,
independently computes RNG draws/rounded offsets, checks gaps, ordering,
weights, endpoints, metadata loading, disabled sound, and failed-load retry.
DX11 `AudioTests.cpp` checks exact copy/blend/overlap bytes, invalid states
and bounds, real infinite-loop advancement, independent effect playback,
safe rebuild, and every recipe through the actual asset-backed backend.

### Sound effects, attenuation, and four-channel admission

The author confirms **effect 5 is Drop**, and remembers random sample
variants, attenuation, and four playback channels. The corresponding
instructions are now preserved in [sound-evidence.txt](sound-evidence.txt).
[Sound.h](Scaffold/Sound.h) defines the manually maintained `SoundEffect`
enum, initially just `Drop=5`, and the virtual `AudioHandler` interface.
[GameContext.cpp](Scaffold/GameContext.cpp) implements table loading, sample selection,
attenuation, and channel admission.

**Correction to the earlier call interpretation:** `10AC:202A` takes
**two** words, X/Z, and returns with `RETF 4`. It does not consume the
earlier `PUSH 5`. That word remains on the stack as the first argument of
`1E48:D15C`, which returns with `RETF 8` and takes **four words**:

| Pascal push order | Meaning | WaterDrop argument |
| --- | --- | --- |
| 1 | Sound-effect ID | `Drop` (5) |
| 2 | Volume | Attenuation of wrapped distance times 3 |
| 3 | Source ID | Original object slot |
| 4 | Signed simultaneous-play limit per source | 1 |

This is **not a priority parameter**. At this entry point there is no
preemption: occupied channels are never selected or stopped. Other audio
entry points are not thereby ruled out.

`PlaySoundEffect(effect, volume, sourceId, instanceLimit)` implements that
contract, returning `SoundPlaybackStatus` for started, disabled/unavailable,
inaudible, missing sample, or channel/limit rejection. An overload takes a
world-object reference and derives its source ID from `worldObjects`.
With an attached backend, an object outside that array is an explicit error;
do not invent a shared source ID for unrelated temporary objects.

**The variant table is data, not embedded sample IDs in the executable.**
The initialization prefix at `1E48:D297` opens the Pascal string
`samp\s_tab.prb`, reads four header bytes, then reads 645 bytes into
DS:`ECEA`. The existing
[S_TAB.PRB](../../Data/SourceAssets/Original/SAMP/S_TAB.PRB) is exactly 649
bytes, with little-endian header words **129, 5**:

- 129 effect records, one-based effect IDs.
- Five bytes per record: count, then **four possible sample references**.
- The shipped table uses at most **three** variants. Drop has two:
  sample IDs **5 and 38**.
- References remain one-based, matching the original samples. Zero or a
  reference above the backend's available sample count produces `NoSample`.
- Zero-count effects are legitimate empty entries. Invalid table dimensions,
  incomplete/extra bytes, counts above four, and nonzero effect IDs outside
  1..129 are explicit errors. Effect 0 is the native no-sound sentinel:
  `PlaySoundEffect` returns `NoSample` before accessing the table, RNG or
  audio backend. This lets level 24's authored silent RotatingMachineCenter
  advance every frame instead of throwing during its sound request.
  Loading validates the whole input before mutation.
- The loader loads all records; only the enum's semantic names await further
  identification. The enum is separate from generated renderer enums.

Selector `1E48:D086` calls Turbo Pascal `Random(count)` at `2CE4:170A`.
The seed-update helper `2CE4:1759` computes:

```text
RandSeed = (RandSeed * 08088405h + 1) modulo 2^32
variant = high16(RandSeed) modulo count
```

The low multiplier word at `CS:178F` is `8405h`; the helper's shifts/additions
provide the other multiplier terms. This implementation uses
`GameContext::randomSeed` (DS:`04C2`), not a separate sound-only generator.
Default seed is zero; timer-based `Randomize`/game startup seeding is not
ported. Nonempty effects consume a random draw before volume, mute, or
channel rejection. Without a backend and without a loaded catalog, requests
report `AudioUnavailable` without attempting selection.

**Four-channel policy (`1E48:D0EE`, `1E48:D15C`):**

1. Scan the four channels in order. Count free channels and active channels
   whose source word matches this request. This count includes **other
   effects and samples from the same source**, not just duplicates.
2. Remember the **last** free channel: native slot 4 is preferred when all
   are free. Host interface indices are 0..3.
3. A **negative** limit requires at least two free channels before starting,
   so this request leaves one free. Positive limits may use the last one.
4. Require an available channel and
   `nativeAbs(instanceLimit) > activeCountForSource`. A zero limit starts
   nothing; native `ABS(-32768)` remains negative and also starts nothing.
5. Ask the backend to start the selected sample/volume on that free channel
   and record the source ID. Backend exceptions propagate; source tracking
   is only published after successful startup.

The original ten-byte channel records begin at DS:`F37C`: sample at +0,
volume at +2, active word at +4, a reset-to-zero playback field at +6, and
source at +8. The host backend owns playback/completion state, exposed by
`IsChannelPlaying`; the gameplay context retains the source IDs needed
for admission and the selected sample IDs needed for native `1E48:D03F`
cancellation. `StopSoundSample` stops only matching channels through the
backend's `StopSample(channel)`; unrelated effects continue. The backend must
own these four channels exclusively, report completion accurately, and throw
on playback failures rather than silently dropping them.

**Distance is separate from playback:**

- `10AC:202A(x,z)` returns wrapped Manhattan distance from DS:`D4D2/D4D6`,
  modeled as `soundListenerX/Z`. These globals' wider camera/player role
  still needs tracing; callers supply the listener explicitly.
- DS:`D4FA`, modeled as `positionalSoundsSuppressed`, forces distance
  10000. Its wider mode meaning is not assigned.
- `1E48:D001(distance)` returns
  `clamp(355 - (unsigned(nativeAbs(distance)) >> 1), 0, 255)`.
- Modern positional attenuation deliberately falls off **twice as fast**:
  `GetPositionalSoundVolume(distance, volumeOffset)` returns
  `clamp(355 - unsigned(nativeAbs(distance)) - volumeOffset / 2, 0, 255)`.
  With no shaping offset, volume is 255 through distance 100, 155 at 200,
  1 at 354, and zero at 355 rather than the native 710.
- `GetSoundVolumeAt(x,z,distanceScale)` now applies this modern positional
  formula, preserving word wrapping and `ABS(-32768)`. The scale defaults
  to 1; WaterDrop uses 3. Direct physical-distance callers use the same
  helper. Frog sounds retain their separate native random/fixed shaping
  offsets. `GetSoundVolume` itself retains the native formula for footsteps,
  bubbles, thunder and other non-spatial loudness shaping.
  `GetSoundDistanceAt` is unchanged, so fog, proximity and gameplay are not
  affected. This remains X/Z Manhattan attenuation, not stereo panning.
- To bypass falloff, pass a fixed volume (typically 255) directly to
  `PlaySoundEffect`. There is no attenuation boolean in the four-word native
  playback call.

Library integration:

```cpp
context.LoadSoundEffects(tableBytes.data(), tableBytes.size());
context.audioHandler = &audio;
context.soundListenerX = listenerX;
context.soundListenerZ = listenerZ;
auto& object = context.worldObjects[2];
context.PlaySoundEffect(SoundEffect::Drop,
    context.GetSoundVolumeAt(object.posX, object.posZ, 3), object, 1);
```

`AudioHandler` supplies sample count, channel-playing queries, and
`PlaySample(channel, sampleReference, volume)`. It is borrowed, like level
state; the host loads/decodes the samples and must keep the handler alive.
No DOS DMA/mixer or renderer audio-device implementation has been invented.
`soundEnabled` models an explicit playback-disable gate. No backend normally
means audio is unavailable, not that gameplay must fail.

The console's optional `--sound-table` installs a **logging-only** backend:

```powershell
.\Source\Decompile\build\Debug\desperabis-recovery.exe --object drop54.bin --sound-table .\Data\SourceAssets\Original\SAMP\S_TAB.PRB
```

This reports channel/sample/volume requests, not audible output. For this
isolated console test its listener is at the object's X/Z, or at the supplied
player when using `--player`. Omitting the option leaves audio unavailable.

Tests use the real table, all four variant counts, all low seed words and
high-seed boundary cases, all 16 channel occupancy masks, signed instance
limits, cross-sample source counting, completion/reuse, muted/empty/unavailable
cases, backend failures, exhaustive X/Z attenuation arithmetic, and WaterDrop's
one-sound-per-impact latch. CTest supplies both original executable and table
paths. These are host tests, not recorded DOS playback comparisons.

## Build and run

From the repository root, using the installed Visual Studio 2026 toolchain:

```powershell
.\Source\Decompile\GenerateSolution.bat
cmake --build .\Source\Decompile\build --config Debug
ctest --test-dir .\Source\Decompile\build -C Debug --output-on-failure

.\Source\Decompile\build\Debug\desperabis-recovery.exe --behavior BatIndoor --ticks 3
.\Source\Decompile\build\Debug\desperabis-recovery.exe --behavior Mummie --ticks 3
.\Source\Decompile\build\Debug\desperabis-recovery.exe --behavior MummieGuard --ticks 3
.\Source\Decompile\build\Debug\desperabis-recovery.exe --behavior IdleAnimation --ticks 4
.\Source\Decompile\build\Debug\desperabis-recovery.exe --behavior SmokeFading --ticks 2
.\Source\Decompile\build\Debug\desperabis-recovery.exe --behavior WaterDrop --ticks 2
.\Source\Decompile\build\Debug\desperabis-recovery.exe --behavior 300
.\Source\Decompile\build\Debug\desperabis-recovery.exe --list
```

The generation script also works from other working directories. It creates
`build\DesperabisRecovery.slnx`; generated build files remain Git-ignored.

The console can also read exactly one 54-byte record:

```powershell
.\Source\Decompile\build\Debug\desperabis-recovery.exe --object object54.bin --ticks 3
```

The console creates the dummy level by default. To execute Pillar and save the
result without supplying a map:

```powershell
.\Source\Decompile\build\Debug\desperabis-recovery.exe --behavior Pillar --collision-map-output dummy-map.bin
```

To replace it with a map-buffer file (four-byte header followed by pixel
bytes, already normalized to header offset zero), use:

```powershell
.\Source\Decompile\build\Debug\desperabis-recovery.exe --behavior Pillar --collision-map map.bin --collision-map-output updated-map.bin
```

For explicit coordinates, use `--object object54.bin` instead of `--behavior`.
The WaterDrop-only console demo starts at X=150/Z=4050 at the computed ceiling;
binary object input always retains its own position. Load actual geometry with:

```powershell
.\Source\Decompile\build\Debug\desperabis-recovery.exe --object drop54.bin --geometry FELD.256 --ticks 3
```

This loads the unpacked stream prefix described above, not a compressed
`GAME.DAT` archive entry. Special surface slots need separate level-info
metadata through the library API; the console reports an error if required
metadata is absent. Geometry loading does not generate collision-map pixels.

Collision-map input must contain 4..40004 bytes and include the entire raster described by
the header; declared dimensions must fit the dummy allocation. The input is
loaded into the existing 40004-byte dummy map, with any remaining bytes zeroed;
this optional buffer import is not a variable-sized level allocator.
Output saves the complete 40004-byte allocation, including any wrapped writes.
This is a scaffold memory dump, not a new on-disk level format.

Execution/selection commands return **exit code 2** to indicate that full
gameplay remains incomplete, even when an implemented case ran.
Invalid input/file/memory errors return 1. Help/list return 0.
Raw record input is not a savegame loader.

The tests check all catalog entries, signed health gating, disabled dispatch,
little-endian words, bounds, sentinel/high-byte handling, and unchanged object state.
They also independently interpret the original selector instructions for
**all 65,536 possible behavior words** and compare the C++ destination.
Routing tests alone do not establish behavior equivalence. Additional tests
verify Pillar's single-byte overwrite, value truncation, health/dispatch gates,
tick/Y independence, missing-state errors, and dummy-level dimensions/zeroing.
An independent modular
arithmetic oracle checks every signed X and every signed Z at four strides,
including coordinate subtraction, stride, and final address wrapping with
a nonzero original pointer offset normalized to header-relative storage.
These are host tests, not DOS runtime validation.

## Level 15 dragon boss

Implemented in [DragonBehaviors.cpp](Scaffold/DragonBehaviors.cpp) and
[ModelAnchors.cpp](Scaffold/ModelAnchors.cpp). The numeric names `Behavior_61`
and `Behavior_204` were renamed, with user approval, to `DragonDying` and
`FireballImpact`; their IDs remain unchanged.

### Original records and attachment

Level 15's `OBJPOS15.DAT` file record 11 becomes native slot 12:
`Dragon` (behavior/collision 60), vector model slot 6 (`modelId=36`), strength
6630, health 1000, first animation bank. File record 4 becomes slot 5:
`DragonHead` (62), sprite bank 5, scale 32, parent slot 12 in word 46.
`LEVELS.INF` uses 124-byte records: model mapping pairs start at offset 64.
Slot 6 resolves `VEKT19.3DA`, slot 9 resolves the dropped-key `VEKT42.3DA`,
and sprite bank 5 resolves `ANIM5.AN2` (six banks, three frames).
The texture-file map for `GRAFIK\\TUR*.256` is a different resource table.

`VEKT19` has six animation banks and four frames. Both live/death banks
contain a type-9 billboard primitive referencing vertex 13 (one-based).
The live muzzle is a type-1 point with color 254, referencing vertex 37;
native `1E48:83B0` records this point instead of drawing it.
The body-fragment banks do not carry the head billboard.

The native renderer positions/projects the linked sprite at the transformed
head vertex (`1E48:8133`) and writes a camera-relative muzzle scratch point.
The head behavior (`10AC:5964`) selects:

```text
modelAnim = (((-playerHeading - parent.winY + 43) & 511) / 86) + 1
animFrame = parent.spriteScale
```

The result is six direction banks, with mouth frame 1 or 2, and updates even
when the behavior tick count is zero. The parent's scale byte is a mouth
selector, not a vector-model scale; the head keeps its own scale 32/64.

GameCore reads checked original 3DA vertices/markers into level-owned geometry,
samples the current frame and same-bank or packed cross-bank `modelFrame2` target, folds weights
above 100 back toward zero (above 200 uses zero), and applies the renderer's
coordinate conversion and X-pitch/Z-roll/Y-yaw order: pitch `-winX`, roll
`+winZ` and yaw `256+winY` after the upload's X/Y reflection; see
[native rotation recovery](Findings.md#native-model-rotation-and-modern-euler-conversion).
Raw model coordinates have ten units per native world unit. World positions round to signed words;
WARP compares head and muzzle samples with the actual renderer transform to
within one native world unit.
Attachments refresh on level installation, before player contact, and around
object dispatch. A head stays present throughout death, then deactivates via
`SetObjectHealth` when its parent becomes the key.

**Intentional modern boundary:** attachment/muzzle positions are derived from
the current model pose in the core, not stale renderer-owned camera scratch.
Firing therefore no longer depends on whether a previous frame rendered the
dragon. This is renderer-independent gameplay, not a bit-exact recreation of
the DOS projection/visibility dependency. Only dragon head linkage is currently
recovered; this does not claim generic support for every type-9 asset.

### Live movement and attacks

The dispatcher (`0000:24C3`) calls `10AC:5697(slot,50)` once per behavior tick,
only doing work at health 1000. It samples the existing player sight line
(`10AC:5556/559E`), refreshing the vertical-velocity word as a 40-tick alert
timer. Every tick consumes `Random(40)`; zero arms attack phase 50 if idle.
Steering toward the listener advances the heading by 3 below distance 200,
otherwise 2, with native angle normalization. The alert decrements before
walking; alignment can also arm phase 50.
Native's alignment comparison can read an uninitialized target-angle local
when not alerted. The core computes that target deterministically rather than
reproducing undefined stack contents.

`10AC:5334` sets Y to terrain floor +50 and takes clamped heading steps of
speed 3. Zero velocity components fall back to the sign toward the listener.
Only frames 2 and 4 move, independently checking X then Z room height >150.
Animation advances by 6 per tick, minus 2 per blocked component; strict
blend >100 wraps to the next of four frames and triggers footstep sound 23
on frames 2/4. Ordinary sine-table high-word products produce the small roll
and heading bob; the clamped table is used only for displacement.

Positive attack phases >23 open the mouth; negative roar phases <-40 also
open it. Below distance 200, phases 50..24 emit breath every tick from the
muzzle: factory variant 4, speed 4, sound 22, downward velocity -2,
damage 7, radius 25, initial scale 3, lifetime `phase/3+7`.
At distance >=200, phase 24 emits variant 5 three times, headings
`winY-10`, `winY`, `winY+10`, speed 8, sound 9, velocity Y -1,
damage 50, radius 20, scale 40, health 500.
Both choose `ANIM5` bank `Random(6)+1`, frame 3.
Attack phases step toward zero; live zero-tick dispatch consumes no RNG.

Flying-arrow variants 4/5/6 are implemented alongside existing spider slime:
breath expands and fades, fireballs cycle banks and become a rising/expanding
ten-tick `FireballImpact` on terrain/wall contact, and death clouds expand
while fading at `(health>>2)+1`, damaging colliding mask-2 objects by 200.
Common player contact applies `-29491 * damage` to signed 16.16 `playerLife`
through `ApplyPlayerLifeDelta`, sets the hit effect and clears the damage byte
so a lingering particle does not repeat its player hit.
Fireball terrain impact bypasses common contact for that substep; the native
flying-arrow dispatcher still finishes its remaining helper substeps before
the next object dispatch selects `FireballImpact`.
The shared factory clamps projectile Y to terrain floor +8.

The renderer must select a reserved flame texture only for model/sprite bank 6;
`SpriteTorchlight` alone does not make bank-5 fireballs into `FACKEL` sprites.
Material changes from fireball to transparent impact must refresh the
instance's transparency mask even when its sprite mesh is unchanged.

### Damage, death, and key

The existing weapon collider halves damage against collision 60. Lethal
strength enters `DragonDying` (61), bank 2, frames 1->2, blend 0,
death counter 250, terminal frame 4, and disables the body's group link.
Surviving hits alert it for 100 ticks; strength-thousand crossings can trigger
the existing -130 roar phase and sound 42.

`10AC:59B8` runs once with the tick count, adding `6*ticks` to the blend and
subtracting ticks from the counter. It advances/clamps the death animation
to frame 4. At counter <1 it plays sounds 32/25 and creates two stationary
corpse halves (bank 3) and twenty randomized shards (banks 4..6), using the
free-slot-only fragment factory. Shard bouncing subtype 5 damps pitch/roll
by signed `3/4` and brings the negative morph weight toward zero by
`Random(4)+1`. Twenty factory-variant-6 clouds follow, preserving the native
right-to-left argument RNG order (speed, angle, Z, Y, X, then bank/velocity/
scale/lifetime).
The original slot is replaced with the pickable unlit model-39 key:
health 1000, behavior None, bank/frame 1, pickup bitmap selector 4, item value 1,
radius 13/12, scale byte 25, at terrain floor.
The core clears the obsolete morph target instead of retaining death frame 4.
Factories snapshot their source before fallback slot 165 can overwrite it,
and all world lifetime transitions use the existing lifecycle helpers.

`level-fifteen-dragon` tests real assets, linkage/direction boundaries,
zero/multitick attacks, the distance-200 boundary and volley RNG,
frame/room movement gates, player damage, allocator fallback, death timing,
fragment/cloud counts and RNG, key replacement, head removal and pickup into
inventory with the original bitmap selector and lock ID.
WARP checks actual body/head pixels for all twelve direction/mouth combinations,
both live/death pose matrices, muzzle origins, and fireball/impact texture and
alpha-pass transitions. These are host regressions, not DOS runtime capture.

The consolidated [native evidence](dragon-native-evidence.txt) includes:

| Module addresses | Recovered contract |
| --- | --- |
| `0000:24C3`, `1E1A`, `4F47` | Body/head/death dispatch, projectile substeps, impact flash |
| `10AC:5334..5BCC` | Walking, sight sampling, steering, muzzle emission, head phase, death/key |
| `10AC:4106..4457`, `4780..4B4A`, `4D14..4D7C` | Shared factory setup, breath/fireball/cloud variants, floor clamp and player contact |
| `10AC:091C`, `0A64..0C1B`, `2CE9..2D4A` | Free-slot factory, corpse halves/shards and subtype-5 morphing |
| `1E48:807C`, `8133`, `83B0` | Model-linked billboard projection and invisible muzzle marker |

Exports stop before the data following `10AC:5BCC`; earlier scratch exports
that linearly decoded those bytes as instructions were removed.

## Reproduction and safe refinement

1. Export the original object routine with `InspectCode.java`, read-only and
   without auto-analysis, using range `0000:1094:448B`. See the headless
   invocation pattern in [HighLevelStructure.md](HighLevelStructure.md).
2. Generate to a **new** directory:

```powershell
.\Source\Decompile\GenerateBehaviorScaffold.ps1 `
    -DisassemblyPath .\Source\Decompile\captures\object-behavior-full.txt `
    -OutputDirectory .\Source\Decompile\captures\fresh-scaffold
```

The generator checks the original hash and every exported instruction byte
against the relocated executable. It walks the selector's comparison spine
instead of guessing boundaries from adjacent text. Its JSON records the
renderer header hash too. It also emits `GameEnums.h`, copying the four
game-relevant enums and adding the unknown/sentinel behavior selectors found
in the executable. Numeric behavior assignments live there; catalog entries
and generated handler results refer to enum members.

It refuses to overwrite any generated output. **Edit recovered handler bodies
in place; do not regenerate over them.** Generate elsewhere and reconcile
catalog/evidence changes deliberately when the source enums or analysis change.
When refreshing enum definitions, reconcile `GameEnums.h` as well. Do not copy
fresh placeholder handlers over already implemented functions.
The original case bodies share a Pascal stack frame and common code; these
C++ functions are recovery boundaries, not claims of original function calls.
