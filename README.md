# Crossover Rebuilt

**Woodland · Unreal Engine 5.9 · Minecraft Java 1.20.1 · Fabric · Windows**

Minecraft runs the world. Unreal draws it. Walk through a woodland stream, enter a cottage in third person, or watch a spell settle onto the helmet you're wearing. The same local Minecraft session keeps track of blocks, equipment, combat and saves.

![Enchanting table in the Woodland development build](Docs/Gallery/ritual-menu.jpg)

[Build from source](#build-from-source) · [World selection](Docs/Frontier.md) · [Combat controls](Docs/Combat.md) · [Enchanting guide](Docs/Enchanting.md) · [Bridge protocol](Docs/PROTOCOL.md)

> **Development build.** This repository contains source and selected project assets. It does not include a playable Windows package, Minecraft, the Unreal installation, third-party texture packs, personal worlds or a complete set of character assets. The screenshots show the local build. A fresh clone may require additional authorized content to match it.

## Inside Woodland

| The stream | Inside the cottage |
| --- | --- |
| ![Waterfall and stream](Docs/Gallery/G02_stream.jpg) | ![Third-person room cutaway](Docs/Gallery/G08_room.jpg) |

- **[Woodland](Docs/Woodland.md)** brings together irregular tree stands, a stream, a furnished house and an interior camera. Switch to first person to see the room at eye level.
- **[Fire](Docs/Fire.md)** grows from nearby ignitions and leaves smoke behind. Minecraft decides which blocks burn and when they disappear.
- **[Block library](Docs/BlockLibrary.md)** covers three collections, 01–50, 201–250 and 301–350. The guide explains how to inspect them in a disposable test world.
- **[World selection and streaming](Docs/Frontier.md)** cover loading, returning to the title and switching saves. Unreal prepares section geometry on workers and limits how many finished sections reach the game thread per tick.

## Enchanting and Black Magic

| Sword binding | Worn helmet |
| --- | --- |
| ![Sword floating during an enchantment](Docs/Gallery/receipt.jpg) | ![Silver seal on an equipped helmet](Docs/Gallery/worn-glow.jpg) |

Build around **15 valid bookshelves** and keep the intervening spaces clear. Place an item and lapis in the table, or double-click equipped armor on the portrait to enchant it in place. Hover over a clue to preview it. A successful purchase starts the animation.

The sword lifts and turns, an axe binds on the second swing, and digging tools tilt toward the player for inspection. Blender supplies the motion curves. Unreal draws the seal, moving highlights, smoke and material-colored flare beneath the frame. Motion and flash can be reduced separately.

The [enchanting guide](Docs/Enchanting.md) covers the discovery sequence, the sorcerer's training and the ring slot. The server checks eligibility and payment. Preview animations never spend levels or lapis.

## Portals

| Nether gateway | End transition |
| --- | --- |
| ![Flame and embers around a Nether portal](Docs/Gallery/nether.jpg) | ![Dark center and swirling light in the End transition](Docs/Gallery/eclipse.jpg) |

Portal previews sample block data from the destination dimension. The [gateway shader](Unreal/Scripts/Gate.ush) and passage effect handle different stages of the crossing. The automated portal test exercises the transition trigger and destination data. A complete player transfer still needs a separate playtest.

## Combat and inventory

Press **M** to enable the optional combat mode. Use **F5** or **V** to switch between chase and first person. See the [control map](Docs/Combat.md) for timed defenses, movement and equipment handling. The [survival HUD](Docs/SurvivalUI.md) includes the hotbar, equipment portrait and stack actions.

## Build from source

The repository retains its original UE4 URL. The current host targets **UE 5.9**. Older status and version notes document earlier builds.

1. Install Git, JDK 17, Unreal Engine 5.9 with Windows C++ build tools, and the Windows SDK. Use an authorized Minecraft Java installation. Fabric Loom resolves development dependencies on the first build.
2. Clone the project. [Setup.ps1](Setup.ps1) looks for JDK 17 and Unreal 5.9 in common Windows installation folders.

   ```powershell
   git clone https://github.com/Joewee018/Minecraft-UE4-Mod.git
   cd Minecraft-UE4-Mod
   ```

3. Run the local checks, then build. The first command validates the JDK, engine version, host map, 20 Unreal materials, menu artwork and 150 geometry records. The second runs the bridge tests and packages the Windows host under `PackageVolume`.

   ```powershell
   .\Setup.ps1 -CheckOnly
   .\Setup.ps1
   ```

   For custom installations set `$env:CRB_JDK17` and `$env:CRB_UE_ROOT` to the JDK and Unreal installation folders in your shell. To work on Java without Unreal, run `.\Setup.ps1 -BridgeOnly`. Use `-MaxParallel 2` to limit parallel Unreal compilation on memory-constrained systems.

4. Close any running development sessions before launching. [Play-Woodland.cmd](Play-Woodland.cmd) starts the host from `PackageVolume\Windows` and the local Fabric client. Wait for both to connect before choosing a world. Back up valued saves before experimenting.

### What comes from where

- **Included** — The project source, original materials and shaders, custom interface artwork, motion curves, editable [block library](Tools/Library.blend) and [vegetation meshes](Tools/Carved.blend). The runtime geometry is checked in, so Blender is optional. [Library.py](Tools/Library.py) and [Carve.py](Tools/Carve.py) regenerate those meshes and overwrite their exports.
- **Local only** — Minecraft files, skins, textures, sounds, saves and third-party resource packs. The bridge reads game content at runtime. The screenshots illustrate the game in use. They are not a resource pack.
- **Optional** — Legacy custom character imports require separately supplied source models. The Windows build skips those imports when the corresponding files are absent. See [water and motion](Docs/Water-and-motion.md) and [weather](Docs/Climate.md) for rendering details.

### Development and verification

| Area | Entry point |
| --- | --- |
| Minecraft world state, item transactions and AI | [Fabric bridge](Bridge/src/) |
| Cameras, HUD, rendering and live tests | [Unreal C++ host](Unreal/Source/CrossoverRebuilt/) |
| Material generation and shaders | [Unreal scripts](Unreal/Scripts/) |
| Regenerate the included enchanting curves | [Blender bake script](Tools/BakeConsecration.py) |

The December 16 enchanting pass completed **34 live checks** and **9 Java tests** locally. The live run checked payment, worn armor, portrait and book updates, discovery and ring state. Individual tool poses and audio still need manual review. Use an isolated development copy and disposable worlds for tests.

## Rights and use

This is an unofficial project, unaffiliated with Mojang, Microsoft or Epic Games. Third-party names and assets belong to their respective owners. No license to redistribute third-party content is granted here.
