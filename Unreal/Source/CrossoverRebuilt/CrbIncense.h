#pragma once
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"

namespace CrbRitual {
// A small software particle pass for the inventory camera. Sample a continuous
// stream in 3D, accumulate extinction and emitted light, then composite once.
// Positions are analytical, so a skipped frame never teleports a particle.
class FIncenseField {
    static constexpr int W=480,H=300;
    TArray<float> Light,Smoke,Halo,Scratch;
    TStrongObjectPtr<UTexture2D> Target;
    double Last=-10;
    int Mode=-1;
    void Scatter(float x,float y,float energy,float soot){
        if(!(x>0 && y>0 && x<W-1 && y<H-1))return;
        int i=int(y)*W+int(x);
        float u=x-int(x),v=y-int(y);
        auto emit=[&](int j,float weight){Light[j]+=energy*weight;Smoke[j]+=soot*weight;};
        emit(i,(1-u)*(1-v));emit(i+1,u*(1-v));emit(i+W,(1-u)*v);emit(i+W+1,u*v);
    }
    // Separable running sum, independent of the chosen glow radius.
    void Blur(TArray<float>& Plane,int Radius){
        float scale=1.f/(2*Radius+1);
        for(int j=0;j<H;j++){
            float sum=0;
            for(int i=-Radius;i<W;i++){
                if(i+Radius<W)sum+=Plane[j*W+i+Radius];
                if(i>Radius)sum-=Plane[j*W+i-Radius-1];
                if(i>=0)Scratch[j*W+i]=sum*scale;
            }
        }
        float sum[W]={};
        for(int j=-Radius;j<H;j++)for(int i=0;i<W;i++){
            if(j+Radius<H)sum[i]+=Scratch[(j+Radius)*W+i];
            if(j>Radius)sum[i]-=Scratch[(j-Radius-1)*W+i];
            if(j>=0)Plane[j*W+i]=sum[i]*scale;
        }
    }
public:
    UTexture2D* Render(const TArray<uint8>* Model,float lift,float tx,float ty,
                       float elapsed,int tint,bool dark,double now){
        if(!Target.IsValid()){
            Target.Reset(UTexture2D::CreateTransient(W,H,PF_B8G8R8A8));
            Target->NeverStream=true;Target->SRGB=false;Target->Filter=TF_Bilinear;
            Target->AddressX=TA_Clamp;Target->AddressY=TA_Clamp;
            auto& bulk=Target->GetPlatformData()->Mips[0].BulkData;
            FMemory::Memzero(bulk.Lock(LOCK_READ_WRITE),W*H*4);
            bulk.Unlock();Target->UpdateResource();
            Scratch.SetNumUninitialized(W*H);
        }
        if(!Target->GetResource())return nullptr;
        if(now>=Last && now-Last<1./48 && Mode==int(dark))return Target.Get();
        Last=now;Mode=int(dark);
        Light.Reset();Light.AddZeroed(W*H);
        Smoke.Reset();Smoke.AddZeroed(W*H);
        const bool hasDepth=Model && Model->Num()==512*640*4;
        float collapse=dark?FMath::SmoothStep(2.24f,3.48f,elapsed):0;
        float head=FMath::SmoothStep(.03f,.63f,elapsed);
        float tail=FMath::SmoothStep(.33f,.92f,elapsed);
        const float tau=6.2831853f;
        for(int k=0;k<5;k++){
            float offset=k*2.399963f;
            for(int j=0;j<340;j++){
                float u=(j+.5f)/340.f;
                float envelope=FMath::Sin(u*PI);
                float theta=offset+elapsed*2.8f-u*8.5f;
                float curl=FMath::Sin(17*u+offset-elapsed*4)*.68f
                         + FMath::Sin(36*u+3*offset-elapsed*6)*.32f;
                float theta2=theta+.48f*curl;
                float x,y,z,width,density;
                if(dark){
                    float radius=(1-collapse)*(19+8*FMath::Sin(u*PI)+curl*4)+1;
                    x=45+radius*FMath::Cos(theta2);
                    y=54-lift+(1-collapse)*(42-75*u+curl*4)+radius*.22f*FMath::Sin(theta2);
                    z=radius*FMath::Sin(theta2);
                    width=(1.4f+u*4.4f)*(1-collapse*.8f);
                    density=envelope*(1-collapse)*(.43f+.28f*FMath::Cos(18*u+offset-6*elapsed));
                }else{
                    float path=tail+(head-tail)*u;
                    float arch=FMath::Sin(path*PI);
                    x=135+(tx-135)*path+arch*curl*1.3f;
                    y=33+(ty-33)*path+arch*(8*FMath::Cos(theta2)-10+curl*3);
                    z=arch*9*FMath::Sin(theta2);
                    width=.56f+arch*2.5f;
                    density=envelope*(head-tail)*(.9f+curl*.4f);
                }
                if(density<.003f)continue;
                float spin=elapsed*2+offset+u*13;
                // Continuous strands inside a wider turbulent smoke column.
                for(int n=0;n<18;n++){
                    float f=(n+.5f)/18.f;
                    float angle=spin+n*(tau*.381966f)+curl*f*4;
                    float radius=f*f*width;
                    float depth=z+radius*FMath::Sin(angle);
                    float px=x+radius*FMath::Cos(angle);
                    float py=y+radius*FMath::Sin(angle+.8f*curl);
                    float visibility=1;
                    if(hasDepth && depth<0){
                        int sx=int((px-5)*6.4f),sy=int((py+lift-10)*6.4f);
                        if(sx>=0&&sx<512&&sy>=0&&sy<640)
                            visibility-=(*Model)[(sy*512+sx)*4+3]/255.f;
                    }
                    float d=visibility*density*(1+depth*.015f);
                    float hot=n<3?(k==0?1.25f:.62f):.049f;
                    Scatter(px*3,(py-5)*3,d*hot,d*f*(dark?1.6f:.16f));
                }
            }
        }
        Halo=Light;
        Blur(Halo,6);Blur(Halo,6);
        Blur(Smoke,3);Blur(Smoke,2);
        const FLinearColor hue=dark?FLinearColor(.62f,.23f,.066f):FLinearColor(FColor(uint8(tint>>16),uint8(tint>>8),uint8(tint)));
        auto* data=new uint8[W*H*4]();
        for(int i=0;i<W*H;i++){
            float raw=FMath::Max(0.f,Light[i]),glow=FMath::Max(0.f,Halo[i]);
            float ash=FMath::Max(0.f,Smoke[i]);
            float energy=raw*.68f+glow*1.8f;
            float opacity=energy+ash*.63f;
            if(opacity<.003f)continue;
            float bright=energy/opacity,white=raw/(1+raw);
            FLinearColor scatter=FMath::Lerp(FLinearColor(.037f,.018f,.048f),hue,bright);
            scatter=FMath::Lerp(scatter,FLinearColor(1,.86f,.64f),white);
            data[i*4]=uint8(255*scatter.B);data[i*4+1]=uint8(255*scatter.G);
            data[i*4+2]=uint8(255*scatter.R);data[i*4+3]=uint8(255*opacity/(1+opacity));
        }
        auto* region=new FUpdateTextureRegion2D(0,0,0,0,W,H);
        Target->UpdateTextureRegions(0,1,region,W*4,4,data,[](uint8* bytes,const FUpdateTextureRegion2D* area){delete[] bytes;delete area;});
        return Target.Get();
    }
};
}
