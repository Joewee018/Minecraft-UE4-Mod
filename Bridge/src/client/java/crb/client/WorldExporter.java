package crb.client;

import com.google.gson.JsonArray;
import com.google.gson.JsonObject;
import crb.Bin;
import crb.Endpoint;
import crb.Wire;
import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.client.renderer.ItemBlockRenderTypes;
import net.minecraft.client.renderer.RenderType;
import net.minecraft.client.renderer.block.model.BakedQuad;
import net.minecraft.client.renderer.texture.TextureAtlasSprite;
import net.minecraft.client.resources.model.BakedModel;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Direction;
import net.minecraft.core.SectionPos;
import net.minecraft.util.RandomSource;
import net.minecraft.world.level.EmptyBlockGetter;
import net.minecraft.world.level.LightLayer;
import net.minecraft.world.level.block.Block;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.level.block.EndPortalFrameBlock;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.chunk.ChunkStatus;
import net.minecraft.world.level.chunk.LevelChunk;
import net.minecraft.world.level.chunk.LevelChunkSection;
import net.minecraft.world.level.material.FluidState;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * Streams a bounded window of copied chunk sections (block-state ids + per-cell sky/block light) and the baked
 * model quads of each state id the host has not seen. Reads the client level on the client thread only.
 */
public final class WorldExporter {
    // Radius 6 = the client renderDistance written by StartMinecraft (vanilla fog ends there too).
    private int RADIUS = 6;
    public static final int RADIUS_Y = 4, SCANS_PER_TICK = 26, NEAR = 27, MAX_QUADS = 512;
    private final GateTracker gates=new GateTracker();
    void portals(Minecraft mc,JsonObject extra,TextureExporter textures){gates.export(mc,extra,textures);}
    private final Set<Long> wetSections = new HashSet<>();
    private final Map<Long, Long> contentHash = new HashMap<>();
    private final Map<Long, Long> sentHash = new HashMap<>();
    private final Map<Long, Integer> revisions = new HashMap<>();
    private final Set<Integer> tintedModels = new HashSet<>();
    private final Set<Integer> sentModels = new HashSet<>();
    private final List<long[]> order = new ArrayList<>();
    private int cursor, nearCursor, canopyCursor;
    private int cx = Integer.MIN_VALUE, cy, cz;
    public long sections, models, modelErrors;
    public String lastError = "";

    // Reset on the ordered world lane, before the new world's models and revision 1 sections.
    private boolean resetWindow;
    // Only the client thread scans. Bin copies these arrays before the next scan.
    private final byte[] scanLight=new byte[4096];
    private final short[] scanIndices=new short[4096];
    private final List<Integer> scanPalette=new ArrayList<>();
    private final it.unimi.dsi.fastutil.ints.Int2IntOpenHashMap scanKeys=new it.unimi.dsi.fastutil.ints.Int2IntOpenHashMap();
    public void reset() { resetWindow=true; tintedModels.clear(); mining=null; fractures.clear(); gates.clear(); wetSections.clear(); contentHash.clear(); sentHash.clear(); revisions.clear(); sentModels.clear(); order.clear(); cursor = 0; cx = Integer.MIN_VALUE; }

    /** Forget a section so it is re-sent (e.g. after a fixture change) — cheap, everything else is hashed. */
    boolean optimum;
    public void invalidateModels() { sentModels.clear(); sentHash.clear(); tintedModels.clear(); }

