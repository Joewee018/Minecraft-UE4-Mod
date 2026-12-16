# Crossover Rebuilt • water and weather preview

Open Play.cmd. Press **Esc → Graphics** for enhanced lighting, dynamic shadows and screen-space reflections. Unreal offers the HDR display switch when supported and reports when unavailable. DX11 does not offer hardware ray tracing. Screen-space reflections can miss offscreen objects.

The new package is in PackageVolume. Set UE-LocalDataCachePath to choose a local cache directory.

 Press F9 to cycle through the modes below. The Unreal console also accepts `crb.Weather 9` for a hurricane and `crb.Weather 0` for automatic weather.

| Number | Mode |
|---|---|
| 0 | Automatic, derived from saved game time, world seed, biome temperature and rain |
| 1–3 | Clear, rain, thunderstorm with lightning |
| 4–7 | Snow, hail, sleet, freezing precipitation |
| 8–9 | Tornado, hurricane |
| 10–11 | Flash flooding, large ocean wave |

## Storm and season controls

Use the Unreal console to type a command. F9 cycles the main weather modes.

* Set **crb.Weather 8** for a tornado. Use **crb.EF 0** through **crb.EF 5** or **crb.EF -1** for automatic selection. Look up toward the positive Minecraft Z direction. The first rotating cloud forms roughly 80 m ahead of the original position on that axis. A rotating cloud develops over the first eight seconds. The funnel lowers in pulses with two brief retreats, reaching the ground at about 96 seconds. It narrows and lifts between 126 and 158 seconds. The demonstration then repeats.
* Set **crb.Weather 9** for a moving hurricane eye. Use **crb.Hurricane 1** through **crb.Hurricane 5** for the wind category. Category 3 is the default.
* Use **crb.Season 1**, **2**, **3** or **4** for spring through winter with automatic weather. **crb.Season 0** restores the 28-game-day temperature cycle. Biome temperature and daylight also affect thaw. Forced snow sets cold air and forced clear weather warms the air for testing.
* Set **crb.Weather 4** for snowfall. Then choose **crb.Snow 1** for dry powder, **crb.Snow 2** for wet snow or **crb.Snow 3** for snow with a refrozen crust. **crb.Snow 0** uses seasonal temperature with forced snow capped at -1 °C. **crb.Weather 6** gives sleet. **crb.Weather 7** gives freezing rain and a surface glaze. **crb.Weather 1** gives clear weather and thaw. Let each run for several seconds. A change of preset does not instantly erase the previous surface. Try **crb.Weather 2** on level ground to see puddles spread. Visible fractional coverage is temporary and works on exposed full blocks throughout the streamed window (2–8 chunks of radius, from the Minecraft render-distance setting). Liquid depth and snowpack use accelerated game rates. Grounded players slow as packed depth increases. Flying and spectator players are exempt.

**Use a disposable test world for terrain changes.** The default leaves block changes disabled. In a project dev world, `crb.StormDamage 1` allows snow and ice placement, permanent water sources, bank erosion and wind damage to leaves and logs, including player builds. Turn it off with `crb.StormDamage 0`. Turning it off does not undo edits. Wind can move exposed entities even with edits off. Mode 10 needs suitable low terrain or a shoreline. It will not fill an empty flat field. Mode 11 needs ocean water. The water test fixture uses the ocean shader in a small pool.

## How it works

