package crb.client.ec;

import crb.client.mixin.AnimalParts;
import crb.ec.EldenCombat;
import net.minecraft.client.model.*;
import net.minecraft.client.model.geom.ModelPart;
import net.minecraft.client.model.geom.PartPose;
import net.minecraft.util.Mth;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.Mob;
import net.minecraft.world.entity.monster.Zombie;
import net.minecraft.world.entity.animal.*;
import java.util.IdentityHashMap;

/** Render-thread scope ends in PoseExporter, after armor, held items and overlays. */
public final class MobMotion {
    private static final IdentityHashMap<ModelPart,PartPose> original=new IdentityHashMap<>();
    private static ModelPart save(ModelPart part) {
        original.computeIfAbsent(part,ModelPart::storePose);
        return part;
    }
    public static void restore(){
        original.forEach(ModelPart::loadPose);
        original.clear();
    }
    private static float ease(float t){t=Mth.clamp(t,0,1);return t*t*(3-2*t);}
    private static float beat(float t,float a,float peak,float b){
        return ease((t-a)/(peak-a))*(1-ease((t-peak)/(b-peak)));
    }

    public static void animate(LivingEntity e,EntityModel<?> model){
        if(!(e instanceof Mob mob)||!e.isAlive()||e.isSleeping()||e.isPassenger()||e.isSwimming()||e.isFallFlying())return;
        int hash=e.getUUID().hashCode();
        float time=e.tickCount+(hash&4095);
        float breath=Mth.sin(time*(.069f+.002f*(hash&15)));
        float weight=Mth.clamp(e.walkAnimation.speed()*1.65f,0,1);
        float step=e.walkAnimation.position()*.6662f;
        float stride=Mth.sin(step)*weight;
        float settle=Mth.cos(step*2)*weight;
        float glance=beat(time%147,84,95,132)*(1-weight)*(mob.getTarget()==null?1:0);
        float direction=(hash&16)==0?1:-1;
        if(model instanceof VillagerModel<?> v){
            ModelPart head=save(v.getHead());
            head.yRot+=direction*.23f*glance;
            head.xRot+=.034f*breath+.13f*beat(time%147,94,101,111)*(1-weight);
            head.zRot+=.035f*stride+.046f*direction*glance;
            head.y+=.16f*settle;
            if(v.root().hasChild("arms")){
                ModelPart arms=save(v.root().getChild("arms"));
                arms.y+=.15f*settle-.105f*breath;
                arms.yRot+=.085f*stride;
            }
        }else if(model instanceof AnimalParts animal && (e instanceof Cow || e instanceof Pig || e instanceof Sheep)){
            ModelPart head=save(animal.crb$head());
            head.yRot+=.19f*direction*glance;
            head.xRot+=.06f*settle+.025f*breath;
            head.zRot+=.029f*stride;
            save(animal.crb$body()).y+=.14f*settle-.08f*breath;
        }else if(model instanceof IronGolemModel<?> g){
            ModelPart root=g.root();
            if(root.hasChild("head"))save(root.getChild("head")).xRot+=.032f*breath+.055f*settle;
            if(root.hasChild("body"))save(root.getChild("body")).y+=.16f*settle;
            if(e instanceof IronGolem golem && golem.getAttackAnimationTick()>0 &&
                    root.hasChild("left_arm") && root.hasChild("right_arm")){
                // Keep the vanilla impact instant, stagger the heavy arm return.
                float phase=10-golem.getAttackAnimationTick();
                float force=beat(phase,-1,2,10);
                save(root.getChild("right_arm")).xRot-=.28f*force;
                save(root.getChild("left_arm")).xRot-=.32f*beat(phase,0,4,10);
                if(root.hasChild("head"))save(root.getChild("head")).xRot-=.18f*force;
            }
        }else if(model instanceof HumanoidModel<?> h){
            ModelPart head=save(h.head);
            head.yRot+=direction*.13f*glance;
            head.xRot+=.019f*breath+.026f*settle;
            float hurt=beat(e.hurtTime,0,7,10);
            head.zRot+=.09f*direction*hurt;
            head.xRot-=.16f*hurt;
            if(e instanceof Zombie){
                save(h.body);save(h.leftArm);save(h.rightArm);
                float sway=.045f*stride+.027f*breath;
                h.rightArm.xRot+=sway; h.leftArm.xRot-=sway;
                h.body.yRot+=.07f*stride;
                var v=EldenCombat.VIEW;
                if(v.attackEntity==e.getId() && (v.wind>0 || v.recover>0)){
                    float t=v.wind>0?14-v.wind:23-v.recover;
                    float load=beat(t,0,9,14), hit=beat(t,9,14,22);
                    boolean both=v.variant==0;
                    int side=v.variant==2?-1:1;
                    float yaw=side*(.43f*load-.36f*hit)*(both?.25f:1);
                    h.body.yRot=yaw;
                    h.head.yRot-=yaw*.47f;
                    h.head.xRot+=.22f*hit-.18f*load;
                    for(int i=-1;i<=1;i+=2){
                        ModelPart arm=i==1?h.rightArm:h.leftArm;
                        arm.x=-i*5*Mth.cos(yaw); arm.z=i*5*Mth.sin(yaw);
                        float influence=ease(t/4)*(1-ease((t-16)/7));
                        if(i==side || both){
                            arm.xRot=Mth.lerp(influence,arm.xRot,-1.29f-(both?1.52f:.94f)*load+.28f*hit);
                            arm.yRot=Mth.lerp(influence,arm.yRot,i*(.57f*load-.32f*hit));
                            arm.zRot=Mth.lerp(influence,arm.zRot,i*(.29f*load+.09f*hit));
                        }else arm.xRot+=.54f*load+.69f*hit;
                    }
                }
            }
            if(e instanceof net.minecraft.world.entity.monster.AbstractSkeleton && e.isUsingItem()
                    && e.getUseItem().getItem() instanceof net.minecraft.world.item.BowItem){
                float draw=ease(e.getTicksUsingItem()/18f);
                boolean right=e.getMainArm()==net.minecraft.world.entity.HumanoidArm.RIGHT;
                ModelPart lead=save(right?h.rightArm:h.leftArm), pull=save(right?h.leftArm:h.rightArm);
                int sign=right?1:-1;
                lead.xRot+=.26f*(1-draw)+.012f*breath;
                pull.yRot+=sign*(.18f-.42f*draw);
                pull.zRot-=sign*.19f*draw;
                head.zRot-=sign*.105f*draw;
            }
            save(h.hat).copyFrom(head);
        }
    }
}
