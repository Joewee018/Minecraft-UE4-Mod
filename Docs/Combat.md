# Combat playtest

Press M and enable Minecraft × Elden Combat. The second combat style uses longer commitment windows. Use one character mode at a time. F5 or V switches between chase and first person. Turn the mod off to resume ordinary movement, attacks and interaction.

| Input | Action |
|---|---|
| Left click | Sword or trident combo, riposte, or axe strike on an entity. Other items use the ordinary Minecraft action. |
| Left click or gamepad LT during STRIKE | A connected light strike can prime a 25% damage and 70% poise damage bonus for the next light strike. Watch for PERFECT on the second hit. |
| R | Heavy strike. Hold for charge. Tap within 18 server ticks of a successful block for a faster guard counter. |
| Right mouse | Use a held consumable, bow or block, interact with a workstation or door, or guard. |
| F | Parry |
| C or Left Alt | Roll while moving, backstep at rest. Hold shield guard while moving to dash with frontal protection instead of roll immunity. |
| Q or middle mouse | Lock on. Scroll while locked to change target. |

Sprint into a light attack for a faster opener. Start an attack while descending for a stronger falling strike. Stamina, the target and hit timing are resolved by the integrated Minecraft server. When a light opener connects with a living hostile monster and stamina remains, the screen desaturates and the gold line contracts over 16 server ticks (0.8 seconds at normal speed). Press once while the cue is visible. On expiry the enemy can retaliate if still within three blocks, able to attack and in line of sight. Armor and normal damage rules apply. The cue cancels if the target leaves reach or dies. The controller trigger is an alternate light attack input. The rest of the controls here assume keyboard and mouse.

The Unreal host presents local player geometry captured from the client. The rig splits the live skin and armor faces at elbow and knee hinges, preserves UVs at the seam and parents the item transforms to the wrists. It restores the shared model immediately after each capture. The inventory portrait is independent. Combat deaths use the existing linked body simulation with explosion separation disabled. The death animation preference applies.

Reference for input buffering and guard counter design: https://github.com/Funny-Bones/ELDEN-RING-Combat-Rewrite/blob/177a3b5ec14a9bde39b9ab458a3400b4038224e3/src/sim/player.rs
The Java and Unreal implementations use the project's combat server and native pose exporter. No external game assets or Bevy runtime are required.

## Timing and combos

- A zombie targeting the local combat player can wind up a strike over 14 server ticks. Three alternating motions show a right sweep, a left sweep and a two-arm overhead attack. Watch the closing brackets. The pale section marks the last few ticks. A second attacker can still hit while you respond.
- Press C with no movement input for a quick backstep, or move and press C to roll. A late evade during invulnerable frames earns five stamina and opens an 18-tick counter window. The shield dash has frontal guard instead of roll immunity. R starts the rising counter when recovery permits. Stay within reach.
- Face the incoming zombie and tap F just before contact. The announced attacker gets one extra tick of input tolerance to accommodate bridge delay. A successful parry staggers it and lets you left-click for a riposte. A missed cue still goes through ordinary damage and armor rules. Distance, obstruction, target changes and stagger can cancel contact.
- To chain a finisher, land a light opener, click during STRIKE, then tap R as the PERFECT hit lands. The final cross-step uses a shorter windup and cannot be charged. Dodge or parry can cancel the STRIKE hold.
- The short gold burst and angled crosshair respond to confirmed hits. The combat camera follows directly behind the player, rising against a wall. Inside an enclosed room, the overhead view changes compass heading after forward travel. See Woodland.md for the rules.

## Mob motion

Villagers glance around while their heads and crossed arms settle with each step. Pigs, cows and sheep shift their weight. Iron golems recover one arm a little before the other, and skeletons settle into their aim as the bow draws. These pose changes apply during capture. The zombie timing window is the part that changes attack resolution.

## Movement

Hold Left Ctrl and move forward to sprint. Use Left Shift for crouch. Hold Z on land to go prone, then move to crawl. Release Z to stand when there is clearance. Crawl uses the integrated server. The green strips below the existing health and food meters show stamina. Exhaustion interrupts sprint until a quarter of the reserve returns.

