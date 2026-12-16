#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace CrbForecast
{
    inline double Sample(int seed, int epoch){
        uint32_t h=uint32_t(seed) ^ (uint32_t(epoch)*0x9e3779b9u);
        h=(h^(h>>16))*0x7feb352du;
        h=(h^(h>>15))*0x846ca68bu;
        return (h^(h>>16))/4294967296.;
    }
    inline double Ease(double a, double b, double x){
        x=std::clamp((x-a)/(b-a),0.,1.);
        return x*x*(3.-2.*x);
    }
    struct Pattern { double Clear, Wet; };

    // Persistent server time drives the front. Sleeping or setting the sun
    // position never resets pressure. The shoulder days retain local showers.
    inline Pattern At(int seed, double ticks){
        double days=std::max(0.,ticks)/24000.;
        int cycle=int(days/9.);
        double t=days-cycle*9.;
        double fairEnd=2.4+1.3*Sample(seed,cycle);
        double rainStart=fairEnd+.8;
        double rainEnd=rainStart+1.8+1.2*Sample(seed+357,cycle);
        return {1.-Ease(fairEnd-.6,fairEnd,t)+Ease(8.35,9.,t),
                Ease(rainStart-.52,rainStart,t)*(1.-Ease(rainEnd,rainEnd+.61,t))};
    }
    inline double Mist(int seed, double solarTicks){
        double days=solarTicks/24000.;
        int night=int(std::floor(days-.25));
        double t=days-night;
        double intensity=Ease(.40,.80,Sample(seed+27,night));
        return intensity*Ease(.50,.63,t)*(1.-Ease(.89,1.,t))
            *(.88+.12*std::cos((t-.75)*31.));
    }
}
