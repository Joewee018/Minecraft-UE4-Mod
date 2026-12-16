package crb;

import java.util.*;
import java.util.function.IntSupplier;
import net.minecraft.nbt.CompoundTag;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.level.saveddata.SavedData;
import net.minecraft.world.level.GameType;

/** Server-only progression. One file per overworld, one record per player. */
public final class Oath extends SavedData {
    public enum Stage { UNKNOWN, DORMANT, AWAKENED }
    private final Map<UUID,Stage> stages=new HashMap<>();
    private UUID localOwner;
    private final Set<UUID> rings=new HashSet<>(),students=new HashSet<>();
    private final Map<UUID,Integer> practice=new HashMap<>();
    public boolean equipped(ServerPlayer p){return rings.contains(identity(p));}
    public boolean toggle(ServerPlayer p){
        if(stage(p)==Stage.UNKNOWN)return false;
        if(!rings.add(identity(p)))rings.remove(identity(p));
        setDirty();return true;
    }
    boolean enrolled(ServerPlayer p){return students.contains(identity(p));}
    void enroll(ServerPlayer p){students.add(identity(p));setDirty();}
    int misses(ServerPlayer p){return practice.getOrDefault(identity(p),0);}
    int chance(ServerPlayer p){return Math.min(80,25+misses(p)*10);}
    boolean learn(ServerPlayer p){
        if(stage(p)!=Stage.AWAKENED || !equipped(p))return false;
        boolean learned=p.getRandom().nextInt(100)<chance(p);
        practice.put(identity(p),learned?0:Math.min(6,misses(p)+1));
        setDirty();return learned;
    }
    void discoverInLab(ServerPlayer p){
        if(!Ritual.lab(p.server) || !"ritual".equals(ServerOps.activeFixture))return;
        stages.put(identity(p),Stage.DORMANT);students.remove(identity(p));rings.remove(identity(p));setDirty();
    }
    public static Oath in(ServerPlayer p){
        return p.server.overworld().getDataStorage().computeIfAbsent(Oath::load,Oath::new,"crb_oaths");
    }
    private UUID identity(ServerPlayer p){
        // Loom supplies a different offline profile at every dev launch. Only the
        // integrated owner may use this alias. LAN guests always use their own UUID.
        if(Boolean.getBoolean("crb.devWorld") && p.server.isSingleplayerOwner(p.getGameProfile())){
            if(localOwner==null){localOwner=p.getUUID();setDirty();}
            return localOwner;
        }
        return p.getUUID();
    }
    public Stage stage(ServerPlayer p){return stages.getOrDefault(identity(p),Stage.UNKNOWN);}
    static boolean eligible(boolean survival,int power,int option,int required,int levels,int lapis){
        return survival && power==15 && option==2 && required==30 && levels==3 && lapis==3;
    }
    static boolean draw(IntSupplier nextTen){return nextTen.getAsInt()==0;}
    boolean discover(ServerPlayer p,int power,int option,int required,int levels,int lapis){
        if(stage(p)!=Stage.UNKNOWN || !eligible(p.gameMode.getGameModeForPlayer()==GameType.SURVIVAL
                && !p.getAbilities().instabuild,power,option,required,levels,lapis))return false;
        if(!draw(()->p.getRandom().nextInt(10)))return false;
        stages.put(identity(p),Stage.DORMANT);
        setDirty();
        return true;
    }
    public boolean canMeetSorcerer(ServerPlayer p){return stage(p)==Stage.DORMANT;}
    public interface SorcererQuest { boolean approved(ServerPlayer player); }
    // A nearby mentor validates the completed lesson on the server.
    public boolean completeSorcererQuest(ServerPlayer p,SorcererQuest quest){
        if(!p.server.isSameThread() || in(p)!=this || !canMeetSorcerer(p) || quest==null || !quest.approved(p))return false;
        stages.put(identity(p),Stage.AWAKENED); setDirty(); return true;
    }
    static Oath load(CompoundTag tag){
        Oath result=new Oath();
        if(tag.hasUUID("owner"))result.localOwner=tag.getUUID("owner");
        CompoundTag saved=tag.getCompound("players");
        for(String id:saved.getAllKeys()){
            try{result.stages.put(UUID.fromString(id),Stage.valueOf(saved.getString(id)));}
            catch(IllegalArgumentException ignored){}
        }
        for(UUID id:result.stages.keySet()){
            CompoundTag data=tag.getCompound("ring_"+id);
            if(data.getBoolean("worn"))result.rings.add(id);
            if(data.getBoolean("lesson"))result.students.add(id);
            result.practice.put(id,Math.max(0,Math.min(6,data.getInt("practice"))));
        }
        return result;
    }
    @Override public CompoundTag save(CompoundTag tag){
        CompoundTag saved=new CompoundTag();
        stages.forEach((id,state)->saved.putString(id.toString(),state.name()));
        for(UUID id:stages.keySet()){
            CompoundTag data=new CompoundTag();
            data.putBoolean("worn",rings.contains(id));data.putBoolean("lesson",students.contains(id));
            data.putInt("practice",practice.getOrDefault(id,0));tag.put("ring_"+id,data);
        }
        tag.put("players",saved);
        if(localOwner!=null)tag.putUUID("owner",localOwner);
        return tag;
    }
}
