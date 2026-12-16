#include "../Unreal/Source/CrossoverRebuilt/CrbForecast.h"
#include <cassert>
#include <cstdio>
int main(){
    for(int seed : {10381,0,-8211,32441}){
        int fair=0,rain=0,fog=0;
        for(int t=0;t<24000*90;t+=60){
            auto sky=CrbForecast::At(seed,t);
            assert(sky.Clear>=0 && sky.Clear<=1 && sky.Wet>=0 && sky.Wet<=1 && sky.Clear*sky.Wet==0);
            fair+=sky.Clear==1;
            rain+=sky.Wet==1;
            if(t%24000<=12000)assert(CrbForecast::Mist(seed,t)==0);
            if(t%24000==18000&&CrbForecast::Mist(seed,t)>.7)++fog;
        }
        assert(fair>7000 && rain>7000 && fog>0 && fog<80);
    }
    for(int i=0;i<10;i++)std::printf("night %d %.2f  ",i,CrbForecast::Mist(10381,24000*i+18000));
}
