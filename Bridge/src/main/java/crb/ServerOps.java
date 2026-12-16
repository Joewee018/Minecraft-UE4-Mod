package crb;

import com.google.gson.JsonArray;
import com.google.gson.JsonObject;
import net.minecraft.core.BlockPos;
import net.minecraft.core.particles.ParticleTypes;
import net.minecraft.server.MinecraftServer;
import net.minecraft.server.level.ServerLevel;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.sounds.SoundEvents;
import net.minecraft.sounds.SoundSource;
import net.minecraft.world.entity.player.Inventory;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.level.GameType;
import net.minecraft.world.level.block.Block;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.levelgen.FlatLevelSource;
import net.minecraft.world.phys.BlockHitResult;
import net.minecraft.world.phys.HitResult;
import net.minecraft.world.phys.Vec3;

import java.util.ArrayList;
import java.util.Iterator;
import java.util.List;
import java.util.UUID;
import java.util.function.Consumer;

/**
 * Server-thread operations: debug fixtures, game mode, gravity gun, Herobrine (From The Fog) control. Every method here must run on the
 * integrated server thread (callers use server.execute). Results/events are reported through the sink.
 */
public final class ServerOps {
    public static final String TEST_WORLD_PREFIX = "crb-superflat";
    public static final int MAX_FIXTURE_BLOCKS = 4096;

    /** Immutable snapshot published for the client exporter (read from the client thread). */
    public record GravityView(boolean holding, int stateId, double x, double y, double z, double distance, long sinceTick) {}
    public static volatile GravityView gravityView = new GravityView(false, 0, 0, 0, 0, 0, 0);
    public static volatile String activeFixture = "";

    private volatile Consumer<JsonObject> events = e -> { };
    /** UUID of the player the Unreal host controls (set by the client side). */
    public static volatile UUID controlledPlayer;
    private Fixtures.Active fixture;
    private BlockState held;
    private BlockPos heldOrigin;
    private double heldDistance = 4.0;
    private long tick;
    private AxeEntity axe;
    private final java.util.Map<UUID, Long> meleeHits = new java.util.HashMap<>();

    public void setEventSink(Consumer<JsonObject> sink) { this.events = sink == null ? e -> { } : sink; }

    public static boolean isDisposableWorld(MinecraftServer server) {
        if (!Boolean.getBoolean("crb.devWorld")) return false;
        String name = server.getWorldData().getLevelName();
        ServerLevel level = server.overworld();
        return name != null && name.startsWith(TEST_WORLD_PREFIX) && level.getChunkSource().getGenerator() instanceof FlatLevelSource;
    }

    public static final String DEBUG_WORLD_PREFIX = "crb-debug";

    /** Any world this project created for itself (the superflat test world or the vanilla debug-mode world). */
    public static boolean isDevWorld(MinecraftServer server) {
        if (!Boolean.getBoolean("crb.devWorld")) return false;
        String name = server.getWorldData().getLevelName();
        return name != null && (name.startsWith(TEST_WORLD_PREFIX) || name.startsWith(DEBUG_WORLD_PREFIX) || Woodland.NAME.equals(name) || isMapWorld(server));
    }

    /** A map imported through the Maps menu (Work\\mc\\saves\\crb-map-*): ops allowed, the Zombies arena is not. */
    public static boolean isMapWorld(MinecraftServer server) {
        if (!Boolean.getBoolean("crb.devWorld")) return false;
        return server.getWorldPath(net.minecraft.world.level.storage.LevelResource.ROOT).toAbsolutePath().normalize().getFileName().toString().startsWith("crb-map-");
    }

    static ServerPlayer player(MinecraftServer server, UUID id) {
        return server.getPlayerList().getPlayer(id);
    }

    // Run the entire transfer on the integrated server thread. Never construct
    // an item from the UI payload. The actual slot supplies its full item data.
    private JsonObject stackAction(ServerPlayer p, JsonObject args) {
        var menu=p.containerMenu;
        int index=args.get("slot").getAsInt();
        int amount=args.get("amount").getAsInt();
        boolean drop=args.get("drop").getAsBoolean();
        if(!p.isAlive() || p.isSpectator() || p.isCreative() || !menu.stillValid(p)
                || menu.containerId!=args.get("menuId").getAsInt() || !menu.getCarried().isEmpty()
                || index<0 || index>=menu.slots.size())return err("inventory changed");
        var slot=menu.getSlot(index);
        var stack=slot.getItem();
        if(slot.container!=p.getInventory() || slot.getContainerSlot()<0 || slot.getContainerSlot()>=36
                || !slot.isActive() || !slot.mayPickup(p) || stack.isEmpty()
                || amount<1 || amount>stack.getCount() || (!drop && amount==stack.getCount())
                || stack.getCount()!=args.get("count").getAsInt()
                || stack.getDamageValue()!=args.get("damage").getAsInt()
                || !net.minecraft.core.registries.BuiltInRegistries.ITEM.getKey(stack.getItem()).toString().equals(args.get("id").getAsString()))
            return err("stack changed");
        var taken=slot.safeTake(amount,amount,p);
        if(taken.isEmpty())return err("cannot take item");
        if(drop){
            if(p.drop(taken,true)==null){
                slot.safeInsert(taken);
                menu.broadcastChanges();
                return err("drop unavailable");
            }
        }else menu.setCarried(taken);
        menu.broadcastChanges();
        return ok(drop?"dropped":"split");
    }

