package crb.client;

import com.mojang.blaze3d.platform.NativeImage;
import net.minecraft.client.Minecraft;
import net.minecraft.resources.ResourceLocation;
import net.minecraft.world.inventory.InventoryMenu;

/** Project surface data onto the live stitch, including resource-pack UV changes. */
final class PackFinish {
    static final String NAME="crb:textures/atlas/finish.png";
    private static final int SIZE=2048;

    static int publish(Minecraft mc,TextureExporter textures) throws Exception {
        var lookup=mc.getTextureAtlas(InventoryMenu.BLOCK_ATLAS);
        int count=0;
        try(NativeImage sheet=new NativeImage(SIZE,SIZE,false)){
            sheet.fillRect(0,0,SIZE,SIZE,0x01198080);
            for(var entry:mc.getResourceManager().listResources("finish/block",id->
                    id.getNamespace().equals("crb") && id.getPath().endsWith(".png")).entrySet()){
                String name=entry.getKey().getPath();
                var key=new ResourceLocation("minecraft",name.substring(7,name.length()-4));
                var sprite=lookup.apply(key);
                if(!key.equals(sprite.contents().name()))continue;
                int u=Math.round(sprite.getU0()*SIZE),v=Math.round(sprite.getV0()*SIZE);
                int width=Math.round(sprite.getU1()*SIZE)-u,height=Math.round(sprite.getV1()*SIZE)-v;
                if(width<1 || height<1 || u<0 || v<0 || u+width>SIZE || v+height>SIZE)continue;
                try(var stream=entry.getValue().open();NativeImage tile=NativeImage.read(stream)){
                    int w=tile.getWidth(),h=Math.min(tile.getHeight(),Math.max(1,Math.round(w*(float)height/width)));
                    for(int y=0;y<height;y++)for(int x=0;x<width;x++){
                        int tx=(2*x+1)*w/(width*2),ty=(2*y+1)*h/(height*2);
                        sheet.setPixelRGBA(u+x,v+y,tile.getPixelRGBA(tx,ty));
                    }
                    count++;
                }
            }
            if(count>0)textures.publish(NAME,sheet.asByteArray(),false);
        }
        return count;
    }
}
