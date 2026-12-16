package crb.client.mixin;

import crb.client.ec.CombatPose;
import com.mojang.blaze3d.vertex.PoseStack;
import net.minecraft.world.entity.HumanoidArm;
import net.minecraft.client.model.PlayerModel;
import net.minecraft.world.entity.LivingEntity;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(PlayerModel.class)
abstract class CombatBody {
    @Inject(method="setupAnim(Lnet/minecraft/world/entity/LivingEntity;FFFFF)V", at=@At("TAIL"))
    private void crb$combat(LivingEntity e,float walk,float speed,float age,float yaw,float pitch,CallbackInfo ci) {
        crb.client.InventoryPortrait.pose((PlayerModel<?>)(Object)this,e);
        if (CombatPose.active!=null) CombatPose.active.apply((PlayerModel<?>)(Object)this,e);
    }
    @Inject(method="translateToHand",at=@At("RETURN"))
    private void crb$wrist(HumanoidArm arm,PoseStack pose,CallbackInfo ci) {
        crb.client.InventoryPortrait.wrist(arm,pose);
        if(CombatPose.active!=null) CombatPose.active.wrist((PlayerModel<?>)(Object)this,arm,pose);
    }
}
