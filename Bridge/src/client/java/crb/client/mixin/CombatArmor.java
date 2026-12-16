package crb.client.mixin;

import crb.client.ec.CombatPose;
import net.minecraft.client.model.HumanoidModel;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(HumanoidModel.class)
abstract class CombatArmor {
    @Inject(method="copyPropertiesTo(Lnet/minecraft/client/model/HumanoidModel;)V",at=@At("RETURN"))
    private void crb$armor(HumanoidModel<?> other,CallbackInfo ci) {
        if(CombatPose.active!=null) CombatPose.active.armor((HumanoidModel<?>)(Object)this,other);
    }
}