* Minecraft supplies wet cells, heights, adjacent solids, flow, biome and depths. Unreal builds the surface and draws waves, shore foam, wake foam, splash sprites, animated normals and sky reflections. The material requests screen space reflections. Reflections outside the camera view use an approximate sky. Common water, bubble and fishing wake particles are filtered from the bridge.
* The moving 24 m square interaction grid integrates disturbances at 60 Hz from up to 96 nearby entity boxes. Boats have an approximate draft. Standard drop entities and mobs use the same path. Custom render-only objects and every mod are not covered. Lakes, rivers and oceans share the solver with different wave amplitudes. Cascades still follow voxel boundaries.
* The bridge still controls swimming, buoyancy, block flow and flooded cells. Visual wave heights do not move the Java collision surface. Rain impacts and returning splash drops perturb the near-field grid. Additional rain rings and wind waves are shader effects. Entity velocity drives bow waves and ballistic spray. With permanent changes enabled, newly placed snow layers can thicken and melt while tracked in the current world session. Melt contributes to runoff. Snow tracking ends on restart, so previously placed layers may persist. The flood model adds sources near banks and depressions and relies on game flow. It does not conserve a watershed's water volume or simulate recession.
* A separate world-space cloud volume samples animated 3D noise at the dimension cloud height. Sun and moon discs follow the day cycle. A single directional light alternates between them. Automatic weather is repeatable from saved inputs. Forced modes are local previews. Storm rendering and impacts are centered around the active client. No global storm object database, atmospheric gas solver, real-time forecasts or validated disaster simulation is included.

## Physical references

