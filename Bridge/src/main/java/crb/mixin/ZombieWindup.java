package crb.mixin;

import crb.ec.EldenCombat;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.monster.Zombie;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

@Mixin(Zombie.class)
abstract class ZombieWindup {
    @Inject(method="doHurtTarget",at=@At("HEAD"),cancellable=true)
    private void crb$windup(Entity target,CallbackInfoReturnable<Boolean> ci) {
        if(target instanceof ServerPlayer p && EldenCombat.INSTANCE.prepareStrike((Zombie)(Object)this,p,false))
            ci.setReturnValue(false);
    }
}