    private static final java.util.Set<String> CARVED=java.util.Set.of(
        "grass_block","dirt","coarse_dirt","rooted_dirt","mud",
        "stone","cobblestone","smooth_stone","granite","diorite",
        "andesite","deepslate","tuff","calcite","sand",
        "red_sand","gravel","clay","snow_block","ice",
        "oak_log","spruce_log","birch_log","jungle_log","acacia_log",
        "dark_oak_log","mangrove_log","cherry_log","bamboo_block","oak_planks",
        "spruce_planks","birch_planks","jungle_planks","acacia_planks","dark_oak_planks",
        "mangrove_planks","cherry_planks","oak_leaves","spruce_leaves","birch_leaves",
        "jungle_leaves","acacia_leaves","dark_oak_leaves","mangrove_leaves","cherry_leaves",
        "moss_block","obsidian","netherrack","end_stone","sculk",
        "raw_iron_block","raw_copper_block","raw_gold_block","nether_quartz_ore","nether_gold_ore",
        "ancient_debris","budding_amethyst","deepslate_diamond_ore","deepslate_emerald_ore","deepslate_lapis_ore",
        "deepslate_redstone_ore","deepslate_gold_ore","deepslate_iron_ore","deepslate_coal_ore",
        "packed_ice","blue_ice","glass","glass_pane",
        "hay_block","stripped_bamboo_block","cactus","melon","pumpkin",
        "carved_pumpkin","jack_o_lantern","flower_pot","decorated_pot","barrel",
        "chest","ender_chest","purple_shulker_box","crafting_table","furnace",
        "blast_furnace","smoker","anvil","enchanting_table","bookshelf",
        "lectern","brewing_stand","water_cauldron","composter","stonecutter",
        "grindstone","observer","dispenser","dropper","sticky_piston",
        "coal_ore","iron_ore","copper_ore","gold_ore","redstone_ore",
        "lapis_ore","emerald_ore","diamond_ore","deepslate_copper_ore","amethyst_block",
        "mossy_cobblestone","stone_bricks","mossy_stone_bricks","cracked_stone_bricks","chiseled_stone_bricks",
        "cobbled_deepslate","polished_deepslate","deepslate_bricks","cracked_deepslate_bricks","chiseled_deepslate",
        "bricks","sandstone","chiseled_sandstone","cut_sandstone","red_sandstone",
        "prismarine","prismarine_bricks","dark_prismarine","sea_lantern","glowstone",
        "quartz_block","quartz_bricks","chiseled_quartz_block","quartz_pillar","bone_block",
        "basalt","polished_basalt","blackstone","gilded_blackstone","polished_blackstone_bricks",
        "nether_bricks","red_nether_bricks","chiseled_nether_bricks","magma_block","crying_obsidian",
        "copper_block","exposed_copper","weathered_copper","oxidized_copper","cut_copper");
    private static long chipsUntil;
    static boolean replacingChips(){return System.nanoTime()-chipsUntil<0;}
    private record Fracture(BlockPos pos,String material){}
    private static final java.util.ArrayDeque<Fracture> fractures=new java.util.ArrayDeque<>();
    public static void broken(BlockPos pos,String material){
        if(CARVED.contains(material))chipsUntil=System.nanoTime()+1200000000L;
        if(fractures.size()>=16)fractures.removeFirst();
        fractures.addLast(new Fracture(pos.immutable(),material));
    }
    private BlockPos mining;
    private String minedMaterial;
    private float progress;
    private void miningTick(Minecraft mc, Endpoint endpoint) {
        if(mc.gameMode==null)return;
        while(!fractures.isEmpty()){
            var event=fractures.peekFirst();
            if(!sendMining(endpoint,event.pos(),event.material(),-1))return;
            fractures.removeFirst();
        }
        var access=(crb.client.mixin.MiningAccess)mc.gameMode;
        BlockPos target=mc.gameMode.isDestroying()?access.crb$target():null;
        float next=target==null?0:access.crb$progress();
        if(mining!=null&&!mining.equals(target)){
            if(!sendMining(endpoint,mining,minedMaterial,0))return;
            mining=null;progress=0;
        }
        if(target!=null&&(mining==null||next!=progress)){
            String mat=net.minecraft.core.registries.BuiltInRegistries.BLOCK.getKey(mc.level.getBlockState(target).getBlock()).getPath();
            if(CARVED.contains(mat))chipsUntil=System.nanoTime()+400000000L;
            if(sendMining(endpoint,target,mat,next)){mining=target.immutable();minedMaterial=mat;progress=next;}
        }
    }
    private boolean sendMining(Endpoint endpoint,BlockPos pos,String mat,float stage){
        JsonObject w=new JsonObject();
        w.addProperty("mining",stage);w.addProperty("material",mat);
        w.addProperty("x",pos.getX());w.addProperty("y",pos.getY());w.addProperty("z",pos.getZ());
        return endpoint.world(Wire.WINDOW,w.toString(),null);
    }
    public void tick(Minecraft mc, Endpoint endpoint) {
        ClientLevel level = mc.level;
        if (level == null || mc.player == null) return;
        miningTick(mc,endpoint);
        SectionPos sp = SectionPos.of(mc.player.blockPosition());
        int dist=Math.max(2,Math.min(8,mc.options.renderDistance().get()));
        if (dist!=RADIUS || sp.x() != cx || sp.y() != cy || sp.z() != cz) {
            RADIUS=dist;
            cx = sp.x(); cy = sp.y(); cz = sp.z();
            JsonObject w = new JsonObject();
            if(resetWindow) w.addProperty("resetWorld",true);
            w.addProperty("sx", cx); w.addProperty("sy", cy); w.addProperty("sz", cz); w.addProperty("r", RADIUS); w.addProperty("ry", RADIUS_Y);
            if (!endpoint.world(Wire.WINDOW, w.toString(), null)) { cx = Integer.MIN_VALUE; return; }
            resetWindow=false;
            order.clear();
            // Skip sections below bedrock and above the build limit. Keep adjacent
            // tree crowns and trunks in the same group during streaming.
            for (int dy = Math.max(-RADIUS_Y, level.getMinSection()-cy);
                 dy <= Math.min(RADIUS_Y,level.getMaxSection()-1-cy); dy++)
                for (int dx = -RADIUS; dx <= RADIUS; dx++)
                    for (int dz = -RADIUS; dz <= RADIUS; dz++) order.add(new long[] { cx + dx, cy + dy, cz + dz, Math.max(Math.max(Math.abs(dx),Math.abs(dz)),Math.abs(dy)) });
            order.sort((a,b)->{
                int band=Long.compare(a[3],b[3]);
                if(band!=0)return band;
                return Long.compare(Math.abs(a[1]-cy),Math.abs(b[1]-cy));
            });
            gates.retain(sentHash.keySet()); wetSections.retainAll(sentHash.keySet()); contentHash.keySet().retainAll(sentHash.keySet());
            sentHash.keySet().removeIf(k -> {
                int x = SectionPos.x(k), y = SectionPos.y(k), z = SectionPos.z(k);
                return Math.abs(x - cx) > RADIUS || Math.abs(z - cz) > RADIUS || Math.abs(y - cy) > RADIUS_Y;
            });
            cursor = 0; nearCursor = 0; canopyCursor = 0;
        }
        if (order.isEmpty()) return;
        // Half the budget keeps the immediate neighborhood fresh. A quarter
        // sweeps the whole window round-robin (unchanged sections hash-match and are not resent).
        int near = Math.min(NEAR, order.size());
        long deadline=System.nanoTime()+4_000_000L;
        for (int n = 0; n < SCANS_PER_TICK && endpoint.worldFree() > 24; n++) {
            // Always service both the nearby and far sweeps, even on slow frames.
            if(n>=4 && System.nanoTime()>=deadline)break;
            long[] s;
            if ((n & 1) == 0) { s = order.get(nearCursor); nearCursor = (nearCursor + 1) % near; }
            else if(n%4==1 && cursor>=147){
                // Refresh the next two rings even while the player crosses
                // section boundaries. Never grow the per-tick scan budget.
                int count=Math.min(147,order.size());
                s=order.get(canopyCursor);
                canopyCursor=(canopyCursor+1)%count;
            } else { s = order.get(cursor); cursor = (cursor + 1) % order.size(); }
            scan(mc, level, endpoint, (int) s[0], (int) s[1], (int) s[2]);
        }
    }

