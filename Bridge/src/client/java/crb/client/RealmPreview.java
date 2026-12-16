package crb.client;

import com.google.gson.JsonArray;
import net.minecraft.client.Minecraft;
import net.minecraft.core.*;
import net.minecraft.server.level.*;
import net.minecraft.world.level.*;
import net.minecraft.world.level.block.*;
import net.minecraft.world.level.chunk.*;
import net.minecraft.world.level.material.Fluids;
import java.io.*;
import java.util.concurrent.CompletableFuture;
import java.awt.image.BufferedImage;
import javax.imageio.ImageIO;

/** One real 64-cubed window, owned by the integrated server. No seed reconstruction,
 * no multiplayer world access, no placement, and no player or entity transfer. */
final class RealmPreview {
    private static final int SIDE=64;
    private record Frame(byte[] png,double x,double y,double z,int fingerprint) {}
    private volatile int serial;
    private String key="";
    private CompletableFuture<Frame> inFlight;
    private Frame frame;
    private long next;
    void clear(){serial++;inFlight=null;frame=null;key="";next=0;}
    void update(Minecraft mc,JsonArray rows,TextureExporter textures){
        var server=mc.getSingleplayerServer();
        if(server==null || mc.level.dimension()!=Level.OVERWORLD){if(!key.isEmpty())clear();return;}
        JsonArray row=null;
        double nearest=18*18;
        for(var element:rows){
            var candidate=element.getAsJsonArray();
            if(candidate.get(1).getAsInt()>3)continue;
            double d=mc.player.distanceToSqr(candidate.get(2).getAsDouble(),candidate.get(3).getAsDouble(),candidate.get(4).getAsDouble());
            if(d<nearest){row=candidate;nearest=d;}
        }
        if(row==null){if(!key.isEmpty())clear();return;}
        String id=row.get(0).getAsString();
        if(!id.equals(key)){clear();key=id;}
        boolean end=row.get(1).getAsInt()==3;
        String name=end?"crb:realm_end":"crb:realm_nether";
        long now=System.nanoTime();
        if(inFlight!=null && inFlight.isDone()){
            try{
                Frame fresh=inFlight.join();
                if(fresh!=null && (frame==null || fresh.fingerprint!=frame.fingerprint)){
                    frame=fresh;textures.publish(name,fresh.png,false);
                    System.out.println("[CRB] "+name+" server volume "+fresh.fingerprint+" bytes "+fresh.png.length);
                }
            }catch(RuntimeException ex){System.err.println("[CRB] realm snapshot unavailable "+ex);}
            inFlight=null;next=now+(frame==null?5L:12L)*1000000000L;
        }
        if(inFlight==null && now>=next){
            BlockPos portal=BlockPos.containing(row.get(2).getAsDouble(),row.get(3).getAsDouble(),row.get(4).getAsDouble());
            int token=serial;
            var job=inFlight=new CompletableFuture<>();
            server.execute(()->{
                try{
                    var level=server.getLevel(end?Level.END:Level.NETHER);
                    if(level==null || serial!=token){job.complete(null);return;}
                    new Snapshot(token,level,portal,end,job).start();
                }catch(Exception ex){job.completeExceptionally(ex);}
            });
        }
        int gen=textures.generationOf(name);
        if(frame!=null && gen>0){
            row.add(gen);row.add(frame.x);row.add(frame.y);row.add(frame.z);
        }
    }
    private final class Snapshot {
        final ServerLevel level;
        final int token;
        final boolean end;
        final CompletableFuture<Frame> result;
        final int[] cells=new int[SIDE*SIDE*SIDE];
        int bx,by,bz,axis,ix,iz,completed,issued;
        BlockPos target;
        boolean linked;
        Snapshot(int token,ServerLevel level,BlockPos portal,boolean end,CompletableFuture<Frame> job){
            this.token=token;this.level=level;this.end=end;result=job;
            target=end?ServerLevel.END_SPAWN_POINT:level.getWorldBorder().clampToBounds(
                    portal.getX()/8.,portal.getY(),portal.getZ()/8.);
        }
        void start(){
            if(!end){
                // Query the saved portal POIs without forcing the whole search
                // square to generate synchronously via PortalForcer.
                var from=target;
                var match=level.getPoiManager().getInSquare(
                        type->type.is(net.minecraft.world.entity.ai.village.poi.PoiTypes.NETHER_PORTAL),
                        from,16,net.minecraft.world.entity.ai.village.poi.PoiManager.Occupancy.ANY)
                        .map(point->point.getPos())
                        .filter(pos->level.getWorldBorder().isWithinBounds(pos))
                        .min(java.util.Comparator.<BlockPos>comparingDouble(pos->pos.distSqr(from))
                            .thenComparingInt(BlockPos::getY));
                if(match.isPresent()){target=match.get();linked=true;}
            }
            bx=((target.getX()+8)>>4)*16-(end?64:32);
            bz=((target.getZ()+8)>>4)*16-32;
            by=end?32:Math.max(0,Math.min(64,(linked?target.getY():Math.max(42,target.getY()))-28));
            ix=target.getX()-bx;iz=target.getZ()-bz;
            // Two asynchronous tickets at a time. Never wait for worldgen on a game thread.
            request();request();
        }
        void request(){
            if(issued>=16 || result.isDone())return;
            if(token!=serial){result.complete(null);return;}
            int i=issued++;
            var cp=new ChunkPos((bx>>4)+(i&3),(bz>>4)+(i>>2));
            var cache=level.getChunkSource();
            var anchor=new BlockPos(cp.getMinBlockX(),by,cp.getMinBlockZ());
            cache.addRegionTicket(TicketType.PORTAL,cp,0,anchor);
            // This API enters a blocking managed loop when requested on the server
            // thread. Its off-thread entry queues the lookup on the chunk executor.
            CompletableFuture.supplyAsync(()->cache.getChunkFuture(cp.x,cp.z,ChunkStatus.FULL,true))
                    .thenCompose(pending->pending).whenCompleteAsync((pair,error)->{
                try{
                    if(token!=serial || result.isDone()){result.complete(null);return;}
                    if(error!=null){result.completeExceptionally(error);return;}
                    ChunkAccess chunk=pair.left().orElseThrow();
                    sample(chunk,cp);
                    if(++completed==16)CompletableFuture.runAsync(this::encode);
                    else request();
                }catch(Exception ex){result.completeExceptionally(ex);}
                finally{cache.removeRegionTicket(TicketType.PORTAL,cp,0,anchor);}
            },level.getServer());
        }
        void sample(ChunkAccess chunk,ChunkPos cp){
            var pos=new BlockPos.MutableBlockPos();
            for(int y=0;y<64;y++)for(int z=cp.getMinBlockZ();z<=cp.getMaxBlockZ();z++)
            for(int x=cp.getMinBlockX();x<=cp.getMaxBlockX();x++){
                pos.set(x,by+y,z);
                var s=chunk.getBlockState(pos);
                if(s.is(Blocks.NETHER_PORTAL)){
                    if(linked && target.equals(pos))axis=s.getValue(NetherPortalBlock.AXIS)==Direction.Axis.Z?1:0;
                    continue;
                }
                if(s.isAir() || s.is(Blocks.END_PORTAL))continue;
                int rgb=s.getMapColor(level,pos).col;
                if(s.getFluidState().getType().isSame(Fluids.LAVA))rgb=0xff530a;
                if(rgb==0)rgb=0x251f27;
                int light=31+Math.min(224,s.getLightEmission()*15);
                int u=x-bx,w=z-bz;
                cells[u+64*w+4096*y]=(light<<24)|(rgb&0xffffff);
            }
        }
        int open(int x,int y,int z){
            int n=0;
            for(int i=0;i<24 && z+i<64;i++){
                if(cells[x+64*(z+i)+4096*y]!=0)break;
                n++;
            }
            return n;
        }
        void encode(){
            try{
                if(axis==1)for(int v=0;v<64;v++)for(int u=0;u<64;u++)for(int w=0;w<u;w++){
                    int a=u+64*w+4096*v,b=w+64*u+4096*v;
                    int tmp=cells[a];cells[a]=cells[b];cells[b]=tmp;
                }
                int x=axis==1?iz:ix,z=axis==1?ix:iz;
                int y=target.getY()-by;
                if(end){x=63;y+=12;}
                else if(!linked){
                    // No exit exists before first transit. Look for a clear view
                    // in the existing cave volume near the scaled coordinates.
                    int best=Integer.MIN_VALUE;
                    for(int v=3;v<61;v++)for(int w=-6;w<=6;w++)for(int u=-6;u<=6;u++){
                        int free=open(ix+u,v,iz+w)+open(ix+u,v+1,iz+w)+open(ix+u,v-1,iz+w);
                        int score=free*3-Math.abs(v-y)-Math.abs(u)*3-Math.abs(w)*3;
                        if(free>0 && score>best){x=ix+u;z=iz+w;best=score;}
                    }
                    int high=-1;
                    for(int v=3;v<61;v++){
                        int score=open(x,v,z)+open(x,v+1,z)+open(x,v-1,z)-Math.abs(v-(target.getY()-by))/3;
                        if(score>high){high=score;y=v;}
                    }
                }
                BufferedImage img=new BufferedImage(512,512,BufferedImage.TYPE_INT_ARGB);
                img.setRGB(0,0,512,512,cells,0,512);
                ByteArrayOutputStream out=new ByteArrayOutputStream();
                ImageIO.write(img,"png",out);
                result.complete(new Frame(out.toByteArray(),x+.5,y+.5,z+.5,java.util.Arrays.hashCode(cells)));
            }catch(Exception ex){result.completeExceptionally(ex);}
        }
    }
}
