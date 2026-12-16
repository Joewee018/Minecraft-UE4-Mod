# The enchanting table

Use the table in the world. Place an enchantable item in the left socket and lapis in the right. Hover over a clue to inspect the effect. Click an available row once to buy it. The level at the right is the minimum required level. In Survival, the three rows spend one, two or three levels and the same number of lapis. Minecraft determines the clues, hidden results, compatibility, seed and item data. Treasure-only effects such as Mending are never added to the ordinary selection pool.

The current room rule requires 15 valid shelves for every purchase. The incomplete-room message is shown even if Minecraft has lower-level offers. Leave the intervening spaces clear. The server recomputes its bookshelf mask while the table is open and before allowing a payment, including one submitted by a vanilla menu packet. Moving an item remains possible with fewer shelves.

The player and book use live Minecraft models rendered into textures. Unreal controls gaze, inspection, recoil, page timing, cinematic sequencing, procedural sound and compositing. The preview equips only a render proxy. Select Motion or Flash below the frame to toggle an accessibility preference. Skip ends playback and has no effect on payments.

## Enchanting armor you are wearing

The first visit opens a three-step guide. Choose Next to follow each highlight, Skip guide to dismiss it or Help to replay it later. The preference belongs to the local Unreal profile.

1. Leave the item socket and cursor empty. With 15 valid shelves, double-click an unenchanted helmet, chestplate, leggings or boots on your character.
2. Choose Yes to see the offers. Supply lapis in the right socket. Previewing the item costs nothing.
3. Choose one available offer. The server verifies the piece is still the one you selected, applies the result in place and leaves the armor equipped. Light follows the selected part of the portrait.

## Portrait lighting

The book has its own 320 × 224 render target. The 512 × 640 portrait carries the main-hand grip coordinates in the RGB channels of two transparent guard pixels. The client and Unreal must preserve these pixels when encoding and reading the PNG. Capturing the pose and grip together avoids applying a more recent pose to an older image. If the markers are absent, the effect uses a fixed fallback. Armor and books have separate anchors.

Each ordinary cast sends small lights from the page toward the equipment. The local highlight samples the visible portrait and its edges at quarter resolution. The forbidden discovery uses rotating, noise-textured ash and a brief warm reflection. Its message temporarily replaces the offer rows. Skip, the two slots, the live book and the character keep their own space.

CrbIncense.h implements the native Unreal particle pass for the portrait. Five streams of 3D samples coil into a moving current. A depth test against the portrait silhouette masks rear strands, and a separate extinction buffer, light accumulation and blur create the translucent smoke and luminous core. A single reusable 480 × 300 texture carries the effect to Canvas while it is visible. Reduced motion bypasses the pass. Outside the menu compositor, the existing world-space point light follows the same casting and discovery clock without allocating new light actors. This is screen-space lighting. The simulation has no mesh depth or ray-traced reflections in the inventory. The light sprites use translucent blending so fully transparent corners stay clear.

## Server authority

The Fabric bridge must run on the server and client. Client purchases identify a menu, its revision and one option. A new revision supersedes stale submissions. A successful result has a unique presentation ID. Only a paid Survival tier-three enchant with 15 shelves, level 30 required and an actual three-level and three-lapis debit can roll for discovery. The original enchanted stack stays in its slot.

The overworld's data/crb_oaths.dat contains a UUID map shared across dimensions. The integrated development owner has a saved identity mapping because development profiles change names between launches. Guests use their individual UUIDs. Discovery unlocks a dormant entry in the player's inventory. No inventory item stores this progression. Each eligible purchase has a 1 in 10 discovery chance.

## The Ash Keeper

After discovery, keep the table open for up to five seconds. Veyr, the Ash Keeper, looks for standing room three to seven blocks from the table. A nearby keeper is reused. Close the menu and interact with him, then return with an amethyst shard in your main hand and interact again. This short introductory lesson spends one shard, awakens the ring and equips it. Click the ring in your inventory to take it off or put it back on. It is a permanent character unlock.

After awakening, enchanting eligible armor, swords and digging tools in Survival has a 25% starting chance to bind a gift to the result. Each failure adds 10 percentage points up to 80%. A success resets that chance. With the ring equipped, wear bound armor for Resistance or hold a bound sword for Speed or a bound tool for Haste. The server refreshes these effects once a second. They can linger for up to three seconds.

Veyr uses the existing robed Illusioner model and a blaze rod. The lesson is a prototype for a longer quest line. The laboratory can simulate discovery for visuals without unlocking a gift.

## Developer laboratory

Use a dedicated disposable superflat checkout. Set CRB_TEST_RITUAL to 1 before starting Minecraft and run Tools/TestUnreal.ps1 -Suite ritual. The suite opens a real table, obstructs and restores the shelf path, attempts a blocked purchase, and submits a maximum-tier purchase twice. The suite also measures live portrait and book updates during the reveal, tests the guide and helmet target, pays for a worn helmet, stages the keeper lesson and toggles the ring. Reports include stills, timing, build hashes and individual checks. The developer fixture contains a partial installation at x=-5 and a full installation at x=5, both at z=6. The debug fixture appears only with the flag in a disposable world. Next cycles through profiles, Preview repeats the current effect, and Oath plays a cosmetic sequence without granting progression.