    private void scan(Minecraft mc, ClientLevel level, Endpoint endpoint, int sx, int sy, int sz) {
        if (sy < level.getMinSection() || sy >= level.getMaxSection()) return;
        LevelChunk chunk = level.getChunkSource().getChunk(sx, sz, ChunkStatus.FULL, false);
        if (chunk == null) return;
        LevelChunkSection section = chunk.getSections()[level.getSectionIndexFromSectionY(sy)];
        boolean empty = section == null || section.hasOnlyAir();
        // A never-reported air section is already air on the receiver.
        // Keep explicit clears when a previously occupied section empties.
        if(empty && !revisions.containsKey(SectionPos.asLong(sx,sy,sz)))return;
        BlockPos.MutableBlockPos pos = new BlockPos.MutableBlockPos();
        byte[] light = scanLight;
        short[] idx = empty ? null : scanIndices;
        List<Integer> palette = scanPalette;
        palette.clear();
        scanKeys.clear();
        long hash = empty ? 1 : 7;
        int bx = sx << 4, by = sy << 4, bz = sz << 4;
        for (int y = 0; y < 16; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
            int c = (y * 16 + z) * 16 + x;
            pos.set(bx + x, by + y, bz + z);
            int sky = level.getBrightness(LightLayer.SKY, pos), blk = level.getBrightness(LightLayer.BLOCK, pos);
            light[c] = (byte) ((sky << 4) | blk);
            hash = hash * 31 + light[c];
            if (!empty) {
                int id = Block.getId(section.getBlockState(x, y, z));
                int pi = scanKeys.getOrDefault(id,-1);
                if (pi < 0) { pi = palette.size(); palette.add(id); scanKeys.put(id, pi); }
                idx[c] = (short) pi;
                hash = hash * 1000003L + id;
            }
        }
        long key = SectionPos.asLong(sx, sy, sz);
        Long old = contentHash.put(key, hash);
        if (old == null || old != hash) {
            gates.update(level,key,bx,by,bz,palette,idx,old!=null,empty);
            // The liquid renderer samples adjacent chunks when calculating corner heights.
            for (int dx=-1; dx<=1; dx++) for (int dz=-1; dz<=1; dz++)
                if ((dx!=0 || dz!=0) && wetSections.contains(SectionPos.asLong(sx+dx,sy,sz+dz))) sentHash.remove(SectionPos.asLong(sx+dx,sy,sz+dz));
            if (wetSections.contains(SectionPos.asLong(sx,sy+1,sz))) sentHash.remove(SectionPos.asLong(sx,sy+1,sz));
            if (wetSections.contains(SectionPos.asLong(sx,sy-1,sz))) sentHash.remove(SectionPos.asLong(sx,sy-1,sz));
        }
        Long prev = sentHash.get(key);
        if (prev != null && prev == hash) return;
        // Models first (same FIFO lane), so the host can mesh as soon as the section arrives.
        if (!empty) for (int id : palette) if (!sentModels.contains(id)) { if (!sendModel(mc, level, endpoint, id)) return; }
        int rev = revisions.merge(key, 1, Integer::sum);
        JsonObject j = new JsonObject();
        j.addProperty("sx", sx); j.addProperty("sy", sy); j.addProperty("sz", sz); j.addProperty("rev", rev); j.addProperty("empty", empty);
        Bin bin = new Bin(empty ? 4096 : 12288, Wire.MAX_BIN);
        if (!empty) {
            JsonArray pa = new JsonArray();
            for (int id : palette) pa.add(id);
            j.add("palette", pa);
            // Models are shared across biomes. Only send overrides on changed sections, never on every scan.
            if (palette.stream().anyMatch(tintedModels::contains)) {
                JsonArray colors = new JsonArray();
                boolean[] tinted = new boolean[palette.size()];
                for (int i = 0; i < tinted.length; ++i) tinted[i] = tintedModels.contains(palette.get(i));
                for (int c = 0; c < idx.length; ++c) {
                    if (!tinted[idx[c]]) continue;
                    pos.set(bx + (c & 15), by + (c >> 8), bz + ((c >> 4) & 15));
                    BlockState bs = Block.stateById(palette.get(idx[c]));
                    int rgb = mc.getBlockColors().getColor(bs, level, pos, 0);
                    colors.add(((long)c << 24) | (rgb & 0xffffffL));
                }
                j.add("cellTints", colors);
            }
            for (short v : idx) bin.u16(v);
        }
        bin.bytes(light, 0, 4096);
        if (!empty) {
            boolean[] wet = new boolean[palette.size()];
            boolean any = false;
            for (int i=0; i<wet.length; ++i) {
                wet[i] = Block.stateById(palette.get(i)).getFluidState().is(net.minecraft.tags.FluidTags.WATER);
                any |= wet[i];
            }
            if (!any) wetSections.remove(key);
            if (any) {
                wetSections.add(key);
                Bin water = new Bin(2048, Wire.MAX_BIN - 12288);
                int[] heights=new int[9];
                int[] depths=new int[9];
                int[] corners={0,1,4,3};
                int[] sides={1,5,7,3};
                for(int c=0;c<idx.length;c++){
                    if(!wet[idx[c]]) continue;
                    pos.set(bx+(c&15),by+(c>>8),bz+((c>>4)&15));
                    var fs=level.getFluidState(pos);
                    var above=level.getBlockState(pos.above());
                    int mask=above.getFluidState().is(net.minecraft.tags.FluidTags.WATER)||above.isSolidRender(level,pos.above())?0:1;
                    for(int k=0;k<9;k++){
                        var at=pos.offset(k%3-1,0,k/3-1);
                        var block=level.getBlockState(at);
                        var fluid=block.getFluidState();
                        heights[k]=fluid.is(net.minecraft.tags.FluidTags.WATER)?Math.max(1,Math.round(250*fluid.getHeight(level,at))):block.isSolidRender(level,at)?255:0;
                    }
                    for(int k=0;k<4;k++) if(heights[sides[k]]==0) mask|=2<<k;
                    if(mask==0) continue;
                    // Shared corner depths keep wave phase continuous at section seams.
                    for(int k=0;k<9;k++){
                        depths[k]=0;
                        if(heights[k]==0 || heights[k]==255) continue;
                        var at=pos.offset(k%3-1,0,k/3-1);
                        int depth=Math.max(1,Math.round(16*heights[k]/250f));
                        for(int dy=1;dy<16 && level.getFluidState(at.below(dy)).is(net.minecraft.tags.FluidTags.WATER);dy++) depth+=16;
                        depths[k]=Math.min(255,depth);
                    }
                    var biome=level.getBiome(pos);
                    int kind=biome.is(net.minecraft.tags.BiomeTags.IS_OCEAN)||"water".equals(crb.ServerOps.activeFixture)?3:
                        biome.is(net.minecraft.tags.BiomeTags.IS_RIVER)?2:1;
                    var flow=fs.getFlow(level,pos);
                    if(fs.isSource()) mask|=32;
                    water.u16(c).u8(depths[4]).u8(kind).u8(mask)
                         .u8(127+(int)Math.round(flow.x*127)).u8(127+(int)Math.round(flow.z*127));
                    for(int h:heights) water.u8(h);
                    for(int n:corners) {
                        int count=(depths[n]>0?1:0)+(depths[n+1]>0?1:0)+(depths[n+3]>0?1:0)+(depths[n+4]>0?1:0);
                        water.u8((depths[n]+depths[n+1]+depths[n+3]+depths[n+4])/Math.max(1,count));
                    }
                }
                j.addProperty("waterCells",water.size()/20);
                bin.bytes(water.toArray(),0,water.size());
            }
        }
        if (endpoint.world(Wire.SECTION, j.toString(), bin.toArray())) { sentHash.put(key, hash); sections++; }
    }

