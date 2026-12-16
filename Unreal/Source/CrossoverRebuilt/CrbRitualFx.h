#pragma once
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"
namespace CrbRitual {
// Soft emission and an advected soot density field, sampled by rotating Canvas sprites.
inline UTexture2D* Plume(bool Smoke){
    static TStrongObjectPtr<UTexture2D> Soft,Soot;
    auto& Tex=Smoke?Soot:Soft;
    if(!Tex.IsValid()){
        constexpr int Size=128;
        Tex.Reset(UTexture2D::CreateTransient(Size,Size,PF_B8G8R8A8));
        Tex->SRGB=false;Tex->Filter=TF_Bilinear;Tex->NeverStream=true;
        auto& Bulk=Tex->GetPlatformData()->Mips[0].BulkData;
        auto* Pixels=static_cast<FColor*>(Bulk.Lock(LOCK_READ_WRITE));
        for(int i=0;i<Size*Size;i++){
            float x=((i%Size)-63.5f)/64,y=((i/Size)-63.5f)/64;
            float r=x*x+y*y;
            float d=Smoke?FMath::Square(FMath::Max(0.f,1-r))*(.58f+.48f*FMath::PerlinNoise2D(FVector2D(x,y)*4)+.23f*FMath::PerlinNoise2D(FVector2D(x,y)*11)):
                FMath::Max(0.f,FMath::Exp(-6*r)-.0026f);
            Pixels[i]=FColor(255,255,255,uint8(FMath::Clamp(d*255,0.f,255.f)));
        }
        Bulk.Unlock();Tex->UpdateResource();
    }
    return Tex.Get();
}

// Relight just the occupied pixels of the current model, including its real
// silhouette. A quarter-resolution light buffer keeps cost independent of DPI.
inline bool Grip(const TArray<uint8>* Skin,float& X,float& Y){
    if(!Skin || Skin->Num()!=512*640*4 || (*Skin)[0]!=0xcd || (*Skin)[4]!=0xab)return false;
    X=5+((*Skin)[2]+256*(*Skin)[1])*(80.f/512);
    Y=10+((*Skin)[6]+256*(*Skin)[5])*(100.f/640);
    return X>=5 && X<=85 && Y>=10 && Y<=110;
}
inline UTexture2D* Bounce(const TArray<uint8>& Skin,float X,float Y,float Time,bool Shadow,int Part=-1,float Cast=0.f){
    static TStrongObjectPtr<UTexture2D> Map;
    constexpr int W=128,H=160;
    if(!Map.IsValid()){
        Map.Reset(UTexture2D::CreateTransient(W,H,PF_B8G8R8A8));
        Map->SRGB=false;Map->NeverStream=true;Map->Filter=TF_Bilinear;
        Map->AddressX=TA_Clamp;Map->AddressY=TA_Clamp;
        FMemory::Memzero(Map->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE),W*H*4);
        Map->GetPlatformData()->Mips[0].BulkData.Unlock();Map->UpdateResource();
    }
    if(!Map->GetResource()||Skin.Num()!=512*640*4)return nullptr;
    auto* Data=new uint8[W*H*4]();
    for(int j=1;j<H-1;++j)for(int i=1;i<W-1;++i){
        int k=4*((4*j+2)*512+(4*i+2));
        if(Skin[k+3]<96)continue;
        float dx=5+.625f*i-X,dy=10+.625f*j-Y,r2=dx*dx+dy*dy;
        float fall=1.f/(1+r2*(Shadow?.0035f:.009f));
        float edge=0;
        for(int d:{16,-16,8192,-8192}){
            if(Skin[k+3+d]<80)edge=1.f;
            else edge=FMath::Max(edge,FMath::Abs(int(Skin[k+1+d])-int(Skin[k+1]))/200.f);
        }
        float gloss=FMath::Square((Skin[k]+Skin[k+1]+Skin[k+2])/765.f);
        float band=FMath::Max(0.f,1-FMath::Abs(dy+dx*.42f+5*FMath::Sin(Time*5))*.36f);
        float intensity=fall*(.12f+.58f*edge+gloss*.53f+band*band*.51f);
        if(Part>=0){
            // Project a moving gilding front onto the current portrait silhouette.
            constexpr float Limits[]={20,42,65,81,98};
            float sy=10+.625f*j,sx=5+.625f*i-45;
            float low=Limits[Part],high=Limits[Part+1];
            float mask=FMath::SmoothStep(low-1,low+1,sy)*(1-FMath::SmoothStep(high-1,high+1,sy));
            // Keep the face aperture clear under the helmet brow.
            if(Part==0)mask*=1-FMath::SmoothStep(29.f,31.f,sy)*(1-FMath::SmoothStep(7.5f,10.5f,FMath::Abs(sx)));
            if(Part>=2)mask*=1-FMath::SmoothStep(9.f,13.f,FMath::Abs(sx));
            if(mask<=0)continue;
            float front=(sy-low)/(high-low)+.075f*sinf(.47f*sx+Time*4)+.045f*cosf(.9f*sx-Time*7);
            float travel=1.45f*FMath::SmoothStep(.31f,.81f,Cast)-.22f-front;
            float flash=1/(1+FMath::Square((Cast-.6f)*17));
            float wave=1/(1+FMath::Square(travel*14));
            float metal=FMath::SmoothStep(-.08f,.05f,travel);
            intensity=mask*(edge*(.68f+flash)+wave*.98f+metal*(.18f+.47f*gloss)+flash*.18f);
        }
        int p=4*(j*W+i);
        Data[p]=Data[p+1]=Data[p+2]=255;
        Data[p+3]=uint8(255*FMath::Min(1.f,intensity));
    }
    auto* Region=new FUpdateTextureRegion2D(0,0,0,0,W,H);
    Map->UpdateTextureRegions(0,1,Region,W*4,4,Data,[](uint8* Pixels,const FUpdateTextureRegion2D* Area){delete[] Pixels;delete Area;});
    return Map.Get();
}
}
