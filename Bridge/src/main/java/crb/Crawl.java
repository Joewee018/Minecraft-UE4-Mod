package crb;

import java.util.UUID;
import net.minecraft.world.entity.player.Player;

// Shared only by the local client and its integrated server. Expire on bridge loss.
public final class Crawl {
    private record Request(UUID id, long time) {}
    private static volatile Request request;
    public static void set(Player p) {
        request=p==null?null:new Request(p.getUUID(),System.nanoTime());
    }
    public static boolean active(Player p) {
        Request q=request;
        return q!=null && q.id.equals(p.getUUID()) && System.nanoTime()-q.time<250000000L
            && p.isAlive() && !p.isPassenger() && !p.isInWater() && !p.isFallFlying()
            && !p.isSleeping() && !p.getAbilities().flying && !p.isSpectator();
    }
}