    /** Sends the model for a block-state id. Returns false if the lane is full (retry next scan). */
    public boolean sendModel(Minecraft mc, ClientLevel level, Endpoint endpoint, int id) {
        BlockState state = Block.stateById(id);
        JsonObject j = new JsonObject();
        j.addProperty("id", id);
        j.addProperty("state", state.toString());
        j.addProperty("optimum",optimum);
        // Fire belongs to the host volume renderer, regardless of the baked pack model.
        // Keep the quads in the packet as a fallback for builds without that material.
        boolean camp=(state.is(Blocks.CAMPFIRE) || state.is(Blocks.SOUL_CAMPFIRE))
            && state.getValue(net.minecraft.world.level.block.state.properties.BlockStateProperties.LIT);
        if(state.is(Blocks.FIRE) || state.is(Blocks.SOUL_FIRE) || camp){
            boolean soul=state.is(Blocks.SOUL_FIRE) || state.is(Blocks.SOUL_CAMPFIRE);
            j.addProperty("fireKind",soul?2:1);
        }
        JsonArray flameFaces=camp?new JsonArray():null;
        Bin bin = new Bin(4096, MAX_QUADS * 88);
        int quads = 0;
        try {
            RenderType rt = ItemBlockRenderTypes.getChunkRenderType(state);
            int layer = rt == RenderType.translucent() ? 2 : (rt == RenderType.solid() ? 0 : 1);
            FluidState fluid = state.getFluidState();
            if (!fluid.isEmpty() && state.getRenderShape() == net.minecraft.world.level.block.RenderShape.INVISIBLE) {
                layer = 2;
                if (!fluid.is(net.minecraft.tags.FluidTags.WATER)) quads = fluidQuads(mc, level, state, fluid, bin);
            } else if (!state.isAir() && !state.is(net.minecraft.world.level.block.Blocks.NETHER_PORTAL) && !state.is(net.minecraft.world.level.block.Blocks.END_PORTAL)) {
                // Only the exported geometry uses an empty socket. Keep the original ID,
                // facing and HAS_EYE for world updates, gate detection and gameplay.
                BlockState geometry = state.is(Blocks.END_PORTAL_FRAME)
                        ? state.setValue(EndPortalFrameBlock.HAS_EYE, false) : state;
                BakedModel model = mc.getBlockRenderer().getBlockModel(geometry);
                BlockPos at = mc.player.blockPosition();
                for (Direction dir : DIRS) {
                    for (BakedQuad q : model.getQuads(geometry, dir, RandomSource.create(42))) {
                        if (quads >= MAX_QUADS) break;
                        if(camp){
                            String path=q.getSprite().contents().name().getPath();
                            if(path.endsWith("campfire_fire") || path.endsWith("/fire_0") || path.endsWith("/fire_1")
                                    || path.endsWith("/soul_fire_0") || path.endsWith("/soul_fire_1"))flameFaces.add(quads);
                        }
                        if (q.isTinted() && q.getTintIndex() == 0) tintedModels.add(id);
                        writeQuad(mc, level, state, q, dir, at, bin); quads++;
                    }
                }
            }
            if(camp)j.add("flameFaces",flameFaces);
            j.addProperty("waterOnly", state.getRenderShape() == net.minecraft.world.level.block.RenderShape.INVISIBLE && fluid.is(net.minecraft.tags.FluidTags.WATER));
            j.addProperty("cullSame", state.getBlock() instanceof net.minecraft.world.level.block.AbstractGlassBlock);
            j.addProperty("layer", layer);
            j.addProperty("opaque", state.isSolidRender(EmptyBlockGetter.INSTANCE, BlockPos.ZERO));
            j.addProperty("emit", state.getLightEmission());
            j.addProperty("air", state.isAir());
            j.addProperty("quads", quads);
        } catch (Exception ex) {
            modelErrors++; lastError = state + ": " + ex;
            j.addProperty("layer", 0); j.addProperty("opaque", false); j.addProperty("emit", 0); j.addProperty("air", false); j.addProperty("quads", 0);
            bin = new Bin(0, 0);
        }
        if (!endpoint.world(Wire.MODEL, j.toString(), bin.toArray())) return false;
        sentModels.add(id);
        models++;
        return true;
    }

