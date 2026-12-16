# Water and entity motion in UE 5.9

These measurements describe the earlier motion and water test fixtures. The current launcher uses PackageVolume.

## How it works

Minecraft sends water faces, surface heights, local depth and the world-space bounding boxes of the player and nearby wet entities. Unreal subtracts the previous displaced volume from the current overlap at each grid cell to drive a wake. Minecraft still decides whether a player can swim, collide or move. Waves do not push Minecraft blocks or rewrite its world state.

The simulation covers a 24 m square around the player, with 0.25 m spacing and 60 fixed solver steps per simulated second. The renderer refreshes the local mesh at up to 32 Hz. The rest of the loaded water retains its Java geometry. The model uses one active surface per grid location, choosing the closest level to the player when pools overlap vertically.

Gravity is 9.80665 m/s² from [NIST](https://physics.nist.gov/cgi-bin/cuu/Value?gn=). Wave speed squared is g tanh(kh) / k, using water depth h and wave number k from the [University of Hawaii surface gravity wave notes](https://uhslc.soest.hawaii.edu/ocn620/lectures/surface-gravity-waves-1.html). The reference wavelength of 4 m is a design choice. The computed speeds at depths 0.25, 1 and 8 m are 1.53, 2.39 and 2.50 m/s respectively.

The material uses depth-dependent transparency, surface normals and Fresnel reflection. It uses a visible-light refractive index of 1.333 for liquid water at 589 nm from the [University of Colorado optics table](https://cires1.colorado.edu/jimenez/AtmChem/CHEM-5151_S05_L16.pdf#page=5). This gives about 2.04% reflectance at normal incidence. Sky color approximates the reflection environment.

The 10% displacement coupling, damping of 1.25 per second, 9 mm ambient amplitude and 12 cm disturbance limit are tuning choices. The measured game peak reached that limit. This linear surface model does not simulate breaking waves, liquid spray, arbitrary volumetric flow, or two-way rigid-body buoyancy.

## Checks

- The standalone C++ check in Tools/WaterCheck.cpp uses the same solver as the game. A 0.60 × 0.60 m box immersed 0.75 m displaced 0.270 m³. A gauge 1.5 m away registered 6.91 mm of disturbance. The gauge behind a dry barrier registered zero. The residual at the source after 10 seconds was below 0.03 mm.
- The packaged water test exported 110 water faces and registered 56 hitbox overlaps while wading. Volume peaked at 0.386 m³.
- The movement test walked 6.07 m past two stationary pigs that shared a texture. The closest pig changed during the pass. In 112 sampled frames, every tested vertex stayed within 0.313 m of one of the two center lines along the travel axis. The bridge now uses stable identifiers and compensates for player motion before interpolating vertices.
- The base regression test passed all 18 checks. To repeat, close the two game clients and run Tools/TestUnreal.ps1 with -Suite water, -Suite motion or -Suite base, individually on a disposable superflat world.
