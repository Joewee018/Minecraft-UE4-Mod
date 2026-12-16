#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

// All distances in metres, seconds for time. A ring grid follows the viewer without
// moving the waves. Reference-wavelength approximation to finite-depth dispersion.
namespace CrbWater
{
constexpr double Gravity=9.80665, Pi=3.141592653589793, Dx=0.25, Dt=1.0/60.0;
inline double Speed2(double depth, double wavelength=4.0)
{
    const double k=2.0*Pi/wavelength;
    return Gravity*std::tanh(k*depth)/k;
}
struct Box { double x0,y0,z0,x1,y1,z1,vx=0,vy=0,vz=0; };
struct Cell
{
    int x=0,z=0,stamp=0;
    double level=0, depth=0, c2=0, height=0, velocity=0, disp=0, foam=0,lastDisp=0;
};
class Surface
{
    static constexpr int N=96;
    std::vector<Cell> cells=std::vector<Cell>(N*N);
    std::vector<int> active;
    int cx=0,cz=0,stamp=0;
    double viewerY=0,accum=0;
    static int slot(int x,int z){return ((x%N+N)%N)+N*((z%N+N)%N);}
public:
    double rain=0;
    double peak=0, seconds=0, maxVolume=0;
    int interactions=0;
    void begin(double x,double y,double z)
    {
        cx=int(std::round(x/Dx)); cz=int(std::round(z/Dx)); viewerY=y;
        ++stamp; active.clear();
    }
    void mark(int x,int z,double level,double depth)
    {
        if(x<cx-N/2 || x>=cx+N/2 || z<cz-N/2 || z>=cz+N/2) return;
        const int i=slot(x,z); Cell& a=cells[i];
        if(a.stamp==stamp && std::abs(a.level-viewerY)<=std::abs(level-viewerY)) return;
        if(a.stamp!=stamp) active.push_back(i);
        if(a.x!=x || a.z!=z || a.stamp<stamp-1 || std::abs(a.level-level)>0.45) a=Cell{};
        a.x=x; a.z=z; a.level=level; a.stamp=stamp; a.disp=0;
        if(a.depth!=depth){a.depth=depth; a.c2=Speed2(depth);}
    }
    Cell* get(int x,int z)
    {
        Cell& a=cells[slot(x,z)];
        return a.stamp==stamp && a.x==x && a.z==z ? &a : nullptr;
    }
    void displace(const Box& b)
    {
        // Integrate overlap of the Java collision box and each wet control volume.
        double volume=0;
        for(int z=std::max(cz-N/2,int(std::floor(b.z0/Dx)));z<=std::min(cz+N/2-1,int(std::ceil(b.z1/Dx)));z++)
        for(int x=std::max(cx-N/2,int(std::floor(b.x0/Dx)));x<=std::min(cx+N/2-1,int(std::ceil(b.x1/Dx)));x++)
        {
            Cell* a=get(x,z); if(!a) continue;
            auto width=[](double lo,double hi,double c){return std::max(0.0,std::min(hi,c+Dx*.5)-std::max(lo,c-Dx*.5));};
            const double wet=std::max(0.0,std::min(b.y1,a->level)-std::max(b.y0,a->level-a->depth));
            const double v=wet*width(b.x0,b.x1,x*Dx)*width(b.z0,b.z1,z*Dx);
            a->disp=std::min(a->depth,a->disp+v/(Dx*Dx)); volume+=v;
            if(v>0){
                double speed=std::min(12.,std::sqrt(b.vx*b.vx+b.vz*b.vz));
                a->foam=std::max(a->foam,std::min(1.,(.11*speed+.18*std::abs(b.vy))*std::min(1.,v*170)));
                double bow=(x*Dx-(b.x0+b.x1)*.5)*b.vx+(z*Dx-(b.z0+b.z1)*.5)*b.vz;
                a->velocity+=std::clamp(bow*.025,-.08,.08);
            }
        }
        if(volume>0){++interactions; maxVolume=std::max(maxVolume,volume);}
    }
    void step(double delta)
    {
        accum+=std::min(delta,0.1);
        while(accum+1e-9>=Dt)
        {
            accum-=Dt; seconds+=Dt;
            for(int i:active)
            {
                Cell& a=cells[i];
                // AABB volume overestimates body fill. Limit the coupling for linear waves.
                const double d=a.disp-a.lastDisp; a.lastDisp=a.disp;
                a.foam=std::min(1.,a.foam*std::exp(-1.48*Dt)+std::abs(d)*4.);
                if(rain>0){
                    unsigned int hash=unsigned(i)*2654435761u+unsigned(seconds*60)*2246822519u;
                    hash^=hash>>16;hash*=0x7feb352du;
                    if((hash&65535u)<rain*72.) a.velocity-=.13*rain;
                }
                a.height+=0.17*std::clamp(d,-0.65,0.65);
            }
            for(int i:active)
            {
                Cell& a=cells[i];
                auto flux=[&](int x,int z){
                    Cell* b=get(x,z);
                    if(!b || std::abs(a.level-b->level)>0.45) return 0.0;
                    return 0.5*(a.c2+b->c2)*(b->height-a.height);
                };
                const double sum=flux(a.x+1,a.z)+flux(a.x-1,a.z)+flux(a.x,a.z+1)+flux(a.x,a.z-1);
                a.velocity=(a.velocity+Dt*sum/(Dx*Dx))*std::exp(-1.25*Dt);
            }
            for(int i:active){
                Cell& a=cells[i];
                const double cap=std::min(0.12,a.depth*0.28);
                a.height=std::clamp(a.height+Dt*a.velocity,-cap,cap);
                peak=std::max(peak,std::abs(a.height));
            }
        }
    }
    double sample(int x,int z,double level)
    {
        Cell* a=get(x,z); if(!a || std::abs(a->level-level)>.45) return 0;
        const double fade=std::clamp((N/2-1-std::max(std::abs(cx-x),std::abs(cz-z)))/8.0,0.0,1.0);
        return a->height*fade;
    }
};
}
