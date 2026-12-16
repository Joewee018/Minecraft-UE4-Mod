#include "../Unreal/Source/CrossoverRebuilt/CrbWaterSim.h"
#include "../Unreal/Source/CrossoverRebuilt/CrbVoxelFlow.h"
#include <cstdio>
#include <cassert>
using namespace CrbWater;
int main(){
 FlowGrid flow;
 flow.begin(0,0,0);
 flow.mark(0,1,0,.92,false);
 flow.mark(0,0,0,.03,false);
 flow.mark(1,0,0,.05,false);
 flow.mark(3,0,0,0,false);
 for(int n=0;n<320;n++){
     flow.step(.025);
     assert(std::abs(flow.total()-1.)<1e-9);
     assert(flow.amount(3,0,0)==0);
 }
 assert(flow.amount(0,1,0)<.01 && flow.amount(1,0,0)>.48);
 std::printf("closed flow volume %.8f, downstream %.6f, across wall %.6f\n",flow.total(),flow.amount(1,0,0),flow.amount(3,0,0));
 Surface w;
 for(double d : {0.25,1.,8.}) std::printf("depth %.2f speed %.5f m/s at 4m wavelength\n",d,std::sqrt(Speed2(d)));
 assert(std::abs(Speed2(0.01,100)-Gravity*.01)<1e-6);
 assert(std::sqrt(Speed2(16))*Dt/Dx<0.707);
 double propagated=0,leak=0,tail=0;
 for(int n=0;n<660;n++){
  w.begin(0,0,0);
  for(int z=-15;z<=15;z++)for(int x=-22;x<=22;x++)if(x!=12)w.mark(x,z,0,1);
  if(n>=3&&n<34) w.displace({-.3,-.75,-.3,.3,.75,.3});
  w.step(Dt);
  if(n>16)propagated=std::max(propagated,std::abs(w.sample(6,0,0)));
  leak=std::max(leak,std::abs(w.sample(14,0,0)));
  if(n>600)tail=std::max(tail,std::abs(w.sample(0,0,0)));
 }
 std::printf("box displaced %.4f m3, peak %.5f m, at 1.5 m %.6f m, past barrier %.6f m, residual after 10 s %.7f m\n",w.maxVolume,w.peak,propagated,leak,tail);
 assert(std::abs(w.maxVolume-.27)<1e-8&&propagated>1e-4&&leak==0&&tail<.001);
}
