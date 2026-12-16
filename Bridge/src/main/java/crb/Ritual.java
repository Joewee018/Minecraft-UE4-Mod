package crb;

import com.google.gson.*;
import crb.mixin.EnchantmentAccess;
import net.fabricmc.fabric.api.networking.v1.*;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerTickEvents;
import net.minecraft.core.BlockPos;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.resources.ResourceLocation;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.inventory.EnchantmentMenu;
import net.minecraft.world.item.*;
import net.minecraft.world.item.enchantment.*;
import net.minecraft.world.level.block.EnchantmentTableBlock;
import java.util.*;

/** One thread (the Minecraft server) owns the menu, its offer revision and all payments. */
public final class Ritual {
    public static final ResourceLocation SYNC=new ResourceLocation("crb","ritual");
    public static final ResourceLocation BUY=new ResourceLocation("crb","choose");
    private static final Map<ServerPlayer,View> views=new WeakHashMap<>();
    private static int serial;
    private static final class View {
        boolean free;
        int menu=-1,power=-1,mask,revision,seed,xp;
        ItemStack item=ItemStack.EMPTY,lapis=ItemStack.EMPTY;
        Oath.Stage stage;
        int[] costs=new int[3];
        int worn=-1,misses=-1;
        boolean ring,working;
        ItemStack selected=ItemStack.EMPTY;
        JsonObject receipt;
        void cancel(){ worn=-1;selected=ItemStack.EMPTY;seed=-1; }
    }
    private static final net.minecraft.world.entity.EquipmentSlot[] ARMOR={
        net.minecraft.world.entity.EquipmentSlot.HEAD,net.minecraft.world.entity.EquipmentSlot.CHEST,
        net.minecraft.world.entity.EquipmentSlot.LEGS,net.minecraft.world.entity.EquipmentSlot.FEET
    };
    private static boolean available(ServerPlayer p,int i){
        var stack=p.getItemBySlot(ARMOR[i]);
        return stack.getItem() instanceof ArmorItem armor && armor.getEquipmentSlot()==ARMOR[i] && stack.isEnchantable();
    }
    // Preview the real seed, shelf layout and costs on a disposable copy.
    // Never put a second wearable in a client-visible menu or remove the worn stack.
    private static EnchantmentMenu preview(ServerPlayer p,EnchantmentMenu m,View v){
        if(v.worn<0)return m;
        var temp=new EnchantmentMenu(m.containerId,p.getInventory(),((EnchantmentAccess)m).crb$access());
        temp.getSlot(0).set(v.selected.copy());
        temp.slotsChanged(((EnchantmentAccess)temp).crb$slots());
        return temp;
    }
    private static void buyWorn(ServerPlayer p,EnchantmentMenu m,View v,int option){
        if(v.worn<0 || !m.getSlot(0).getItem().isEmpty() || !available(p,v.worn))return;
        var worn=p.getItemBySlot(ARMOR[v.worn]);
        if(!ItemStack.matches(worn,v.selected))return;
        var inventory=((EnchantmentAccess)m).crb$slots();
        v.working=true;
        v.receipt=null;
        // Vanilla broadcasts each intermediate slot mutation. Keep the temporary
        // input on the server so clients never render an extra piece of armor.
        m.suppressRemoteUpdates();
        try{
            // Temporary server input exists only for this synchronous vanilla transaction.
            inventory.setItem(0,worn.copy());
            m.slotsChanged(inventory);
            if(m.costs[option]==v.costs[option] && m.clickMenuButton(p,option)){
                var result=inventory.getItem(0);
                if(result.is(worn.getItem()) && result.isEnchanted()){
                    worn.setTag(result.getTag().copy());
                    p.getInventory().setChanged();
                    p.inventoryMenu.broadcastChanges();
                    // While the table is open the client may ignore armor packets
                    // for menu zero. Address the equipment inventory directly.
                    syncArmor(p,v.worn);
                }
            }
        }finally{
            inventory.removeItemNoUpdate(0);
            m.resumeRemoteUpdates();
            v.working=false;v.cancel();
            m.slotsChanged(inventory);
            m.broadcastChanges();
        }
        sync(p,v.receipt);v.receipt=null;
    }
    static void syncArmor(ServerPlayer player,int piece){
        var slot=ARMOR[piece];
        int inventoryIndex=net.minecraft.world.entity.player.Inventory.INVENTORY_SIZE+slot.getIndex();
        player.connection.send(new net.minecraft.network.protocol.game.ClientboundContainerSetSlotPacket(
                -2,0,inventoryIndex,player.getItemBySlot(slot).copy()));
    }
    public static void init(){
        Sorcerer.init();
        ServerTickEvents.END_SERVER_TICK.register(server->{
            for(var p:server.getPlayerList().getPlayers())sync(p,null);
        });
        ServerPlayConnectionEvents.DISCONNECT.register((h,s)->views.remove(h.player));
        ServerPlayNetworking.registerGlobalReceiver(BUY,(server,p,h,buf,responder)->{
            int menu=buf.readVarInt(),revision=buf.readInt(),option=buf.readVarInt();
            server.execute(()->{
                if(p.isRemoved() || !p.isAlive() || option<0 || option>7 ||
                        !(p.containerMenu instanceof EnchantmentMenu m) || m.containerId!=menu ||
                        !m.stillValid(p) || !m.getCarried().isEmpty())return;
                sync(p,null);
                View v=views.get(p);
                if(v==null || v.revision!=revision || v.menu!=menu)return;
                if(option>=3){
                    int i=option-3;
                    if(i==4){v.cancel();sync(p,null);return;}
                    if(!m.getSlot(0).getItem().isEmpty() || !available(p,i))return;
                    v.worn=i;v.selected=p.getItemBySlot(ARMOR[i]).copy();v.seed=-1;
                    sync(p,null);return;
                }
                if(v.power<15 || v.costs[option]<=0)return;
                if(v.worn>=0){buyWorn(p,m,v,option);return;}
                v.revision=++serial;
                v.menu=-1;
                m.clickMenuButton(p,option);
                m.broadcastChanges();
                sync(p,null);
            });
        });
    }
    static boolean lab(net.minecraft.server.MinecraftServer server){
        return "1".equals(System.getenv("CRB_TEST_RITUAL")) && ServerOps.isDisposableWorld(server);
    }
    static int mask(EnchantmentMenu menu){
        return ((EnchantmentAccess)menu).crb$access().evaluate((level,at)->{
            int bits=0,i=0;
            for(BlockPos d:EnchantmentTableBlock.BOOKSHELF_OFFSETS){
                if(EnchantmentTableBlock.isValidBookShelf(level,at,d))bits|=1<<i;
                i++;
            }
            return bits;
        },0);
    }
    public static int refresh(ServerPlayer p,EnchantmentMenu m){
        View v=views.computeIfAbsent(p,k->new View());
        int bits=mask(m),power=Math.min(15,Integer.bitCount(bits));
        if(v.menu!=m.containerId || bits!=v.mask){
            // Recalculate the real offers if an obstruction changed while the screen was open.
            m.slotsChanged(((EnchantmentAccess)m).crb$slots());
            m.broadcastChanges();
        }
        return power;
    }
    public record Before(int power,int option,int required,int levels,int lapis,ItemStack original){}
    public static Before before(ServerPlayer p,EnchantmentMenu m,int option){
        if(p.containerMenu!=m || option<0 || option>2 || !m.stillValid(p))return null;
        int power=refresh(p,m);
        return new Before(power,option,m.costs[option],p.experienceLevel,m.getSlot(1).getItem().getCount(),m.getSlot(0).getItem().copy());
    }
    public static void paid(ServerPlayer p,EnchantmentMenu m,Before pre){
        if(pre==null || pre.original.isEmpty())return;
        ItemStack result=m.getSlot(0).getItem();
        var enchants=EnchantmentHelper.getEnchantments(result);
        if(result.isEmpty() || ItemStack.matches(pre.original,result) || enchants.isEmpty())return;
        JsonObject event=new JsonObject();
        event.addProperty("id",UUID.randomUUID().toString());
        JsonArray list=new JsonArray();
        enchants.forEach((e,n)->{
            JsonObject entry=new JsonObject();
            entry.addProperty("key",BuiltInRegistries.ENCHANTMENT.getKey(e).toString());
            entry.addProperty("label",e.getFullname(n).getString());
            list.add(entry);
        });
        event.add("results",list);
        event.addProperty("item",result.getHoverName().getString());
        event.addProperty("discovered",Oath.in(p).discover(p,pre.power,pre.option,pre.required,
            pre.levels-p.experienceLevel,pre.lapis-m.getSlot(1).getItem().getCount()));
        var v=views.get(p);
        if(v!=null && v.working)event.addProperty("worn",v.worn);
        if(Sorcerer.inscribe(p,result))event.addProperty("blessing",true);
        if(v!=null && v.working)v.receipt=event;
        else sync(p,event);
    }
    static void sync(ServerPlayer p,JsonObject event){
        if(!ServerPlayNetworking.canSend(p,SYNC))return;
        View v=views.computeIfAbsent(p,k->new View());
        if(v.working)return;
        var oath=Oath.in(p);
        Oath.Stage stage=oath.stage(p);
        boolean ring=oath.equipped(p);
        int misses=oath.misses(p);
        boolean changed=ring!=v.ring || misses!=v.misses;
        v.ring=ring;v.misses=misses;
        JsonObject msg=new JsonObject();
        msg.addProperty("stage",stage.name());
        msg.addProperty("ring",ring);msg.addProperty("chance",oath.chance(p));
        if(p.containerMenu instanceof EnchantmentMenu m){
            int power=refresh(p,m),bits=mask(m);
            if(v.worn>=0 && (v.menu!=m.containerId || !m.getSlot(0).getItem().isEmpty() ||
                !ItemStack.matches(v.selected,p.getItemBySlot(ARMOR[v.worn]))))v.cancel();
            var item=v.worn<0?m.getSlot(0).getItem():v.selected;
            var lapis=m.getSlot(1).getItem();
            if(!changed && event==null && v.stage==stage && v.menu==m.containerId && v.mask==bits && v.seed==m.getEnchantmentSeed() &&
                    v.xp==p.experienceLevel && v.free==p.getAbilities().instabuild && ItemStack.matches(v.item,item) && ItemStack.matches(v.lapis,lapis) &&
                    (v.worn>=0 || Arrays.equals(v.costs,m.costs)))return;
            var offers=preview(p,m,v);
            msg.addProperty("worn",v.worn);
            v.mask=bits;v.menu=m.containerId;v.seed=m.getEnchantmentSeed();v.xp=p.experienceLevel;
            v.free=p.getAbilities().instabuild;v.item=item.copy();v.lapis=lapis.copy();v.costs=offers.costs.clone();v.power=power;
            msg.addProperty("menu",m.containerId);msg.addProperty("power",power);
            msg.addProperty("xp",p.experienceLevel);msg.addProperty("lapis",lapis.getCount());
            msg.addProperty("lab",lab(p.server) && "ritual".equals(ServerOps.activeFixture));
            msg.addProperty("free",p.getAbilities().instabuild);
            msg.addProperty("revision",v.revision=++serial);
            JsonArray rows=new JsonArray();
            for(int i=0;i<3;i++){
                JsonObject o=new JsonObject();o.addProperty("cost",offers.costs[i]);
                var e=BuiltInRegistries.ENCHANTMENT.byId(offers.enchantClue[i]);
                if(e!=null && offers.enchantClue[i]>=0 && offers.costs[i]>0){
                    o.addProperty("label",e.getFullname(offers.levelClue[i]).getString());
                    o.addProperty("key",BuiltInRegistries.ENCHANTMENT.getKey(e).toString());
                }
                o.addProperty("allowed",power==15 && offers.costs[i]>0 && (p.getAbilities().instabuild ||
                    (lapis.getCount()>i && p.experienceLevel>=Math.max(i+1,offers.costs[i]))));
                rows.add(o);
            }
            msg.add("offers",rows);
        }else{
            if(!changed && event==null && v.menu==0 && v.stage==stage)return;
            v.cancel();
            v.menu=0;v.mask=0;
        }
        v.stage=stage;
        if(event!=null)msg.add("event",event);
        var buf=PacketByteBufs.create();
        buf.writeUtf(msg.toString());
        ServerPlayNetworking.send(p,SYNC,buf);
    }
}
