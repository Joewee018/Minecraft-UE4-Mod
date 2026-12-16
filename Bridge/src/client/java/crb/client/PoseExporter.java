package crb.client;

import com.google.gson.JsonArray;
import com.google.gson.JsonObject;
import com.mojang.blaze3d.vertex.PoseStack;
import crb.Bin;
import crb.Endpoint;
import crb.Wire;
import net.minecraft.client.Minecraft;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.client.renderer.LightTexture;
import net.minecraft.client.renderer.entity.EntityRenderer;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.resources.ResourceLocation;
import net.minecraft.util.Mth;
import net.minecraft.world.entity.Entity;

import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;
import org.slf4j.Logger;
import org.slf4j.LoggerFactory;

/**
 * Exports fresh Java pose frames every client tick: the real PlayerRenderer output (third person body, armor,
 * held items) and the real first-person ItemInHandRenderer output. Geometry is sent regardless of whether any
 * referenced texture has been (or can be) exported — the texture lane is independent.
 */
public final class PoseExporter {
    // Restore item-local UVs without changing the baked model, its silhouette or tint.
    // Mixed/custom atlas surfaces must remain intact if even one vertex is outside.
    private static String localEquipment(Minecraft mc, LocalPlayer player, Capture.Surface s,int count) {
        if(s.group>1 || !s.texture.contains("textures/atlas/"))return s.texture;
        boolean shield=s.texture.endsWith("shield_patterns.png");
        if(!shield && !s.texture.endsWith("blocks.png"))return s.texture;
        var atlas=mc.getTextureAtlas(new ResourceLocation(s.texture));
        for(var stack:player.getHandSlots()) {
            var item=stack.getItem();
            if(shield ? !(item instanceof net.minecraft.world.item.ShieldItem)
                    : !(item instanceof net.minecraft.world.item.SwordItem || item instanceof net.minecraft.world.item.DiggerItem))continue;
            ResourceLocation key=BuiltInRegistries.ITEM.getKey(item);
            for(int pass=0;pass<(shield?2:1);pass++){
                var id=shield?new ResourceLocation(pass==0?"entity/shield_base_nopattern":"entity/shield_base")
                    :new ResourceLocation(key.getNamespace(),"item/"+key.getPath());
                var sprite=atlas.apply(id);
                if(sprite==null || !id.equals(sprite.contents().name()))continue;
                float du=sprite.getU1()-sprite.getU0(),dv=sprite.getV1()-sprite.getV0();
                if(du<=0 || dv<=0)continue;
                boolean fits=true;
                for(int i=0;i<count;i++){
                    int o=i*9;
                    if(s.data[o+3]<sprite.getU0()-1e-6f || s.data[o+3]>sprite.getU1()+1e-6f ||
                       s.data[o+4]<sprite.getV0()-1e-6f || s.data[o+4]>sprite.getV1()+1e-6f){fits=false;break;}
                }
                if(!fits)continue;
                for(int i=0;i<count;i++){
                    int o=i*9;
                    s.data[o+3]=Mth.clamp((s.data[o+3]-sprite.getU0())/du,.0001f,.9999f);
                    s.data[o+4]=Mth.clamp((s.data[o+4]-sprite.getV0())/dv,.0001f,.9999f);
                }
                return id.getNamespace()+":textures/"+id.getPath()+".png";
            }
        }
        return s.texture;
    }

    private final crb.client.ec.CombatPose ecPose = new crb.client.ec.CombatPose();
    private static final Logger LOG = LoggerFactory.getLogger("crossover_rebuilt");
    public static final int STRIDE = 28;
    private long seq;
    public long frames, errors, overflowVertices;
    public String lastError = "";
    public float lastWalkPos, lastWalkSpeed;
    public int lastVertices;
    public long entityErrors;
    public static final int MAX_ENTITIES = 48;
    public static final double MAX_ENTITY_DIST = 64.0;

    public long seq() { return seq; }

