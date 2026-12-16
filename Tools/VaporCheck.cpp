#include "../Unreal/Source/CrossoverRebuilt/CrbVapor.h"
#include <cassert>
#include <cstdio>
int main(){
    CrbAir::SkyCycle slow,fast;
    slow.update(0,0,0,true);fast.update(0,0,0,true);
    for(int i=0;i<30;i++)slow.update(1,1,1./30,false);
    for(int i=0;i<120;i++)fast.update(1,1,1./120,false);
    assert(std::abs(slow.cover-fast.cover)<.0001 && slow.cover>.35f && slow.cover<.5f);
    fast.update(0,0,.1,true);
    assert(fast.cover==0 && fast.shadow==0);
    CrbAir::Parcel q{.9f,0,0};
    q.exchange(.6f,.25f);
    assert(q.cloud>0 && q.lift>0 && std::abs(q.vapor+q.cloud-.9f)<1e-6f);
    q.exchange(1.4f,.5f);
    assert(q.cloud==0 && std::abs(q.vapor-.9f)<1e-6f);
    CrbAir::Field wet,dry,still;
    double a=0,b=0,shift=0;
    for(int i=0;i<150;i++){
        for(auto* f:{&wet,&dry,&still}){
            assert(f->advance(i*.2,i/45,0,f==&still?0:9,2,0,0,f==&dry?0:1,.4f));
            for(auto cell:f->cells)assert(cell.vapor>=0 && cell.cloud>=0 && std::isfinite(cell.lift));
        }
    }
    for(int i=0;i<wet.Count;i++){
        a+=wet.cells[i].cloud;b+=dry.cells[i].cloud;
        shift+=std::abs(wet.cells[i].cloud-still.cells[i].cloud);
    }
    assert(a>b && shift>1);
    std::printf("150 steps, wet %.3f, dry %.3f, wind difference %.3f",a,b,shift);
}
