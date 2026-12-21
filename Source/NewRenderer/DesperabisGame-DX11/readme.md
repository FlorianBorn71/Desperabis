# Desperabis Game (DX11)

Standalone DX11 host with core-owned nonblocking gameplay, inventory and a
first-pass main menu.
Fresh submarine-level loads add one cyan underwater-fairy guide, leaving
twenty-two ordinary dynamic slots. Its finer route follows the annotated
reference curve with native hull clearance, taking the wider initial opening,
crossing north of the southern buoy and looping west after the hidden tunnel
switch before reaching the gate. Within 500 DOS units of the submarine, the
guide quickly flies in a straight line to the next waypoint, continuing ahead
while still within that distance. It disappears only within 120 units of the
final point beyond the gate. It starts about 495 units ahead of the moored
submarine, with a smaller corona, subtle flickering and gentle vertical/sideways
hovering. Hovering is presentation-only and freezes with the saved pulse when
paused. Route points live
outside the original object table; the one guide saves its progress and pulse.
Loading a save without a guide never adds one; saves with the old stationary
lights consolidate them to one guide near the first remaining light.
Older moving guides rebase to the nearest point on the corrected route. This is a
modern navigation aid, not original DOS behavior; excess cosmetic submarine
particles are skipped when the shared pool is full.
While riding, Enter/interaction targets the submarine directly so nearby
contacts cannot steal its steering pulse after a collision.
Forward submarine dust is replaced with suspended underwater point clouds,
spawned 90..160 DOS units ahead of the view. They use the existing point
models unlit, without morphing or gravity, with a 1.1-second fade-in and a total
lifetime of about 2.7 seconds at no more than 20% opacity. World-space placement provides relative motion
as the submarine passes them. Progress survives saves; emissions are skipped
when the ordinary object pool is full. Other native dust/debris is unchanged.
Startup uses the core's `StartMuseumIntro` for the
level-98 museum tour; Escape skips it and returns to the main menu.
`StartEndingBookPreview` remains available for inspecting the rigid closing
cover without replaying the ending cutscene. Ordinary paper turns retain
their rolling curl.
Part 1 restores the metadata-selected castle image between its opening book
and park story. Core-owned fades use 0.6 seconds per direction for book/level
boundaries and 0.15 seconds for inventory/menu navigation. Death slowly fades
through dark red to black before the main menu.
The final closed cover retains its slow four-second fade-out. Main-menu
fade-in always takes the normal 0.15 seconds, including after death and the final book.
Environmental ambience waits until gameplay, not its preceding book text.
The opening Part-1 book/castle uses MUSIC20; the main menu after the museum uses
MUSIC14 once.
The museum's intro song starts one second (33 cutscene ticks) after its path
begins, a hardcoded audio offset for the song's door-opening cue. Gameplay and
camera timing are unchanged; leaving early cancels the delayed start. It starts
silently and fades to full volume over three seconds (99 ticks), combined with
the existing screen-transition audio gain.
It plays the steps/door opening only once, then repeats from native PCM frame
215000 (19.501 seconds) once and stops independently of camera-path completion.
The two gamepart endings (91/96) start MUSIC1 at that
same offset and play without looping; 95 retains 96's playback.
Cutscene/death transitions fade ambient/music with the picture, while inventory
navigation leaves the current track running. An active game's
main menu and its submenus pause the ambient/music voice without discarding
its buffer; gameplay resumes from the same playback position.
Release builds keep a fixed window title and omit debug-only gameplay prompts.
Free camera, collision/invulnerability and ammo cheats, automatic weapon/map
grants, and Tab/Shift+Tab level navigation are available only in Debug.
Diagnostic errors remain logged in both configurations.

### Directional shadow prototype (DX11)

The playable DX11 host permits `RenderingSettings::directionalShadows` only
for outdoor levels: the presence of a sky texture is the same heuristic used
to create the sky and select outdoor lighting. The policy is checked every
world frame, so F7 cannot force shadows into indoor levels. In mixed levels,
the native teleporter destination's `playerIndoors` flag also suppresses
shadows until an outdoor teleport destination restores it. This is not a
general roof/room detector for walking through doorways. Underwater views
disable world shadows too. The saved Shadows option and debug toggle must
both be enabled.
Level 33 is explicitly treated as indoor despite its sky texture (the staircase).
Other renderer users retain the default of disabled shadows.

`shadowSunDirection` points **toward** the sun in world space (positive Y is
up). Outdoor levels use the direction of their first live, visible sun/moon
sprite, sharing its sky-position conversion rather than its native world
coordinates. The height component is doubled before normalization for a
steeper inclination without changing azimuth. Levels without one fall back to `{1,1,1}`, diagonally down from
above; a previous level's direction is never carried over. Its length does
not matter. `shadowDarkness` defaults to `0.5` (50% darkening, not remaining
brightness); `0` leaves pixels unchanged. Shadow attenuation has a subtle
blue skylight tint (RGB attenuation ratios `1,0.98,0.95`), so full-strength
shadow retains a trace of blue rather than going completely black.
`shadowRange` is the camera-centred half-width, initially 1500
DOS units. `shadowDepthBias` is the normalized comparison-depth offset,
initially `0.00002`; increase it to suppress acne or decrease it to tighten
contact edges. Direction, darkness, range and bias are runtime renderer
settings; only the user's Shadows on/off preference is persisted.

The prototype renders an independent light-view caster list into a 2048-square
depth map before the scene, preserving the main view's face-culling mode so
single-sided sprites and billboard primitives also cast. Receiver-plane depth
correction, a small adjustable comparison bias, alpha testing and 3x3 comparison
filtering avoid the large raster offsets that detached shadows from walls.
Off-screen and visibility-grid-hidden
objects can cast shadows. Opaque world geometry receives a multiplicative
darkening before fog; no directional illumination or real sun light is added.
Back-facing surface normals also receive a cosine-weighted negative directional
light: the shadow amount is the greater of map occlusion and
`saturate(dot(normal, normalizedSunDirection))`. The native normals point inward,
so positive dot products identify surfaces facing away from the sun. The two
terms do not stack beyond `shadowDarkness`. Normal-based darkening continues
outside the map's limited coverage; only the map term fades at its border.
An oblique back-facing wall receives partial cosine-weighted darkness; only
a normal directly away from the sun, or map occlusion, reaches the full amount.
Sky, alpha/additive effects, water surfaces, mirror views, reveal-only casters,
UI and first-person/foreground geometry are excluded. The single shadow map
has limited coverage, a fading border and no cascades; expect prototype-quality
resolution and bias trade-offs, particularly at low sun angles.
The map is generated once per main scene render, not once per water reflection.
Mirror views currently neither regenerate nor sample it.
Story books deliberately keep their page-cast shadows, independent of the
current level's indoor state, with a fixed diagonal direction and 60% of the
world shadow darkness (30% at the default world 50%). The saved Shadows
option and debug toggle affect books too.