    public JsonObject handle(MinecraftServer server, UUID playerId, String op, JsonObject args) {
        ServerPlayer p = player(server, playerId);
        if (p == null) return err("no server player");
        if("inv.stack".equals(op))return stackAction(p,args);
        if("oath.ring".equals(op))return Oath.in(p).toggle(p)?ok(op):err("Ring is sealed");
        boolean disposable = isDisposableWorld(server);
        if(disposable && fixture!=null && "ritual".equals(activeFixture) && Ritual.lab(server) && op.startsWith("test.ritual.")){
            var level=p.serverLevel();
            var at=new net.minecraft.core.BlockPos(5,Fixtures.FLOOR_Y+1,6);
            switch(op){
                case "test.ritual.open" -> p.openMenu(level.getBlockState(at).getMenuProvider(level,at));
                case "test.ritual.block","test.ritual.clear" -> fixture.put(level,6,at.getY(),6,
                    (op.endsWith("block")?Blocks.STONE:Blocks.AIR).defaultBlockState());
                case "test.ritual.fill" -> {
                    if(!(p.containerMenu instanceof net.minecraft.world.inventory.EnchantmentMenu m))return err("no table");
                    m.clicked(29,0,net.minecraft.world.inventory.ClickType.QUICK_MOVE,p);
                    m.clicked(30,0,net.minecraft.world.inventory.ClickType.QUICK_MOVE,p);
                    m.broadcastChanges();
                }
                case "test.ritual.wear" -> {
                    if(!(p.containerMenu instanceof net.minecraft.world.inventory.EnchantmentMenu m))return err("no table");
                    m.clicked(0,0,net.minecraft.world.inventory.ClickType.QUICK_MOVE,p);
                    p.setItemSlot(net.minecraft.world.entity.EquipmentSlot.HEAD,new net.minecraft.world.item.ItemStack(net.minecraft.world.item.Items.IRON_HELMET));
                    Ritual.syncArmor(p,0);
                    m.broadcastChanges();
                }
                case "test.ritual.worn" -> {
                    if(!p.getItemBySlot(net.minecraft.world.entity.EquipmentSlot.HEAD).isEnchanted() ||
                        !p.containerMenu.getSlot(0).getItem().isEmpty())return err("armor not enchanted in place");
                }
                case "test.ritual.mage" -> {
                    Oath.in(p).discoverInLab(p);
                    if(Sorcerer.summon(p,at)==null)return err("no place for mentor");
                }
                case "test.ritual.lesson" -> {
                    var mentor=Sorcerer.summon(p,at);
                    var oath=Oath.in(p);
                    if(mentor==null || !oath.canMeetSorcerer(p))return err("mentor unavailable");
                    mentor.moveTo(p.getX(),p.getY(),p.getZ(),0,0);
                    Sorcerer.speak(p,mentor);
                    if(!oath.enrolled(p) || !oath.canMeetSorcerer(p))return err("lesson bypass");
                    var held=p.getMainHandItem();
                    var shard=new net.minecraft.world.item.ItemStack(net.minecraft.world.item.Items.AMETHYST_SHARD);
                    try{
                        p.setItemInHand(net.minecraft.world.InteractionHand.MAIN_HAND,shard);
                        Sorcerer.speak(p,mentor);
                    }finally{p.setItemInHand(net.minecraft.world.InteractionHand.MAIN_HAND,held);}
                    if(!shard.isEmpty() || !oath.equipped(p))return err("lesson incomplete");
                }
                case "test.ritual.reject" -> {
                    if(!(p.containerMenu instanceof net.minecraft.world.inventory.EnchantmentMenu m) || m.clickMenuButton(p,2))return err("incomplete table accepted");
                }
                default -> {return err("unknown laboratory operation");}
            }
            return ok(op);
        }
        if(disposable && "test.woodland".equals(op) && "1".equals(System.getenv("CRB_TEST_WOODLAND"))){
            var ctx=net.minecraft.world.phys.shapes.CollisionContext.of(p);
            var at=p.blockPosition();
            var leaf=Blocks.OAK_LEAVES.defaultBlockState();
            var level=p.serverLevel();
            if(!leaf.getCollisionShape(level,at,ctx).isEmpty() || leaf.getCollisionShape(level,at).isEmpty()
                    || Blocks.OAK_LOG.defaultBlockState().getCollisionShape(level,at,ctx).isEmpty())
                return ok("invalid brush collision");
            Woodland.plant(p);
            return ok("woodland planted");
        }
        if(disposable && fixture!=null && "sm64".equals(activeFixture) && op.startsWith("test.work.")){
            var level=p.serverLevel();
            int y=Fixtures.FLOOR_Y+1;
            if(op.equals("test.work.check")){
                return ok(level.getBlockState(new net.minecraft.core.BlockPos(18,y,3)).isAir()?"mined":"still solid");
            }
            if(op.equals("test.work.ate"))return ok(p.getInventory().getItem(8).getCount()==1?"ate one":"wrong count");
            boolean wood=op.endsWith("wood"),food=op.endsWith("food"),hand=op.endsWith("hand");
            var item=wood?net.minecraft.world.item.Items.DIAMOND_AXE:food?net.minecraft.world.item.Items.APPLE:net.minecraft.world.item.Items.DIAMOND_PICKAXE;
            if(food)p.getFoodData().setFoodLevel(12);
            else fixture.put(level,18,y,3,(wood?Blocks.OAK_LOG:hand?Blocks.DIRT:Blocks.STONE).defaultBlockState());
            p.getInventory().setItem(8,hand?net.minecraft.world.item.ItemStack.EMPTY:new net.minecraft.world.item.ItemStack(item,food?2:1));
            p.inventoryMenu.broadcastChanges();
            return ok("equipped");
        }
        if(disposable && fixture!=null && "water".equals(activeFixture) && "test.stackDrops".equals(op)){
            int count=0;
            for(var e:p.serverLevel().getEntitiesOfClass(net.minecraft.world.entity.item.ItemEntity.class,p.getBoundingBox().inflate(6)))
                if(e.getItem().is(Blocks.OAK_PLANKS.asItem())) count+=e.getItem().getCount();
            return ok("planks on ground "+count);
        }
        if(disposable && fixture!=null && "water".equals(activeFixture) && "test.workbench".equals(op)){
            int y=Fixtures.FLOOR_Y+1;
            var level=p.serverLevel();
            fixture.put(level,18,y,3,Blocks.CRAFTING_TABLE.defaultBlockState());
            fixture.put(level,22,y,3,Blocks.CHEST.defaultBlockState());
            fixture.put(level,26,y,3,Blocks.LEVER.defaultBlockState().setValue(
                net.minecraft.world.level.block.LeverBlock.FACE,net.minecraft.world.level.block.state.properties.AttachFace.FLOOR));
            for(int x=16;x<=20;x++)fixture.put(level,x,y,5,Blocks.GRASS_BLOCK.defaultBlockState());
            for(int i=9;i<11;i++)p.getInventory().setItem(i,new net.minecraft.world.item.ItemStack(Blocks.OAK_LOG));
            p.getInventory().setItem(11,net.minecraft.world.item.ItemStack.EMPTY);
            p.getInventory().setItem(12,net.minecraft.world.item.ItemStack.EMPTY);
            p.inventoryMenu.broadcastChanges();
            return ok("workbench ready");
        }
        if(disposable && "test.fall".equals(op)){
            // Exercise presentation through damage events in the test world only.
            p.invulnerableTime=0;
            p.setHealth(p.getMaxHealth());
            boolean blast=args.has("blast") && args.get("blast").getAsBoolean();
            if(blast)p.hurt(p.damageSources().explosion(null,null),60);
            else {
                p.hurt(p.damageSources().generic(),8);
                probeHealTick=server.getTickCount()+32;
            }
            return ok("impact");
        }
        if(disposable && fixture!=null && "water".equals(activeFixture) && "gate.demo".equals(op)){
            var level=p.serverLevel();
            int ground=Fixtures.FLOOR_Y;
            var obs=net.minecraft.world.level.block.Blocks.OBSIDIAN.defaultBlockState();
            var frame=net.minecraft.world.level.block.Blocks.END_PORTAL_FRAME.defaultBlockState();
            switch(args.get("stage").getAsInt()){
                case 0 -> {
                    // Drain only the two test lanes. Leave the original floor
                    // in the fixture's undo map so cleanup restores the world.
                    for(int x=-7;x<=6;x++)for(int z=1;z<=10;z++)if(Math.abs(x)>=2)
                        fixture.put(level,x,ground,z,net.minecraft.world.level.block.Blocks.STONE_BRICKS.defaultBlockState());
                    for(int x=3;x<=6;x++)for(int y=0;y<=4;y++)
                        fixture.put(level,x,ground+y,6,x==3 || x==6 || y==0 || y==4?obs:net.minecraft.world.level.block.Blocks.AIR.defaultBlockState());
                    for(var dir:net.minecraft.core.Direction.Plane.HORIZONTAL)for(int n=-1;n<=1;n++){
                        int x=-5+dir.getStepX()*2+dir.getStepZ()*n,z=6+dir.getStepZ()*2+dir.getStepX()*n;
                        fixture.put(level,x,ground,z,frame.setValue(net.minecraft.world.level.block.EndPortalFrameBlock.FACING,dir.getOpposite())
                            .setValue(net.minecraft.world.level.block.EndPortalFrameBlock.HAS_EYE,!(x==-5 && z==4)));
                    }
                    p.teleportTo(level,5.,ground+1,1.,0,0);
                }
                case 1 -> {
                    fixture.put(level,4,ground+1,6,net.minecraft.world.level.block.Blocks.FIRE.defaultBlockState());
                    if(!level.getBlockState(new net.minecraft.core.BlockPos(4,ground+1,6)).is(net.minecraft.world.level.block.Blocks.NETHER_PORTAL))return err("ignition failed");
                    // Exercise the live equipment snapshot near a lit frame in the disposable test lane.
                    p.teleportTo(level,5.,ground+1,2.8,0,0);
                    p.setItemSlot(net.minecraft.world.entity.EquipmentSlot.OFFHAND,
                            new net.minecraft.world.item.ItemStack(net.minecraft.world.item.Items.GOLD_INGOT));
                    p.inventoryMenu.broadcastChanges();
                }
                case 2 -> {
                    p.setItemSlot(net.minecraft.world.entity.EquipmentSlot.OFFHAND,net.minecraft.world.item.ItemStack.EMPTY);
                    p.inventoryMenu.broadcastChanges();
                    p.teleportTo(level,-4.5,ground+1,2.1,0,0);
                    var eye=new net.minecraft.world.entity.projectile.EyeOfEnder(level,-4.5,ground+2,4.);
                    eye.signalTo(new net.minecraft.core.BlockPos(-4,ground+5,12));
                    if(level.addFreshEntity(eye))fixture.testEntities.add(eye);
                }
                case 3 -> {
                    var at=new net.minecraft.core.BlockPos(-5,ground,4);
                    fixture.put(level,-5,ground,4,level.getBlockState(at).setValue(net.minecraft.world.level.block.EndPortalFrameBlock.HAS_EYE,true));
                    if(net.minecraft.world.level.block.EndPortalFrameBlock.getOrCreatePortalShape().find(level,at)==null)return err("incomplete ring");
                    for(int x=-6;x<=-4;x++)for(int z=5;z<=7;z++)
                        fixture.put(level,x,ground,z,net.minecraft.world.level.block.Blocks.END_PORTAL.defaultBlockState());
                }
                case 4 -> {
                    p.teleportTo(level,5.,ground+1,7.25,0,0);
                    var crystal=new net.minecraft.world.entity.boss.enderdragon.EndCrystal(level,5.,ground+1,10.25);
                    crystal.setInvulnerable(true);
                    crystal.setShowBottom(true);
                    if(!level.addFreshEntity(crystal))return err("crystal spawn failed");
                    fixture.testEntities.add(crystal);
                }
                case 5 -> {
                    for(var e:fixture.testEntities)if(e instanceof net.minecraft.world.entity.boss.enderdragon.EndCrystal)e.discard();
                }
                default -> {return err("unknown portal demo");}
            }
            return ok("portal demo");
        }
        if(disposable && fixture!=null && "water".equals(activeFixture) && "float.prepare".equals(op)){
            p.getInventory().setItem(p.getInventory().selected,new net.minecraft.world.item.ItemStack(net.minecraft.world.item.Items.COBBLESTONE,3));
            p.inventoryMenu.broadcastChanges();
            for(int i=0;i<2;i++){
                var stack=new net.minecraft.world.item.ItemStack(i==0?net.minecraft.world.item.Items.OAK_PLANKS:net.minecraft.world.item.Items.IRON_INGOT);
                var probe=new net.minecraft.world.entity.item.ItemEntity(p.serverLevel(),3.6,Fixtures.FLOOR_Y+1.35,4.5+2*i,stack);
                probe.setDeltaMovement(0,-.08,0);
                probe.setNoPickUpDelay();
                if(p.serverLevel().addFreshEntity(probe))fixture.testEntities.add(probe);
            }
            return ok("samples");
        }
        if(disposable && fixture!=null && "water".equals(activeFixture) && "float.inspect".equals(op)){
            boolean wood=false,iron=false;
            for(var e:fixture.testEntities) if(e instanceof net.minecraft.world.entity.item.ItemEntity item && waves.containsKey(e.getUUID())){
                if(item.getItem().is(net.minecraft.world.item.Items.OAK_PLANKS))wood=e.getY()>Fixtures.FLOOR_Y+.4;
                if(item.getItem().is(net.minecraft.world.item.Items.IRON_INGOT))iron=e.getY()<Fixtures.FLOOR_Y-.45;
            }
            return wood && iron && p.getMainHandItem().isEmpty()?ok("settled"):err("wood="+wood+" iron="+iron+" remaining="+p.getMainHandItem().getCount());
        }
        if ("water.motion".equals(op)) {
            if (!server.isSingleplayer() || !isDevWorld(server)) return err("local project worlds only");
            for (var entry : args.getAsJsonArray("loads")) {
                var row=entry.getAsJsonArray();
                if(row.size()!=6) continue;
                var e=p.serverLevel().getEntity(row.get(0).getAsInt());
                if(!(e instanceof net.minecraft.world.entity.vehicle.Boat || e instanceof net.minecraft.world.entity.item.ItemEntity)
                    || e.distanceToSqr(p)>256 || !e.isInWater()) continue;
                double h=row.get(1).getAsDouble(), dx=row.get(2).getAsDouble(), dz=row.get(3).getAsDouble();
                double x=row.get(4).getAsDouble(), z=row.get(5).getAsDouble();
                if(!(Math.abs(h)<8 && Math.hypot(dx,dz)<10 && Math.hypot(x,z)<32)) continue;
                var id=e.getUUID();
                var old=waves.getOrDefault(id,Wave.REST);
                waves.put(id,new Wave(server.getTickCount()+7,old.h+.33*(net.minecraft.util.Mth.clamp(h,-.36,.42)-old.h),
                    old.dx+.32*(dx-old.dx),old.dz+.32*(dz-old.dz),x,z));
            }
            return ok("water loads");
        }
        if("snow.inspect".equals(op) && disposable){
            var speed=p.getAttribute(net.minecraft.world.entity.ai.attributes.Attributes.MOVEMENT_SPEED);
            return ok(speed!=null && speed.getModifier(SNOW_DRAG)!=null?"resisting":"free");
        }
        if ("snow.contact".equals(op)) {
            if (!isDevWorld(server) || !server.isSingleplayer())return err("project world required");
            double depth=args.get("depth").getAsDouble();
            if(!(depth>=0 && depth<=3))return err("invalid snow depth");
            snowExpires=server.getTickCount()+12;
            setSnowDrag(p,p.getAbilities().flying || p.isSpectator() || !p.onGround()?0:depth);
            return ok("snow contact");
        }
        if ("climate.apply".equals(op)) {
            if (!isDevWorld(server) || !server.isSingleplayer()) return err("local project worlds only");
            if(args.has("testOnly") && !isDisposableWorld(server)) return err("disposable test world required");
            return applyClimate(p,args);
        }
        if (op.startsWith("pp.")) {
            // Physics & Portal mod, server side: portals, physics objects, course, position reset.
            switch (op) {
                case "pp.shoot": return ok(crb.pp.Portals.INSTANCE.shoot(p, args.has("which") ? args.get("which").getAsInt() : 0));
                case "pp.clearPortals": crb.pp.Portals.INSTANCE.clear(); return ok("portals removed");
                case "pp.portal": {
                    if (!isDevWorld(server)) return err("pp.portal is limited to this project's dev worlds");
                    net.minecraft.core.BlockPos bp = new net.minecraft.core.BlockPos(args.get("x").getAsInt(), args.get("y").getAsInt(), args.get("z").getAsInt());
                    net.minecraft.core.Direction face = net.minecraft.core.Direction.byName(args.get("face").getAsString());
                    if (face == null) return err("bad face");
                    String m = crb.pp.Portals.INSTANCE.place(p.serverLevel(), args.get("which").getAsInt(), bp, face, p.getYRot());
                    return m.startsWith("portal ") ? ok(m) : err(m);
                }
                case "pp.object": {
                    JsonObject r = ok("physics object"); r.addProperty("uuid", crb.pp.Portals.INSTANCE.spawnObject(p, args.has("speed") ? args.get("speed").getAsDouble() : 8)); return r;
                }
                case "pp.prop": {
                    if (!isDevWorld(server)) return err("pp.prop is limited to this project's dev worlds");
                    return ok(crb.pp.PPProps.spawn(p, args.has("kind") ? args.get("kind").getAsString() : "ramp"));
                }
                case "pp.propClear": return ok(crb.pp.PPProps.clear());
                case "pp.cleanup": crb.pp.Portals.INSTANCE.cleanup(server); return ok("portals and physics objects removed");
                case "pp.home": {
                    if (!isDevWorld(server)) return err("pp.home is limited to this project's dev worlds");
                    p.teleportTo(0.5, Fixtures.FLOOR_Y + 1, 0.5); p.setDeltaMovement(Vec3.ZERO); return ok("reset world position");
                }
                default: return err("unknown op " + op);
            }
        }
        if (op.startsWith("ec.")) return crb.ec.EldenCombat.INSTANCE.op(p, op, args, isDevWorld(server));   // Minecraft x Elden Combat
        if (op.startsWith("c64.")) {
            if ((op.equals("c64.give") || op.equals("c64.drop") || op.equals("c64.hurt")) && !isDevWorld(server)) return err(op + " is limited to this project's dev worlds");
            return crb.c64.Craft64.INSTANCE.op(p, op, args);
        }
        switch (op) {
            case "world.info": {
                JsonObject r = ok("world");
                r.addProperty("levelName", server.getWorldData().getLevelName());
                r.addProperty("generator", server.overworld().getChunkSource().getGenerator().getClass().getSimpleName());
                r.addProperty("superflat", server.overworld().getChunkSource().getGenerator() instanceof FlatLevelSource);
                r.addProperty("disposable", disposable);
                r.addProperty("fixture", activeFixture);
                return r;
            }
            case "player.reset": {
                if (!disposable) return err("player.reset is limited to the disposable superflat test world");
                p.teleportTo(p.serverLevel(), 0.5, Fixtures.FLOOR_Y + 1, 0.5, 0f, 0f);
                p.setDeltaMovement(Vec3.ZERO);
                p.resetFallDistance();
                return ok("player reset");
            }
            case "fixture.list": {
                JsonObject r = ok("fixtures");
                JsonArray a = new JsonArray();
                for (Fixtures.Kind k : Fixtures.Kind.values()) { if(k==Fixtures.Kind.RITUAL && !Ritual.lab(server))continue; JsonObject o = new JsonObject(); o.addProperty("id", k.id); o.addProperty("label", k.label); a.add(o); }
                r.add("fixtures", a);
                return r;
            }
            case "fixture.toggle": {
                if (!disposable) return err("fixtures are limited to the disposable superflat test world");
                String id = args.has("id") ? args.get("id").getAsString() : "";
                Fixtures.Kind kind = Fixtures.Kind.byId(id);
                if (kind==Fixtures.Kind.RITUAL && !Ritual.lab(server))return err("private lab");
                if (kind == null) return err("unknown fixture " + id);
                boolean wasActive = fixture != null && fixture.kind == kind;
                if (fixture != null) { fixture.restore(server, p); fixture = null; activeFixture = ""; }
                if (wasActive) {
                    JsonObject r = ok("fixture off: " + kind.label); r.addProperty("active", ""); return r;
                }
                fixture = Fixtures.apply(kind, server, p);
                activeFixture = kind.id;
                JsonObject r = ok("fixture on: " + kind.label + " (" + fixture.blockCount() + " blocks)");
                r.addProperty("active", kind.id);
                return r;
            }
            case "fixture.off": {
                if (fixture != null) { fixture.restore(server, p); fixture = null; activeFixture = ""; }
                return ok("fixtures off");
            }
            case "time.set": {
                if (!disposable) return err("time.set is limited to the disposable test world");
                p.serverLevel().setDayTime(args.get("time").getAsLong());
                return ok("time set");
            }
            case "gravity.grab": return gravityGrab(p);
            case "gravity.release": return gravityRelease(p, true);
            case "gravity.distance": {
                if (held == null) return err("not holding a block");
                double d = args.has("value") ? args.get("value").getAsDouble() : heldDistance + (args.has("delta") ? args.get("delta").getAsDouble() : 0);
                heldDistance = Math.max(2.0, Math.min(10.0, d));
                publishGravity(p);
                JsonObject r = ok("distance"); r.addProperty("distance", heldDistance); return r;
            }
            case "gamemode.set": {
                // Survival <-> creative (and spectator) for this project's own dev worlds, via vanilla setGameMode
                // (which syncs abilities and the client's game mode exactly like /gamemode).
                if (!isDevWorld(server)) return err("game mode switching is limited to this project's dev worlds");
                String m = args.has("mode") ? args.get("mode").getAsString() : "";
                GameType type = GameType.byName(m, null);
                if (type == null) return err("unknown game mode " + m);
                p.setGameMode(type);
                JsonObject r = ok("game mode " + type.getName()); r.addProperty("mode", type.getName()); return r;
            }
            case "player.kill": {
                // Test support (dev worlds only): vanilla /kill, so the client shows its real DeathScreen.
                if (!isDevWorld(server)) return err("player.kill is limited to this project's dev worlds");
                p.kill();
                return ok("player killed");
            }
            case "ui.test": {
                // Test support (dev worlds only): a vanilla /title and a chat line through the real command system.
                if (!isDevWorld(server)) return err("ui.test is limited to this project's dev worlds");
                var src = p.createCommandSourceStack().withPermission(4).withSuppressedOutput();
                server.getCommands().performPrefixedCommand(src, "title @s times 5 60 10");
                server.getCommands().performPrefixedCommand(src, "title @s subtitle {\"text\":\"Crossover-Rebuilt UI test\",\"color\":\"gray\"}");
                server.getCommands().performPrefixedCommand(src, "title @s title {\"text\":\"Herobrine is watching\",\"color\":\"red\"}");
                server.getCommands().performPrefixedCommand(src, "tellraw @s {\"text\":\"[Crossover] chat line from Java\",\"color\":\"yellow\"}");
                return ok("title and chat sent");
            }
            case "avatar.axe.throw": {
                // God of War Unity port (dev worlds only): PlayerController.ThrowAxe - launch from the hand toward the
                // point under the camera crosshair. Origin must be near the player; direction is normalised.
                if (!isDevWorld(server)) return err("avatar.axe is limited to this project's dev worlds");
                if (axe != null && !axe.isRemoved()) return err("axe already thrown; recall it first");
                Vec3 eye = p.getEyePosition();
                Vec3 from = eye;
                if (args.has("ox") && args.has("oy") && args.has("oz")) {
                    Vec3 o = new Vec3(args.get("ox").getAsDouble(), args.get("oy").getAsDouble(), args.get("oz").getAsDouble());
                    if (Double.isFinite(o.x) && Double.isFinite(o.y) && Double.isFinite(o.z) && o.distanceTo(eye) < 3.0) from = o;
                }
                Vec3 dir;
                if (args.has("dx") && args.has("dy") && args.has("dz")) dir = new Vec3(args.get("dx").getAsDouble(), args.get("dy").getAsDouble(), args.get("dz").getAsDouble());
                else dir = Vec3.directionFromRotation(args.has("pitch") ? args.get("pitch").getAsFloat() : p.getXRot(), args.has("yaw") ? args.get("yaw").getAsFloat() : p.getYRot());
                if (!Double.isFinite(dir.x) || !Double.isFinite(dir.y) || !Double.isFinite(dir.z) || dir.lengthSqr() < 1e-6) return err("bad throw direction");
                axe = AxeEntity.launch(p, from, dir);
                return ok("axe thrown");
            }
            case "avatar.axe.recall": {
                if (!isDevWorld(server)) return err("avatar.axe is limited to this project's dev worlds");
                if (axe == null || axe.isRemoved()) return err("no axe out");
                axe.recall();
                return ok("axe recalling");
            }
            case "gow.melee": {
                // Melee with the axe in hand (AxeController: attached + attacking): 30 damage to living entities in a
                // 2.6-block, 70-degree arc in front of the player, 1 s cooldown per target.
                if (!isDevWorld(server)) return err("gow.melee is limited to this project's dev worlds");
                if (axe != null && !axe.isRemoved()) return ok("axe not in hand");
                Vec3 eye = p.getEyePosition(), look = Vec3.directionFromRotation(0, p.getYRot());
                int n = 0;
                for (net.minecraft.world.entity.Entity e : p.serverLevel().getEntities(p, p.getBoundingBox().inflate(3.0),
                        e -> e instanceof net.minecraft.world.entity.LivingEntity && e.isAlive())) {
                    Vec3 to = e.getBoundingBox().getCenter().subtract(eye);
                    Vec3 flat = new Vec3(to.x, 0, to.z);
                    double dist = flat.length();
                    if (dist > 2.6 + e.getBbWidth() / 2 || Math.abs(to.y) > 2.2) continue;
                    if (dist > 0.3 && flat.normalize().dot(look) < Math.cos(Math.toRadians(70))) continue;
                    Long last = meleeHits.get(e.getUUID());
                    if (last != null && tick - last < AxeEntity.COOLDOWN_TICKS) continue;
                    meleeHits.put(e.getUUID(), tick);
                    e.hurt(p.serverLevel().damageSources().playerAttack(p), AxeEntity.DAMAGE);
                    n++;
                }
                JsonObject r = ok("melee"); r.addProperty("hits", n); return r;
            }
            case "gow.mutant.spawn": {
                if (!isDevWorld(server)) return err("gow.mutant is limited to this project's dev worlds");
                double dist = args.has("distance") ? Math.max(2, Math.min(24, args.get("distance").getAsDouble())) : 6;
                float yaw = args.has("yaw") ? args.get("yaw").getAsFloat() : p.getYRot();
                if (!Float.isFinite(yaw)) yaw = p.getYRot();
                Vec3 at = p.position().add(Vec3.directionFromRotation(0, yaw).scale(dist));
                MutantEntity m = BridgeMod.MUTANT.create(p.serverLevel());
                if (m == null) return err("cannot create mutant");
                m.moveTo(at.x, p.getY(), at.z, yaw + 180f, 0f);
                p.serverLevel().addFreshEntity(m);
                JsonObject r = ok("mutant spawned"); r.addProperty("uuid", m.getUUID().toString());
                r.addProperty("x", at.x); r.addProperty("y", p.getY()); r.addProperty("z", at.z); return r;
            }
            case "gow.mutant.clear": {
                if (!isDevWorld(server)) return err("gow.mutant is limited to this project's dev worlds");
                int n = 0;
                for (net.minecraft.world.entity.Entity e : p.serverLevel().getEntities(BridgeMod.MUTANT, p.getBoundingBox().inflate(256), e -> true)) { e.discard(); n++; }
                JsonObject r = ok("mutants removed"); r.addProperty("removed", n); return r;
            }
            case "test.spawn": {
                // Test support (dev worlds only): a no-AI mob at a fixed offset in front of the player.
                if (!isDevWorld(server)) return err("test.spawn is limited to this project's dev worlds");
                String id = args.has("type") ? args.get("type").getAsString() : "minecraft:pig";
                var type = net.minecraft.core.registries.BuiltInRegistries.ENTITY_TYPE.getOptional(new net.minecraft.resources.ResourceLocation(id));
                if (type.isEmpty()) return err("unknown entity type " + id);
                double dist = args.has("distance") ? Math.max(1, Math.min(24, args.get("distance").getAsDouble())) : 6;
                Vec3 look = Vec3.directionFromRotation(0, p.getYRot());
                Vec3 at = p.position().add(look.scale(dist));
                net.minecraft.world.entity.Entity e = type.get().create(p.serverLevel());
                if (e == null) return err("cannot create " + id);
                e.moveTo(at.x, p.getY(), at.z, p.getYRot() + 180f, 0f);
                if (e instanceof net.minecraft.world.entity.Mob m) m.setNoAi(true);
                p.serverLevel().addFreshEntity(e);
                JsonObject r = ok("spawned " + id); r.addProperty("uuid", e.getUUID().toString());
                r.addProperty("x", at.x); r.addProperty("y", p.getY()); r.addProperty("z", at.z); return r;
            }
            case "test.entity": {
                if (!isDevWorld(server)) return err("test.entity is limited to this project's dev worlds");
                if (!args.has("uuid")) return err("uuid required");
                net.minecraft.world.entity.Entity e = p.serverLevel().getEntity(UUID.fromString(args.get("uuid").getAsString()));
                JsonObject r = ok("entity");
                r.addProperty("exists", e != null);
                if (e instanceof net.minecraft.world.entity.LivingEntity le) {
                    r.addProperty("health", le.getHealth()); r.addProperty("maxHealth", le.getMaxHealth()); r.addProperty("alive", le.isAlive());
                }
                if (e != null && args.has("discard") && args.get("discard").getAsBoolean()) e.discard();
                return r;
            }
            case "test.glass": {
                // Test support (dev worlds only): a row of glass blocks/panes at eye height in front of the player.
                if (!isDevWorld(server)) return err("test.glass is limited to this project's dev worlds");
                String id = args.has("block") ? args.get("block").getAsString() : "minecraft:glass";
                var block = net.minecraft.core.registries.BuiltInRegistries.BLOCK.getOptional(new net.minecraft.resources.ResourceLocation(id));
                if (block.isEmpty() || !Shatter.isGlass(block.get().defaultBlockState())) return err("not a glass block: " + id);
                double dist = args.has("distance") ? Math.max(2, Math.min(12, args.get("distance").getAsDouble())) : 5;
                Vec3 look = Vec3.directionFromRotation(0, p.getYRot());
                BlockPos at = BlockPos.containing(p.getEyePosition().add(look.scale(dist)));
                BlockState gs = block.get().defaultBlockState();
                p.serverLevel().setBlock(at, gs, Block.UPDATE_ALL);
                p.serverLevel().setBlock(at.below(), Blocks.STONE.defaultBlockState(), Block.UPDATE_ALL);
                JsonObject r = ok("placed " + id); r.addProperty("x", at.getX()); r.addProperty("y", at.getY()); r.addProperty("z", at.getZ());
                r.addProperty("state", Block.getId(p.serverLevel().getBlockState(at))); return r;
            }
            case "test.arrow": {
                // Test support (dev worlds only): a real arrow fired from the player's eye at a block centre.
                if (!isDevWorld(server)) return err("test.arrow is limited to this project's dev worlds");
                Vec3 target = new Vec3(args.get("x").getAsDouble() + 0.5, args.get("y").getAsDouble() + 0.5, args.get("z").getAsDouble() + 0.5);
                net.minecraft.world.entity.projectile.Arrow a = new net.minecraft.world.entity.projectile.Arrow(p.serverLevel(), p);
                Vec3 eye = p.getEyePosition();
                a.setPos(eye.x, eye.y - 0.1, eye.z);
                Vec3 d = target.subtract(eye).normalize();
                a.shoot(d.x, d.y, d.z, 3.0f, 0f);
                a.pickup = net.minecraft.world.entity.projectile.AbstractArrow.Pickup.DISALLOWED;
                p.serverLevel().addFreshEntity(a);
                JsonObject r = ok("arrow fired"); r.addProperty("shatterBefore", Shatter.total); return r;
            }
            case "test.tp": {
                // Test support (dev worlds only): place the player (SM64 drops, wall kicks) with zero velocity.
                if (!isDevWorld(server)) return err("test.tp is limited to this project's dev worlds");
                double x = args.get("x").getAsDouble(), y = args.get("y").getAsDouble(), z = args.get("z").getAsDouble();
                float yaw = args.has("yaw") ? args.get("yaw").getAsFloat() : p.getYRot();
                // Keep test cameras on top of the viewing deck, clear of its collision shape.
                if(("gallery".equals(activeFixture)||"gallery2".equals(activeFixture)||"gallery3".equals(activeFixture)) && y==Fixtures.FLOOR_Y+1 &&
                        Math.floorMod((int)Math.floor(z),5)==1 && z>=1 && z<47 && Math.abs(x)<8.5){
                    y+=1;
                    x-=.36;
                    z-=.20;
                }
                p.teleportTo(p.serverLevel(), x, y, z, yaw, p.getXRot());
                p.setDeltaMovement(Vec3.ZERO);
                p.resetFallDistance();
                JsonObject r = ok("teleported"); r.addProperty("noFall", Sm64Server.noFall(p.getUUID())); return r;
            }
            case "test.health": {
                JsonObject r = ok("health"); r.addProperty("health", p.getHealth()); r.addProperty("noFall", Sm64Server.noFall(p.getUUID()));
                if (args.has("set") && isDevWorld(server)) p.setHealth(args.get("set").getAsFloat());
                return r;
            }
            case "test.blockAt": {
                if (!args.has("x")) return err("x,y,z required");
                BlockPos bp = new BlockPos(args.get("x").getAsInt(), args.get("y").getAsInt(), args.get("z").getAsInt());
                JsonObject r = ok(p.serverLevel().getBlockState(bp).toString()); r.addProperty("air", p.serverLevel().getBlockState(bp).isAir()); return r;
            }
            case "zm.start": {
                if (!isDevWorld(server)) return err("zombies mode is limited to this project's dev worlds and imported maps");
                if (held != null) gravityRelease(p, false);
                return ok(crb.zm.ZombiesGame.INSTANCE.start(server, p));
            }
            case "zm.stop": {
                boolean was = crb.zm.ZombiesGame.INSTANCE.running();
                crb.zm.ZombiesGame.INSTANCE.stop(server);
                return ok(was ? "zombies stopped" : "zombies not running");
            }
            case "zm.interact": return ok(crb.zm.ZombiesGame.INSTANCE.interact(server, p));
            case "zm.reload": return ok(crb.zm.ZombiesGame.INSTANCE.running() ? crb.zm.ZombiesGame.INSTANCE.reload(server, p) : "zombies not running");
            case "zm.debug": {
                if (!isDevWorld(server)) return err("zm.debug is limited to this project's dev worlds");
                if (!crb.zm.ZombiesGame.INSTANCE.running()) return err("zombies not running");
                return ok(crb.zm.ZombiesGame.INSTANCE.debug(server, p, args));
            }
            case "herobrine.status": return Herobrine.status(server, p);
            case "herobrine.config": return Herobrine.config(server, p, args);
            case "herobrine.summon": return Herobrine.summon(server, p, args);
            case "herobrine.clear": return Herobrine.clear(server, p);
            default: return err("unknown op " + op);
        }
    }

