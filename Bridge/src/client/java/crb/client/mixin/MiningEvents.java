package crb.client.mixin;

import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.MultiPlayerGameMode;
import net.minecraft.core.BlockPos;
import net.minecraft.core.registries.BuiltInRegistries;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Unique;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

@Mixin(MultiPlayerGameMode.class)
abstract class MiningEvents {
    @Unique private String crb$material;
    @Inject(method="destroyBlock",at=@At("HEAD"))
    private void crb$start(BlockPos pos, CallbackInfoReturnable<Boolean> ci){
        crb$material=BuiltInRegistries.BLOCK.getKey(Minecraft.getInstance().level.getBlockState(pos).getBlock()).getPath();
    }
    @Inject(method="destroyBlock",at=@At("RETURN"))
    private void crb$finish(BlockPos pos, CallbackInfoReturnable<Boolean> ci){
        if(ci.getReturnValueZ())crb.client.WorldExporter.broken(pos,crb$material);
    }
}