In a **Debug build**, use these keys during gameplay (no modifiers):

- **F3/F4:** rotate sun azimuth by 5 degrees.
- **F8/F9:** raise/lower elevation by 5 degrees (clamped to 5..85 degrees).
- **F10/F11:** make shadows brighter/darker by 5 percentage points.
- **F7:** toggle directional shadows.

**F5** remains quicksave and **F6** remains quickload in both build configurations.
Navigation keys, Ctrl and Shift are no longer used for shadow tuning. The
function keys are consumed rather than passed to gameplay bindings. Current
values appear in the gameplay prompt and debugger output. F7 is a runtime
debug toggle, not a bypass for the saved preference or indoor suppression.
Sun direction resets on the next level load. Release builds use the same initial shadow settings but
do not include these debug controls.

While lightning is visible, the most recent flash's presentation-light
direction temporarily replaces the sun/moon direction. Clearing the flash
restores the level's normal direction without changing the saved/debug base
settings or bypassing indoor suppression. This still uses the single shadow map.
Fullbright/unlit materials do not receive either map or normal-based shadows.
The level-95 epilogue sun is a normal vector actor in native slot 2; its
renderer-only object presentation marks it fullbright.

Focused WARP regression tests:

```powershell
msbuild Source\NewRenderer\DesperabisGame-DX11\ApplicationUiTests.vcxproj /p:Configuration=Release /p:Platform=x64 /nologo
.\Source\NewRenderer\DesperabisGame-DX11\x64\Release\ApplicationUiTests\ApplicationUiTests.exe --directional-shadows-only
```

### Further presentation details

Successful save overwrites update the cached slot name before the save menu
fades away, so the old name does not flash after confirming the replacement.
Incoming gameplay executes one native tick while the screen is still fully
black; the host synchronizes objects, updates the scene/camera and renders
that frame before fade-in progresses. Gameplay, including automatic slope
movement and cutscenes, continues throughout fade-in. Transition input stays
consumed, and loading stalls are not replayed as warm-up time.
The burning-vertex flame overlay uses an 18-step/second sequence of both flame
frames and their horizontal mirrors, with hashed per-vertex offsets and stepped
random sizes. Both frames retain their atlas mappings and sprite dimensions.
Intensity controls flame strength, not its animation clock. Fixed-intensity
meteor terrain animates without changing native surface flags; paused world
time freezes the frame, mirror and size.
Implicit burning-object, puddle and terrain lights use the held torch's warm
orange tint rather than pale cream, retaining their existing intensity and radius.
The three training fire coronas (level 50, slots 25–27) are centered on their
fire sprite origins instead of raised above them. Their illumination height,
corona size and native damage volumes are unchanged.
The authored sky backdrop has a second cylindrical band above its original
top edge, using the same texture vertically mirrored at the seam. The original
band, skyline and stars remain unchanged; the extension shares the sky draw call.
World rendering uses the existing grid/island visibility collector: only the
current camera/player island is shown, including after teleporting. Disconnected
outdoor islands are hidden too. Static geometry retains its authored island
assignment when added to a scene or when its bounds are refreshed; moving objects
and lights continue to derive theirs from their current positions. Shared sky
geometry remains visible. Objects wholly outside the grid remain eligible for
rendering, subject to normal frustum culling, so the approaching meteor is not
hidden until it enters the map.
Every empty cell bordering a single island inherits that island, including
corners around small staircases; ambiguous gaps between islands remain unassigned.
The tile visibility pass includes the complete current island and its boundary
cells, rather than directional traversal. Island-zero geometry retains neutral
visibility; other assigned islands stay hidden. Windmill body walls use the
ordinary tiny depth epsilon; only their recessed door, handle and adjacent cutout primitives
retain the strong bias.
Forest skyline cylinders alpha-test palette-index-zero cutouts so the background
sky is visible between distant trees; the background sky remains opaque.
The shared DX11 renderer's `SetVignette(texture, tint)` and final
`RenderVignette(stats)` pass multiply the complete framebuffer; null texture
selects white, and white tint skips the pass entirely.

Flame markers (`TrackFireAnimation`, 202) load `FACKEL<n>.AN2` into reserved
texture slots 13..15. Native sprite bank 6 uses its one-based animation row to
select those slots, including ordinary transparent sprites in the tutorial;
torch-display sprites and model materials share the same animation bindings.
Sprite updates retain their explicit material instead of overwriting it with
level wall textures. Animation bindings survive material-vector replacement,
are refreshed after core-state presentation updates, and are removed with their
renderable instances. The existing renderer supplies independent flame phases
and its approximate animation speeds; this is not DOS-frame-exact timing.

GameCore now drives level-10 wind, airborne/ground leaves and individual rain
drops/splashes through ordinary object presentation. Thunder uses the existing
effects backend. Native lightning geometry is available as
`GameContext::GetLightningFlashes()` (360x240 screen-space segments, palette
250, render-table request 16). Weather state is context-owned and resets across
level loads. Native palette-table flashing is not applied; a modern textured
bolt and distant dynamic light now provide the flash presentation instead.
The locked building entrance is the existing key-99 paired teleporter, not
the markers formerly labeled as possible door controllers.
Native sprite display mode 13 is now recognized, so both rain and floor splashes
use their original bank-4 frames through the unlit sprite path. Exact DOS shading
for that mode remains unrecovered. WARP tests check visible pixels for both frames.

`GameAppContext::OnLightningShown(const LightningFlash&)` and
`OnLightningHidden()` are explicit renderer extension points; no polling is needed.
Show receives each completed bolt; hide clears all bolts/lights at the next
object-update batch or load/unload. Paused/modal gameplay keeps the current flash.
Copy the borrowed show argument if retaining it. Its `sourceSlot` and optional
`sourcePosition` give the generator's native XYZ (convert with `Level::DespToPos`),
not a physical 3D strike.

`LightningPresentation` maps the native screen lines through the current camera
onto a world-space plane 1800 DOS units away. Per-endpoint full widths start at
2 native pixels on the trunk, decrease with height, reduce to 55% on each side
branch, and end at exactly zero at every tip. This is a deliberate visual
enhancement; native endpoints, segment order, RNG and thunder timing are unchanged.
The existing `SetTexturedLine` vertex stretch builds camera-facing tapered strips
with a cached cool-white glow texture, additive blending and no lighting/fog.
Models split at 128 segments to respect the byte-sized second-position index;
no lines are dropped.

Each flash adds a cool-white light near its distant lower endpoint, radius 1700
DOS units and intensity multiplier 80. Its radius excludes the player's immediate
area, so distant surfaces brighten more than the foreground. No corona is added.
Show registers models/instances/lights with the scene; hide removes all of them
and releases per-flash model buffers. The glow texture is reused. WARP tests check
rendered bolt pixels, real distant-versus-foreground illumination, large-bolt
chunking, multiple flashes and cleanup.

## Building and publishing