    // ---------------- gravity gun ----------------
    private JsonObject gravityGrab(ServerPlayer p) {
        if (held != null) return err("already holding a block");
        HitResult hit = p.pick(10.0, 1.0f, false);
        if (!(hit instanceof BlockHitResult bh) || hit.getType() != HitResult.Type.BLOCK) return err("no block in range");
        ServerLevel level = p.serverLevel();
        BlockPos pos = bh.getBlockPos();
        BlockState state = level.getBlockState(pos);
        if (state.isAir() || state.hasBlockEntity() || !state.getFluidState().isEmpty() || state.getDestroySpeed(level, pos) < 0 || state.is(Blocks.BEDROCK))
            return err("block is not eligible: " + state);
        if (!level.mayInteract(p, pos)) return err("not allowed to modify this block");
        held = state;
        heldOrigin = pos.immutable();
        heldDistance = Math.max(2.0, Math.min(10.0, p.getEyePosition().distanceTo(Vec3.atCenterOf(pos))));
        level.setBlock(pos, Blocks.AIR.defaultBlockState(), Block.UPDATE_ALL);
        publishGravity(p);
        JsonObject r = ok("grabbed " + state);
        r.addProperty("stateId", Block.getId(state));
        r.addProperty("x", pos.getX()); r.addProperty("y", pos.getY()); r.addProperty("z", pos.getZ());
        return r;
    }

