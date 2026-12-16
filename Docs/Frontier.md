# Starting a session

Play-Woodland.cmd opens Unreal and starts the local Minecraft client. The aurora scene covers the viewport while the bridge connects, player state arrives, the block atlas and avatar are applied, and visible geometry is ready. The usual threshold is twenty sections. A smaller world can enter once all received sections are meshed and five seconds have passed. The bar shows those stages. Distant chunks keep streaming in play.

The title pauses the integrated single-player world. Click a row or use arrows and Enter. A controller can use the D-pad and face buttons. Escape returns from a submenu. Escape during loading quits both games.

- Press Esc while playing and choose Main Menu to return without restarting either client. This pauses local play and keeps the current save loaded for Continue. A game published to LAN continues running while the title is open.
- Continue enters the current world. The cottage screen shows the destination and progress during entry, including after New Game and Select World. The final fade only runs once geometry, player state and the avatar are ready.
- Select World and the profile both open the local save list. Use Next page and First page to cycle through five saves at a time. Current marks the loaded save. Choosing another save closes the old world through Minecraft and waits for the destination. Worlds are identified by their directory, so two saves can share an in-game name. The list excludes generated test worlds.
- New Game creates a persistent Vale save. Campaign starts Survival and Free Roam starts Creative. There is no story campaign yet.
- Multiplayer requires confirmation to host the loaded world on LAN. The world stays open to LAN until closed. There is no remote server browser.
- Settings shares lighting, shadow, reflection and texture pack options with the game.
- Quit asks Minecraft to save and exit.

The visual assets live under Unreal/Content/Frontier. Keep that directory when staging a loose development build. The supplied loading and menu artwork provide the background, controls and engraving. Player data and interaction are live. The menu measures and draws letters from the Minecraft font atlas. System text is a fallback before that texture arrives or for unsupported characters.

Set CRB_TEST_TITLE=1 for an automated Unreal suite to capture startup, title, settings, New Game and the Continue transition. Normal test runs skip the menu. Normal player launches always stop at the title.

## Local installation

Play-Woodland.cmd uses the package in PackageVolume. Use a separate working directory for disposable test saves.

## Block streaming

The bridge reuses its section scan buffers and checks a four-millisecond soft budget after four probes. Unreal compares changed section boundaries by block state and light. Only changed faces invalidate adjacent meshes. Each section has one build in flight and an evicted section cannot accept an old job's results. Workers prepare the solid and cutout/translucent vertex buffers, including colors and all four UV channels. The game thread publishes at most two completed sections per tick and defers the second after 1.5 ms. A single upload can exceed that budget.

## Regression check

In an isolated project, put a disposable save named CRB-Menu-Test under Work/mc/saves. Set CRB_TEST_TITLE to 1 and run Tools/TestUnreal.ps1 -Suite worldmenu. The suite loads the test fixture, clicks Main Menu in the pause menu, opens Select World and checks the destination. The debugworld suite measures the maximum section publish time in the report under maxSectionApplyMs.
