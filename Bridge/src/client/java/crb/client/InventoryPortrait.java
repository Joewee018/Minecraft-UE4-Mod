package crb.client;

import com.mojang.blaze3d.pipeline.TextureTarget;
import com.mojang.blaze3d.platform.Lighting;
import com.mojang.blaze3d.platform.NativeImage;
import com.mojang.blaze3d.systems.RenderSystem;
import com.mojang.blaze3d.vertex.PoseStack;
import com.mojang.blaze3d.vertex.VertexSorting;
import org.joml.Matrix4f;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.GuiGraphics;
import net.minecraft.client.gui.screens.inventory.InventoryScreen;

/** Live vanilla inventory portrait. The entity renderer handles skin, armor layers, trims,
 * held items, handedness, glint and pose. No armor or shield models are duplicated here. */
public final class InventoryPortrait {
    private static final int WIDTH=512,HEIGHT=640;
    private static TextureTarget target,bookTarget;
    private static byte[] titles;
    // Rasterize local system typography once. No typeface files are distributed.
    static byte[] inscriptions() throws Exception {
        if(titles!=null)return titles;
        var sheet=new java.awt.image.BufferedImage(1024,1024,java.awt.image.BufferedImage.TYPE_INT_ARGB);
        var g=sheet.createGraphics();
        g.setRenderingHint(java.awt.RenderingHints.KEY_TEXT_ANTIALIASING,java.awt.RenderingHints.VALUE_TEXT_ANTIALIAS_ON);
        String[] rows={"ENCHANTING","ENCHANTMENT OPTIONS","Enchantment Power","BLACK MAGIC","FORBIDDEN MAGIC DISCOVERED",
            "Black Magic \u2014 Dormant","INVENTORY","QUICK SLOTS"};
        for(int i=0;i<rows.length;i++){
            int size=i==1?62:i==4?49:i==2||i==5?74:89;
            var font=new java.awt.Font("Palatino Linotype",java.awt.Font.BOLD,size)
                .deriveFont(java.util.Map.of(java.awt.font.TextAttribute.TRACKING,i==2||i==5?.012f:.066f));
            g.setFont(font);var fm=g.getFontMetrics();
            int x=(1024-fm.stringWidth(rows[i]))/2,y=i*128+64+size/3;
            g.setColor(new java.awt.Color(5,2,0,215));g.drawString(rows[i],x+4,y+5);
            g.setPaint(new java.awt.GradientPaint(0,y-size*.68f,new java.awt.Color(255,242,188),0,y,new java.awt.Color(199,143,75)));
            g.drawString(rows[i],x,y);
        }
        g.dispose();
        var bytes=new java.io.ByteArrayOutputStream();
        javax.imageio.ImageIO.write(sheet,"png",bytes);titles=bytes.toByteArray();return titles;
    }
    private static net.minecraft.client.model.BookModel book;
    private static float reach,recoil,rest,opening,pages,turn;
    private static boolean inspect,sword,axe;
    private static float flight,stroke,study,startle,spin;
    private static String sounded="";
    private static void bind(com.google.gson.JsonObject j){
        var mc=Minecraft.getInstance();
        flight=stroke=study=startle=spin=0;
        if(mc.player==null || !(mc.player.containerMenu instanceof net.minecraft.world.inventory.EnchantmentMenu table))return;
        var item=table.getSlot(0).getItem();
        int part=j.has("bindPart")?j.get("bindPart").getAsInt():-1;
        if(part>=0 && part<4)item=mc.player.getInventory().armor.get(3-part);
        sword=item.getItem() instanceof net.minecraft.world.item.SwordItem;
        axe=item.getItem() instanceof net.minecraft.world.item.AxeItem;
        float t=control(j,"bindPhase");
        if(t>0 && t<1 && rest<.99f){
            flight=sword?Consecration.sample(0,t):0;
            spin=sword?Consecration.sample(4,t):0;
            stroke=axe?Consecration.sample(1,t):0;
            study=item.getItem() instanceof net.minecraft.world.item.DiggerItem && !axe?Consecration.sample(2,t):0;
            startle=Consecration.sample(3,t);
        }
        if(t>=.60f && j.has("bindId") && !j.get("bindId").getAsString().equals(sounded)){
            sounded=j.get("bindId").getAsString();
            if(item.getItem() instanceof net.minecraft.world.item.ArmorItem armor)
                mc.player.playSound(armor.getEquipSound(),.74f,1f);
            else if(sword||axe)mc.player.playSound(net.minecraft.sounds.SoundEvents.PLAYER_ATTACK_SWEEP,.62f,axe?.76f:1.14f);
            else if(item.getItem() instanceof net.minecraft.world.item.DiggerItem)
                mc.player.playSound(item.getItem() instanceof net.minecraft.world.item.ShovelItem?
                    net.minecraft.sounds.SoundEvents.GRAVEL_BREAK:net.minecraft.sounds.SoundEvents.STONE_BREAK,.46f,1.15f);
            mc.player.playSound(net.minecraft.sounds.SoundEvents.EXPERIENCE_ORB_PICKUP,.66f,1.24f);
        }
    }
    static void animate(com.google.gson.JsonObject j){
        reach+=.57f*(control(j,"inspectPose")-reach);
        recoil+=.52f*(control(j,"oathPose")-recoil);rest=control(j,"stillPose");
        opening=control(j,"bookOpen");pages=control(j,"bookFlip");turn=control(j,"wrist");bind(j);
    }
    private static float control(com.google.gson.JsonObject j,String key){
        float value=j.has(key)?j.get(key).getAsFloat():0;
        return Float.isFinite(value)?net.minecraft.util.Mth.clamp(value,0,1):0;
    }
    // Only the render proxy may respond to presentation controls.
    public static void pose(net.minecraft.client.model.PlayerModel<?> model,net.minecraft.world.entity.LivingEntity entity){
        if(stand==null || entity!=stand)return;
        float t=stand.tickCount*.05f,breath=(float)Math.sin(t*2.2f)*(1-rest);
        var arm=stand.getMainArm()==net.minecraft.world.entity.HumanoidArm.RIGHT?model.rightArm:model.leftArm;
        var free=arm==model.rightArm?model.leftArm:model.rightArm;
        float s=arm==model.rightArm?1:-1;
        float look=inspect?.48f+.10f*breath:0;
        model.body.yRot=s*(.04f*breath+.18f*reach);
        model.body.xRot=.022f*breath-.13f*recoil;
        model.head.zRot=s*(.08f*look-.12f*recoil);
        model.head.xRot+=.18f*look-.37f*recoil;
        arm.xRot=-.1f-.025f*breath-1.58f*look-.77f*reach-.43f*recoil;
        arm.yRot=s*(-.1f+.31f*look+.34f*reach-.59f*recoil);
        arm.zRot=s*(.08f+.08f*look+.21f*reach+.67f*recoil);
        free.xRot=-.04f+.035f*breath-.75f*reach-.51f*recoil;
        free.zRot=-s*(.09f+.02f*breath+.16f*reach+.86f*recoil);
        model.rightLeg.xRot=.11f+.17f*recoil;model.leftLeg.xRot=-.12f-.09f*recoil;
        model.head.yRot-=s*(.34f*study+.18f*flight);
        model.head.xRot+=.14f*study-.25f*startle-.16f*flight;
        model.body.yRot+=s*(.32f*stroke-.09f*study);
        model.body.xRot-=.09f*startle;
        arm.xRot+=.78f*stroke+.39f*flight-.24f*study;
        arm.yRot+=s*(.37f*stroke+.13f*study);
        arm.zRot+=s*(.16f*flight-.16f*stroke);
        free.xRot-=.31f*flight+.16f*startle;
        model.hat.copyFrom(model.head);model.jacket.copyFrom(model.body);
        model.rightSleeve.copyFrom(model.rightArm);model.leftSleeve.copyFrom(model.leftArm);
        model.leftPants.copyFrom(model.leftLeg);model.rightPants.copyFrom(model.rightLeg);
    }
    static boolean active;
    private static int palmX,palmY;
    private static boolean palmValid;
    public static void wrist(net.minecraft.world.entity.HumanoidArm side,PoseStack stack){
        if(active && stand!=null && side==stand.getMainArm()){
            stack.mulPose(com.mojang.math.Axis.YP.rotationDegrees((side==net.minecraft.world.entity.HumanoidArm.RIGHT?1:-1)*(turn-.5f)*48));
            float hand=side==net.minecraft.world.entity.HumanoidArm.RIGHT?1:-1;
            float pivot=-hand*.0625f;
            stack.translate(pivot,.625f,-.125f);
            stack.mulPose(com.mojang.math.Axis.YP.rotationDegrees(hand*(360*spin+study*(turn-.62f)*156+stroke*21)));
            stack.mulPose(com.mojang.math.Axis.ZP.rotationDegrees(hand*(18*study-24*stroke)));
            if(flight>0){
                // Move around the projected grip, toward the viewer and above the palm.
                var m=stack.last().pose();
                m.m30(m.m30()+(WIDTH*.5f-hand*93-m.m30())*flight);
                m.m31(m.m31()+(HEIGHT*.43f-m.m31())*flight);
                m.m32(m.m32()+56*flight);
            }
            stack.translate(-pivot,-.625f,.125f);
            // Project the grip in the same pose and viewport used to draw this frame.
            var grip=stack.last().pose().transformPosition(new org.joml.Vector3f(
                side==net.minecraft.world.entity.HumanoidArm.RIGHT?-.0625f:.0625f,.625f,-.125f));
            palmX=Math.round(grip.x);palmY=Math.round(grip.y);
            palmValid=palmX>0 && palmX<WIDTH && palmY>0 && palmY<HEIGHT;
        }
    }
    private static net.minecraft.client.player.RemotePlayer stand;
    private static net.minecraft.world.entity.LivingEntity subject(Minecraft mc){
        var self=mc.player;
        if(!(self.containerMenu instanceof net.minecraft.world.inventory.EnchantmentMenu table)){stand=null;return self;}
        if(stand==null || stand.level()!=mc.level || !stand.getUUID().equals(self.getUUID()))
            stand=new net.minecraft.client.player.RemotePlayer(mc.level,self.getGameProfile());
        for(var slot:net.minecraft.world.entity.EquipmentSlot.values())
            stand.setItemSlot(slot,self.getItemBySlot(slot).copy());
        var item=table.getSlot(0).getItem();
        inspect=!item.isEmpty() && !(item.getItem() instanceof net.minecraft.world.item.ArmorItem)
            && !item.is(net.minecraft.world.item.Items.BOOK) && !item.is(net.minecraft.world.item.Items.ENCHANTED_BOOK);
        if(!item.isEmpty()){
            if(item.getItem() instanceof net.minecraft.world.item.ArmorItem armor)
                stand.setItemSlot(armor.getEquipmentSlot(),item.copy());
            else if(!item.is(net.minecraft.world.item.Items.BOOK) && !item.is(net.minecraft.world.item.Items.ENCHANTED_BOOK))
                stand.setItemSlot(net.minecraft.world.entity.EquipmentSlot.MAINHAND,item.copy());
        }
        stand.tickCount=self.tickCount;stand.setMainArm(self.getMainArm());
        stand.swingingArm=net.minecraft.world.InteractionHand.MAIN_HAND;
        stand.oAttackAnim=stand.attackAnim=0f;
        return stand;
    }
    static byte[] render(Minecraft mc,float x,float y) throws Exception {
        return draw(mc,x,y,false);
    }
    static byte[] grimoire(Minecraft mc)throws Exception{return draw(mc,0,0,true);}
    private static byte[] draw(Minecraft mc,float x,float y,boolean pagesOnly)throws Exception{
        RenderSystem.assertOnRenderThread();
        if (target == null) target = new TextureTarget(WIDTH, HEIGHT, true, Minecraft.ON_OSX);
        if(pagesOnly && bookTarget==null)bookTarget=new TextureTarget(320,224,true,Minecraft.ON_OSX);
        TextureTarget buffer=pagesOnly?bookTarget:target;
        boolean hide=mc.options.hideGui;
        Matrix4f oldProjection = new Matrix4f(RenderSystem.getProjectionMatrix());
        VertexSorting oldSorting = RenderSystem.getVertexSorting();
        PoseStack mv = RenderSystem.getModelViewStack();
        mv.pushPose();
        try {
            buffer.setClearColor(0, 0, 0, 0);
            buffer.clear(Minecraft.ON_OSX);
            buffer.bindWrite(true);
            RenderSystem.setProjectionMatrix(new Matrix4f().setOrtho(0, buffer.width, buffer.height, 0, 1000f, 21000f), VertexSorting.ORTHOGRAPHIC_Z);
            mv.setIdentity();
            mv.translate(0, 0, -11000f);
            RenderSystem.applyModelViewMatrix();
            Lighting.setupFor3DItems();
            GuiGraphics g = new GuiGraphics(mc, mc.renderBuffers().bufferSource());
            if(pagesOnly){
                if(book==null)book=new net.minecraft.client.model.BookModel(mc.getEntityModels().bakeLayer(net.minecraft.client.model.geom.ModelLayers.BOOK));
                var stack=g.pose();stack.pushPose();stack.translate(160,100,0);
                stack.scale(-277,277,277);
                stack.mulPose(com.mojang.math.Axis.XP.rotationDegrees(26));
                stack.mulPose(com.mojang.math.Axis.YP.rotationDegrees(-90+58*(1-opening)));
                stack.mulPose(com.mojang.math.Axis.XP.rotationDegrees(180));
                book.setupAnim(mc.player.tickCount,pages,Math.max(0,pages*1.75f-.75f),opening);
                var source=mc.renderBuffers().bufferSource();
                book.renderToBuffer(stack,source.getBuffer(book.renderType(new net.minecraft.resources.ResourceLocation("textures/entity/enchanting_table_book.png"))),
                    15728880,net.minecraft.client.renderer.texture.OverlayTexture.NO_OVERLAY,1,1,1,1);
                stack.popPose();
            }else{
                var proxy=subject(mc);active=proxy==stand;palmValid=false;
                if(active)mc.options.hideGui=true;
                InventoryScreen.renderEntityInInventoryFollowsMouse(g, WIDTH/2, 544, 232,-40f*x, -32f*y, proxy);
            }
            g.flush();
            try (NativeImage img = new NativeImage(buffer.width, buffer.height, false)) {
                RenderSystem.bindTexture(buffer.getColorTextureId());
                img.downloadTexture(0, false);
                img.flipY();
                if(active && palmValid){
                    // Pack into two invisible guard pixels. Position and portrait must
                    // reach the renderer together even if decodes finish out of order.
                    img.setPixelRGBA(0,0,0x00cd0000|palmX);
                    img.setPixelRGBA(1,0,0x00ab0000|palmY);
                }
                return img.asByteArray();
            }
        } finally {
            active=false;mc.options.hideGui=hide;
            mv.popPose();
            RenderSystem.applyModelViewMatrix();
            RenderSystem.setProjectionMatrix(oldProjection, oldSorting);
            RenderSystem.bindTexture(0);
            mc.getMainRenderTarget().bindWrite(true);
        }
    }
}