    private JsonObject gravityRelease(ServerPlayer p, boolean place) {
        if (held == null) return err("not holding a block");
        ServerLevel level = p.serverLevel();
        BlockState state = held;
        BlockPos placed = null;
        if (place) {
            Vec3 eye = p.getEyePosition(), look = p.getLookAngle();
            for (double d = heldDistance; d >= 1.5 && placed == null; d -= 0.5) {
                BlockPos c = BlockPos.containing(eye.add(look.scale(d)));
                if (level.getBlockState(c).canBeReplaced() && !c.equals(p.blockPosition()) && !c.equals(p.blockPosition().above())) placed = c;
            }
        }
        if (placed == null && heldOrigin != null && level.getBlockState(heldOrigin).canBeReplaced()) placed = heldOrigin;
        JsonObject r;
        if (placed != null) {
            level.setBlock(placed, Block.updateFromNeighbourShapes(state, level, placed), Block.UPDATE_ALL);
            r = ok("placed " + state);
            r.addProperty("x", placed.getX()); r.addProperty("y", placed.getY()); r.addProperty("z", placed.getZ());
        } else {
            Block.popResource(level, p.blockPosition(), new ItemStack(state.getBlock()));
            r = ok("dropped " + state + " as an item");
        }
        r.addProperty("stateId", Block.getId(state));
        held = null; heldOrigin = null;
        gravityView = new GravityView(false, 0, 0, 0, 0, 0, tick);
        return r;
    }

