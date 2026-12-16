package crb.client.mixin;

import crb.client.HostInput;
import net.minecraft.client.Minecraft;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Unique;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.ModifyVariable;

@Mixin(Player.class)
abstract class CombatTravel {
    @Unique private Vec3 crb$stride=Vec3.ZERO;
    // Filter the movement request before vanilla resolves gravity, slopes and collision.
    @ModifyVariable(method="travel",at=@At("HEAD"),argsOnly=true)
    private Vec3 crb$footwork(Vec3 input) {
        Player p=(Player)(Object)this;
        if(p==Minecraft.getInstance().player && !p.isPassenger() && !p.isSpectator() && !p.getAbilities().flying){
            // Scale horizontal input once per step, independent of canopy density.
            if(p.level().getBlockStates(p.getBoundingBox().deflate(.035))
                    .anyMatch(s->s.getBlock() instanceof net.minecraft.world.level.block.LeavesBlock))
                input=input.multiply(.67,1,.67);
        }
        if(crb.Crawl.active(p)){crb$stride=Vec3.ZERO; return input.scale(.35);}
        if (!HostInput.ecDriving || p!=Minecraft.getInstance().player || p.isPassenger() || p.isSwimming()
                || p.isInWater() || p.getAbilities().flying || p.isFallFlying() || p.onClimbable()) {
            crb$stride=Vec3.ZERO;
            return input;
        }
        Vec3 wish=new Vec3(input.x*.86,0,input.z*(input.z<0?.76:1));
        double blend=wish.lengthSqr()<.001?.74:p.onGround()?(p.isSprinting()?.34:.52):.23;
        crb$stride=crb$stride.lerp(wish,blend);
        return new Vec3(crb$stride.x,input.y,crb$stride.z);
    }
}
