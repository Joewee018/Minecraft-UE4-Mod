package crb.client;

import crb.Crawl;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.world.phys.Vec3;

public final class Parkour {
    private static LocalPlayer owner;
    private static int air, delay;
    private static boolean jumped, tired;
    private static float energy=100;
    public static float energy(){return energy;}
    public static void clear(){Crawl.set(null);jumped=false;}
    public static boolean update(LocalPlayer p, boolean enabled, boolean prone, boolean sprint,
                                 boolean jump, float forward, float yaw, boolean combat) {
        if(owner!=p){owner=p;air=delay=0;energy=100;tired=jumped=false;}
        boolean edge=jump&&!jumped;
        jumped=jump;
        boolean valid=p.isAlive()&&!p.isPassenger()&&!p.isInWater()&&!p.isFallFlying()
            && !p.getAbilities().flying&&!p.isSpectator()&&!p.onClimbable()&&!p.isInLava()&&!p.isSleeping();
        boolean crawl=valid && prone && (p.onGround()||Crawl.active(p));
        Crawl.set(crawl?p:null);
        if(p.onGround())air=0;
        if(!valid)return true;
        if(!combat){
            if(!p.isCreative()&&!crawl&&!tired&&forward>.3f&&p.isSprinting()){
                energy=Math.max(0,energy-.68f);delay=10;
            }else if(delay>0)delay--;
            else energy=Math.min(100,energy+1.6f);
            if(energy<=0)tired=true;
            if(energy>=25)tired=false;
        }
        if(crawl || (!combat&&tired)){p.setSprinting(false);return false;}
        if(!enabled || !sprint || forward<.5f || p.onGround() || air>=12 || p.isCrouching())return true;
        if(combat){
            var state=crb.ec.EldenCombat.viewJson();
            if(!state.has("stamina")||state.get("stamina").getAsFloat()<5||
                !"IDLE".equals(state.get("act").getAsString()))return true;
        }
        Vec3 v=p.getDeltaMovement();
        if(v.y<-.46 || v.horizontalDistanceSqr()<.018)return true;
        double a=Math.toRadians(yaw);
        Vec3 along=new Vec3(-Math.sin(a),0,Math.cos(a));
        Vec3 side=new Vec3(along.z,0,-along.x);
        var box=p.getBoundingBox().deflate(.025,.16,.025);
        for(int sign:new int[]{1,-1}){
            Vec3 toward=side.scale(sign);
            if(p.level().noCollision(p,box.move(toward.scale(.23))))continue;
            if(edge && air>0){
                p.setDeltaMovement(along.scale(.21).add(toward.scale(-.35)).add(0,.42,0));
                air=12;
            }else{
                p.setDeltaMovement(along.scale(.29).add(0,Math.max(v.y,.055-air*.009),0));
                air++;
            }
            break;
        }
        return true;
    }
}