    private void publishGravity(ServerPlayer p) {
        if (held == null) { gravityView = new GravityView(false, 0, 0, 0, 0, 0, tick); return; }
        Vec3 c = p.getEyePosition().add(p.getLookAngle().scale(heldDistance));
        gravityView = new GravityView(true, Block.getId(held), c.x, c.y, c.z, heldDistance, tick);
    }

    /** Server tick: fixture emitters, held-block tracking. */
    private static final UUID SNOW_DRAG=UUID.fromString("ba311ee3-a2a4-44c6-bd5c-964d12ab69fb");
    // Density relative to water. The volume represents a miniature dropped object.
    public record ItemLoad(double density,double side,double impact) {}
    public static ItemLoad itemLoad(net.minecraft.world.item.ItemStack stack){
        String path=net.minecraft.core.registries.BuiltInRegistries.ITEM.getKey(stack.getItem()).getPath();
        double density=1.12;
        if(stack.is(net.minecraft.tags.ItemTags.LOGS) || stack.is(net.minecraft.tags.ItemTags.PLANKS)
            || path.contains("wood") || path.contains("stick") || path.contains("boat")) density=.56;
        else if(path.contains("wool") || path.contains("feather") || path.contains("leaves") || path.contains("paper")) density=.16;
        else if(path.contains("iron") || path.contains("copper") || path.contains("anvil") || path.contains("chain")) density=7.8;
        else if(path.contains("gold") || path.contains("netherite")) density=19.;
        else if(stack.isEdible() || path.contains("ice") || path.contains("seeds")) density=.83;
        else if(path.contains("stone") || path.contains("brick") || path.contains("diamond") || path.contains("sand")) density=2.6;
        else if(stack.getItem() instanceof net.minecraft.world.item.BlockItem) density=1.65;
        double volume=(stack.getItem() instanceof net.minecraft.world.item.BlockItem?.0016:.00052)*stack.getCount();
        double kg=volume*1000*density;
        return new ItemLoad(density,Math.cbrt(Math.min(.027,volume)),Math.min(2.3,Math.sqrt(kg*.5)));
    }
    private static void pushItem(net.minecraft.world.entity.item.ItemEntity item,Wave wave){
        var load=itemLoad(item.getItem());
        var pos=item.blockPosition();
        var fluid=item.level().getFluidState(pos);
        if(!fluid.is(net.minecraft.tags.FluidTags.WATER))return;
        double top=pos.getY()+fluid.getHeight(item.level(),pos);
        boolean deep=item.level().getFluidState(pos.above()).is(net.minecraft.tags.FluidTags.WATER);
        double immersion=deep?1:net.minecraft.util.Mth.clamp((top+wave.h*.45-item.getY())/load.side,0.,1.);
        var v=item.getDeltaMovement();
        var flow=fluid.getFlow(item.level(),pos);
        double drag=Math.min(.34,.019/(load.side*Math.max(.65,load.density)));
        double buoyancy=.02452*net.minecraft.util.Mth.clamp(immersion/load.density-1,-1.,1.5);
        double coupling=deep?.18:1.;
        double x=v.x+drag*((flow.x+wave.x*coupling)/20-v.x)-.014*wave.dx*coupling;
        double z=v.z+drag*((flow.z+wave.z*coupling)/20-v.z)-.014*wave.dz*coupling;
        double y=net.minecraft.util.Mth.clamp(v.y*(1.-drag)+buoyancy,-.23,.095);
        item.setDeltaMovement(x,y,z);
        if(item.tickCount%3==0)item.hurtMarked=true;
    }