Parkour has its own switch in the M menu and starts off. Sprint parallel to a wall and jump beside it. Release Space and press it again during the wall run to kick away. A run lasts at most twelve movement ticks. Landing resets the limit. The other character controllers keep their own movement.

## Combat feedback and animation

The selected resource pack supplies the crosshair. A hit rotates a short-lived copy at screen center. Only critical and perfect hits get a result caption. STRIKE is the input cue.

Tools/BakeCombat.py regenerates thirteen 49-sample curves in CombatClips.java. These are hand-keyed interpretations of the supplied footage. The two locomotion curves follow gait phase, the shield drives alternate by dodge sequence, and three attack curves follow the server windup, contact and recovery phases. A third-hit step-in, idle ready shift, checked backstep and stagger recovery draw on the other four takes. Two original recovery cuts handle the late dodge counter and the timed finisher. Running and spear thrusts retain their own direction. The joint solver and first-person capture share the same timing.

The first-person grip uses the two broad faces of a standard item sprite. Models without those faces retain their original placement. Armor and the shield retain their original geometry. Gear keeps its original pixel colors and alpha. A separate lighting term combines Unreal material lighting with a procedural view-dependent highlight. It cannot reproduce individual nearby objects accurately. Copper needs compatible item textures. The inventory portrait still uses the bridge renderer.

The linked body simulation covers the fall. The recovery uses a two-hand brace, a rear knee support and a lead foot plant. A fixed-length sagittal solve transfers weight onto the planted leg before the shoulder brush. Targets use the spawn floor. Uneven ground, custom skins and third-party equipment need more playtesting.

## Texture packs and workshop

Run `python Tools/InstallOptimum.py "D:/Optimum-Realism-R4.2.2-64x-4.2.1.zip"` with Pillow installed and Minecraft closed. This builds a local 1.20.1 resource pack and enables it. The source archive excludes the private pack. Use Pause > Texture Packs > Optimum Realism 64x to toggle live. Off removes the optional pack and uses vanilla block textures. Custom water stays active in both modes. Use -CrbGallery with Optimum off for the earlier block art test.

The installer replaces the pack's connected-texture setup notice with its 16 grass tiles. Unreal repeats them every four blocks across chunk borders. The finish atlas maps normals, smoothness and metal response to active block sprites. Other OptiFine rules are outside this conversion.

Combat mode routes use actions on interactive targets to Minecraft. The arm uses the earlier distance-driven elbow and grip. A forward or sideways roll into a solid obstacle at foot and chest height ends the roll and staggers the player. Survival damage is one health point before vanilla damage rules. Shield dashes, backsteps, single steps and pass-through foliage are excluded. Survival storage and crafting use live menu slots and separate ingredient and bench feedback. The ecwork test needs Optimum installed and enabled in a disposable client.

## Impact and timing

Roll into a two-block wall to test the short recoil. A shield dash and a standing backstep do not trigger a wall hit. The local player uses a brief red tint on body and hands. The HUD switches between keyboard and Xbox-style labels after detecting combat inputs. Use C or B to evade, F or LB to parry, R or RT to counter, and left click or LT for the timed follow-up. The outer brass ring tracks the remaining ticks. A brighter ring marks the defensive timing window.

The death option controls the local physics sequence. Combat death carries a short impact impulse through the linked body. The recovery plants the hands, steps to one knee and brushes off. The last part of the stand samples the live skin and eases the first-person hands back up. Equipment and outer skin layers resume with the live mesh.

## Working with tools

The empty first-person hand rests a little lower and moves in time with the shield hand as you breathe and walk. The idle movement fades out as you punch or change items and eases back in when your hand is free.

While combat is active, hold primary with a pickaxe to mine, an axe to chop or an empty hand to punch. The bridge chooses the action on the initial press. Look away or finish the block without starting a combat combo. Release before changing tools. Minecraft calculates break time, durability, harvest eligibility and drops.

Hold use to eat when hungry. The native use action drives the first-person animation. The third-person elbow follows the eating timer. Release early to cancel. A drawn bow uses the base game's animation.

The timing cue reflects the last detected input. On keyboard the triangle converges on the key. On a mouse attack the highlighted section is the left button. With a controller the outer circle contracts toward the binding. The server still determines the timing window.
