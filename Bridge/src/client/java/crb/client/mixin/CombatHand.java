package crb.client.mixin;

import com.mojang.blaze3d.vertex.PoseStack;
import crb.client.ec.CombatPose;
import net.minecraft.client.player.AbstractClientPlayer;
import net.minecraft.client.renderer.ItemInHandRenderer;
import net.minecraft.client.renderer.MultiBufferSource;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.item.ItemStack;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(ItemInHandRenderer.class)
abstract class CombatHand {
    @Inject(method="renderArmWithItem", at=@At("HEAD"))
    private void crb$begin(AbstractClientPlayer p,float pt,float pitch,InteractionHand hand,float swing,ItemStack stack,float equip,PoseStack pose,MultiBufferSource buffers,int light,CallbackInfo ci) {
        if (CombatPose.active!=null) {
            pose.pushPose();
            CombatPose.active.hand(pose,hand,stack,swing,equip);
            CombatPose.active.grip(pose,hand,stack,buffers,light);
        }
    }
    @Inject(method="renderArmWithItem", at=@At("RETURN"))
    private void crb$end(AbstractClientPlayer p,float pt,float pitch,InteractionHand hand,float swing,ItemStack stack,float equip,PoseStack pose,MultiBufferSource buffers,int light,CallbackInfo ci) {
        if (CombatPose.active!=null) {
            try { CombatPose.active.fitTool(stack,buffers); }
            finally { pose.popPose(); }
        }
    }
}
