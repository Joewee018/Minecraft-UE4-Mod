package crb;

import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;
import java.util.*;
import net.minecraft.nbt.CompoundTag;

class OathTest {
    @Test void eligibleOnly(){
        assertTrue(Oath.eligible(true,15,2,30,3,3));
        assertFalse(Oath.eligible(false,15,2,30,3,3));
        assertFalse(Oath.eligible(true,14,2,30,3,3));
        assertFalse(Oath.eligible(true,15,1,30,3,3));
        assertFalse(Oath.eligible(true,15,2,29,3,3));
        assertFalse(Oath.eligible(true,15,2,30,2,3));
        assertFalse(Oath.eligible(true,15,2,30,3,0));
    }
    @Test void probability(){
        var rng=new Random(310325);
        int hits=0;
        for(int i=0;i<1000000;i++)if(Oath.draw(()->rng.nextInt(10)))hits++;
        System.out.println("Oath hits per million = "+hits);
        assertTrue(Math.abs(hits-100000)<1200);
    }
    @Test void saveRoundTrip(){
        UUID a=UUID.randomUUID(),b=UUID.randomUUID();
        var data=new CompoundTag(); var players=new CompoundTag();
        players.putString(a.toString(),"DORMANT");data.put("players",players);
        var restored=Oath.load(data).save(new CompoundTag()).getCompound("players");
        assertEquals("DORMANT",restored.getString(a.toString()));
        assertFalse(restored.contains(b.toString()));
        assertFalse(new Oath().save(new CompoundTag()).getCompound("players").contains(a.toString()));
    }
}
