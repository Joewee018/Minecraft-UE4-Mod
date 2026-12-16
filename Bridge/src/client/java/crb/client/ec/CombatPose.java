package crb.client.ec;

import com.google.gson.JsonObject;
import com.mojang.blaze3d.vertex.PoseStack;
import com.mojang.math.Axis;
import crb.ec.EldenCombat;
import net.minecraft.client.model.PlayerModel;
import net.minecraft.client.model.HumanoidModel;
import com.mojang.blaze3d.vertex.VertexConsumer;
import crb.client.mixin.CombatFaces;
import java.util.List;
import java.util.IdentityHashMap;
import org.joml.Vector3f;
import net.minecraft.client.model.geom.ModelPart;
import net.minecraft.client.model.geom.PartPose;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.util.Mth;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.entity.HumanoidArm;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.ShieldItem;

/** Only active inside the two local pose captures. No changes to world entities or inventory. */
public final class CombatPose {
    public static CombatPose active;
    private LocalPlayer player;
    private PlayerModel<?> model;
    private final IdentityHashMap<ModelPart,Joint> joints=new IdentityHashMap<>();
    private record Joint(float pivot, float angle) {}
    private boolean naturalMain;
    private float mainFlex, offFlex, leftKnee, rightKnee;
    private float sweep, lift, extension, wristLag;
    private float baseGuard,restBlend,smoothCoil,smoothReach,smoothArc,smoothHigh,smoothLean,smoothTwist;
    private final ModelPart[] parts=new ModelPart[12];
    private final PartPose[] original=new PartPose[12];
    private int side;
    private float flinch,step,breath;
    private long lastHurt=-1;
    private float guard, coil, reach, arc, drop, lean, twist, kick, tuck, recoil, high;
    private long lastBlock=-1;
    private static float ease(float t) {
        t=Mth.clamp(t,0,1);
        return t*t*(3-2*t);
    }
    private void sample(float[][] clip,float phase,float weight) {
        float x=Mth.clamp(phase,0,1)*(clip.length-1);
        int i=Math.min((int)x,clip.length-2);
        float[] a=clip[i], b=clip[i+1];
        float t=x-i;
        high+=weight*Mth.lerp(t,a[0],b[0]);
        arc+=weight*Mth.lerp(t,a[1],b[1]);
        twist+=side*weight*Mth.lerp(t,a[2],b[2]);
        lean+=weight*Mth.lerp(t,a[3],b[3]);
        drop+=weight*Mth.lerp(t,a[4],b[4]);
        kick+=weight*Mth.lerp(t,a[5],b[5]);
        guard=Math.min(1,guard+weight*Mth.lerp(t,a[6],b[6]));
    }
    public void begin(PoseStack root,LocalPlayer p) {
        JsonObject v=EldenCombat.viewJson();
        if(!v.get("on").getAsBoolean() || crb.Crawl.active(p) || p.isDeadOrDying()) {
            restBlend=baseGuard=guard=recoil=smoothCoil=smoothReach=smoothArc=smoothHigh=smoothLean=smoothTwist=0; lastHurt=lastBlock=-1; flinch=0; return;
        }
        player=p;
        side=p.getMainArm()==HumanoidArm.RIGHT?1:-1;
        String act=v.get("act").getAsString(), motion=v.get("motion").getAsString();
        var tool=p.getMainHandItem().getItem();
        naturalMain=act.equals("IDLE") && !(tool instanceof net.minecraft.world.item.SwordItem)
            && !(tool instanceof net.minecraft.world.item.TridentItem);
        float t=v.get("t").getAsFloat(), len=Math.max(1,v.get("len").getAsFloat());
        float w=Math.max(1,v.get("w").getAsFloat()), a=Math.max(1,v.get("a").getAsFloat());
        float phase=Mth.clamp(t/len,0,1), pulse=Mth.sin(phase*Mth.PI);
        long block=v.get("blockSeq").getAsLong();
        recoil=lastBlock>=0 && block!=lastBlock ? 1 : recoil*.6f;
        lastBlock=block;
        long hurt=v.get("hurtSeq").getAsLong();
        flinch=lastHurt>=0 && hurt!=lastHurt?1:flinch*.67f;
        lastHurt=hurt;
        float stride=p.walkAnimation.position();
        step=Mth.sin(stride*.6662f)*p.walkAnimation.speed();
        breath=Mth.sin(p.tickCount*.113f);
        boolean dash=act.equals("DODGE") && motion.equals("dash");
        guard=baseGuard=Mth.lerp(.56f,baseGuard,(act.equals("BLOCK")||dash||act.equals("PARRY"))?1:0);
        coil=reach=arc=kick=tuck=high=0;
        lean=p.isSprinting()?.19f:.045f;
        twist=.13f*side;
        drop=.035f*guard;
        switch(act) {
            case "LIGHT","HEAVY","CHARGE","RIPOSTE" -> {
                boolean heavy=act.equals("HEAVY") || act.equals("CHARGE");
                boolean thrust=act.equals("RIPOSTE") || motion.equals("running") || v.get("weapon").getAsString().equals("spear");
                if(act.equals("RIPOSTE")) { w=9; a=4; }
                float wind=ease(t/(w*.82f)), cut=ease((t-w+1)/(a+1));
                float settle=1-ease((t-w-a)/Math.max(1,len-w-a));
                coil=wind*(1-cut);
                reach=cut*settle;
                float dir=v.get("combo").getAsInt()==1?-1:1;
                arc=thrust?0:dir*(coil-reach)*(heavy?.64f:1);
                high=coil*(heavy?1.15f:.48f);
                twist+=side*(arc*.68f-.25f*reach);
                lean+=reach*(thrust?.36f:.23f)-coil*.12f;
                drop+=.075f*coil+.05f*reach;
                kick=.42f*reach-.22f*coil;
            }
            case "FOLLOW" -> {
                reach=.90f-.36f*phase; arc=-.78f+.52f*phase;
                twist-=side*(.62f-.42f*phase); lean+=reach*.23f;
                kick=.4f*reach; drop=.055f;
            }
            case "BLOCK" -> { lean+=.15f-recoil*.2f; twist-=.44f*side; }
            case "PARRY" -> { arc=-.46f*pulse; twist-=side*.72f*pulse; kick=.26f*pulse; }
            case "DODGE" -> {
                if(dash) { lean+=.44f*pulse; drop+=.17f*pulse; kick=.65f*pulse; }
                else {
                    tuck=pulse; drop=.29f*pulse;
                    // Turn around the local centre of mass, relative to the actual travel vector.
                    var vel=p.getDeltaMovement();
                    float yaw=vel.horizontalDistanceSqr()>.003?(float)Math.atan2(vel.x,vel.z):-p.getYRot()*Mth.DEG_TO_RAD;
                    root.translate(0,.91,0);
                    root.mulPose(Axis.YP.rotation(yaw));
                    root.mulPose(Axis.XP.rotation(Mth.TWO_PI*ease(phase)));
                    root.mulPose(Axis.YP.rotation(-yaw));
                    root.translate(0,-.91,0);
                }
            }
            case "BACKSTEP" -> { lean-=.37f*pulse; drop=.13f*pulse; kick=-.74f*pulse; }
            case "STAGGER","GUARD_BREAK" -> { lean-=.52f*pulse; drop=.2f*pulse; twist+=side*.36f*pulse; }
        }
        // Blend the ready stance out before locomotion or a hit. Pose offsets never
        // feed back into the next tick's guard input.
        boolean resting=act.equals("IDLE") && p.onGround() && !p.isCrouching()
                && !p.getMainHandItem().isEmpty() && !p.isUsingItem() && p.walkAnimation.speed()<.05f;
        restBlend=Mth.lerp(resting?.09f:.6f,restBlend,resting?1f:0f);
        if(act.equals("IDLE") || act.equals("BLOCK")){
            sample(CombatClips.REST,(p.tickCount%173)/173f,restBlend);
            float cycle=stride*.6662f/Mth.TWO_PI;
            sample(p.isCrouching()?CombatClips.LOW:CombatClips.WALK,cycle-Mth.floor(cycle),
                   Mth.clamp(p.walkAnimation.speed(),0,1));
            lean+=.018f*breath;
            high+=.021f*breath;
            if(p.isCrouching()) lean+=.12f;
        }else if(act.equals("BACKSTEP")){
            sample(CombatClips.CHECK,phase,1);
        }else if(act.equals("STAGGER")||act.equals("GUARD_BREAK")){
            if(motion.equals("wall") && act.equals("STAGGER")){
                // Compress on contact, then spread the hands as the lead leg catches weight.
                float catchStep=ease(phase*3.2f)*(1-ease((phase-.36f)/.64f));
                float brace=(1-ease(phase*1.75f));
                sample(CombatClips.CHECK,phase,.64f);
                drop+=.12f*brace;
                kick-=.58f*catchStep;
                lift+=.46f*brace;
                guard+=.32f*brace;
                twist-=side*.42f*catchStep;
                lean+=.53f*brace;
            }else sample(CombatClips.REGAIN,phase,1);
        }else if(dash){
            sample((v.get("dodges").getAsInt()&1)==0?CombatClips.DRIVE:CombatClips.SLIP,phase,1);
        }else if(act.equals("LIGHT") || act.equals("HEAVY")){
            float contact=t<w?.45f*t/w:t<w+a?.45f+.2f*(t-w)/a:
                .65f+.35f*(t-w-a)/Math.max(1,len-w-a);
            boolean reverse=v.get("combo").getAsInt()==1;
            boolean down=act.equals("HEAVY")||motion.equals("falling")||motion.equals("counter");
            if(motion.equals("evade_cut"))sample(CombatClips.LIFT,contact,1);
            else if(motion.equals("finisher"))sample(CombatClips.CLOSE,contact,1);
            else {
                if(down)arc*=.32f;
                int combo=v.get("combo").getAsInt();
                if(!motion.equals("running")&&!v.get("weapon").getAsString().equals("spear"))
                    sample(down?CombatClips.DROP:reverse?CombatClips.RETURN:combo==2?CombatClips.STEP_IN:CombatClips.CROSS,contact,1);
            }
        }
        // Damped release, fast contact. Keep the weapon peak on the server hit frames.
        coil=smoothCoil=Mth.lerp(.63f,smoothCoil,coil);
        reach=smoothReach=Mth.lerp(.81f,smoothReach,reach);
        arc=smoothArc=Mth.lerp(.72f,smoothArc,arc);
        high=smoothHigh=Mth.lerp(.6f,smoothHigh,high);
        lean=smoothLean=Mth.lerp(.54f,smoothLean,lean);
        twist=smoothTwist=Mth.lerp(.64f,smoothTwist,twist);
        lean-=.32f*flinch;
        twist+=.21f*side*flinch;
        float oldSweep=sweep;
        sweep=Mth.clamp(.72f*arc+.15f*side*twist,-.91f,.98f);
        lift=Mth.clamp(.77f*reach+.55f*coil+.78f*high-.17f*recoil,-.35f,1.91f);
        extension=Mth.clamp(reach+.48f*coil*(1-coil),0,1);
        wristLag=Mth.lerp(.57f,wristLag,Mth.clamp(oldSweep-sweep,-.32f,.32f));
        root.translate(0,-drop,0);
        active=this;
    }
    public void end() {
        active=null; starts.clear(); joints.clear(); model=null;
        player=null;
        // Models are shared with normal game renders. Restore the exact pre-combat pose.
        for(int i=0;i<parts.length && parts[i]!=null;i++) {
            parts[i].loadPose(original[i]);
            parts[i]=null;
        }
    }
    private void solveWeaponArm(ModelPart arm) {
        // Model space uses +Y down and -Z forward. The elbow is four pixels
        // below the shoulder and the held-item socket is six beyond the elbow.
        float heading=side*(.12f+sweep);
        float angle=.74f+lift+.09f*guard+.81f*tuck;
        float pitch=Mth.clamp(angle-.19f*step*(1-extension)-.14f*flinch,.12f,2.68f);
        float distance=Mth.clamp(9.04f+.84f*extension-1.48f*coil-1.16f*tuck-.4f*guard,6.45f,9.91f);
        float ca=Mth.clamp((distance*distance-52f)/48f,-1,1);
        mainFlex=-(float)Math.acos(ca);
        float elbow=(float)Math.atan2(-6f*Mth.sin(mainFlex),4f+6f*ca);
        Vector3f target=new Vector3f(0,Mth.cos(pitch),-Mth.sin(pitch)).rotateY(heading);
        // Pole follows the arc so the elbow stays on the outside on backhands.
        Vector3f pole=new Vector3f(-side*(.52f+.27f*coil),Mth.sin(pitch),Mth.cos(pitch))
                .normalize().rotateY(heading);
        Vector3f x=new Vector3f(target).cross(pole);
        Vector3f y=new Vector3f(target).mul(Mth.cos(elbow)).fma(Mth.sin(elbow),pole);
        Vector3f z=new Vector3f(x).cross(y);
        // ModelPart uses ZYX rotation order. Shared skin, sleeve, held item
        // and equipped armor all consume this same orthonormal frame.
        arm.xRot=(float)Math.atan2(y.z,z.z);
        arm.yRot=-(float)Math.asin(Mth.clamp(x.z,-1,1));
        arm.zRot=(float)Math.atan2(x.y,x.x);
    }