    private static final Direction[] DIRS = { null, Direction.DOWN, Direction.UP, Direction.NORTH, Direction.SOUTH, Direction.WEST, Direction.EAST };

    private static void writeQuad(Minecraft mc, ClientLevel level, BlockState state, BakedQuad q, Direction cullDir, BlockPos at, Bin bin) {
        // Keep the masked grass fringe in front of its dirt base at grazing angles.
        boolean fringe = q.getSprite().contents().name().getPath().equals("block/grass_block_side_overlay");
        float offset = fringe ? 0.0005f : 0;
        int[] v = q.getVertices();
        int stride = v.length / 4;
        for (int i = 0; i < 4; i++) {
            int o = i * stride;
            bin.f32(Float.intBitsToFloat(v[o]) + offset * q.getDirection().getStepX())
               .f32(Float.intBitsToFloat(v[o + 1]) + offset * q.getDirection().getStepY())
               .f32(Float.intBitsToFloat(v[o + 2]) + offset * q.getDirection().getStepZ());
            bin.f32(Float.intBitsToFloat(v[o + 4])).f32(Float.intBitsToFloat(v[o + 5]));
        }
        int tint = 0xFFFFFFFF;
        if (q.isTinted()) tint = 0xFF000000 | mc.getBlockColors().getColor(state, level, at, q.getTintIndex());
        bin.u32(tint);
        // Cull face: vanilla culls a quad against its declared direction when it lies on the block boundary.
        // Quads returned for a direction are culled against that neighbour (vanilla semantics); null-direction quads never are.
        Direction d = q.getDirection();
        bin.u8(cullDir != null ? cullDir.get3DDataValue() : -1);
        bin.u8(d.get3DDataValue());
        bin.u8(q.isShade() ? 1 : 0);
        bin.u8(q.isTinted() && q.getTintIndex() == 0 ? 1 : 0);
    }

