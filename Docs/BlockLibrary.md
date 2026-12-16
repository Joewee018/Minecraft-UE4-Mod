# Block library · 01–50, 201–250 and 301–350

Close other Crossover game windows, run Play.cmd, then press F4 in the disposable superflat world and choose **Block library - 01 to 50**. Close the menu. Look toward positive Z. The first row goes from grass on the left to mud on the right. Walk forward five blocks between rows. Climb the slab steps onto the raised viewing strips. The centre stands are at X = 0. The first row is at Z = 3, the last at 48. Tools occupy slots 2 through 6. Slots and time are restored when you turn off the fixture. Drops and player changes can survive toggling. Use a new disposable world for a clean display.

## Second display

Choose **Block library - 201 to 250** under F4 to switch to the second collection. It follows the same five-column layout. Tools/TestUnreal.ps1 -Suite art2 photographs these in local order 01 through 50. Output gallery filenames use the reference numbers. The second gallery uses the same snow and ice models as the first via registry lookup.

207 and 222 are reference concepts. On the test pedestals, budding amethyst and stripped bamboo provide their Minecraft behavior. The water cauldron is full. Sand supports cactus. Containers and stations retain their underlying Minecraft interactions. The Blender display meshes are static previews, so they do not reproduce all moving parts, contents, orientation or powered states. Some active states switch to the bridge model. Standard functional blocks away from the display plinths retain the bridge visuals. The art-only geometry does not change hitboxes.

## Third display

Choose **Block library - 301 to 350** for 50 new registry names. Numbers 301–350 are local catalog labels. Ores and amethyst are first, followed by masonry, marine blocks, quartz, Nether stone and copper. Run Tools/TestUnreal.ps1 -Suite art3 to visit the full display.

The lode generator clips the host rock and mineral polygons against a warped spatial field. Adjacent block faces sample common coordinates so veins cross corners. Only the exterior is meshed. The interior is not destructible in layers. The carved pumpkin uses a second recessed shell, the pumpkin stem uses tapered segments and the sticky piston shows a static shaft and head. For extended pistons, the Minecraft bridge takes over.

## Source and ownership

* The Minecraft server places the display blocks and owns collision, tool speed, hardness, gravity, drops and placement. The bridge forwards local mining progress and predicted destroy events. All extra geometry, surfaces, cracks and debris render in Unreal.
* Tools/Library.py builds one editable Blender mesh per entry in Unreal/Content/Lapidary/blocks.txt. Set CRB_BLEND to your preferred output path before running Blender in background factory mode with --python Tools/Library.py. Run python Tools/CheckLibrary.py to validate the binary against the fixture.
* blocks.bin stores little-endian triangle counts followed by three XYZ floats per corner in centimetres and RGB plus roughness bytes per triangle. The cooked game reads this file once. Restart to load changes.
* Unreal/Source/CrossoverRebuilt/Lapidary.inl handles loading, fracture messages and visual fragment dynamics. CrbWorld.cpp selects isolated models and uploads geometry. The original full collision volume is unchanged. Close-fitting block sides or tops and saturated mesh sections fall back to the terrain renderer to limit cost. The bottoms can touch a stand. Vertical cut logs are the intended display orientation.
* The material graph uses UV3.x for block identity (60 through 209) and UV3.y for finish. CreateAssets.py embeds Hollow.ush, Lapidary.ush and Relief.ush into both block materials. Set CRB_ART_ONLY=1 for the material-only Unreal Python commandlet and recook. Geometry and surface shading are procedural. Ice uses translucency, specular response and a sky approximation.
* Tools/TestUnreal.ps1 -Suite art uses the disposable server to inspect all 50 positions, capture rows and individual blocks, then mine the first specimen. State checks do not independently prove art quality. Inspect the captures and check the game log for the Blender model count.

Keep registry order synchronized across the list, Blender palette, shader and fixture. Treat the face chips as decorative. They bounce against Minecraft terrain without changing gameplay or creating collectible entities.

## Bushes 38–45

The eight foliage meshes have open interiors. Folded leaves and small branches cast shadows through the terrain mesh. Use Dynamic Shadows in the Unreal graphics settings. The grass world still uses Minecraft skylight for ambient fill. This does not change Minecraft light propagation.

Run python Tools/CheckCanopy.py to measure the open fraction as a percentage of 160 by 160 parallel rays across the central 80 cm. The sun_45 projection uses a 45 degree diagonal. These measurements describe geometry and exclude wind displacement, shadow filtering, and ambient lighting. Results are not a photometric brightness reading. For a side view with open sky, stand at the end of a display row and look through the outer specimen.

## Rendering regression test

The art, art2 and art3 suites need Python with Pillow. Each checks all 50 close views and 10 wide views for missing captures and sky-colored holes below the horizon on the superflat fixture. Run python Tools/CheckGallery.py followed by a raw report directory to repeat the check. This only tests the fixed camera paths and daytime palette. Inspect flagged images for blue materials before attributing failures to rendering.

## Workstations

Inspect 234 and 235 at the end of row seven, 239 in row eight, and 250 at the right end of row ten. The unextended sticky piston follows all six Minecraft facing states. The furnace follows its horizontal facing. Extended pistons and lit furnaces use the existing Minecraft geometry path.

The book on 239 is part of the Blender mesh. The Unreal vertex shader uses local centimetres in UV2 and finish numbers 69 through 73 for lift, tilt and rotation. Finish 73 marks the segmented page that turns around the spine. The motion loops in Unreal and the Blender file contains the rest pose. This is a visual effect and leaves the enchanting interaction unchanged.