Normal standalone project and solution builds write the game to the ignored
`_build\DX11\x64\Debug` or `_build\DX11\x64\Release` directory at the repository
root. Intermediate game files live in its `obj` subfolder. Normal builds do
not modify the published game in `Bin`.

To deliberately publish a playable version, run from PowerShell:

```powershell
.\PublishGame.ps1
```

The root script locates Visual Studio's C++ MSBuild installation, builds the
Release game and existing presentation/audio tests, then runs both test suites.
Only after success does it copy `Desperabis-Game-DX11.exe` and the installed
x64 Visual C++ CRT redistributable DLLs into `Bin`. Game assets and shaders are
already embedded. Publishing requires the original sample fixtures for audio
tests and WARP/D3D11 support for presentation tests. No Retail configuration or
automatic post-build deployment is used.

The published EXE can be explicitly added to Git; runtime DLLs are ignored
and recreated by publishing (or supplied by the Visual C++ Redistributable on
another machine). The script never stages files or commits anything.
`Bin\SaveGames` and `Bin\settings.json` are local-only and never published or
removed. Development builds share these existing files; portable published
copies use `SaveGames` and `settings.json` alongside their EXE.

## Settings and keyboard layout

The core owns Settings, Show Keyboard Layout, sequential keyboard setup and
display confirmation. Up/Down selects a row; Left/Right adjusts values; Enter
opens actions; Escape or Back applies and saves. The two ornamental volume
sliders preview immediately in independent XAudio2 effects and ambient/music
mixers. User gains multiply native positional volume, indoor attenuation and
screen fades; changing a slider does not restart playing voices. Underwater
ambience belongs to the ambient/music mixer.

Resolution presets are 960x640, 1440x960 and 1920x1280 (the game's native 3:2
canvas ratio). Display changes happen only when leaving Settings. Borderless
fullscreen uses the current monitor without changing its desktop mode: the
selected game resolution is letterboxed inside a monitor-aspect backbuffer,
then scaled to the screen. DX11 text meshes use target-pixel coordinates,
converted to viewport-local positions so letterbox offsets are applied once.
Framebuffer effects copy only the game viewport; water and refractive spheres
sample that local image, while coronas sample depth at full-backbuffer coordinates.
Windowed mode uses the selected client size.
Enter confirms the new display; Escape or a 15-second timeout restores the
previous mode. The timeout continues while unfocused or minimized. Restore
Defaults resets the editable display, volumes, shadows and bindings.
The Shadows row defaults to On and affects outdoor world shadows and book
page shadows. Settings rows are spaced to fit all nine controls; the sword
cursor is three native pixels higher than the main-menu text offset.

Keyboard setup reveals each next action only after receiving a fresh key
press, in the original layout order. Duplicate keys and reserved Escape,
Tab, F1/F2/F5/F6, and weapon keys 1..9 are rejected. Escape discards the whole
incomplete layout; a complete layout is applied/saved when leaving Settings.
Defaults are arrows for movement/turning, Left/Right Shift for strafing,
Page Down for crouch, Page Up for jump, Home/End for looking, Delete for
straight ahead, Space for attack, Enter for interaction, and H for swapping
hand slots. Left mouse also attacks. The fixed UI keys remain available
regardless of gameplay bindings. Debug F/N shortcuts yield to assigned keys.

`settings.json` lives in the user-data directory described above, shared by
development Debug/Release and the repository's published game.
Version 1 stores a resolution index (0..2), fullscreen flag, `shadows` boolean,
independent volume percentages (0..100), and all fourteen action-key IDs.
Older version-1 files without `shadows` remain valid and default to On.
Key IDs match Win32 virtual keys, including distinct left/right modifiers.
Missing files use defaults; malformed, out-of-range, duplicate or reserved
bindings reject the whole file with an explicit warning and use defaults.
Writes use a process-specific temporary file and atomic replacement; failures
remain visible in Settings rather than claiming a successful save.

## Polygon normal generation

Normals are baked during geometry conversion, using a single normal vertex
attribute. There is no runtime flat/smooth switch. Pixel lighting
always normalizes interpolated normals with `normalize`, including billboard normals.

Models default to `SlopedFaces`: exactly horizontal or vertical faces retain flat
normals, including vertical faces at arbitrary yaw. All other faces smooth across
shared edges, regardless of material or bend angle. Flat faces neither inherit nor
contribute to sloped-face normals. Classification uses a normalized-component
tolerance of 0.000001 for numerical noise, not an architectural crease angle.

Normals remain corner-angle weighted across UV/render-vertex splits. Surfaces
that only touch at a vertex and non-manifold edges are not welded. Generated
reverse faces use separate normal groups. Compatible animation frames use their
animation's first frame to classify face orientation, avoiding policy changes as
a model animates.

`Model::m_normalGeneration` can be set before conversion to `SlopedFaces`,
`ConnectedMaterial`, the original per-edge `CreaseAngle`, `Smooth`, or `Flat`.
`ConnectedMaterial` promotes a connected same-material patch when a noncoplanar
edge passes `creaseAngleDegrees` (default 60); `CreaseAngle` applies that threshold
per edge. The default `SlopedFaces` policy does not use this angle. This is a conversion-time
per-model override, not mutable runtime material state; no asset-specific override
table is imposed yet.

Generated floor and ceiling tiles always use full smoothing, in separate normal
groups. Generated wall meshes always retain flat face normals, regardless of
angle. Three-dimensional objects, including models used as floors or ceilings,
use the sloped-face policy above unless explicitly overridden.

The WARP tests cover the original sewer tunnel models from levels 21 and 22,
including arches stored in the floor-model layer. They reproduce normals pointing
against their own triangles under the previous patch policy and verify that the
default policy leaves every tested lit corner in its triangle's own hemisphere.

## Authored vertex brightness and grid lightmap

Type-8 `DarkenVertex` records multiply vertex RGB, leaving alpha/emissive channels
unchanged. Their
one-based position index applies to all render copies, including UV/normal splits
and reverse faces. They are collected before conversion regardless of record
order; the last modifier for a position wins, and frames remain independent.

The RGB approximation uses `clamp(1 + (code - C8) / 4, 0, 1)` for C0..CF
relative modifiers and `clamp((code - F0) / 4, 0, 1)` for F0..FF absolute
modifiers. D0..E0 remains treated as enabled, with relative delta `(code - D0)/4`;
the native conditional-enable flag is not emulated. Other codes select black.
This bakes against unit reference brightness rather than implementing the
original dynamic lighting or palette lookup. Positive adjustments saturate at
the original RGB values. Distance fog is unchanged, and disabling fog no longer
removes the authored darkening. The experimental fog vertex attribute and shader
input have been removed.

