#include "CrbSurvival.h"
namespace {
struct FFieldUI {
    float Slot=0, Start=0, LastXP=0, OldXP=0, Hover[128]={};
    int Target=-1,Level=-1;
    double Change=-10,Gain=-10,Equip[5]={};
    FString Gear[5];
    FVector2D Ghost[4]={};
    bool Dragging=false;
    double Opened=-1,Pickup=-1,Craft=-10,Placed[128]={};
    int CraftSeq=-1,Counts[128]={};
    FString Names[128];
    FVector2D Cursor=FVector2D::ZeroVector;
    float Tilt=0;
    FVector2D Look=FVector2D::ZeroVector;
};
FFieldUI& FieldUI(ACrbHUD* Hud){
    static TWeakObjectPtr<ACrbHUD> Last;
    static FFieldUI Data;
    if(Last.Get()!=Hud){Data=FFieldUI();Last=Hud;}
    return Data;
}
struct FForge {
    ACrbHUD* Hud;
    float X,Y,S;
    void R(float x,float y,float w,float h,int c,float a=1) const {
        if(w<=0||h<=0||a<=0)return;
        FLinearColor Ink(FColor((c>>16)&255,(c>>8)&255,c&255));
        Ink.A=a;Hud->DrawRect(Ink,X+x*S,Y+y*S,w*S,h*S);
    }
    void Gem(float x,float y,float r,int c) const{
        for(int i=-3;i<=3;i++){
            float w=(4-FMath::Abs(i))*.25f*r;
            R(x-w,y+(i-.5f)*r*.28f,2*w,r*.3f,c);
        }
    }
    void Frame(float x,float y,float w,float h,int fill,bool fancy=false) const{
        R(x,y,w,h,0x100d0d);
        R(x+.55,y+.55,w-1.1,h-1.1,0x916c44);
        R(x+1,y+1,w-2,h-2,fill);
        R(x+1,y+1,w-2,.45,0xe6c288,.62);
        R(x+1,y+h-2,w-2,1,0x09090b,.7);
        if(fancy)for(int a:{-1,1})for(int b:{-1,1}){
            float u=x+(a==1?w-2:2),v=y+(b==1?h-2:2);
            R(u-(a==1?9:0),v-.5,9,1,0xbe925e);
            R(u-.5,v-(b==1?9:0),1,9,0xbe925e);
            Gem(u,v,2.35,0x604125);Gem(u,v,1.45,0xf2ce8b);
            Gem(u-a*3,v-b*3,1,0xb78249);
        }
    }
};
void BodyZone(int slot,FVector2D& mid,FVector2D& half){
    switch(slot){
        case 5:mid={59,47};half={16,16};break;
        case 6:mid={59,83};half={28,20};break;
        case 7:mid={59,116};half={16,13};break;
        case 8:mid={59,137};half={17,8};break;
        default:mid={87,104};half={11,18};break;
    }
}
}
