package crb.mixin;

import crb.Ritual;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.inventory.EnchantmentMenu;
import org.spongepowered.asm.mixin.*;
import org.spongepowered.asm.mixin.injection.*;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

@Mixin(EnchantmentMenu.class)
abstract class RitualReceipt {
    @Unique private Ritual.Before crb$before;
    @Inject(method="clickMenuButton",at=@At("HEAD"),cancellable=true)
    private void crb$begin(Player player,int index,CallbackInfoReturnable<Boolean> ci){
        crb$before=player instanceof ServerPlayer p?Ritual.before(p,(EnchantmentMenu)(Object)this,index):null;
        if(player instanceof ServerPlayer && (crb$before==null || crb$before.power()<15)){
            crb$before=null;
            ci.setReturnValue(false);
        }
    }
    @Inject(method="clickMenuButton",at=@At("RETURN"))
    private void crb$finish(Player player,int index,CallbackInfoReturnable<Boolean> ci){
        var pre=crb$before;
        crb$before=null;
        if(pre!=null && ci.getReturnValueZ() && player instanceof ServerPlayer p)Ritual.paid(p,(EnchantmentMenu)(Object)this,pre);
    }
}