Textured walls, quads and strips also carry a lighting mode in bits 5..6 of their
texture byte. Native `1E48:8AC3..8B98` uses base lighting for mode 0, fixed brightness
5 for mode 1, leaves brightness zero for mode 2, and computes spatial lighting for
mode 3. The RGB renderer approximates these as normal lighting, fullbright, black,
and normal per-pixel lighting respectively. Explicit type-8 vertex modifiers take
precedence over the fixed-dark default. This restores the dark ground quads in
burning-forest VEKT45 row 3, not just the type-8 borders of path row 4. Normals and
physical geometry are unchanged.

The grid lightmap is still sampled in world X/Z for lit geometry, including
placed floor models. It is a 50x40 texture built from the upper three bits of each
surface-flags byte, mapped to the existing approximate 100..255 brightness range.
The low five surface bits do not affect it. Many path and adjacent forest tiles
in level 25 share brightness value 4: their contrast cannot come from that map
alone. Authored primitive/vertex shading and the lightmap are separate layers.

## First-person weapons

The core's `GetWeaponView()` now drives all named weapon views: walking bob,
draw/holster, attacks, crossbow reload and casting frames. Fist, dagger,
crossbow and casting use cached original WAFFEN bitmaps; stone uses its held
item art. Sword, shovel, scythe and electricity use the original level weapon
model bank with recovered pose tables and per-instance texture-slot-9 binding.
Placeables retain their own geometry. The model pass has private depth, and
does not recenter/normalize weapon geometry as inventory pictures do.

The sword retains its original flat geometry and original artwork. Its instance
rotates only around the animated long axis to maximize camera-facing width,
including during swings and walking. No replacement mesh, new artwork, added
lighting or fixed pitch/yaw offsets are used. A six-native-unit downward
presentation offset keeps the grip end below the bottom edge at rest; depth and
the animated long-axis direction are unchanged. This facing/placement adjustment
is a renderer adaptation, not recovered DOS ground truth. Other weapons and
inventory pictures are unchanged. WARP tests verify original GPU geometry reuse,
unchanged long-axis direction/depth, grip-end clipping and optimal facing throughout both hands'
draw/attack poses. The test executable optionally
accepts a HUD bitmap output path followed by a sword bitmap output path.

