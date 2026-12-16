#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace CrbAir {
// Sky fades and water transport run independently of the precipitation
// effects. Use seconds so changes have the same timing across frame rates.
struct SkyCycle {
    float cover=0, shadow=0;
    bool ready=false;
    void update(float requested,float moisture,double dt,bool reset){
        requested=std::clamp(requested,0.f,1.f);
        float amount=(!ready || reset)?1.f:float(-std::expm1(-std::clamp(dt,0.,.25)/(requested>cover?1.8:3.6)));
        cover+=(requested-cover)*amount;
        shadow+=(std::clamp(.79f*cover+.21f*moisture,0.f,1.f)-shadow)*amount;
        ready=true;
    }
};

struct Parcel {
    float vapor=0, cloud=0, lift=0, previous=0;
    Parcel mix(const Parcel& b,float t) const {
        return {vapor+t*(b.vapor-vapor),cloud+t*(b.cloud-cloud),lift+t*(b.lift-lift)};
    }
    void exchange(float capacity,float dt) {
        // Condense excess vapour, or evaporate only the liquid available.
        float amount=std::max(-cloud,(vapor-capacity)*std::min(1.f,dt*1.6f));
        vapor-=amount; cloud+=amount;
        lift+=amount*3.2f;
    }
};

struct Field {
    static constexpr int W=40,H=16,Count=W*W*H;
    std::vector<Parcel> cells, scratch;
    int cx=0,cy=0;
    double updated=-1;
    static int index(int x,int y,int z){return x+W*(y+W*z);}
    Parcel sample(float x,float y,float z) const {
        int i=int(x),j=int(y),k=int(z);
        auto plane=[&](int layer){
            int b=index(i,j,layer);
            return cells[b].mix(cells[b+1],x-i).mix(cells[b+W].mix(cells[b+W+1],x-i),y-j);
        };
        return plane(k).mix(plane(k+1),z-k);
    }
    // Horizontal grid in absolute UE metres. Altitude is relative to cloud base.
    bool advance(double time,int nx,int ny,float windX,float windY,double eyeX,double eyeY,float moisture,float spin){
        double elapsed=time-updated;
        bool reset=cells.empty() || elapsed<0 || elapsed>3 || std::abs(nx-cx)>=W || std::abs(ny-cy)>=W;
        if(!reset && elapsed<.16)return false;
        float dt=reset?.16f:float(std::min(.32,elapsed));
        scratch.resize(Count);
        for(int y=0;y<W;y++)for(int x=0;x<W;x++){
            double wx=(nx+x-W/2)*16.,wy=(ny+y-W/2)*16.;
            float dx=float(wx-eyeX),dy=float(wy-eyeY);
            float core=std::exp(-(dx*dx+dy*dy)/39000.f);
            float a=float(std::sin((wx-2.6*time)*.042+std::sin(wy*.039)));
            float b=float(std::cos((wy-.93*time)*.036+std::sin(wx*.024+time*.031)));
            float warm=.5f+.25f*(a+b);
            float feed=.51f+.51f*warm+.22f*a*b+.33f*core*moisture;
            for(int z=0;z<H;z++){
                float h=z/15.f;
                float cap=.58f+1.74f*(h-.48f)*(h-.48f);
                float target=feed-.29f*h;
                float shear=.65f+h*.72f;
                float px=x+(nx-cx)-dt*(windX*shear+b*1.8f-dy*spin*core*.055f)/16;
                float py=y+(ny-cy)-dt*(windY*shear-a*1.8f+dx*spin*core*.055f)/16;
                Parcel q{target,0,0};
                if(!reset && px>=0 && py>=0 && px<W-1 && py<W-1){
                    float lift=cells[index(int(px),int(py),z)].lift;
                    q=sample(px,py,std::clamp(z-lift*dt/5.f,0.f,H-1.001f));
                    float replenish=z<4?.49f:.066f;
                    q.vapor+=dt*replenish*(target-q.vapor-q.cloud);
                } else q.exchange(cap,1.f);
                q.vapor=std::max(0.f,q.vapor);
                q.exchange(cap,dt);
                float buoyancy=3.4f*(warm-.49f)+core*moisture*2.7f-h*1.05f-q.cloud*1.4f;
                q.lift=std::clamp(q.lift+dt*(buoyancy-.46f*q.lift),-4.f,9.f);
                q.cloud-=dt*(.012f*q.cloud+.38f*std::max(0.f,q.cloud-.37f));
                // Alpha stores the prior frame at this world cell, even when
                // the camera crosses a grid boundary between simulation steps.
                int oldX=x+nx-cx,oldY=y+ny-cy;
                q.previous=(!reset && oldX>=0 && oldX<W && oldY>=0 && oldY<W)
                    ?cells[index(oldX,oldY,z)].cloud:q.cloud;
                scratch[index(x,y,z)]=q;
            }
        }
        cells.swap(scratch);cx=nx;cy=ny;updated=time;
        return true;
    }
};
}
