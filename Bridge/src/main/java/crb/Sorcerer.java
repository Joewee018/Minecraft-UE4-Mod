package crb;

import net.fabricmc.fabric.api.event.lifecycle.v1.ServerTickEvents;
import net.fabricmc.fabric.api.event.player.UseEntityCallback;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.network.chat.Component;
import net.minecraft.world.InteractionResult;
import net.minecraft.world.InteractionHand;
import net.minecraft.world.entity.*;
import net.minecraft.world.entity.monster.Illusioner;
import net.minecraft.world.item.*;
import net.minecraft.world.effect.*;
import net.minecraft.world.inventory.EnchantmentMenu;
import net.minecraft.world.phys.AABB;
import net.minecraft.core.BlockPos;
import net.minecraft.ChatFormatting;
import net.minecraft.commands.arguments.EntityAnchorArgument;

final class Sorcerer {
    static final String MARK="crb_oath_keeper";
    static void init(){
        UseEntityCallback.EVENT.register((player,level,hand,entity,hit)->{
            if(hand!=InteractionHand.MAIN_HAND || !(entity instanceof Illusioner mage) ||
                    !mage.hasCustomName() || !mage.getCustomName().getString().equals("Veyr, the Ash Keeper"))
                return InteractionResult.PASS;
            if(player instanceof ServerPlayer p)speak(p,mage);
            return InteractionResult.SUCCESS;
        });
        ServerTickEvents.END_SERVER_TICK.register(server->{
            if(server.getTickCount()%20!=0)return;
            for(ServerPlayer p:server.getPlayerList().getPlayers()){
                var oath=Oath.in(p);
                if(!p.isAlive() || p.isSpectator())continue;
                if(oath.canMeetSorcerer(p) && server.getTickCount()%100==0 && p.containerMenu instanceof EnchantmentMenu m)
                    ((crb.mixin.EnchantmentAccess)m).crb$access().execute((level,pos)->summon(p,pos));
                if(oath.stage(p)!=Oath.Stage.AWAKENED || !oath.equipped(p))continue;
                for(EquipmentSlot slot:EquipmentSlot.values()){
                    if(slot==EquipmentSlot.OFFHAND)continue;
                    var stack=p.getItemBySlot(slot);
                    if(!stack.isEnchanted() || !stack.hasTag() || !stack.getTag().getBoolean("crb_ash"))continue;
                    MobEffect boon=stack.getItem() instanceof ArmorItem ? MobEffects.DAMAGE_RESISTANCE :
                            stack.getItem() instanceof SwordItem ? MobEffects.MOVEMENT_SPEED : MobEffects.DIG_SPEED;
                    if(!p.hasEffect(boon) || p.getEffect(boon).getDuration()<32)
                        p.addEffect(new MobEffectInstance(boon,60,0,true,false,true));
                }
            }
        });
    }
    static Illusioner summon(ServerPlayer p,BlockPos origin){
        var world=p.serverLevel();
        var existing=world.getEntitiesOfClass(Illusioner.class,new AABB(origin).inflate(32),e->e.getTags().contains(MARK));
        if(!existing.isEmpty())return existing.get(0);
        for(int radius=3;radius<=7;radius++)for(int side=-radius;side<=radius;side++)for(int z:new int[]{-radius,radius})
        for(int swap=0;swap<2;swap++)for(int dy:new int[]{0,1,-1,2,-2}){
            var spot=origin.offset(swap==0?side:z,dy,swap==0?z:side);
            if(!world.hasChunkAt(spot) || !world.getWorldBorder().isWithinBounds(spot)
                    || !world.getBlockState(spot.below()).isFaceSturdy(world,spot.below(),net.minecraft.core.Direction.UP)
                    || !world.isEmptyBlock(spot) || !world.isEmptyBlock(spot.above()))continue;
            var mage=EntityType.ILLUSIONER.create(world);
            if(mage==null)return null;
            mage.moveTo(spot.getX()+.5,spot.getY(),spot.getZ()+.5,0,0);
            if(!world.noCollision(mage))continue;
            mage.setNoAi(true);mage.setPersistenceRequired();mage.setCanJoinRaid(false);
            mage.addTag(MARK);mage.setCustomName(Component.literal("Veyr, the Ash Keeper").withStyle(ChatFormatting.GOLD));
            mage.setCustomNameVisible(true);mage.setSilent(true);mage.setAggressive(true);
            mage.setItemSlot(EquipmentSlot.MAINHAND,new ItemStack(Items.BLAZE_ROD));
            mage.setDropChance(EquipmentSlot.MAINHAND,0);
            mage.lookAt(EntityAnchorArgument.Anchor.EYES,p.getEyePosition());
            if(world.addFreshEntity(mage))return mage;
        }
        return null;
    }
    static void speak(ServerPlayer p,Illusioner mage){
        if(!mage.isAlive() || p.isSpectator() || !mage.getTags().contains(MARK) ||
                mage.level()!=p.level() || p.distanceToSqr(mage)>36 || !p.hasLineOfSight(mage))return;
        var oath=Oath.in(p);
        if(!oath.canMeetSorcerer(p)){tell(p,"The ash remembers you.");return;}
        if(!oath.enrolled(p)){
            oath.enroll(p);tell(p,"First lesson. Bring me an amethyst shard in your hand.");return;
        }
        var shard=p.getMainHandItem();
        if(!shard.is(Items.AMETHYST_SHARD)){tell(p,"Hold an amethyst shard and speak to me again.");return;}
        if(oath.completeSorcererQuest(p,q->oath.enrolled(q) && q.getMainHandItem()==shard)){
            shard.shrink(1);
            if(!oath.equipped(p))oath.toggle(p);
            tell(p,"The ring awakens. Enchant your gear to bind its first gift.");
        }
    }
    static boolean inscribe(ServerPlayer p,ItemStack stack){
        if(p.getAbilities().instabuild || !(stack.getItem() instanceof ArmorItem || stack.getItem() instanceof SwordItem
                || stack.getItem() instanceof DiggerItem))return false;
        var oath=Oath.in(p);
        if(!oath.learn(p))return false;
        stack.getOrCreateTag().putBoolean("crb_ash",true);
        return true;
    }
    static void tell(ServerPlayer p,String line){p.sendSystemMessage(Component.literal(line).withStyle(ChatFormatting.GOLD));}
}
