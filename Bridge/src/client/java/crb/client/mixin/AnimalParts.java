package crb.client.mixin;

import net.minecraft.client.model.QuadrupedModel;
import net.minecraft.client.model.geom.ModelPart;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.gen.Accessor;

@Mixin(QuadrupedModel.class)
public interface AnimalParts {
    @Accessor("head") ModelPart crb$head();
    @Accessor("body") ModelPart crb$body();
}