[Standard gravity from NIST](https://physics.nist.gov/cgi-bin/cuu/Value?gn=) supplies 9.80665 m/s². [University of Hawaii surface gravity waves](https://uhslc.soest.hawaii.edu/ocn620/lectures/surface-gravity-waves-1.html) describes the finite-depth dispersion relation used for wave speed. The local model uses a 4 m reference wavelength. The ocean shader combines two directions and a 12 m primary wavelength.

[NOAA lunar day](https://oceanservice.noaa.gov/education/tutorial_tides/tides05_lunarday.html) informs the 44,700 second semidiurnal cycle. The 16 cm amplitude is illustrative. [NHC wind scale](https://www.nhc.noaa.gov/aboutsshws.php?unit=m) informs the synthetic hurricane peak of 54 m/s at category 3. Storm dimensions, timing and damage rates are scaled for gameplay. The surge preset is a traveling crest, not a tsunami model.


The [National Weather Service Enhanced Fujita scale](https://www.weather.gov/oun/efscale) uses damage indicators to estimate gusts. The six game presets use representative gusts of 75, 98, 123, 150, 183 and 215 mph. These are selectable visual and physics inputs. They do not rate simulated damage. The hurricane presets use 38, 46, 54, 64 and 76 m/s. Storm paths, funnel evolution and the cloud density field are procedural.

## Rendering and weather behavior

A quarter-metre near grid and metre-scale distant grid shares vertices across adjacent exposed columns at the same elevation. It interpolates snow, ice and water independently. Soft coverage masks, drifts, grain, crust highlights and player compression affect the rendered surface. Elevation changes still follow the underlying blocks. Existing Minecraft snow and terrain may remain visible. It is a nearby rendering effect with a bounded in-memory cache. Leaving a world or moving far enough can clear the visual history. Physical snow layers and ice blocks require the terrain option. They remain discrete. Fine-grained slip, tyre tracks and individual footprints are not simulated.

Automatic weather uses moving zones and a world-time clock. Cloud drift and wind shear evolve over time. Tornadoes build a rotating cloud base, a descending condensation funnel and, on touchdown, a rotating debris skirt. EF grades use the same development timeline with different wind and width. Forced storms begin in the positive Z direction. They do not stay attached to the camera. Storm centers use simplified terrain height, so funnels may intersect uneven ground. The weather does not download observations from real locations.

The climate test samples simulated storm ages of 8, 57 and 108 seconds for each EF preset. The winter tests clear the local visual cache between presets to compare deposition and thaw. The climate suite is designed for disposable test worlds.

The storm shader integrates the rotating condensation column inside the world cloud volume. It shares a moving center with the storm ceiling and a separate near-ground debris effect. The lowering and partial retreats are inspired by [National Geographic's tornado footage](https://www.youtube.com/watch?v=7KDz6dGQ5RE). A visible funnel is an artistic proxy for condensation. The game does not solve a three-dimensional atmospheric pressure field.

## Voxel water and snow

I used [Minetest dynamic_liquid](https://github.com/minetest-mods/dynamic_liquid) as a design reference for gravity and lateral exchange. This solver uses fractional mass, head and face momentum on a moving 32³ grid with a 40 Hz step. A closed-domain test in Tools/WaterCheck.cpp checks conservation, downward flow, equalization and an isolated cell. The gameplay domain uses exposed wet cells sent by Minecraft. Its boundary and source reservoirs can add or remove water. It cannot independently flood dry blocks. The nearest boat has a hull mask. Unreal samples the wave slope across each nearby hull, combining the rendered wave train and local disturbances with voxel currents and wind. The bridge pushes empty boats on the server and ridden boats on the controlling client. Minecraft handles collisions, base buoyancy and steering. Heave and tilt are visual, limited for comfort, and do not tilt the hitbox or camera. Loads expire after seven server ticks. This operates on up to 16 wet boats within 14 blocks in local project worlds.

Snow uses packed 10 cm vertical cells with fractional coverage at the top. Weather adds mass, steep drifts slump, stepping compresses and displaces snow, and warming transfers meltwater into the surface layer. A temporary movement modifier applies in local project worlds. These columns only describe the upper exposed surface. They do not support snow caves. Tile streaming and staggered distant updates can leave temporary gaps. Weather uses procedural moving cells and an approximate updraft, with a scripted growth curve for condensation. It is not an atmospheric forecasting model.


## Dropping items and water

With the Unreal game focused, press **Q** to drop one held item or **Ctrl+Q** for the stack. **G** and **Ctrl+G** are alternatives when Elden Combat reserves Q. Dropping is disabled in menus and Zombies mode.

Dropped items share up to 48 nearby water samples with boats. Unreal returns wave slopes, surface height and current to the integrated server. Item volume grows with stack count up to a cap and affects displacement. Impact speed and estimated mass drive spray and foam. The bridge uses material names, tags and item categories to estimate density. Wood generally floats and metal sinks. No mod-specific weight database is required, and some custom items may get the fallback density. Buoyancy is local to the player and vanilla item behavior resumes outside the simulation area.

Dynamic shadows use the directional light with four cascades and contact shadows. Screen-space water reflections use filtered highlights and variable roughness. Try disabling reflections first if the frame rate drops.


## Aurora

Look up on a clear night. The sky shader uses two moving folded curtains with fine vertical strands, green and cyan cores, violet borders and a slow brightness pulse. The same function shades the reflected sky using the water normal. The effect fades in twilight, through cloud and in strong storms. Use F9 for clear conditions. This artistic effect appears on clear nights in all overworld biomes. No hardware ray tracing or external shader pack is needed.

The normal Play launcher creates a fresh development world. Resume-032008.cmd loads the saved session from before the item update if it is still present.


## Flying through clouds

At the dimension cloud height, Unreal transports vapour, condensed water and vertical velocity through a 40 x 40 x 16 grid around the player. Horizontal cells span 16 metres and vertical cells span 5 metres. Local wind, shear and storm rotation move the air. Moisture condenses above a height-dependent threshold and evaporates as air dries. The model uses prescribed horizontal winds and approximate buoyancy. It has no pressure solve or measured atmospheric profile. The grid follows the player, blends into procedural distant clouds and resets on large jumps. It is transient.

The renderer uses centered samples with shorter steps near the camera, anchors steps to the camera instead of the cloud boundary and filters distant detail. This reduces the horizontal slices visible in flight. Some grain and soft edges remain possible. Tools/VaporCheck.cpp checks phase exchange, wind response, moisture response and moving grid stability.

The new sky controller coordinates exposure, light and changing cloud cover. The design draws on the sky and weather managers in [DynamicWeather](https://github.com/DanialKama/DynamicWeather). The cloud shader interpolates between simulation steps to smooth movement.

## Portal effects

Light a completed obsidian frame and watch violet filaments climb in front of and behind the rippling opening. The thrown Eye and each socket Eye use a spherical mesh. Unreal draws the frame with an empty socket and seats the sphere at the center of the old insert. The eye stretches slightly on descent, compresses at contact and settles through two smaller rebounds. The shader widens the sphere as it compresses to keep its volume constant. The landing motion stops while blinking and gaze tracking continue. Minecraft keeps the occupied frame state and original model. The iris follows the camera with a short delay, the lids blink independently and the cornea catches a moving highlight.

When Minecraft activates the End portal, twelve staggered arcs converge above the frame. Three violet rings rise around a narrow beam, then collapse into the opening. A low teal veil remains along its edges. The portal shows a moving dark core that bends starlight. Foreground motes and planets shift as you move. Both openings briefly darken and flash at the rim without pausing gameplay.

Unreal filters vanilla portal sprites and hides other Minecraft particles very close to the apertures and Eyes. This can also hide unrelated particles in that small region. The effect does not change the Minecraft window.

Minecraft controls collision and travel timing. Previously open portals normally load at full brightness. The renderer assumes rectangular apertures, tracks up to 48 nearby effects and limits dynamic portal lights to five. Custom shapes and portal blocks from other mods are outside this implementation.

## Walking through a portal

The Nether frame develops luminous seams on both faces. Inside 6.5 blocks the membrane ripples toward the player and blends colors from the selected item, offhand and four armor slots. Gold adds amber, diamond and ice add cyan, netherite adds crimson, iron adds silver, and emerald and Ender items add green. Other identifiers including modded items get a stable tint. The selected item has the strongest individual influence.

The approach gradually shades the edges of the view. Backing away cancels it. A confirmed dimension change near a known portal starts a 5.6 second sequence. Both shots use a first-person view without a cinematic player model. The Nether frame rushes past the viewer into a tunnel of incandescent glass and ash. The End shows a warped disk of light with curved trails that unwind as the camera passes through. The destination appears from the center of the effect. The trails use [Effekseer’s ribbon renderer](https://effekseer.github.io/Help_Tool/en/ToolReference/rendererRibbon.html) as a design reference. The effects use Unreal shaders and require no additional runtime.

The HUD hides during travel. Opening a menu or taking damage interrupts the sequence. Minecraft keeps running. Your regular camera and held items become visible again as the destination comes into view.

## Death and return

Press **M** or open **Esc > Mods** and select **Death and respawn animations**. It starts on and saves your choice locally. Turning it off centers the death menu and skips the cinematic camera, explosion separation, embers and rising sequence. Surviving a heavy hit can still trigger a fall. Press **F5** or **V** to cycle through perspectives.

The death screen retains the cause of death, Respawn and Quit controls. The return effect begins when Minecraft confirms that the player is alive again. Inventory, location and game rules stay under Minecraft control.

The default player uses the current skin on a six-part physical rig. A hit of at least six health points or damaging high-speed knockback can trigger a fall. Joints constrain the arms, legs and head while gravity and ground contact move the pieces. A confirmed explosion death releases the joints. After a surviving hit or server respawn, a staged recovery lifts the head, brings the arms forward and returns to normal movement.

Terrain contact samples supporting blocks, so steep edges, walls and partial blocks can still clip. The rig uses the base skin without armor or held equipment. Separate character and camera mods keep their own animation systems.

## End Crystal

Placed End Crystals use an Unreal mesh with a floating cut-glass shell, pulsing ruby core, two rotating square frames and eight orbiting fragments. A base appears for crystals that request one. Explicit beam targets stay anchored while the core floats. Surface lighting and screen-space reflections supplement shader-based glints. Reflections depend on what the camera can see.

The bridge sends up to 24 combined crystal and thrown Eye entries within the shared effects budget. Crystals beyond 160 blocks are omitted. Animation updates slow down beyond 25 blocks. Minecraft controls hit detection, healing and explosions.