    // The server owns empty boats. The client owns a boat steered by the local player.
    // Immutable snapshots cross the integrated server/client thread boundary.
    public record Wave(int expires,double h,double dx,double dz,double x,double z) {
        static final Wave REST=new Wave(0,0,0,0,0,0);
        public void push(net.minecraft.world.entity.vehicle.Boat boat) {
            if(!boat.isInWater() || boat.isRemoved()) return;
            var flow=boat.level().getFluidState(boat.blockPosition()).getFlow(boat.level(),boat.blockPosition());
            // Gravity projected down the local surface plus current and wind drag.
            // Convert acceleration in m/s^2 to velocity in blocks/tick at 20 Hz.
            double ax=2*(x+flow.x)-9.80665*dx, az=2*(z+flow.z)-9.80665*dz;
            double scale=.0025*Math.min(1,2.6/Math.max(.001,Math.hypot(ax,az)));
            boat.push(ax*scale,0,az*scale);
        }
    }
    private static final java.util.concurrent.ConcurrentHashMap<UUID,Wave> waves=new java.util.concurrent.ConcurrentHashMap<>();
    public static Wave wave(net.minecraft.world.entity.Entity e) {
        return e.isInWater()?waves.getOrDefault(e.getUUID(),Wave.REST):Wave.REST;
    }
    private int probeHealTick=-1;
    private int snowExpires;
    private void setSnowDrag(ServerPlayer p,double depth){
        var speed=p.getAttribute(net.minecraft.world.entity.ai.attributes.Attributes.MOVEMENT_SPEED);
        if(speed==null)return;
        double amount=-Math.min(.79,Math.max(0,depth-.025)*1.25);
        var old=speed.getModifier(SNOW_DRAG);
        if(old!=null && Math.abs(old.getAmount()-amount)<.001)return;
        if(old!=null)speed.removeModifier(SNOW_DRAG);
        if(amount<0)speed.addTransientModifier(new net.minecraft.world.entity.ai.attributes.AttributeModifier(SNOW_DRAG,"Snow resistance",amount,net.minecraft.world.entity.ai.attributes.AttributeModifier.Operation.MULTIPLY_TOTAL));
    }