    public void apply(PlayerModel<?> m, LivingEntity e) {
        if(e!=player || player.isSwimming() || player.isFallFlying())return;
        if(parts[0]!=null)return;
        parts[0]=m.head; parts[1]=m.hat; parts[2]=m.body; parts[3]=m.jacket;
        parts[4]=m.leftArm; parts[5]=m.leftSleeve; parts[6]=m.rightArm; parts[7]=m.rightSleeve;
        parts[8]=m.leftLeg; parts[9]=m.leftPants; parts[10]=m.rightLeg; parts[11]=m.rightPants;
        for(int i=0;i<parts.length;i++)original[i]=parts[i].storePose();
        ModelPart main=side>0?m.rightArm:m.leftArm, off=side>0?m.leftArm:m.rightArm;
        model=m;
        m.body.yRot+=twist;
        m.body.xRot+=lean;
        m.head.xRot-=.36f*lean;
        m.head.yRot-=.24f*twist;
        // Pivot the torso about the pelvis and place the neck on its upper face.
        Vector3f hip=new Vector3f(0,12,0).rotateX(m.body.xRot).rotateY(m.body.yRot);
        m.body.setPos(-hip.x,m.rightLeg.y-hip.y,m.rightLeg.z-hip.z);
        m.head.setPos(m.body.x,m.body.y,m.body.z);
        m.hat.copyFrom(m.head);
        for(ModelPart arm:new ModelPart[]{main,off}) {
            int sign=arm==main?side:-side;
            Vector3f socket=new Vector3f(-sign*5,2,0).rotateX(m.body.xRot).rotateY(m.body.yRot);
            arm.setPos(m.body.x+socket.x,m.body.y+socket.y,m.body.z+socket.z);
        }
        // The weapon hand follows a continuous arc in front of the chest.
        // The clavicle is already on the rotated torso. Avoid stacking a
        // second vanilla walk/swing rotation over the combat motion.
        if(!naturalMain && !player.isUsingItem())solveWeaponArm(main);
        else mainFlex=0;
        float vanillaOff=off.xRot;
        off.xRot=off.xRot*.58f-.18f-1.14f*guard-.22f*coil+.3f*reach-1.28f*tuck+.17f*recoil;
        off.yRot-=side*(.48f*guard+.22f*reach);
        m.rightLeg.xRot+=side*kick-1.54f*tuck;
        m.leftLeg.xRot-=side*kick+1.34f*tuck;
        m.rightLeg.zRot+=.08f+.11f*guard;
        m.leftLeg.zRot-=.08f+.11f*guard;

        offFlex=-Mth.clamp(.30f+.87f*guard+.35f*coil+.66f*tuck,.2f,1.48f);

        off.xRot-=offFlex*.66f;
        // Retain vanilla swing and walk curves for work. Leave both hands on the
        // native two-handed pose during a draw, including the mirrored model.
        if((naturalMain && player.getOffhandItem().isEmpty()) || player.isUsingItem()){
            off.xRot=vanillaOff;
            offFlex=0;
        }
        if(player.isUsingItem()){
            var use=player.getUseItem().getUseAnimation();
            if(use==net.minecraft.world.item.UseAnim.EAT || use==net.minecraft.world.item.UseAnim.DRINK){
                boolean right=player.getUsedItemHand()==InteractionHand.MAIN_HAND;
                ModelPart hand=right?main:off;
                float tick=player.getTicksUsingItem();
                float weight=(float)Mth.smoothstep(Mth.clamp(Math.min(tick,player.getUseItemRemainingTicks())/4f,0,1));
                float flex=weight*(-1.23f+.09f*Mth.sin(tick*1.55f));
                hand.xRot=Mth.lerp(weight,hand.xRot,-.98f+.4f*m.head.xRot);
                hand.yRot=Mth.lerp(weight,hand.yRot,m.head.yRot*.45f-(right?side:-side)*.53f);
                if(right)mainFlex=flex;else offFlex=flex;
            }
        }
        float base=.12f+drop*2.2f+.56f*tuck;
        leftKnee=Mth.clamp(base+Math.max(0,m.leftLeg.xRot)*.72f,0,1.55f);
        rightKnee=Mth.clamp(base+Math.max(0,m.rightLeg.xRot)*.72f,0,1.55f);
        m.leftLeg.xRot-=.52f*leftKnee;
        m.rightLeg.xRot-=.52f*rightKnee;
        bind(m);
        joints.put(m.leftSleeve,joints.get(m.leftArm)); joints.put(m.rightSleeve,joints.get(m.rightArm));
        joints.put(m.leftPants,joints.get(m.leftLeg)); joints.put(m.rightPants,joints.get(m.rightLeg));
        m.jacket.copyFrom(m.body);
        m.leftSleeve.copyFrom(m.leftArm); m.rightSleeve.copyFrom(m.rightArm);
        m.leftPants.copyFrom(m.leftLeg); m.rightPants.copyFrom(m.rightLeg);
    }
    public void hand(PoseStack pose,InteractionHand hand,ItemStack stack,float swing,float equip) {
        boolean main=hand==InteractionHand.MAIN_HAND;
        boolean bare=main && naturalMain && stack.isEmpty() && player.getMainHandItem().isEmpty();
        if(main && (player.isUsingItem() || (naturalMain && !bare)))return;

        // Both wrists ride the same breath and stride. Fade the relaxed hand out
        // during vanilla punches and item changes without shifting the hinge.
        float weight=bare ? (1-ease(1.7f*Mth.sin(swing*Mth.PI)))*(1-ease(equip)) : 1;
        if(weight<=0)return;
        int sign=main?side:-side;
        float bend=bare?-.30f:(main?mainFlex:offFlex);
        pose.translate(weight*(.032*step-.075*twist),
            weight*(.012*breath-.048*Math.abs(step)-.4*drop+.075*flinch-(bare?.04:0)),
            weight*(.12*flinch-.12*lean));
        pose.mulPose(Axis.ZP.rotation(weight*(.085f*step-.14f*twist+.21f*flinch+.34f*tuck)));
        pose.mulPose(Axis.YP.rotation(weight*.31f*twist));
        pose.translate(.32*sign,-.56,-.32);
        pose.mulPose(Axis.XP.rotation(weight*(-.34f*(bend+.42f)+.17f*lean)));
        pose.translate(-.32*sign,.56,.32);
        if(bare)return;
        if(stack.getItem() instanceof ShieldItem) {
            int s=hand==InteractionHand.MAIN_HAND?-side:side;
            pose.translate(s*.29*guard,.19*guard-.05*recoil,.085*recoil);
            pose.mulPose(Axis.YP.rotation(-s*.22f*guard));
        } else if(hand==InteractionHand.MAIN_HAND) {
            // Centre the swing on the grip so follow-through stays inside the camera frustum.
            pose.translate(side*(.21*Mth.sin(sweep)-.16*reach),.108*lift-.16*tuck,.075*coil-.15*extension);
            pose.translate(.46*side,-.32,-.67);
            pose.mulPose(Axis.ZP.rotation(side*(.71f*sweep+wristLag+.12f*coil)));
            pose.mulPose(Axis.XP.rotation(.31f*high-.36f*reach));
            pose.translate(-.46*side,.32,.67);
        }
    }

