package crb.client;

import com.google.gson.JsonArray;
import com.google.gson.JsonObject;
import java.util.*;
import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Direction;
import net.minecraft.world.level.block.Block;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.level.block.EndPortalFrameBlock;
import net.minecraft.world.level.block.NetherPortalBlock;
import net.minecraft.world.level.block.state.BlockState;

// Only inspect changed sections whose palettes include an aperture or a socket.
// Initial chunk streaming must not restart the opening animation.
final class GateTracker {
    private record Gate(int kind,BlockPos origin,int width,int height,long birth) {}
    private final Map<Long,Map<BlockPos,Gate>> sections=new HashMap<>();
    private final RealmPreview preview=new RealmPreview();
    void clear(){sections.clear();preview.clear();}
    void retain(Set<Long> keys){sections.keySet().retainAll(keys);}
    private static int type(BlockState s){
        if(s.is(Blocks.NETHER_PORTAL))return s.getValue(NetherPortalBlock.AXIS)==Direction.Axis.X?1:2;
        if(s.is(Blocks.END_PORTAL))return 3;
        if(s.is(Blocks.END_PORTAL_FRAME) && s.getValue(EndPortalFrameBlock.HAS_EYE))return 4;
        return 0;
    }
    void update(ClientLevel level,long key,int bx,int by,int bz,List<Integer> palette,short[] idx,boolean changed,boolean empty){
        var previous=sections.remove(key);
        if(empty)return;
        int[] kinds=new int[palette.size()];
        boolean any=false;
        for(int i=0;i<kinds.length;i++){kinds[i]=type(Block.stateById(palette.get(i)));any|=kinds[i]!=0;}
        if(!any)return;
        Map<BlockPos,Gate> next=new HashMap<>();
        for(int i=0;i<4096;i++){
            int kind=kinds[idx[i]];
            if(kind==0)continue;
            BlockPos pos=new BlockPos(bx+(i&15),by+(i>>8),bz+((i>>4)&15));
            int w=1,h=1;
            if(kind!=4){
                Direction across=kind==2?Direction.SOUTH:Direction.EAST;
                Direction up=kind==3?Direction.SOUTH:Direction.UP;
                if(type(level.getBlockState(pos.relative(across.getOpposite())))==kind ||
                   type(level.getBlockState(pos.relative(up.getOpposite())))==kind)continue;
                while(w<21 && type(level.getBlockState(pos.relative(across,w)))==kind)w++;
                while(h<21 && type(level.getBlockState(pos.relative(up,h)))==kind)h++;
            }
            var old=previous==null?null:previous.get(pos);
            long birth=old!=null && old.kind==kind?old.birth:changed?level.getGameTime():-1;
            next.put(pos,new Gate(kind,pos,w,h,birth));
        }
        if(!next.isEmpty())sections.put(key,next);
    }
    static void add(JsonArray list,String key,int kind,double x,double y,double z,double w,double h,double age){
        JsonArray row=new JsonArray();row.add(key);row.add(kind);row.add(x);row.add(y);row.add(z);row.add(w);row.add(h);row.add(age);list.add(row);
    }
    void export(Minecraft mc,JsonObject extra,TextureExporter textures){
        if(mc.player==null || mc.level==null)return;
        JsonArray list=new JsonArray();
        String dim=mc.level.dimension().location().toString();
        for(var e:mc.level.entitiesForRendering()){
            if(e instanceof net.minecraft.world.entity.projectile.EyeOfEnder && list.size()<8)
                add(list,e.getStringUUID(),5,e.getX(),e.getY()+.12,e.getZ(),1,1,e.tickCount*.05);
        }
        for(var e:mc.level.entitiesForRendering()){
            if(list.size()>=24)break;
            if(!(e instanceof net.minecraft.world.entity.boss.enderdragon.EndCrystal crystal)
                    || e.isRemoved() || e.distanceToSqr(mc.player)>160*160)continue;
            add(list,e.getStringUUID(),6,e.getX(),e.getY(),e.getZ(),1,1,e.tickCount*.05);
            var row=list.get(list.size()-1).getAsJsonArray();
            row.add(crystal.showsBottom());
            var target=crystal.getBeamTarget();
            if(target!=null){
                row.add(target.getX()+.5-e.getX());row.add(target.getY()+.5-e.getY());row.add(target.getZ()+.5-e.getZ());
            }
        }
        for(var cells:sections.values())for(var gate:cells.values()){
            if(list.size()>=48)break;
            var p=gate.origin;
            if(!p.closerToCenterThan(mc.player.position(),112) || type(mc.level.getBlockState(p))!=gate.kind)continue;
            double age=gate.birth<0?30:(mc.level.getGameTime()-gate.birth)*.05;

            double x=p.getX()+(gate.kind==2?.5:gate.width*.5);
            double y=p.getY()+(gate.kind==3?.751:gate.kind==4?14.5/16.0:gate.height*.5);
            double z=p.getZ()+(gate.kind==3?gate.height*.5:gate.kind==2?gate.width*.5:.5);
            add(list,dim+"/"+gate.kind+"/"+p.asLong(),gate.kind,x,y,z,gate.width,gate.height,age);
        }
        preview.update(mc,list,textures);
        extra.add("gates",list);
    }
}
