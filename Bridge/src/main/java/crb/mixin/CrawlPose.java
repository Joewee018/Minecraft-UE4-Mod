package crb.mixin;

import net.minecraft.world.entity.Pose;
import net.minecraft.world.entity.player.Player;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(Player.class)
public abstract class CrawlPose {
    @Inject(method="updatePlayerPose",at=@At("TAIL"))
    private void crb$crawl(CallbackInfo ci) {
        Player p=(Player)(Object)this;
        if(crb.Crawl.active(p)) p.setPose(Pose.SWIMMING);
    }
}