    private static boolean onBoundary(int[] v, int stride, Direction d) {
        for (int i = 0; i < 4; i++) {
            float c = switch (d.getAxis()) {
                case X -> Float.intBitsToFloat(v[i * stride]);
                case Y -> Float.intBitsToFloat(v[i * stride + 1]);
                case Z -> Float.intBitsToFloat(v[i * stride + 2]);
            };
            float target = d.getAxisDirection() == Direction.AxisDirection.POSITIVE ? 1f : 0f;
            if (Math.abs(c - target) > 1.0e-4f) return false;
        }
        return true;
    }

    private static int fluidQuads(Minecraft mc, ClientLevel level, BlockState state, FluidState fluid, Bin bin) {
        boolean water = fluid.is(net.minecraft.tags.FluidTags.WATER);
        TextureAtlasSprite sprite = mc.getTextureAtlas(net.minecraft.world.inventory.InventoryMenu.BLOCK_ATLAS).apply(
            new net.minecraft.resources.ResourceLocation("minecraft", water ? "block/water_still" : "block/lava_still"));
        int tint = 0xFF000000 | mc.getBlockColors().getColor(state, level, mc.player.blockPosition(), 0);
        float h = Math.max(0.1f, Math.min(1f, fluid.getOwnHeight()));
        float u0 = sprite.getU0(), u1 = sprite.getU1(), v0 = sprite.getV0(), v1 = sprite.getV1();
        float vh = v0 + (v1 - v0) * (1 - h);
        // Up, down, north, south, west, east (positions in block units; CCW as seen from outside).
        float[][] faces = {
            { 0, h, 0, 0, h, 1, 1, h, 1, 1, h, 0 },
            { 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 1 },
            { 1, h, 0, 1, 0, 0, 0, 0, 0, 0, h, 0 },
            { 0, h, 1, 0, 0, 1, 1, 0, 1, 1, h, 1 },
            { 0, h, 0, 0, 0, 0, 0, 0, 1, 0, h, 1 },
            { 1, h, 1, 1, 0, 1, 1, 0, 0, 1, h, 0 } };
        Direction[] dirs = { Direction.UP, Direction.DOWN, Direction.NORTH, Direction.SOUTH, Direction.WEST, Direction.EAST };
        for (int f = 0; f < 6; f++) {
            float[] p = faces[f];
            boolean top = dirs[f] == Direction.UP;
            float[][] uv = top || dirs[f] == Direction.DOWN
                ? new float[][] { { u0, v0 }, { u0, v1 }, { u1, v1 }, { u1, v0 } }
                : new float[][] { { u0, vh }, { u0, v1 }, { u1, v1 }, { u1, vh } };
            for (int i = 0; i < 4; i++) bin.f32(p[i * 3]).f32(p[i * 3 + 1]).f32(p[i * 3 + 2]).f32(uv[i][0]).f32(uv[i][1]);
            bin.u32(tint);
            bin.u8(top && h < 1f ? -1 : dirs[f].get3DDataValue());
            bin.u8(dirs[f].get3DDataValue());
            bin.u8(1); bin.u8(water ? 1 : 0);
        }
        return 6;
    }
}