    public void tick(Minecraft mc, Endpoint endpoint, TextureExporter textures, int epoch) {
        LocalPlayer p = mc.player;
        if (p == null || mc.level == null) return;
        // The entity dispatcher has no camera until the first level frame renders (name tags read it).
        if (mc.getEntityRenderDispatcher().camera == null) return;
        try {
            Capture cap = new Capture();
            float pt = 1.0f;
            // Third-person body: real PlayerRenderer, identity pose = feet-relative, world-aligned axes.
            cap.beginGroup(0);
            EntityRenderer<? super LocalPlayer> renderer = mc.getEntityRenderDispatcher().getRenderer(p);
            float yaw = Mth.lerp(pt, p.yRotO, p.getYRot());
            PoseStack body = new PoseStack();
            ecPose.begin(body,p);
            try {
                renderer.render(p, yaw, pt, body, cap, LightTexture.FULL_BRIGHT);
            // First-person hands and held item: real ItemInHandRenderer, OpenGL view space.
                cap.beginGroup(1);
                mc.gameRenderer.itemInHandRenderer.renderHandsWithItems(pt, new PoseStack(), cap, p, LightTexture.FULL_BRIGHT);
            } finally { ecPose.end(); }
            // World entities (mobs, items, armor stands - e.g. From The Fog's Herobrine rig, projectiles): the real
            // EntityRenderDispatcher output, feet-relative to the player like group 0. Bounded by count and by the
            // shared vertex budget (they are captured last, so overflow never costs the player's own pose).
            cap.beginGroup(2);
            var dispatcher = mc.getEntityRenderDispatcher();
            List<Entity> near = new ArrayList<>();
            for (Entity e : mc.level.entitiesForRendering()) {
                if (e instanceof net.minecraft.world.entity.boss.enderdragon.EndCrystal || e instanceof net.minecraft.world.entity.projectile.EyeOfEnder || e == p || e.isRemoved() || e.distanceToSqr(p) > MAX_ENTITY_DIST * MAX_ENTITY_DIST) continue;
                near.add(e);
            }
            near.sort(Comparator.comparingDouble(e -> e.distanceToSqr(p)));
            JsonArray ents = new JsonArray();
            for (int i = 0; i < near.size() && i < MAX_ENTITIES; i++) {
                Entity e = near.get(i);
                try {
                    cap.source = e.getStringUUID();
                    PoseStack hull=new PoseStack();
                    if(e instanceof net.minecraft.world.entity.vehicle.Boat){
                        var wave=crb.ServerOps.wave(e);
                        // Rotate about the keel in world axes before the renderer applies yaw.
                        hull.translate(e.getX()-p.getX(),e.getY()-p.getY()+wave.h(),e.getZ()-p.getZ());
                        hull.mulPose(com.mojang.math.Axis.ZP.rotation((float)Math.atan(Math.max(-.28,Math.min(.28,wave.dx())))));
                        hull.mulPose(com.mojang.math.Axis.XP.rotation((float)-Math.atan(Math.max(-.28,Math.min(.28,wave.dz())))));
                        hull.translate(p.getX()-e.getX(),p.getY()-e.getY(),p.getZ()-e.getZ());
                    }
                    try { dispatcher.render(e, e.getX() - p.getX(), e.getY() - p.getY(), e.getZ() - p.getZ(), e.getYRot(), pt, hull, cap, dispatcher.getPackedLightCoords(e, pt)); }
                    finally { crb.client.ec.MobMotion.restore(); }
                    JsonObject eo = new JsonObject();
                    eo.addProperty("type", BuiltInRegistries.ENTITY_TYPE.getKey(e.getType()).toString());
                    eo.addProperty("x", e.getX()); eo.addProperty("y", e.getY()); eo.addProperty("z", e.getZ());
                    ents.add(eo);
                } catch (Throwable t) { entityErrors++; lastError = "entity " + e.getType() + ": " + t; }
            }

            // Animated blocks have no static terrain quads. Use the running client's own renderer
            // and resource pack. Never create or load chunks to collect them.
            var blocks = new ArrayList<net.minecraft.world.level.block.entity.BlockEntity>();
            int px = p.blockPosition().getX() >> 4, pz = p.blockPosition().getZ() >> 4;
            for (int x = px-2; x <= px+2; x++) for (int z = pz-2; z <= pz+2; z++) {
                var chunk = mc.level.getChunkSource().getChunk(x, z, net.minecraft.world.level.chunk.ChunkStatus.FULL, false);
                if (chunk == null) continue;
                for (var be : chunk.getBlockEntities().values()) {
                    if (be.isRemoved() || !be.getBlockPos().closerToCenterThan(p.position(), 32)) continue;
                    if (be.getBlockState().getRenderShape() == net.minecraft.world.level.block.RenderShape.ENTITYBLOCK_ANIMATED
                        || be instanceof net.minecraft.world.level.block.entity.EnchantmentTableBlockEntity
                        || be instanceof net.minecraft.world.level.block.entity.SignBlockEntity) blocks.add(be);
                }
            }
            blocks.sort(Comparator.comparingDouble(be -> be.getBlockPos().distToCenterSqr(p.position())));
            for (int i=0; i<Math.min(24, blocks.size()) && cap.total < Capture.MAX_VERTICES - 512; i++) {
                var be = blocks.get(i);
                if(be instanceof net.minecraft.world.level.block.entity.EnchantmentTableBlockEntity altar)RitualClient.visit(mc,altar);
                var pos = be.getBlockPos();
                // The gallery mesh already contains the lid and latch. Keep the normal
                // block entity path everywhere outside the three display slots.
                if ("gallery2".equals(crb.ServerOps.activeFixture) && pos.getY()==crb.Fixtures.FLOOR_Y+2 &&
                    pos.getZ()==33 && (pos.getX()==0||pos.getX()==3||pos.getX()==6) &&
                    mc.level.getBlockState(pos.below()).is(net.minecraft.world.level.block.Blocks.CHISELED_POLISHED_BLACKSTONE) &&
                    (be.getBlockState().is(net.minecraft.world.level.block.Blocks.CHEST) ||
                     be.getBlockState().is(net.minecraft.world.level.block.Blocks.ENDER_CHEST) ||
                     be.getBlockState().is(net.minecraft.world.level.block.Blocks.PURPLE_SHULKER_BOX))) continue;
                PoseStack transform = new PoseStack();
                transform.translate(pos.getX()-p.getX(), pos.getY()-p.getY(), pos.getZ()-p.getZ());
                try {
                    cap.source = "block:" + pos.asLong() + ":" + BuiltInRegistries.BLOCK_ENTITY_TYPE.getKey(be.getType());
                    var blockRenderer = mc.getBlockEntityRenderDispatcher().getRenderer(be);
                    if (blockRenderer != null) blockRenderer.render(be, pt, transform, cap,
                        net.minecraft.client.renderer.LevelRenderer.getLightColor(mc.level, pos), net.minecraft.client.renderer.texture.OverlayTexture.NO_OVERLAY);
                } catch (RuntimeException ex) { entityErrors++; lastError = "block entity " + pos + ": " + ex; }
            }
            Bin bin = new Bin(cap.total * STRIDE + 64, Capture.MAX_VERTICES * STRIDE);
            JsonArray groups = new JsonArray();
            JsonArray debug = new JsonArray();
            for (Capture.Surface s : cap.surfaces) {
                int count = s.vertices - (s.vertices % 4);
                if (count <= 0) continue;
                JsonObject g = new JsonObject();
                String surfaceTexture=localEquipment(mc,p,s,count);
                g.addProperty("g", s.group); g.addProperty("tex", surfaceTexture); g.addProperty("layer", s.layer); g.addProperty("count", count);
                if (s.group == 2) g.add("spans", s.spans);
                groups.add(g);
                if (!surfaceTexture.isEmpty()) textures.request(new ResourceLocation(surfaceTexture));
                float[] d = s.data;
                // Debug summary per surface: bounds of positions and UVs as exported (compared against Unreal).
                float[] mn = { Float.MAX_VALUE, Float.MAX_VALUE, Float.MAX_VALUE, Float.MAX_VALUE, Float.MAX_VALUE };
                float[] mx = { -Float.MAX_VALUE, -Float.MAX_VALUE, -Float.MAX_VALUE, -Float.MAX_VALUE, -Float.MAX_VALUE };
                for (int i = 0; i < count; i++) for (int k = 0; k < 5; k++) { mn[k] = Math.min(mn[k], d[i * 9 + k]); mx[k] = Math.max(mx[k], d[i * 9 + k]); }
                JsonObject dg = g.deepCopy();
                JsonArray b = new JsonArray(); for (int k = 0; k < 5; k++) { b.add(mn[k]); b.add(mx[k]); }
                dg.add("xyzuvMinMax", b);
                debug.add(dg);
                for (int i = 0; i < count; i++) {
                    int o = i * 9;
                    bin.f32(d[o]).f32(d[o + 1]).f32(d[o + 2]).f32(d[o + 3]).f32(d[o + 4]);
                    bin.u32(Float.floatToRawIntBits(d[o + 5]));
                    bin.u8(Math.round(Mth.clamp(d[o + 6], -1, 1) * 127)).u8(Math.round(Mth.clamp(d[o + 7], -1, 1) * 127)).u8(Math.round(Mth.clamp(d[o + 8], -1, 1) * 127)).u8(0);
                }
            }
            overflowVertices += cap.overflow;
            DebugCapture.lastSurfaces = debug;
            JsonObject j = new JsonObject();
            j.addProperty("seq", ++seq);
            j.addProperty("tick", mc.level.getGameTime());
            j.addProperty("epoch", epoch);
            j.addProperty("dimension", mc.level.dimension().location().toString());
            j.addProperty("x", p.getX()); j.addProperty("y", p.getY()); j.addProperty("z", p.getZ());
            lastWalkPos = p.walkAnimation.position();
            lastWalkSpeed = p.walkAnimation.speed();
            j.addProperty("walkPos", lastWalkPos);
            j.addProperty("walkSpeed", lastWalkSpeed);
            j.addProperty("attack", p.getAttackAnim(pt));
            // Vanilla view-bobbing inputs (GameRenderer.bobView), so Unreal can bob camera + hands identically.
            j.addProperty("yaw", p.getYRot()); j.addProperty("pitch", p.getXRot());
            j.addProperty("walkDist", p.walkDist); j.addProperty("walkDistO", p.walkDistO);
            j.addProperty("bob", p.bob); j.addProperty("oBob", p.oBob);
            j.addProperty("using", p.isUsingItem());
            j.addProperty("mainhand", BuiltInRegistries.ITEM.getKey(p.getMainHandItem().getItem()).toString());
            j.addProperty("overflow", cap.overflow);
            j.add("groups", groups);
            j.add("entities", ents);
            lastVertices = bin.size() / STRIDE;
            endpoint.latest(Endpoint.LANE_POSE, Wire.POSE, j.toString(), bin.toArray());
            frames++;
        } catch (Throwable t) {
            errors++;
            lastError = t.toString();
            if (errors < 5 || errors % 200 == 0) LOG.warn("Pose capture failed (frame skipped, next tick retries): {}", t.toString());
        }
    }
}
