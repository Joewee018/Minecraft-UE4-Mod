package crb.client.mixin;

import com.mojang.blaze3d.vertex.PoseStack;
import com.mojang.blaze3d.vertex.VertexConsumer;
import crb.client.ec.CombatPose;
import java.util.List;
import net.minecraft.client.model.geom.ModelPart;
import org.spongepowered.asm.mixin.Final;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Shadow;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(ModelPart.class)
abstract class CombatJoint {
    @Shadow @Final private List<ModelPart.Cube> cubes;
    @Inject(method="compile",at=@At("HEAD"),cancellable=true)
    private void crb$joint(PoseStack.Pose pose,VertexConsumer out,int light,int overlay,
                            float r,float g,float b,float a,CallbackInfo ci) {
        if(CombatPose.active!=null && CombatPose.active.draw((ModelPart)(Object)this,cubes,pose,out,light,overlay,r,g,b,a))
            ci.cancel();
    }
}
