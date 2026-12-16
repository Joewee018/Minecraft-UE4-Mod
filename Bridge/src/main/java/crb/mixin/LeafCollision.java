package crb.mixin;

import net.minecraft.world.level.block.LeavesBlock;
import net.minecraft.world.level.block.state.BlockBehaviour;
import net.minecraft.world.level.BlockGetter;
import net.minecraft.core.BlockPos;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.phys.shapes.*;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.*;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

@Mixin(BlockBehaviour.BlockStateBase.class)
abstract class LeafCollision {
    // Only the player's movement query. Preserve selection, block interaction,
    // projectiles, mob pathfinding and context-free support checks.
    @Inject(method="getCollisionShape(Lnet/minecraft/world/level/BlockGetter;Lnet/minecraft/core/BlockPos;Lnet/minecraft/world/phys/shapes/CollisionContext;)Lnet/minecraft/world/phys/shapes/VoxelShape;",
            at=@At("HEAD"), cancellable=true)
    private void crb$brush(BlockGetter level, BlockPos pos, CollisionContext context,
                           CallbackInfoReturnable<VoxelShape> answer) {
        if(context instanceof EntityCollisionContext e && e.getEntity() instanceof Player
                && ((BlockBehaviour.BlockStateBase)(Object)this).getBlock() instanceof LeavesBlock)
            answer.setReturnValue(Shapes.empty());
    }
}