    public void tick(MinecraftServer server, UUID playerId) {
        tick++;
        ServerPlayer p = playerId == null ? null : player(server, playerId);
        if(Woodland.requested && p!=null && Boolean.getBoolean("crb.devWorld")
                && Woodland.NAME.equals(server.getWorldData().getLevelName()) && p.serverLevel()==server.overworld()){
            Woodland.requested=false;
            Woodland.plant(p);
        }
        if(probeHealTick>=0 && server.getTickCount()>=probeHealTick){
            probeHealTick=-1;
            if(p!=null && p.isAlive() && isDisposableWorld(server))p.setHealth(p.getMaxHealth());
        }
        waves.entrySet().removeIf(entry -> {
            var w=entry.getValue();
            if(p==null || w.expires<server.getTickCount() || w.expires>server.getTickCount()+7) return true;
            var e=p.serverLevel().getEntity(entry.getKey());
            if(e==null || !e.isInWater() || e.distanceToSqr(p)>256)return true;
            if(e instanceof net.minecraft.world.entity.item.ItemEntity item){
                pushItem(item,w);
                return false;
            }
            if(!(e instanceof net.minecraft.world.entity.vehicle.Boat boat))return true;
            if(!(boat.getControllingPassenger() instanceof ServerPlayer)) w.push(boat);
            return false;
        });
        if(p!=null && server.getTickCount()>snowExpires)setSnowDrag(p,0);
        if (fixture != null && p != null) fixture.tick(server, p, tick);
        if (held != null && p != null) publishGravity(p);
    }

    /** Host disconnected or world closing: never lose the held block, leave the arena as it was. */
    public void cleanup(MinecraftServer server, UUID playerId) {
        ServerPlayer p = playerId == null ? null : player(server, playerId);
        if(p!=null)setSnowDrag(p,0);
        if (held != null) {
            if (p != null) gravityRelease(p, false);
            else if (heldOrigin != null) { server.overworld().setBlock(heldOrigin, held, Block.UPDATE_ALL); held = null; }
        }
        gravityView = new GravityView(false, 0, 0, 0, 0, 0, tick);
    }