    // Render the same skin and sleeve in the item transform. Keep the wrist at
    // the handle and let the elbow extend back towards the bottom of the view.
    private final IdentityHashMap<crb.client.Capture.Surface,Integer> starts=new IdentityHashMap<>();
    private final Vector3f palm=new Vector3f();

    // Only translate the quads emitted by this hand. Sample both broad faces of
    // the actual sprite so the handle pivot follows model rotation and handedness.
    public void fitTool(ItemStack stack,net.minecraft.client.renderer.MultiBufferSource buffers) {
        if(model==null || !(buffers instanceof crb.client.Capture cap) ||
            !(stack.getItem() instanceof net.minecraft.world.item.SwordItem ||
              stack.getItem() instanceof net.minecraft.world.item.DiggerItem))return;
        var key=net.minecraft.core.registries.BuiltInRegistries.ITEM.getKey(stack.getItem());
        var spriteKey=new net.minecraft.resources.ResourceLocation(key.getNamespace(),"item/"+key.getPath());
        for(var surf:cap.surfaces){
            if(surf.group!=1 || !surf.texture.endsWith("textures/atlas/blocks.png"))continue;
            int first=starts.getOrDefault(surf,0);
            if(surf.vertices-first<8)continue;
            var sprite=net.minecraft.client.Minecraft.getInstance().getTextureAtlas(
                new net.minecraft.resources.ResourceLocation(surf.texture)).apply(spriteKey);
            if(!spriteKey.equals(sprite.contents().name()))continue;
            float[] d=surf.data;
            Vector3f center=new Vector3f();
            int faces=0;
            float u=sprite.getU(3.5),v=sprite.getV(12.5);
            for(int i=first;i+3<surf.vertices;i+=4){
                int a=i*9,b=a+9,h=a+27;
                float du=d[b+3]-d[a+3], dv=d[b+4]-d[a+4];
                float eu=d[h+3]-d[a+3], ev=d[h+4]-d[a+4];
                float det=du*ev-dv*eu;
                if(Math.abs(det)<.8f*(sprite.getU1()-sprite.getU0())*(sprite.getV1()-sprite.getV0()))continue;
                float x=((u-d[a+3])*ev-(v-d[a+4])*eu)/det;
                float y=((v-d[a+4])*du-(u-d[a+3])*dv)/det;
                if(x<0||x>1||y<0||y>1)continue;
                for(int k=0;k<3;k++)center.setComponent(k,center.get(k)+d[a+k]+x*(d[b+k]-d[a+k])+y*(d[h+k]-d[a+k]));
                faces++;
            }
            if(faces!=2)continue;
            Vector3f offset=new Vector3f(palm).sub(center.div(2f));
            for(int i=first;i<surf.vertices;i++){
                d[9*i]+=offset.x;d[9*i+1]+=offset.y;d[9*i+2]+=offset.z;
            }
        }
    }
    public void grip(PoseStack pose, InteractionHand hand, ItemStack stack,
                     net.minecraft.client.renderer.MultiBufferSource buffers,int light) {
        if(model==null || stack.isEmpty() || !(stack.getItem() instanceof net.minecraft.world.item.SwordItem
            || stack.getItem() instanceof net.minecraft.world.item.DiggerItem || stack.getItem() instanceof ShieldItem))return;
        int s=hand==InteractionHand.MAIN_HAND?side:-side;
        ModelPart arm=s>0?model.rightArm:model.leftArm, sleeve=s>0?model.rightSleeve:model.leftSleeve;
        var texture=player.getSkinTextureLocation();
        var material=net.minecraft.client.renderer.RenderType.entityCutoutNoCull(texture);
        int overlay=net.minecraft.client.renderer.texture.OverlayTexture.NO_OVERLAY;
        pose.pushPose();
        pose.translate(.46*s,-.37,-.63);
        pose.mulPose(Axis.YP.rotation(.36f*s));
        pose.mulPose(Axis.XP.rotation(-1.01f));
        pose.scale(.78f,.78f,.78f);
        pose.translate(.054*s,-.57,0);
        starts.clear();
        if(buffers instanceof crb.client.Capture cap)
            for(var surf:cap.surfaces)if(surf.group==1)starts.put(surf,surf.vertices);

        palm.set(-.0625f*s,.52f,0);
        pose.last().pose().transformPosition(palm);
        for(var piece:new ModelPart[]{arm,sleeve}) {
            PartPose old=piece.storePose();
            Joint joint=joints.remove(piece);
            try {
                piece.loadPose(PartPose.ZERO);
                piece.render(pose,buffers.getBuffer(material),light,overlay);
            } finally {
                piece.loadPose(old);
                if(joint!=null)joints.put(piece,joint);
            }
        }
        pose.popPose();
    }
    private void bind(HumanoidModel<?> m) {
        joints.put(m.leftArm,new Joint(4,side>0?offFlex:mainFlex));
        joints.put(m.rightArm,new Joint(4,side>0?mainFlex:offFlex));
        joints.put(m.leftLeg,new Joint(6,leftKnee));
        joints.put(m.rightLeg,new Joint(6,rightKnee));
    }
    public void armor(HumanoidModel<?> source,HumanoidModel<?> target) {
        if(source==model)bind(target);
    }
    public void wrist(PlayerModel<?> source,HumanoidArm arm,PoseStack pose) {
        if(source!=model)return;
        pose.translate(0,.25,0);
        pose.mulPose(Axis.XP.rotation(arm==player.getMainArm()?mainFlex:offFlex));
        pose.translate(0,-.25,0);
        if(arm==player.getMainArm() && !naturalMain && !player.isUsingItem()){
            pose.translate(0,.625,0);
            pose.mulPose(Axis.ZP.rotation(side*(wristLag+.11f*sweep)));
            pose.mulPose(Axis.XP.rotation(.14f*coil-.20f*reach));
            pose.translate(0,-.625,0);
        }
    }