Bridge tests in OathTest exercise eligibility, a seeded million-roll trial and a two-ID NBT round trip. A multi-client play session and a full dedicated-server restart are separate integration checks. The effects use the existing Unreal Canvas, native texture and light facilities. The build does not contain authored Niagara systems.

## Portal effects

In an integrated Overworld save, approach a Nether or End portal within 18 blocks. For the nearest gate the bridge asks the server for actual block states from a 64 by 64 by 64 region. The server loads up to two target chunks concurrently and releases the preview tickets after sampling. On first approach this can generate real chunks in the save. The bridge samples the volume again after 12 seconds while you stay nearby.

The Nether view uses the nearest existing linked portal around the scaled center. Before a link exists, it looks for a clear vantage in the actual terrain around those coordinates. The game may place a new exit elsewhere when you travel. The End looks from near the arrival platform toward the central island. The view is a terrain preview. The shader traces the actual blocks using their map colors and light emission, with its own atmospheric lighting, fire and ash. It omits mobs, block entities, sub-block geometry and resource-pack surface textures. Lighting, inventory, equipment and dimension changes continue to be controlled by the game.

No destination data is requested from remote multiplayer worlds. While data is loading or unavailable, or when viewing return gates, the portal shows only its atmospheric effect. The material uses no substitute landscape or background image.

The opening keeps a 36 by 36 mesh grid anchored to its rim. The shader bends the Nether surface in two crossing vertical waves and sends concentric ripples across the End. Up to 36 translucent smoke plumes drift in world space around each nearby opening.

An opening pulls the strands inward before releasing short streaks into the air. Sustained ribbons climb the Nether frame and circle above the End. The particle geometry fades out between 8.6 and 12.5 blocks from the camera.

The test moves the camera sideways by 77 cm, then restores the original position. Compare nether, nether-drift and nether-return, then cosmos, end-drift and end-return. The suite simulates the dimension acknowledgement only in the disposable fixture.

The surface shader lives in Unreal/Scripts/Gate.ush. Rebuild the material with Unreal/Scripts/BuildClimate.py and recook after changing shader source. The close-range mesh pass lives in CrbGates.h. Run Tools/TestUnreal.ps1 -Suite gates in a disposable world for the portal checks.

## Portal motion references

I used YouTube storyboard samples to study the following motion cues. The game draws its own effects. No footage, stills, audio or external VFX assets from these videos ship in the project.

* [Blink Portal, Module B](https://www.youtube.com/watch?v=gOcFS1lmGfo&t=7s) shows a bright, broken edge with spill near the ground. In Woodland, two turbulent bands of different thicknesses travel around the opening.
* [Abstract tunnel](https://www.youtube.com/watch?v=AlZHxl2gFkY) shows successive folds moving around a receding center. Five independently moving layers of ash cross the flight path, fading before control returns.
* [FA26 portal submission](https://www.youtube.com/watch?v=ABX7KnQs2dY&t=2s) shows a small source expanding into a wide opening. The spell in this build starts with a pinpoint, swells, overshoots the frame, then releases a fading wave.
* [Magic portal opening](https://www.youtube.com/watch?v=VYRAeSnk_e4) keeps a clear center inside a restless boundary. The threshold effect concentrates most of its light around the edge.
* The first six entries sampled in [DND portal animations](https://www.youtube.com/playlist?list=PLsCgXw8HA-oavm8W90ds5fdX_uFxIKq9j) informed the flare, suspended dust and speed changes. The palette favors ember, amethyst and pale gold.

The portal shader runs in M_CrbGate. The passage shader runs in M_CrbPassage during the transition. The portal camera test simulates the transition trigger and reads actual blocks from both destination dimensions. It does not walk a player through a real dimension transfer.

## Consecration

A successful receipt drives the preview stand. Blender supplies five sampled animation curves in Bridge/src/client/java/crb/client/Consecration.java. Rebuild them with Blender in background factory mode using Tools/BakeConsecration.py. The player model remains a render proxy throughout the motion.

The first 1.38 seconds drive the equipment motion and one sound cue. The final inscription releases a material-colored border plume. During the intervening inscriptions the individual enchantment motifs continue. Reduced Motion suppresses the staged gestures and burst. Reduced Flash attenuates highlights. Lab previews omit equipment and XP sounds.

Unreal samples the synchronized portrait and grip. The armor light mask uses the portrait alpha, local contrast and the vertical range of the selected armor piece. It can include nearby sleeves or exposed skin, especially around open helmets. The four inscribed triangles represent the classical elements. The metal trim is composited after the spell pass.

For a manual check use an iron helmet and diamond boots, then inspect a sword, axe, pickaxe and shovel. Check the grip in both handedness settings, a single sound on multi-enchantment rolls, a smooth return to idle and no equipment change on preview.
