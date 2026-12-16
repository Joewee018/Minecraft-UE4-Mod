#pragma once
#include <cmath>
#include <vector>
#include <algorithm>

// A metre cube per wet block. Face exchanges conserve volume even when
// multiple neighbours draw from a cell. Only explicit reservoirs add water.
namespace CrbWater {
class FlowGrid {
    static constexpr int N=32;
    struct Voxel {
        int x=0,y=0,z=0,stamp=-1;
        double rest=0,mass=0,head=0,q[3]={},speed=0;
        bool reservoir=false;
    };
    static int slot(int x,int y,int z){return (x&31)+N*((z&31)+N*(y&31));}
    std::vector<Voxel> voxels=std::vector<Voxel>(N*N*N);
    std::vector<int> wet;
    int stamp=0,cx=0,cy=0,cz=0;
    double clock=0;
    Voxel* find(int x,int y,int z){
        auto& v=voxels[slot(x,y,z)];
        return v.stamp==stamp && v.x==x && v.y==y && v.z==z?&v:nullptr;
    }
    void advance(){
        constexpr double dt=1./40.;
        for(int i:wet){
            auto& v=voxels[i];
            if(v.reservoir)v.mass=v.rest;
            v.head=v.mass;v.speed=0;
            for(int j=1;j<=6;j++){
                auto* above=find(v.x,v.y+j,v.z);
                if(!above)break;
                v.head+=above->mass;
            }
        }
        // Staggered face momentum. Order alternates each substep to
        // reduce sweep bias near a nearly empty donor.
        reverse=!reverse;
        for(size_t j=0;j<wet.size();j++){
            auto& a=voxels[wet[reverse?wet.size()-1-j:j]];
            for(int k=0;k<3;k++){
                int d=reverse?2-k:k;
                auto* b=find(a.x+(d==1),a.y-(d==0),a.z+(d==2));
                if(!b || (a.reservoir&&b->reservoir)){a.q[d]=0;continue;}
                double diff=d==0?1.+a.head-b->head:a.head-b->head;
                double q=std::clamp(a.q[d]*(d==0?.972:.916)+9.80665*dt*diff,-5.,5.);
                double vol=std::clamp(q*dt,-std::min(b->mass,1.-a.mass),std::min(a.mass,1.-b->mass));
                a.mass-=vol;b->mass+=vol;
                a.q[d]=vol/dt;
                a.speed+=std::abs(a.q[d]);b->speed+=std::abs(a.q[d]);
            }
        }
    }
    bool reverse=false;
public:
    void begin(int x,int y,int z){cx=x;cy=y;cz=z;++stamp;wet.clear();}
    void mark(int x,int y,int z,double amount,bool source){
        if(x<cx-16||x>=cx+16||y<cy-16||y>=cy+16||z<cz-16||z>=cz+16)return;
        int i=slot(x,y,z);auto& a=voxels[i];
        if(a.stamp==stamp)return;
        if(a.stamp!=stamp-1||a.x!=x||a.y!=y||a.z!=z||a.reservoir!=source){
            a=Voxel{};a.mass=amount;
        }else if(a.rest!=amount) a.mass=std::clamp(a.mass+amount-a.rest,0.,1.);
        a.rest=amount;a.reservoir=source;a.stamp=stamp;
        a.x=x;a.y=y;a.z=z;wet.push_back(i);
    }
    void step(double dt){
        clock+=std::min(.125,dt);
        while(clock>=.025){clock-=.025;advance();}
    }
    double total()const{double m=0;for(int i:wet)m+=voxels[i].mass;return m;}
    double amount(int x,int y,int z){auto* v=find(x,y,z);return v?v->mass:0.;}
    int count()const{return int(wet.size());}
    struct Sample {double height=0,x=0,z=0,foam=0;};
    Sample sample(double x,int y,double z){
        int ix=int(std::floor(x-.5)),iz=int(std::floor(z-.5));
        Sample result{};
        for(int k=0;k<4;k++){
            int X=ix+(k&1),Z=iz+(k>>1);
            auto* v=find(X,y,Z);
            if(!v)continue;
            double weight=(1.-std::abs(x-X-.5))*(1.-std::abs(z-Z-.5));
            result.height+=weight*std::clamp(v->mass-v->rest,-.76*v->rest,1.-v->rest);
            result.x+=weight*v->q[1];result.z+=weight*v->q[2];
            result.foam+=weight*std::min(.85,v->speed*.21);
        }
        return result;
    }
};
}