Weapon rendering is independent of the pickup preview and suppressed on menu
pages. Native art proportions are preserved and the view remains attached to
the bottom edge on wide/portrait targets. Exact DOS weapon palette shading is
not emulated. See [recovery details](../../Decompile/BehaviorRecovery.md#first-person-weapon-presentation)
for native formulas and the scythe bitmap selector. WARP tests render every
named weapon using original level-10/11/50 assets and occluding world depth.

## Underwater view

GameCore emits `OnUnderwaterChanged` for the active underwater gameplay view and
`OnPlayerOxygenChanged` when its fixed-point oxygen changes. The host enables
darker, desaturated gray-green distance fog, replacing the fullscreen tint. Its
linear RGB is `(0.045,0.065,0.055)`, with an exponential attenuation distance of
400 native units and a start 160 units behind the camera, so nearby geometry
is hazy but distant attenuation is more gradual.
World geometry (including fullbright materials), water receivers and the
first-person weapon use this fog; sky is hidden against the matching gray-green
clear color. Pickup previews and HUD text remain unaffected. The effect survives
pause and viewport resizing; menus, surfacing and level/part transitions restore
the level's original fog without mutating it. Underwater fog remains active when
ordinary level fog is disabled. This is a visual adaptation, not DOS palette cycling.

The application selects this policy through per-view `RenderingSettings`:
`fogOverride` supplies color, falloff, distance offset and an independent
`affectUnlit` flag; `renderSky` and `clearColorOverride` control presentation.
The renderer has no underwater state or underwater-specific parameters.
Weapon rendering inherits the world settings; model previews discard the fog
override. The host retains base settings for HUD and menu rendering.

The player light automatically switches to **blue** while submerged; F6 cycling
is disabled. The blue mode uses
RGB `(32,80,255)` with a 220-unit radius and a base multiplier of 6.0,
oscillating from 4.2 to 7.8 over six seconds of world time. The dominant
blue creates a visible nearby pool while red/green retain surface detail. Normal retains
the original steady white light, 1.5 multiplier and 600-unit radius. Surfacing restores
normal white lighting; entering water again automatically restores blue lighting.
Other scene lights are unchanged.
The occupied submarine uses its original 1600-unit headlight radius, letting
the fairy illuminate the route ahead while retaining its blue color, base multiplier 4.5 and six-second
pulse. Ordinary swimming still uses the short 220-unit radius.
`LevelScene` retains the typed `PlayerLight` created by `Level::PopulateScene`,
so the host changes its mode directly without RTTI or searching scene lights.
Clearing the scene releases that reference. Light color, radius and pulse tuning
remain in `SharedSource/base/Renderer/LightSource.cpp`; application fog tuning is
in `GameAppContext::GetWorldRenderSettings`.

Underwater, the existing bottom health strip becomes two half-height rows:
blue/white oxygen above health, using exactly the old total screen area. Outside
water, health keeps its previous full height. HUD colors are not tinted.
Page and cutscene transitions refresh the vital meters even when health and
oxygen are unchanged, restoring the strip after returning from inventory.
The original underwater sound (effect 58/sample 58) loops on its own XAudio2
voice; it does not replace level ambient sound or occupy an effect channel.
Pause, menus, sound disable, death and loading stop that loop.

Water visibility preserves the material's reflection/refraction choice above
the surface, but a reflecting surface seen from below uses refraction instead.
DX11/OpenGL water receivers temporarily disable backface culling, then restore
the prior state. WARP tests check depth-dependent fog pixels, dry restoration,
wide/portrait coverage, oxygen/health layout and underside refraction pixels.
Native bubbles use the original model/animation bank; no new artwork is added.
The separately deferred localized underwater brightness behavior 104 remains
unimplemented. See [native recovery](../../Decompile/BehaviorRecovery.md#underwater-oxygen-audio-and-bubbles).

Level-19 graveyard digging keeps the four morphing holes at geometric depth.
Only their ten buried contents use a small, renderer-only 10-DOS-unit material
offset against the uncut terrain. Native reveal timing, collision and saved
positions are unchanged. The deeper key (slot 86) receives a 20-DOS-unit
visual lift of its origin to the hole's surface, just 3 DOS units above ground,
not aligning its bounding box above ground. It retains the normal 10-unit
depth offset. The correction is guarded by the original
level, slots and model poses, and remains after the native behaviors clear.

## CPU profiling

The game exposes `g_profilingStats` alongside the renderer's existing visibility
and rendering timings. Inspect it in the debugger; durations are **microseconds**:

* `m_duration_game`: time spent inside the current frame's `GameContext::UpdateApplication`,
  including page input, optional gameplay ticks and synchronous callbacks.
* `m_max_duration_game`: largest recorded application-update duration since startup or `ResetMax()`.

The scope excludes input polling, `Scene::Update`, post-tick `SyncGameObjects`,
rendering and swap-chain presentation. A catch-up call can simulate several native
ticks; the measurement is the whole call, not a per-native-tick average.
Existing visibility/rendering timings share the same stats object.

## Audio and asset loading

The host installs an XAudio2-backed `AudioPlayer` through GameCore's existing
`AudioHandler` interface. GameCore alone resolves `S_TAB.PRB`, draws random
sample variants, computes volume and admits sounds to the four native channels.
The backend receives a **one-based sample index**, zero-based channel and
volume 0..255; it does not interpret sound-effect IDs or use an RNG.
The supplied volume is a fixed linear gain (`volume / 255`) for the entire sample;
moving the listener does not change an already-playing sample's volume.

Environmental ambient audio uses a separate, infinitely looping XAudio2 voice,
not one of the four effect channels. GameCore reads `LEVELS.INF` byte 100 and
chooses the original indoor, rain, forest, morning/crows or burning-forest recipe.
It owns all random placement/weight decisions; `AudioPlayer` owns the PCM.
The creation API allocates 1,800,000 mono frames (bytes), copies the base sounds,
blends overlays with `(existing*weight + source*(255-weight)) >> 8`, and finalizes
the actual loop length separately. Silence gaps are initialized to 128.
Generation uses the same prepared/faded samples as effects, without changing
the entire-file PCM policy below; it is not claimed to be DOS-byte-identical.
Music/cutscene selectors 100..150 are explicitly unsupported.
Positional `AmbientSoundPosition` markers (190) are separate from that loop:
GameCore owns their probability, effect selection, attenuation and per-source
limits, while the existing four-channel effects backend plays them. Tutorial
slots 100/101 request effects 87/88 with probability 9/1000 per enabled update.
Underwater brightness markers (104) have been recovered, but remain disabled
pending renderer lighting integration; no underwater rendering was changed.

All 129 `SAMP\SOUND<n>.SMP` files are `SoundSample` resources loaded and cached
through `AssetManager`. Match the browser's original loader: **the entire file**
is unsigned 8-bit, mono PCM at **11025 Hz**. No bytes are interpreted as a header
or removed, even if leading bytes resemble a frequency or length. XAudio2 handles
resampling to the output device. Playback is centered mono; music WAV files and
additional spatialization are not implemented.

At load time, a separate playback buffer receives short linear fade-in and fade-out
envelopes around unsigned PCM silence (128), reducing clicks at both sample ends. The raw
buffer and embedded files remain byte-exact; no leading bytes are removed.
`AssetSettings::Instance().soundFadeInMilliseconds` and `soundFadeOutMilliseconds`
configure the durations independently (both default to **5 ms**, **0** disables
that fade). Set them before loading sound assets;
already-cached resources retain their prepared buffers. The fade is clamped to
the sample length and does not add a playback delay or change sample length.
Overlapping fades use the lower gain, applied once to raw PCM, so even short
samples start and end at silence. Negative/nonfinite durations
are rejected. Water-drop variants 5 and 38 both have strong six-byte onset
transients; tests verify the default fade reduces these to at most 12 PCM units
from silence, versus up to 128 in the originals.

`BuiltInSAMP.cpp` embeds those samples and `SAMP\S_TAB.PRB`, so no external sample
directory is needed. To regenerate from the repository root, build
`GenerateBuiltInCpps`, then run:

```powershell
.\Source\NewRenderer\GenerateBuiltInCpps\x64\Debug\GenerateBuiltInCpps.exe --samples `
  Data\SourceAssets\Original\SAMP `
  Source\NewRenderer\SharedSource\IO\builtin\BuiltInSAMP.cpp
```

The backend retains shared sample resources until its voices are destroyed.
Level changes and shutdown stop all sounds and clear core channel ownership.
Because XAudio2 stop/flush is asynchronous, `StopAllSamples` destroys the source
voices synchronously; subsequent playback recreates only the channels it needs.
The output voice/engine remain alive. Initialization/API errors are explicit;
audio initialization failures are shown in the startup error dialog.
`StopAllSamples` affects only effects; `StopAmbientPlayback` destroys only the
dedicated looping voice. The game calls both for level changes and shutdown.
Starting a new creation pass also destroys any old ambient voice before its
buffer is replaced. Creation/placement/finalization errors fail level loading
through the existing host error reporting.

Asset loading uses `CO_AWAIT`, which is empty in synchronous builds. The synchronous
core file-loading override uses `FORCE_GET`; `FORCE_WAIT` consumes void results at
startup and existing synchronous host boundaries. Both helpers use `.get()` in
async builds so exceptions are not discarded. No per-call `D_ASYNC` branches are
needed. To build this game or its audio tests in async mode, pass
`/p:DesperabisAsyncAssets=true` to MSBuild; the game and BaseLibrary use the same
`D_ASYNC` definition and existing MSVC C++17 `/await` support.

Audio integration tests (require a working Windows audio output device):

```powershell
msbuild Source\NewRenderer\DesperabisGame-DX11\AudioTests.vcxproj /p:Configuration=Debug /p:Platform=x64
.\Source\NewRenderer\DesperabisGame-DX11\x64\Debug\AudioTests\AudioTests.exe Data\SourceAssets\Original\SAMP
```

Repeat with `/p:DesperabisAsyncAssets=true` to exercise async loading. Tests compare
every built-in PCM byte with the original, verify asset caching and invalid-input
errors, exercise all four XAudio2 channels, natural completion, immediate stop/reuse,
resource ownership after cache teardown, core RNG/channel dispatch and await-result/
exception propagation. A volume-meter test checks actual mixed-output gain at
0, 64, 128 and 255 throughout playback and after channel reuse, using a quiet test
tone. Other direct playback checks are muted; the core-dispatch check uses volume 1/255.
Ambient tests verify exact PCM blending and overlap ordering, buffer bounds and
creation-state errors, logical length versus allocation size, actual loop
advancement, independent effect/ambient stops, rebuilding during playback, and
all five core recipes using the original cached sample resources.

## Gameplay integration

### Application flow and inventory

The host forwards F1/F2, UI arrows, Enter and Escape through `GameInput`, but
does not interpret their actions. `UpdateApplication(elapsedSeconds, input)`
runs every frame; GameCore checks shortcuts and dispatches the current page.
It owns the 33 Hz accumulator and discards modal/pause time, including fractional
catch-up. `worldDeltaSeconds` advances scene/free-camera animations and renderer
shader time only during gameplay. Native object ticks and message countdowns
also freeze in inventory/main menu. Keys held across page transitions must be
released before they can affect gameplay again.

The core supplies a 360x240 drawing recipe through `GetApplicationPresentation()`:
layout, labels, resource availability shades, source pulse and item picture
references all originate there. `ApplicationUi` resolves assets and executes
the commands with aspect-preserving canvas scaling/letterboxing. It caches
screen meshes, handles stored bitmap and model pictures separately, and does
not modify shared renderable metadata/materials. No shared renderer API was added.
Model pictures use the supplied fixed pose/depth, not the corner preview's
rotating/bounds-fitting policy.

Inventory supports separate focus/source, complete-record swaps (including
nonweapons in hand slots), self-swap cancellation, Back/Escape, and Use on the
selected medicine. It retains the original potion's final-dose refund and
suppression behavior. Its 512-phase source pulse advances at the port's 33 Hz
UI rate; native wall-clock timing has not been measured.

Inventory uses the original `AMA_ANI.AN2` frames, hand/Back/Use artwork and
chapter-specific `ANIM4.AN2`/`ANIM12.AN2` resource pictures, at their recovered coordinates and natural pixel
sizes. The right hand is mirrored as in the original. Focus, pulse and
unavailable icons use `LEVEL\OPSET10.256`, not RGB-tint approximations.
The health meter retains the original gradient, fill threshold and beveled
palette shading; numbers use the recovered percent glyph and formatting.
Inventory text also preserves native glyph Y offsets, pen-X adjustment and
character advances, so the health caption clears the bar and resource numbers
do not use the wider modern spacing. Main-menu and prompt text are unchanged.
All extra texture variants live in `ApplicationUi`, not shared renderer data.
The focused item's localized name appears in prompt-orange RGB(255,192,128) in the native gap beneath the pockets,
using the recovered collision/name-subtype selector (not its attack ID).
Empty slots, action cells and deliberately unnamed items leave this line blank.
Model projection/centering and the disabled electricity-model tint still use
modern approximations; preview animation remains open.
The crypt main menu offers New Game, Load, Save, Settings and Quit, with Resume
as an additional row above New Game when available. It uses native label placement
without an extra title; the rotating sword moves smoothly between selected rows.
Unavailable actions are greyed out (including Save during cutscenes and Load
without valid saves). Settings is currently a heading with Escape return.
Escape or F1 during gameplay opens the menu. Escape in a story book exits the
whole book rather than turning a page. Menu-to-menu fades affect only foreground
text and cursor, leaving the crypt background visible.
Main-menu rows are vertically centered. New Game matches the original
caption-free layout: three choices at X=75, Y=68/92/116. Save/load headings
share a top margin and their lists are centered below it.
The crypt bitmap is uploaded fully opaque, including palette index zero,
rather than inheriting sprite transparency; fades affect only foreground
content, without relying on a black backing fill.

Fresh normal levels now use native heading zero (`0000:E8D2`), corresponding to
direction `{0,0,100}` rather than the old host's `{-256,0,0}` (a 90-degree
difference). Saved views and recorded cutscene headings remain unchanged.
Architectural VEKT6 cave tiles and VEKT9 animation 3 frames 3/4 use zero sorting
depth-bias scale; adjacent VEKT9 props keep their existing scale.
At model load, individual textured ground quads spanning the full X/Z tile
footprint, within two DOS units of zero and with at most two units of vertical
extent, are flattened to local Y=0 before bounds, normals, physics and GPU
buffers are generated. Puddle vertices and other details keep their authored
heights, including in models with taller details. No ground-tile marker is
stored on Model. Model water receivers use a small 0.5-DOS-unit material depth
offset to prevent coplanar puddle fighting; backing ground, vertex positions
and reflection planes remain unchanged. Grid water quads are unaffected.
Static floor models stay at the grid-floor origin in both fresh and saved
scenes, rather than receiving the generic two-unit decal lift.
VEKT29 animation 2's graveyard paving
uses sorting-bias scale 0.02: its priority-2/3 stones receive 1/1.5 DOS units
of depth clearance while priority-zero backing faces remain unbiased.
Tab is still a development level-switching shortcut.

Headless presentation tests use D3D11 WARP plus the debug layer; no window,
keyboard injection or audio device is needed:

```powershell
msbuild Source\NewRenderer\DesperabisGame-DX11\ApplicationUiTests.vcxproj /p:Configuration=Debug /p:Platform=x64 /nologo
.\Source\NewRenderer\DesperabisGame-DX11\x64\Debug\ApplicationUiTests\ApplicationUiTests.exe
```

Append `--submarine-guide-only` to run just the guide's moving light/corona,
pulse, pause and removal checks.

They render original key/medicine and cheat-weapon pictures at native, wide
and portrait sizes, verify natural-size hand artwork, horizontal mirroring,
palette-state changes, both chapters' resource/model banks, native text metrics,
health-caption separation at all tested aspect ratios, the health meter's bounds, cache stability and
shared-material isolation, and check for D3D11 error/corruption messages.
They also reject undersized constant-buffer warnings. Ordinary DX11 atlas
buffers supply two entries to match the shared vertex shader's flame-frame
addressing; entry 0 contains the ordinary texture and entry 1 is zeroed.
This prevents per-draw warning floods without disabling Debug validation.
An optional output BMP path captures the native-size inventory for inspection:
`ApplicationUiTests.exe <output.bmp>`. Core behavior is covered by CTest's
`application-update` and existing `application-flow`, `game-runtime`,
`weapon-sequences` and `player-health` tests.

An opt-in outdoor profiler uses offscreen hardware rendering at 640x360,
without opening or controlling a game window:

```powershell
.\Source\NewRenderer\DesperabisGame-DX11\x64\Debug\ApplicationUiTests\ApplicationUiTests.exe --profile-outdoors --d3d-debug
.\Source\NewRenderer\DesperabisGame-DX11\x64\Debug\ApplicationUiTests\ApplicationUiTests.exe --profile-outdoors
.\Source\NewRenderer\DesperabisGame-DX11\x64\Release\ApplicationUiTests\ApplicationUiTests.exe --profile-outdoors
```

It profiles original levels 30, 19, 24 and 25 at their starting positions,
looking in four directions. After ten warm-up frames it averages 120 frames,
separating core ticks, geometry/object synchronization, scene updates,
visibility, render submission and GPU completion waits. Compare runs
sequentially; these are diagnostic phase timings, not windowed/vsync FPS.
`--d3d-debug` enables the validation layer and reports its messages; the game
itself continues to enable that layer automatically in Debug.

### World integration

The project links against `Desperabis-GameCore`. `GameAppContext` in
`DesperabisGame-DX11.cpp` derives directly from `Desperabis::GameContext`:

* GameCore is authoritative for level progression. `StartLevel` invokes the host's
  `LoadLevel(request)` hook, which builds the renderer scene for that exact request
  and completes it with owned data. Startup requests level 10; subsequent exits
  and development navigation are decided by GameCore, not renderer scene state.
  GameContext's `LoadLevelGeometry` reads `LEVEL\FELD<n>.256` and builds
  the static collision map from material bytes and embedded original 5x5 wall icons.
  `LoadLevelObjects` reads `LEVEL\OBJPOS<n>.DAT` and decodes the native object array (record `i` -> slot `i + 2`).
  GameCore also reads the level's 124-byte `LEVEL\LEVELS.INF` record for all four
  surface depth/value pairs and repeated-floor height. Water contact previously
  failed mid-tick without this metadata, leaving camera rotation stale.
  These loaders use the app's `LoadFile` override. Malformed files fail loading explicitly.
  The renderer scene does not create game objects itself.
  Core `LevelEnd` contact advances within the current game part; completing a
  part unloads the core world and returns to a non-resumable main menu.
  Old effects/ambient stop at request time, loading errors are explicit, and
  transition frames do not simulate the new scene with old-frame delta/ticks.
  Renderables and the health bar synchronize after core completion.
* GameCore schedules game ticks (33 Hz, as in the original game).
  Changed slots update their `RenderableInstance` via `Level::ApplyRenderProperties`.
* The camera comes from `GameContext::GetPlayerCamera()`: eye position via `Level::DespToPos`, with no extra offset,
  forward = normalize(-dir.x, dir.y + (110-lookHeight)*horizontalLength/100, dir.z);
  a zero direction keeps the previous orientation. `lookHeight` is the core's native
  screen horizon, shared with weapon aiming. Converting its displacement into
  rotational perspective pitch is a modern host approximation; the original shifted
  the screen horizon rather than rotating a 3D camera.
* GameCore selects the exact `0xE1` marker in FELD's wall-texture plane and computes native eye Y as
  terrain height plus 45. It does not use the renderer's approximate start position. Its collision
  mask is 3, horizontal radius 15, and normal vertical radius 23, matching original save records. At normal
  standing eye height 45, the object center is 20 above terrain, not 33 as with the former placeholder radius.
  `InitializeLevelPlayerSpawn` selects position; the host supplies only direction. GameContext initializes
  the player record and performs eye/center conversion during level completion. Recovery tests can
  supply `LevelLoadData::playerSpawn`; normal play always uses the native map marker.
* `LevelStartOverride` is a one-shot player-contact behavior. The original cave object moves the player
  above the floor, consumes itself, and lets normal gravity begin the drop; no Enter press is needed.
* Jump/crouch use the recovered 45/28 body heights, changing collision radius and camera height.
  Low rooms cancel ascent and force crouching. Water contact also forces crouching; submersion
  is detected separately. Underwater play remains bottom walking/crouching;
  oxygen and other underwater effects remain deferred, not free-swimming controls.
* Walking now uses native steep-slope correction, bobbing and collision-47 bridge support.
  Planks remain walkable before Lentils reveal them; activated drawbridges become walkable
  once fully opened. Footsteps follow native movement cadence and landing events, select
  floor/bridge-specific sounds, and are suppressed underwater. They share the existing
  effect channels with a two-instance limit and use load-time sample fades.
* Teleporters support Enter-to-unlock/open/use, native automatic-contact gates,
  destination eye height/heading and departure cooldown. Ladder behaviors 75/133
  and behavior 184's wall-bypass volume are implemented. The special vertical
  mode belongs to activated ladders, not water. Vehicle controllers, several
  contact hazards and teleporter-specific DOS render-table/lighting effects
  remain incomplete; behavior 178's suspected foil viewport effect is unproven.
* Awake skeletons use recovered pursuit, wall avoidance, attacks and fixed-point player-life damage.
  Indoor bats use recovered flight, wall lookahead, ceiling roosting/waking,
  wing animation, positional sound and weapon-hit falling/corpse states.
  Ordinary mummies use recovered pursuit, alternating movement, contact damage,
  packed walk/attack animation-bank blending, staged collapse and smoke/despawn.
  Final-level mummy guards count down player overlap, then open and clear collision.
  Originally paused mummies retain their native health/state >1000 gate until
  an activation volume wakes them. Level 12's invisible trigger now activates
  its three group-1 mummies automatically on player overlap.
  Large spiders (including white ceiling spiders), harvestmen, devils and gorillas
  now use their native object-local movement/attack/death states. Spider spit uses
  the original model's second animation bank, half-rate gravity and a dissolving
  impact puddle; no substitute texture or global enemy state is needed.
  Gorillas share mummy packed walk/attack-bank blending but leave permanent corpses.
  Disappearance display modes 30..35 are forwarded, but their original shading
  is not yet reproduced by the renderer's generic 30..37 handling.
  Skeleton death creates moving body parts and a pickable sword. `WeaponDamageCollider` (2)
  now resolves hits through the complete shared damage/activation dispatcher, reusing the contact
  as `DriftingParticle` (18) for native impact categories. Ordinary switches activate non-door
  targets too. Dagger/sword input, equip/holster, swing/recovery and contact creation are now
  driven by GameCore. A dagger hits immediately; a sword hits after its wind-up. Held attack
  repeats after recovery. Eligible hand slot 2 takes priority over slot 1; weapon-number
  selection moves the requested weapon into slot 2. Crossbow, fireball, stone,
  electricity, shovel and scythe attacks are also driven by GameCore, as are
  Lentils throws and bear-trap/metal-pole placement. Scythe hits deform hedges
  and clear their blocking map pixels; Lentils reveal individual invisible bridge
  pieces; player support is independent of their visibility.
  Other placeable tools, extra item IDs 9/23 (bucket and foil),
  and remaining dormant-object activation drivers are still incomplete;
  unsupported placement leaves the item intact. Enter remains interaction.
  The host supplies stone sprite-bottom metadata from loaded level assets and
  presents fireballs using the ten original `ANIMS\SCHUSS1.AN2` images.
  Terrain-impact breakup flames now use recovered `BouncingObject` physics,
  size flicker and dynamic light, then `FadingParticle` opacity on settling.
  Their sprite bounds and images come from the level-mapped common animation bank.
  The sample does not yet draw a held-weapon overlay, but world hits/particles are active.
  Player-life depletion installs the core death state and disables normal keyboard movement,
  but the death camera and restart/menu presentation are not yet available.
* The selected pickable contact has a bottom-right preview above the health bar.
  Selection follows `playerCollisionSlot`; inactive/non-pickable contacts, death
  and free-camera mode hide it. Collectibles that do not require a pickup flag
  (poison, medicine, gold and maps) are included. Picking an item up removes its
  preview immediately, without retaining its world slot or changing gameplay.
  3D items share the world's assets/materials but use a separate instance, a
  sphere-fitted orthographic camera and a slow independent rotation with a fixed
  camera-space tilt of about 17 degrees to show their depth. Sprites
  remain flat, preserving their aspect ratio and atlas mapping.
  Models consisting of one billboard (such as the small key) use that same
  bitmap-fitting path instead of their conservative world-culling sphere,
  so their pictures occupy comparable space without changing world bounds.
  The preview detects these on demand from the existing geometry counts
  (one anchor position, one polygon, one two-triangle draw call, no submodels);
  no extra flag is stored on the shared renderable.
  Bitmap previews fill two-thirds of their available rectangle, centered with
  their aspect ratio preserved; rotating 3D model fitting is unchanged.
  `RendererDX11::SetItemPreview` retains a shared instance and viewport for
  one render. HUD geometry uses the statically dispatched render context, not a
  renderer virtual hook. The pass runs after world transparency, water and
  depth-reading coronas, but before text/health. For 3D previews it clears and
  reuses the main depth buffer (not its color), retaining normal self-occlusion.
  No world-depth consumer may be scheduled after this pass. Copied preview
  materials use full-bright rendering with a neutral white tint, retaining
  original texture/vertex colors and opacity but ignoring world brightness,
  light maps, fog and lights. World instances and shared materials are unchanged.
  Ambient is uploaded normally by `TrackGlobals`; full-bright is an explicit HUD
  policy, not a workaround for missing ambient tracking.
  This is modern presentation, not a reconstruction of native preview timing.
* A full-width health track is anchored to the viewport bottom. The default-empty
  core hook `OnPlayerHealthChanged(previousLife, currentLife)` is overridden to
  update it immediately after actual life changes; no per-frame health polling
  or rounding to whole health points is used. It is also built on level load and
  rebuilt on resize, while health itself persists across ordinary level changes.
  The texture is the original 90x2 `ANIMS\AMA_ANI.AN2` frame `(2,1)` (one-based),
  using the default `BACKGR1.PAL`. Native maximum health is 360, not the texture's
  90-pixel width. Filled width and UVs are cropped by current/max health, so low
  health leaves the red end visible; the empty track stays dark even at zero.
  Height is one quarter of the original texture-aspect height at the current screen width.
  `TextMesh::CreateTexturedQuad` supplies regular textured screen-space triangles
  to the existing text shader, using RGBA sampling rather than the font batches'
  red-channel coverage mode. Atlas scale/bias is baked into the vertices once,
  before the shader samples the shared atlas; no second UV transform is applied.
  Quad UVs are inset to texel centers. The health fill samples only the first
  pixel row of the 90x2 frame, preventing filtering into its different second row.
* Gameplay prompts from the overridable `GameContext::PromptUserMessage` hook are displayed as
  centered light-orange screen text (`RGB(255, 192, 128)`).
  The game loads `ANIMS\SCHRIFT0.AN2`, `SCHRIFT1.AN2`, and `SCHRIFT2.AN2` with the desktop
  sample's grayscale palette, with character mappings keyed by the original DOS bytes.
  Messages retain those bytes through storage and glyph lookup, including German umlauts;
  the original letter banks end in o-umlaut, u-umlaut, a-umlaut order.
  no UTF-8 or Windows code-page conversion is applied.
  `GameAppContext::PromptUserMessage` owns the text and countdown and updates the text mesh directly,
  including tutorial texture-row prompts. Backslashes split independently centered lines at
  20 native pixels; negative durations place the block above the health bar. Long prompts
  scale down to fit the viewport width, including portrait windows.
  Glyph generation interprets DOS byte `0xFB` as dark red (`RGB(128, 0, 0)`) and
  `0xFA` as restoring the caller's color. Controls consume no glyph width; the
  style persists across line breaks but never leaks into another message.
  with no host adapter, forwarded callback or message polling. The core queries the app's active
  state only to gate locked-door feedback. Advanced frame ticks control visibility without an
  additional wall-clock timer or fade. Replacement, refresh, expiration, level changes and viewport
  resizing are reflected by the presenter. Interaction diagnostics still
  appear in the window title; they are separate from native gameplay prompts.

Current assumptions/limitations:

* The host's global `g_cheatMode` defaults to `true`. After every level load it grants missing
  dagger, sword, crossbow, fireball, electricity and stone items using original OBJPOS templates.
  It refills crossbow ammo to 10 arrows, electricity to 360 (100%), and fireballs to 32,767
  (the maximum positive native signed-word charge count, including the item-local counter).
  Existing inventory items are preserved; other weapons remain level-specific.
  Set `g_cheatMode = false` to leave inventory and ammo unchanged on level load.
* FELD geometry up to 50x40 uses the recovered native row placement and outside-file defaults.
  Static collision is built on loading; doors, pillars and wall destruction mutate the same map.
  Core wall/floor-object changes increment `Level::geometryRevision`, but this sample does not
  yet rebuild its cached renderer meshes after those changes. Follow-on target behaviors that
  remain unrecovered still report their own unsupported status.
* The initial player direction is a host choice (OBJPOS has no player record).
* Light sources created for an object are not removed when the object disappears.

# Controls

* `WASD` / arrow keys: move/turn the player (simulated by GameCore)
* `Enter`: interaction key
  (the window title reports the result and selected native slot/type; supports medicine pickup,
  ordinary doors, grouped switches, and ordinary switches linked to damage/activation targets)
* `F1`: open the main menu; arrows/Enter choose Resume or Quit.
* `F2`: open inventory; arrows navigate, Enter selects/moves/swaps.
  Select medicine, then choose Use to consume it; Back or Escape returns to gameplay.
* `Esc`: leave inventory/main menu, not window shutdown. Quit through the main menu
  or use the window close button/Alt+F4.
* `Ctrl` or left mouse: attack with the equipped weapon (normal player camera only)
* `1`..`8`: select dagger, sword, crossbow, fireball, stone, placeable item,
  electricity, or shovel from inventory (normal player camera only)
* `9`: select scythe; `0`: select Lentils from inventory (sample bindings)
  The weapon must be available and its current animation idle; selection uses native holster/draw timing.
* `Space`: jump, or stand up first when crouched (normal player camera only)
* `C`: crouch; release keeps the stance, as in the original. Use `Space` to stand.
* `Page Up` / `Page Down`: look up/down; `Home`: center manual look (sample bindings).
  Look is smoothed and also follows the terrain ahead, affecting arrow launch elevation.
* `F`: toggle free camera (`WASD` move, `Shift` faster, mouse position relative to the window center steers)
* `N`: toggle the player collision cheat (`GameContext::DEBUG_noPlayerCollision`).
  When enabled, player wall collisions and all player damage are suppressed;
  pickups/interactions and healing remain enabled. The HUD shows `Player collision: off/on`.
  The flag defaults to false and persists across level changes. Key repeat is ignored.
* `Tab`: send a development next-level input to GameCore, using DesktopPlayer menu order:
  training `50`, part 1 `30, 31, 32, 33, 36, 34, 35`, then part 2
  `10, 11, 12, 13, 14, 15, 16, 17, 18, 90, 19, 20, 21, 22, 23, 24, 25, 26`.
  Reloads the renderer scene and gameplay state, reapplies the cheat loadout when enabled,
  and resets the camera to the new start. Holding the key does not skip multiple levels.
  Startup is level 10. At a part's final entry (50, 35 or 26), the core returns
  to the main menu instead of crossing into another part or wrapping.
* `Shift+Tab`: ask GameCore to jump to the next game part: training -> part 1 (30) -> part 2 (10).
  From any level within a part, skips its remaining levels. In part 2, stops
  without wrapping and reports that no next game part exists. Key repeat is ignored.
Development shortcuts `F`, `N`, `Tab` and `Shift+Tab` are available only in gameplay.