    /** Fully reset (fixtures too) — used when the world closes. */
    public void shutdown(MinecraftServer server, UUID playerId) {
        cleanup(server, playerId);
        ServerPlayer p = playerId == null ? null : player(server, playerId);
        if (fixture != null && p != null) fixture.restore(server, p);
        fixture = null; activeFixture = "";
        if (axe != null && !axe.isRemoved()) axe.discard();
        axe = null;
        AxeEntity.VIEW = new AxeEntity.View(false, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    }

    // Unreal computes intensity. Limit block updates per event and never force-load a chunk.
    private long lastClimateTick=Long.MIN_VALUE;
    private double runoff;
    private final java.util.LinkedHashMap<BlockPos,Integer> weatherSnow=new java.util.LinkedHashMap<>();
    private ServerLevel weatherWorld;
    private JsonObject applyClimate(ServerPlayer p,JsonObject args) {
        ServerLevel w=p.serverLevel();
        long now=w.getGameTime();
        if(now>=lastClimateTick && now-lastClimateTick>=0 && now-lastClimateTick<10) return ok("waiting");
        if(now<lastClimateTick || now-lastClimateTick>100) runoff=0;
        lastClimateTick=now;
        int mode=args.get("mode").getAsInt();
        double x=args.get("x").getAsDouble(),z=args.get("z").getAsDouble(), rain=args.get("rain").getAsDouble();
        if(weatherWorld!=w){weatherWorld=w;weatherSnow.clear();runoff=0;}
        double temp=args.has("temp")?args.get("temp").getAsDouble():12;
        double cx=args.has("centerX")?args.get("centerX").getAsDouble():p.getX();
        double cz=args.has("centerZ")?args.get("centerZ").getAsDouble():p.getZ();
        double peak=args.has("peak")?args.get("peak").getAsDouble():0;
        double radiusWind=4+2.4*(args.has("grade")?args.get("grade").getAsInt():0);
        if(!(Math.hypot(x,z)<100 && peak>=0 && peak<=100 && radiusWind>=4 && radiusWind<=16.01 && rain>=0 && rain<=1 && mode>=1 && mode<=10)) return err("weather range");
        if(mode==8 || mode==9){
            for(var e:w.getEntities((net.minecraft.world.entity.Entity)null,p.getBoundingBox().inflate(18),e->!e.isSpectator() && e.isPushable())){
                if(!w.canSeeSky(e.blockPosition().above()) || e instanceof ServerPlayer sp && sp.getAbilities().flying) continue;
                if(mode==8){
                    double dx=e.getX()-cx,dz=e.getZ()-cz,d=Math.max(.5,Math.hypot(dx,dz));
                    double v=peak*Math.min(d/radiusWind,radiusWind/d);
                    e.push((dz-.36*dx)*v*.005/d,Math.min(.44,peak*.007*Math.exp(-d/radiusWind)),(-dx-.36*dz)*v*.005/d);
                }else e.push(x*.003,.025,z*.003);
                e.hurtMarked=true;
            }
        }
        if(!args.get("damage").getAsBoolean()) return ok("wind only");
        double input=mode==4||mode==7?0:rain*(mode==10?3:mode==9?1.4:.34);
        runoff=Math.max(0,Math.min(12,runoff+input-.10));
        int changed=0;
        var layers=net.minecraft.world.level.block.SnowLayerBlock.LAYERS;
        if(temp>1 || mode==4){
            int budget=24;
            for(var iter=weatherSnow.entrySet().iterator();iter.hasNext() && budget-->0;){
                var entry=iter.next();
                var at=entry.getKey();
                if(!w.hasChunkAt(at)||!at.closerThan(p.blockPosition(),24))continue;
                var state=w.getBlockState(at);
                if(!state.is(Blocks.SNOW) || state.getValue(layers).intValue()!=entry.getValue()){iter.remove();continue;}
                int n=entry.getValue();
                if(temp>1){
                    if(n==1){w.removeBlock(at,false);iter.remove();}
                    else {w.setBlockAndUpdate(at,state.setValue(layers,n-1));entry.setValue(n-1);}
                    runoff=Math.min(12,runoff+.025);
                }else if(n<8 && w.random.nextFloat()<.13){
                    w.setBlockAndUpdate(at,state.setValue(layers,n+1));entry.setValue(n+1);
                }else continue;
                if(++changed>=3)break;
            }
        }
        if(mode==1)return ok("weather edits "+changed);
        for(int i=0;i<(mode==10?144:48) && changed<3;i++){
            int radius=mode==10?9:16;
            BlockPos col=p.blockPosition().offset(w.random.nextInt(2*radius+1)-radius,0,w.random.nextInt(2*radius+1)-radius);
            if(!w.hasChunkAt(col)) continue;
            BlockPos air=w.getHeightmapPos(net.minecraft.world.level.levelgen.Heightmap.Types.MOTION_BLOCKING,col);
            BlockPos ground=air.below();
            BlockState s=w.getBlockState(ground);
            if(s.hasBlockEntity() || !w.isEmptyBlock(air)) continue;
            if(mode==7 && s.is(Blocks.WATER) && s.getFluidState().isSource()){
                w.setBlockAndUpdate(ground,Blocks.ICE.defaultBlockState());changed++;
            } else if(mode==4 && weatherSnow.size()<2048 && Blocks.SNOW.defaultBlockState().canSurvive(w,air)){
                if(w.setBlockAndUpdate(air,Blocks.SNOW.defaultBlockState())){weatherSnow.put(air.immutable(),1);changed++;}
            } else if((mode==8 || mode==9) && Math.hypot(x,z)>33 && s.is(net.minecraft.tags.BlockTags.LEAVES)){
                w.destroyBlock(ground,false);changed++;
                for(int dy=1;dy<=8;dy++){
                    var log=ground.below(dy);
                    var wood=w.getBlockState(log);
                    if(wood.is(net.minecraft.tags.BlockTags.LOGS) && !wood.hasBlockEntity()){
                        var falling=net.minecraft.world.entity.item.FallingBlockEntity.fall(w,log,wood);
                        falling.setDeltaMovement(x*.018,.15,z*.018);
                    }else if(!wood.is(net.minecraft.tags.BlockTags.LEAVES)) break;
                }
            } else if(mode!=4 && mode!=7 && runoff>=1 && (s.is(Blocks.GRASS_BLOCK)||s.is(Blocks.DIRT)||s.is(Blocks.SAND)||s.is(Blocks.GRAVEL))){
                int banks=0;boolean stream=false;
                for(var dir:net.minecraft.core.Direction.Plane.HORIZONTAL){
                    BlockPos near=air.relative(dir);
                    if(!w.hasChunkAt(near)) continue;
                    if(w.getBlockState(near).isSolidRender(w,near)) banks++;
                    if(w.getFluidState(near).is(net.minecraft.tags.FluidTags.WATER) || w.getFluidState(near.below()).is(net.minecraft.tags.FluidTags.WATER)) stream=true;
                }
                if(stream || banks>=2){
                    if(mode==10 && stream && (s.is(Blocks.SAND)||s.is(Blocks.GRAVEL))) w.destroyBlock(ground,false);
                    w.setBlockAndUpdate(air,Blocks.WATER.defaultBlockState());runoff--;changed++;
                }
            }
        }
        return ok("weather edits "+changed);
    }

    static JsonObject ok(String message) { JsonObject o = new JsonObject(); o.addProperty("ok", true); o.addProperty("message", message); return o; }
    static JsonObject err(String message) { JsonObject o = new JsonObject(); o.addProperty("ok", false); o.addProperty("message", message); return o; }
}
