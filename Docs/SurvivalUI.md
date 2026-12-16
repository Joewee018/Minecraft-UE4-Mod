# Survival inventory

The left preview uses the connected client's live player renderer. The skin, armor, selected hotbar stack and offhand follow Minecraft's equipment state. Drag gear onto the matching body area, or drop an offhand item on the shield hand. Minecraft validates the inventory clicks. The body targets assume the default right-handed layout. Creative keeps its own inventory.

## Split or drop a stack

With the cursor empty, double-click a backpack or quick slot. This also works on your own items at a crafting table or chest. The menu starts at half the stack, rounded up. Use the mouse wheel, minus, plus, Half or All to choose a quantity.

- Split picks up the chosen number. Click another slot to place them. At least one item must remain in the source.
- Drop immediately tosses the chosen number into the world. Use All and Drop to toss the full stack.
- Escape, right-click, the close button or a click outside the panel dismisses it.

A stationary click waits up to 340 ms for a second click. Dragging, right-clicking, Shift-clicking, crafting results and equipped gear keep their normal behavior. The integrated server checks the menu, player slot, cursor, item and amount before acting. Run `Tools/TestUnreal.ps1 -Suite ecwork` with the isolated client to exercise stack actions and both crafting grids.

## Portrait stability

InventoryPortrait renders into a transparent target while Survival inventory is open. StateExporter throttles capture and skips work when the texture queue is busy. Unreal retains the last completed image across those gaps. CrbTextures updates matching portrait and item atlas textures in place. Changing dimensions or color space requires recreation.

Run Tools/TestUnreal.ps1 -Suite survivalui in an isolated test world. Inspect equipment.png, carried.png, shield_off.png and shield_on.png for skin and equipment changes. After warm-up the portrait probe checks texture resource identity and sampler validity each frame. This detects missing or rebound resources. It cannot detect incorrect pixels in an otherwise valid frame.
