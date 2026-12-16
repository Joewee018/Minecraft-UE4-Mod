# Woodland lighting test

Launch Play-Woodland.cmd to create a private flat save called crb-woodland. Running it again opens that same save. It lives separately from the disposable course and never needs the source texture ZIP at runtime. Close the current session normally before switching. The launcher starts Unreal and the bridge.

Follow the dirt trail toward the cottage. Take the left fork across the spruce bridge to look up the stream toward the spring. The stream uses the existing water renderer. The ridge feeds a small waterfall. The forest uses a fixed seed for repeatable comparisons, with spacing, clearing and slope rules, persistent leaf crowns, rooted soil, trailing vines and clustered ground plants. Changes to terrain are limited to this test scene.

The woodland starts near dusk with daylight cycling on. Night mist follows the saved day and world seed. In this seed the first midnight is misty and the third midnight is clear. The automatic weather model uses the saved game clock to alternate multi-day fair and wet periods with changing local cells. Server rain and forced weather still take precedence. F9 cycles the weather overrides. This is a visual simulation in Unreal and does not change the server weather rules.

## Camera and foliage

While combat is active, the rear camera follows the center line outdoors. Inside a roofed room with four detectable walls, the camera rises to a 61-degree view. Looking around does not rotate that view. Walk about 0.7 blocks toward a new compass heading to turn it. Switch to first person to see the full room and roof. Detection uses nearby block faces, so open shelters, irregular layouts, stairs and large halls may behave differently from the cottage. The grey treatment affects the block materials. Water and entities keep their own materials.

Players can pass through leaf blocks. Walking input drops to 67% while the player overlaps foliage. The collision exception also means players can fall through a canopy. Tree trunks remain solid. This is a bridge rule, so the same mod must be present on the server for multiplayer.

The eight leaf varieties use the Blender library. Connected crowns use folded leaves sampled from the original forms. Fruiting cave vines keep their resource-pack berries. The block atlas uses four reduced resolutions with coverage-aware color and point sampling to keep neighboring sprites out of the transparent margins.

## Regression checks

Use the woodland suite only in a separate disposable superflat client. Set CRB_TEST_WOODLAND=1 before starting its Minecraft process. It checks player and context-free collision shapes, plants a test grove and captures the approach, stream, cottage, night, bridge, rear camera, cutaway, turn, first person and flower bed. Check the images for streaming gaps and the borders of transparent plants. Tools/ForecastCheck.cpp tests the calendar independently.

CRB_TRACE_JOINT=1 logs the main arm hinge in degrees at draw time while combat is enabled. Leave it unset for normal play.
