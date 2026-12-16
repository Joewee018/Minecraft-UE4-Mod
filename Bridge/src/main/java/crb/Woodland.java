package crb;

import java.util.ArrayList;
import java.util.Random;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Direction;
import net.minecraft.server.level.ServerLevel;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.level.block.*;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.block.state.properties.DoubleBlockHalf;
import net.minecraft.world.level.block.state.properties.BlockStateProperties;

/** One-shot handcrafted landscape for the private flat-world lighting stage. */
public final class Woodland {
    public static final String NAME="crb-woodland";
    public static volatile boolean requested;
    private static final int FLOOR=-61;
    private final ServerLevel world;
    private final Random rng=new Random(731892L);
    private final ArrayList<BlockPos> trees=new ArrayList<>();
    private Woodland(ServerLevel level){world=level;}

    public static void plant(ServerPlayer player){
        Woodland glen=new Woodland(player.serverLevel());
        glen.build();
        var start=new BlockPos(0,FLOOR+2,-16);
        glen.world.setDefaultSpawnPos(start,0);
        glen.world.setDayTime(11100L);
        player.teleportTo(glen.world,.5,start.getY(),-15.5,0,-6);
        player.setRespawnPosition(glen.world.dimension(),start,0,true,false);
    }

    private BlockPos at(int x,int h,int z){return new BlockPos(x,FLOOR+h,z);}
    private void set(int x,int h,int z,BlockState state){
        world.setBlock(at(x,h,z),state,Block.UPDATE_CLIENTS|Block.UPDATE_KNOWN_SHAPE);
    }
    private void set(int x,int h,int z,Block b){set(x,h,z,b.defaultBlockState());}
    private void air(int x,int h,int z,Block b){
        if(world.isEmptyBlock(at(x,h,z)))set(x,h,z,b);
    }
    private int river(int z){return (int)Math.round(-6+2.35*Math.sin(.214*z)+1.4*Math.cos(.31*z));}
    private int width(int z){return Math.abs(z-10)<4?3:Math.sin(.42*z)>0?2:1;}
    private int path(int z){return (int)Math.round(3+2.4*Math.sin(.152*z)+.74*Math.sin(z*.35));}
    private boolean cabin(int x,int z){return x>=0&&x<=12&&z>=1&&z<=15;}
    private boolean trail(int x,int z){
        return (z<=5&&Math.abs(x-path(z))<=1) || (x>=-13&&x<=4&&Math.abs(z+2)<=1);
    }
    private int height(int x,int z){
        int edge=Math.abs(x-river(z))-width(z);
        if(z>20 && z<34 && Math.abs(x)<30){
            double crown=5.8+2.9*Math.cos(x*.36+z*.14)+1.8*Math.sin(x*.61-z*.24);
            return Math.max(1,Math.min(34-z,(int)Math.round(crown)));
        }
        if(z>=15 && Math.abs(x+6)<12 && z<=28)
            return 1+Math.min(5,Math.min(29-z,12-Math.abs(x+6)));
        if(cabin(x,z)||trail(x,z)||edge<=1||Math.abs(x)<=2&&z<0)return 1;
        double swell=1.4+1.2*Math.sin(x*.23+z*.11)+.75*Math.cos(z*.33-x*.12)
              +1.4*Math.sin(.09*x-.15*z);
        int rim=Math.min(35-Math.abs(x),36-Math.abs(z));
        return Math.max(1,Math.min(Math.min(rim,edge),(int)Math.round(swell)));
    }
    private Block stone(){
        return switch(rng.nextInt(6)){
            case 0 -> Blocks.MOSSY_COBBLESTONE;
            case 1 -> Blocks.TUFF;
            case 2 -> Blocks.ANDESITE;
            default -> Blocks.STONE;
        };
    }
    private void build(){
        for(int z=-35;z<=35;z++)for(int x=-34;x<=34;x++){
            int h=height(x,z), d=Math.abs(x-river(z))-width(z);
            boolean bed=d<=0 && z<15 && z>-34;
            if(bed){
                set(x,-1,z,rng.nextBoolean()?Blocks.GRAVEL:Blocks.CLAY);
                set(x,0,z,Blocks.WATER);
                continue;
            }
            boolean outcrop=z>=15&&z<29&&Math.abs(x+6)<12;
            for(int i=1;i<h;i++)set(x,i,z,outcrop?stone():Blocks.DIRT);
            Block top=trail(x,z)?(rng.nextInt(5)==0?Blocks.COARSE_DIRT:Blocks.DIRT_PATH)
                    :d==1&&rng.nextBoolean()?Blocks.GRAVEL:outcrop?stone():Blocks.GRASS_BLOCK;
            set(x,h,z,top);
        }
        // A stone lip contains the spring. Only the notch at the front spills.
        int cx=river(14);
        for(int z=15;z<22;z++)for(int x=cx-3;x<=cx+3;x++){
            boolean cut=(z==15?Math.abs(x-cx)<=1:Math.abs(x-cx)<=2&&z<21);
            set(x,5,z,stone());set(x,6,z,cut?Blocks.WATER:stone());
            if(!cut && rng.nextBoolean())set(x,7,z,Blocks.MOSS_BLOCK);
        }
        for(int x=cx-1;x<=cx+1;x++)
            world.scheduleTick(at(x,6,15),net.minecraft.world.level.material.Fluids.WATER,2);
        // Split the exposed cliff into rounded buttresses and shaded gullies.
        // Preserve the central spillway and let the spring break over two steps.
        for(int i=-12;i<=11;i++){
            int x=cx+i;
            if(x>=1 || Math.abs(i)<2)continue;
            int depth=2+(int)Math.round(1.7*Math.cos(i*1.51)+1.1*Math.sin(i*.63));
            for(int k=0;k<=Math.max(1,depth);k++){
                int z=14-k;
                int height=Math.max(1,(int)Math.round(4.7+1.7*Math.sin(i*1.14)-k*1.44));
                if(Math.abs(i)<4)height=Math.min(height,3);
                if(k>0 && Math.abs(x-river(z))<=1)continue;
                for(int h=0;h<height;h++)set(x,h,z,stone());
                set(x,height,z,k==0||rng.nextBoolean()?Blocks.MOSS_BLOCK:stone());
                if(rng.nextBoolean())air(x,height+1,z,Blocks.FERN);
            }
        }
        for(int side:new int[]{-1,1}){
            set(cx+side,1,14,stone());
            if(side==1)set(cx+side,2,14,stone());
            for(int d=2;d<=6;d++){
                int x=cx+side*d;
                if(x>=1)continue;
                int rise=d==2?6:7+rng.nextInt(3);
                for(int y=6;y<=rise;y++)set(x,y,15,y==rise?Blocks.MOSS_BLOCK:stone());
                if(d>2){
                    int length=1+rng.nextInt(3);
                    for(int v=0;v<length;v++)if(world.isEmptyBlock(at(x,rise-v,14)))set(x,rise-v,14,Blocks.VINE.defaultBlockState()
                        .setValue(BlockStateProperties.SOUTH,true));
                }
            }
        }
        for(int[] b:new int[][]{{-14,16},{-11,18},{-3,17},{0,19},{5,17},{9,20},
                {-19,12},{-22,11},{-16,8},{-21,2},{-26,6},{-24,17},{-9,23},{-2,25},{14,16}}){
            int x=b[0],z=b[1],h=height(x,z);
            trees.add(at(x,h,z));tree(x,h,z,0);
        }
        int middle=river(-2);
        for(int x=middle-4;x<=middle+4;x++){
            int deck=1;
            for(int z=-3;z<=-1;z++){
                set(x,deck,z,z==-2?Blocks.SPRUCE_PLANKS.defaultBlockState():Blocks.STRIPPED_DARK_OAK_LOG.defaultBlockState()
                        .setValue(BlockStateProperties.AXIS,Direction.Axis.X));
                if(z!=-2&&Math.abs(x-middle)==3){
                    set(x,2,z,Blocks.STRIPPED_DARK_OAK_LOG);
                    set(x,3,z,Blocks.LANTERN);
                }
            }
        }
        // Solid rail posts at the approaches leave the centre of the bridge walkable.
        for(int z:new int[]{-3,-1})for(int x=middle-2;x<=middle+2;x++)
            set(x,2,z,Blocks.SPRUCE_FENCE.defaultBlockState().setValue(BlockStateProperties.EAST,true)
                .setValue(BlockStateProperties.WEST,true));
        house();
        // Irregular stands with clearings and open sight lines from the path.
        for(int i=0;i<1700&&trees.size()<157;i++){
            int x=rng.nextInt(61)-30,z=rng.nextInt(63)-31;
            if(cabin(x,z)||trail(x,z)||Math.abs(x-river(z))<width(z)+3
                ||(x>-11&&x<9&&z>=-19&&z<16)||(z>=13&&z<=23&&x>-15&&x<1))continue;
            if(Math.cos(x*.31)+Math.sin(z*.22)>.82&&rng.nextFloat()<.82)continue;
            int gap=4+rng.nextInt(3);
            if(trees.stream().anyMatch(p->Math.hypot(x-p.getX(),z-p.getZ())<gap))continue;
            int h=height(x,z);
            trees.add(at(x,h,z));tree(x,h,z,rng.nextInt(6));
        }
        for(int z=-33;z<=33;z++)for(int x=-32;x<=32;x++){
            if(cabin(x,z)||trail(x,z)||Math.abs(x-river(z))<=width(z)
                ||(z>13&&z<23&&Math.abs(x-cx)<5))continue;
            int h=height(x,z);
            if(!world.isEmptyBlock(at(x,h+1,z)))continue;
            if(rng.nextDouble()<.022 && Math.abs(x)>2){
                set(x,h+1,z,stone());
                if(rng.nextBoolean())air(x,h+2,z,Blocks.MOSS_CARPET);
                if(rng.nextBoolean()&&height(x,z+1)==h&&Math.abs(x-river(z+1))>width(z+1))air(x,h+1,z+1,Blocks.COBBLESTONE_SLAB);
            }else if(world.getBlockState(at(x,h,z)).is(Blocks.GRASS_BLOCK)){
                double field=Math.sin(.55*x)+Math.cos(.49*z);
                if(rng.nextDouble()<.33+.14*field)
                    set(x,h+1,z,field>1.1&&rng.nextDouble()<.53?
                        (x<0?Blocks.OXEYE_DAISY:Blocks.CORNFLOWER):rng.nextInt(3)==0?Blocks.FERN:Blocks.GRASS);
            }
        }
    }
    private void tree(int x,int h,int z,int kind){
        boolean fir=kind<2;
        Block bark=fir?Blocks.SPRUCE_LOG:kind==2?Blocks.BIRCH_LOG:Blocks.OAK_LOG;
        BlockState leaf=(fir?Blocks.SPRUCE_LEAVES:kind==2?Blocks.BIRCH_LEAVES:Blocks.OAK_LEAVES)
            .defaultBlockState().setValue(LeavesBlock.PERSISTENT,true);
        int high=(fir?10:6)+rng.nextInt(5);
        int lean=rng.nextInt(3)-1;
        for(int i=1;i<=high;i++){
            if(i==4&&!fir){
                set(x,h+i,z,bark);x+=lean;
            }
            set(x,h+i,z,bark);
        }
        int base=x-(fir?0:lean);
        for(Direction a:Direction.Plane.HORIZONTAL){
            int dx=a.getStepX(),dz=a.getStepZ();
            int bx=base+dx,bz=z+dz;
            if(!trail(bx,bz)&&!cabin(bx,bz)&&rng.nextDouble()<.67&&!(bz>=15&&bz<=21&&Math.abs(bx-river(14))<=3)){
                int y=height(bx,bz);
                set(bx,y,bz,Blocks.ROOTED_DIRT);
                if(kind>=3&&Math.abs(y-h)<2)set(bx,y+1,bz,Blocks.OAK_WOOD.defaultBlockState().setValue(BlockStateProperties.AXIS,a.getAxis()));
                if(rng.nextBoolean())air(bx,y+(world.isEmptyBlock(at(bx,y+1,bz))?1:2),bz,Blocks.MOSS_CARPET);
            }
            if(!fir){
                int y=h+high-3+rng.nextInt(2);
                set(x+dx,y,z+dz,bark.defaultBlockState().setValue(BlockStateProperties.AXIS,a.getAxis()));
                set(x+2*dx,y+1,z+2*dz,bark);
            }
        }
        for(int k=fir?-high+4:-3;k<=2;k++){
            double radius=fir?Math.max(.7,1.2-k*.25+(k%2==0?.55:-.35)):3.36-.25*(k+.6)*(k+.6);
            for(int i=-4;i<=4;i++)for(int j=-4;j<=4;j++){
                int X=x+i,Y=h+high+k,Z=z+j;
                double d=Math.hypot(i,j);
                if(d>radius+rng.nextFloat()*.88-.44||!world.isEmptyBlock(at(X,Y,Z)))continue;
                set(X,Y,Z,leaf);
                if(kind>=3&&k<0&&d>1.8&&rng.nextInt(14)==0){
                    int n=1+rng.nextInt(4);
                    for(int v=1;v<=n&&world.isEmptyBlock(at(X,Y-v,Z));v++)
                        set(X,Y-v,Z,v==n?Blocks.CAVE_VINES:Blocks.CAVE_VINES_PLANT);
                }
            }
        }
    }
    private void house(){
        for(int x=2;x<=10;x++)for(int z=5;z<=13;z++){
            boolean outside=x==2||x==10||z==5||z==13;
            set(x,1,z,outside?Blocks.STONE_BRICKS:Blocks.SPRUCE_PLANKS);
            if(!outside)continue;
            for(int y=2;y<=5;y++){
                boolean post=(x==2||x==10)&&(z==5||z==13||z==9) ||(x==5||x==7)&&z==5;
                boolean window=(z==5||z==13?x==3||x==4||x==8||x==9:z==7||z==11);
                set(x,y,z,post||y==5?Blocks.DARK_OAK_WOOD:y==2?Blocks.COBBLESTONE:
                    window?Blocks.GLASS:Blocks.STRIPPED_SPRUCE_LOG);
            }
        }
        for(int x=1;x<=11;x++){
            int roof=10-Math.abs(x-6);
            for(int z=4;z<=14;z++){
                if(z==5||z==13)for(int y=6;y<roof;y++)
                    set(x,y,z,x==6?Blocks.DARK_OAK_LOG:y==7?Blocks.GLASS:Blocks.OAK_PLANKS);
                if(x==6)set(x,roof,z,Blocks.DEEPSLATE_TILE_SLAB);
                else set(x,roof,z,Blocks.DEEPSLATE_TILE_STAIRS.defaultBlockState()
                    .setValue(StairBlock.FACING,x<6?Direction.EAST:Direction.WEST));
                if(x!=1&&x!=11)set(x,roof-1,z,z==4||z==14?Blocks.DARK_OAK_WOOD:Blocks.SPRUCE_PLANKS);
            }
        }
        for(int y=2;y<=3;y++)set(6,y,5,Blocks.SPRUCE_DOOR.defaultBlockState()
            .setValue(DoorBlock.HALF,y==2?DoubleBlockHalf.LOWER:DoubleBlockHalf.UPPER));
        for(int x:new int[]{3,9}){
            set(x,2,4,Blocks.STONE_BRICK_WALL);set(x,3,4,Blocks.LANTERN);
            set(x,3,6,Blocks.GLOWSTONE);set(x,3,12,Blocks.LANTERN);
            set(x,2,6,Blocks.BARREL);set(x,2,12,Blocks.BOOKSHELF);
        }
        for(int x=5;x<=7;x++)for(int z=3;z<=4;z++)set(x,1,z,Blocks.SPRUCE_PLANKS);
        for(int y=2;y<=10;y++)set(8,y,11,Blocks.STONE_BRICKS);
        set(8,11,11,Blocks.CAMPFIRE);
        set(8,2,10,Blocks.FURNACE);set(7,2,11,Blocks.CRAFTING_TABLE);
        set(4,2,12,Blocks.CHEST);set(6,6,6,Blocks.GLOWSTONE);
        for(int x=4;x<=6;x++)for(int z=8;z<=10;z++)set(x,2,z,Blocks.RED_CARPET);
    }
}
