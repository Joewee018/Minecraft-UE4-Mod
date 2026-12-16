package crb.client;

import com.google.gson.*;
import crb.Ritual;
import net.fabricmc.fabric.api.client.networking.v1.*;
import net.fabricmc.fabric.api.networking.v1.PacketByteBufs;
import net.minecraft.client.Minecraft;
import net.minecraft.world.inventory.EnchantmentMenu;

final class RitualClient {
    static JsonObject view=new JsonObject();
    static JsonObject event;
    static long last;
    static void init(){
        ClientPlayConnectionEvents.DISCONNECT.register((h,mc)->{view=new JsonObject();event=null;near=null;emitted=Long.MIN_VALUE;});
        ClientPlayNetworking.registerGlobalReceiver(Ritual.SYNC,(mc,listener,in,sender)->{
            JsonObject data=JsonParser.parseString(in.readUtf()).getAsJsonObject();
            mc.execute(()->{
                if(mc.getConnection()!=listener)return;
                view=data;
                if(view.has("event")){event=view.remove("event").getAsJsonObject();last=System.nanoTime();}
                if(!view.has("menu"))event=null;
            });
        });
    }
    private static net.minecraft.core.BlockPos near;
    private static int strength;
    private static long emitted=Long.MIN_VALUE;
    static void visit(Minecraft mc,net.minecraft.world.level.block.entity.EnchantmentTableBlockEntity table){
        var pos=table.getBlockPos();
        if(!pos.closerToCenterThan(mc.player.position(),12))return;
        long tick=mc.level.getGameTime();
        if(tick==emitted)return;
        emitted=tick;near=pos;
        int count=0;
        var rng=mc.level.random;
        for(var d:net.minecraft.world.level.block.EnchantmentTableBlock.BOOKSHELF_OFFSETS){
            if(!net.minecraft.world.level.block.EnchantmentTableBlock.isValidBookShelf(mc.level,pos,d))continue;
            count++;
            if(rng.nextInt(42)==0)mc.level.addParticle(net.minecraft.core.particles.ParticleTypes.ENCHANT,
                pos.getX()+.5,pos.getY()+1.7,pos.getZ()+.5,d.getX(),d.getY()-.4,d.getZ());
        }
        strength=Math.min(15,count);
        if(strength==15 && table.open>.6f && tick%27==0)table.flipT+=rng.nextBoolean()?2:-2;
    }
    static void export(JsonObject j){
        var world=Minecraft.getInstance().level;
        if(world!=null && near!=null && Math.abs(world.getGameTime()-emitted)<4){
            j.addProperty("altarX",near.getX());j.addProperty("altarY",near.getY());j.addProperty("altarZ",near.getZ());
            j.addProperty("altarLight",strength);
        }
        JsonObject msg=view.deepCopy();
        if(event!=null && System.nanoTime()-last<6_000_000_000L)msg.add("event",event);
        j.add("ritual",msg);
    }
    static boolean buy(Minecraft mc,JsonObject args){
        if(mc.player==null || !(mc.player.containerMenu instanceof EnchantmentMenu m) || !view.has("revision") ||
                !args.has("menu") || !args.has("revision") || !args.has("option") ||
                args.get("menu").getAsInt()!=m.containerId || view.get("menu").getAsInt()!=m.containerId ||
                args.get("revision").getAsInt()!=view.get("revision").getAsInt() || !ClientPlayNetworking.canSend(Ritual.BUY))return false;
        int option=args.get("option").getAsInt();
        if(option<0 || option>7 || (option<3 && !view.getAsJsonArray("offers").get(option).getAsJsonObject().get("allowed").getAsBoolean()))return false;
        var b=PacketByteBufs.create();
        b.writeVarInt(m.containerId);b.writeInt(view.get("revision").getAsInt());b.writeVarInt(option);
        ClientPlayNetworking.send(Ritual.BUY,b);
        return true;
    }
}