    // Split every side quad at the hinge, interpolating UVs along the original face.
    // Both bones share a mitered seam. Vertex order stays fixed through extension.
    public boolean draw(ModelPart part,List<ModelPart.Cube> cubes,PoseStack.Pose pose,
                        VertexConsumer out,int light,int overlay,float r,float g,float b,float a) {
        Joint joint=joints.get(part);
        if(joint==null)return false;
        float k=joint.pivot, angle=joint.angle;
        float sin=Mth.sin(angle), cos=Mth.cos(angle), miter=sin/(1+cos);
        for(ModelPart.Cube cube:cubes) {
            for(ModelPart.Polygon face:((CombatFaces)(Object)cube).crb$faces()) {
                ModelPart.Vertex[] vs=face.vertices;
                boolean top=false,bottom=false;
                for(var v:vs) { top|=v.pos.y<=k; bottom|=v.pos.y>k; }
                for(int half=0;half<2;half++) {
                    if(half==0?!top:!bottom)continue;
                    Vector3f normal=new Vector3f(face.normal);
                    if(half==1)normal.rotateX(angle);
                    pose.normal().transform(normal);
                    for(int i=0;i<4;i++) {
                        var v=vs[i];
                        float x=v.pos.x,y=v.pos.y,z=v.pos.z,u=v.u,t=v.v;
                        if((y>k)!=(half==1)) {
                            var next=vs[(i+1)%4];
                            var to=next.pos.y!=y?next:vs[(i+3)%4];
                            float f=(k-y)/(to.pos.y-y);
                            u=Mth.lerp(f,u,to.u); t=Mth.lerp(f,t,to.v);
                            y=k-z*miter;
                        } else if(half==1) {
                            float dy=y-k;
                            y=k+dy*cos-z*sin;
                            z=dy*sin+z*cos;
                        }
                        out.vertex(pose.pose(),x/16,y/16,z/16).color(r,g,b,a).uv(u,t)
                           .overlayCoords(overlay).uv2(light).normal(normal.x,normal.y,normal.z).endVertex();
                    }
                }
            }
        }
        return true;
    }
}
