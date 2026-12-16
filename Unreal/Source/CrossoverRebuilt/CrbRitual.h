#pragma once
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Misc/ConfigCacheIni.h"

namespace CrbRitual {
struct FChoice { FString Key,Label; int Cost=0; bool Allowed=false; };
struct FSession {
    bool Open=false,Lab=false,Free=false,Still=false,Soft=false,Prefs=false,Forbidden=false,Demo=false;
    int Menu=0,Power=-1,Xp=0,Lapis=0,Revision=-1,Preview=0,Pending=-1,LastCue=-1,Count=0;
    double Started=-100,Sent=-100;
    FString Stage,LastEvent,Item;
    int Worn=-1,CastPart=-1,Ask=-1,Previous=-1,Chance=25;
    bool Ring=false,Blessing=false,GuideSeen=false;
    int Guide=-1;
    float GuideX()const{return Guide==0?14.f:Guide==1?81.f:151.f;}
    void GuideDone(){
        Guide=-1;GuideSeen=true;
        if(GConfig&&!Lab){
            GConfig->SetBool(TEXT("Ritual"),TEXT("ArmorGuide"),true,GGameUserSettingsIni);
            GConfig->Flush(false,GGameUserSettingsIni);
        }
    }
    double LastClick=-10;
    FVector2D RingCenter=FVector2D::ZeroVector;
    float RingRadius=0;
    static const TCHAR* Part(int PartIndex){
        switch(PartIndex){
            case 0:return TEXT("Helmet");
            case 1:return TEXT("Chestplate");
            case 2:return TEXT("Leggings");
            case 3:return TEXT("Boots");
            default:return TEXT("");
        }
    }
    int Body(const FVector2D& Pt)const{
        if(Scale<=0 || !Open)return -1;
        const FVector2D P=(Pt-Origin)/Scale;
        if(P.Y<21||P.Y>97||FMath::Abs(P.X-45.)>(P.Y<64?15.:10.))return -1;
        return P.Y<42?0:P.Y<63?1:P.Y<82?2:3;
    }
    FChoice Offers[3];
    TArray<FChoice> Results;
    FVector2D Origin=FVector2D::ZeroVector;
    float Scale=0;
    int Ambient=-1;
    FIntVector Source=FIntVector::ZeroValue;
    void Pose(const TSharedPtr<FJsonObject>& Packet,double Now)const{
        if(!Open)return;
        const float elapsed=Now-Started;
        const float disturbance=elapsed-Results.Num()*1.38f;
        const bool dark=Playing(Now)&&Forbidden&&disturbance>=0;
        const float time=Still?0:float(FMath::Fmod(Now,600.));
        float reach=Playing(Now)&&disturbance<0?FMath::Sin(PI*FMath::Frac(elapsed/1.38f)):0.f;
        float shock=dark?FMath::SmoothStep(.67f,1.91f,disturbance)*(1-FMath::SmoothStep(2.75f,3.82f,disturbance)):0;
        // Keep both models moving during the message. The book flinches,
        // reopens and returns to its normal rhythm *before* control returns.
        const float catchBreath=dark?FMath::SmoothStep(2.9f,3.94f,disturbance)*(1-FMath::SmoothStep(4.f,6.9f,disturbance)):0;
        const float recover=dark?FMath::SmoothStep(3.45f,4.75f,disturbance)*(1-FMath::SmoothStep(4.9f,7.18f,disturbance)):0;
        if(Playing(Now) && Results.Num()){
            Packet->SetNumberField(TEXT("bindPhase"),FMath::Clamp(elapsed/1.38f,0.f,1.f));
            Packet->SetNumberField(TEXT("bindPart"),Demo?Worn:CastPart);
            if(!Demo)Packet->SetStringField(TEXT("bindId"),LastEvent);
        }
        const float pageWave=.5f-.46f*FMath::Cos(time*(Power==15?2.45f:1.24f)+reach*2.1f+recover*1.35f);
        Packet->SetNumberField(TEXT("inspectPose"),Still?0.f:reach+.21f*recover);
        Packet->SetNumberField(TEXT("oathPose"),Still?0.f:shock);
        Packet->SetNumberField(TEXT("stillPose"),Still?1.f:.74f*shock);
        Packet->SetNumberField(TEXT("bookOpen"),Still?.85f:.85f-.46f*catchBreath+.055f*FMath::Sin(time*1.77f));
        Packet->SetNumberField(TEXT("bookFlip"),Still?.18f:pageWave);
        Packet->SetNumberField(TEXT("wrist"),Still?.5f:.5f+.16f*FMath::Sin(time*1.43f)+.23f*reach-.19f*recover);
    }
    float Focus[3]={};
    void Begin(double Now,bool Dark,bool Simulated){
        Started=Now;Forbidden=Dark;Demo=Simulated;LastCue=-1;Pending=-1;
    }
    float Duration()const{return Results.Num()*1.38f+(Forbidden?7.6f:1.65f);}
    bool Playing(double Now)const{return Now-Started<Duration();}
    void Read(const TSharedPtr<FJsonObject>& Root,int Id,double Now){
        Ambient=-1;
        if(Root->TryGetNumberField(TEXT("altarLight"),Ambient))
            Source=FIntVector(Root->GetIntegerField(TEXT("altarX")),Root->GetIntegerField(TEXT("altarY")),Root->GetIntegerField(TEXT("altarZ")));
        Open=Id>0 && Root->HasField(TEXT("enchanting")) && Root->GetBoolField(TEXT("enchanting"));
        if(!Open || Menu!=Id){Guide=Worn=CastPart=Ask=Previous=-1;LastClick=-10;Started=-100;Scale=0;Pending=-1;Results.Reset();Revision=-1;Power=-1;Lab=false;}
        Menu=Open?Id:0;
        const TSharedPtr<FJsonObject>* View=nullptr;
        Stage.Empty();
        if(!Root->TryGetObjectField(TEXT("ritual"),View))return;
        const auto& Msg=*View;
        Msg->TryGetStringField(TEXT("stage"),Stage);
        Msg->TryGetBoolField(TEXT("ring"),Ring);
        Msg->TryGetNumberField(TEXT("chance"),Chance);
        Worn=-1;Msg->TryGetNumberField(TEXT("worn"),Worn);
        int Received=0;
        if(!Open||!Msg->TryGetNumberField(TEXT("menu"),Received)||Received!=Id){Revision=-1;Power=-1;return;}
        if(!Prefs && GConfig){
            GConfig->GetBool(TEXT("Ritual"),TEXT("ReduceMotion"),Still,GGameUserSettingsIni);
            GConfig->GetBool(TEXT("Ritual"),TEXT("ReduceFlash"),Soft,GGameUserSettingsIni);
            GConfig->GetBool(TEXT("Ritual"),TEXT("ArmorGuide"),GuideSeen,GGameUserSettingsIni);
            Prefs=true;
        }
        int Next=Msg->GetIntegerField(TEXT("revision"));
        if(Revision!=Next){
            Revision=Next;Pending=-1;
            Power=Msg->GetIntegerField(TEXT("power"));Xp=Msg->GetIntegerField(TEXT("xp"));
            Lapis=Msg->GetIntegerField(TEXT("lapis"));Lab=Msg->GetBoolField(TEXT("lab"));Free=Msg->GetBoolField(TEXT("free"));
            if(!Lab&&!GuideSeen && Guide<0)Guide=0;
            int i=0;
            for(auto& Row:Msg->GetArrayField(TEXT("offers"))){
                if(i==3)break;
                auto V=Row->AsObject();auto& Out=Offers[i++];Out=FChoice();
                V->TryGetStringField(TEXT("key"),Out.Key);V->TryGetStringField(TEXT("label"),Out.Label);
                Out.Cost=V->GetIntegerField(TEXT("cost"));Out.Allowed=V->GetBoolField(TEXT("allowed"));
            }
        }
        const TSharedPtr<FJsonObject>* E=nullptr;
        if(Msg->TryGetObjectField(TEXT("event"),E) && LastEvent!=(*E)->GetStringField(TEXT("id"))){
            LastEvent=(*E)->GetStringField(TEXT("id"));Item=(*E)->GetStringField(TEXT("item"));
            CastPart=-1;Blessing=false;Ask=-1;if(Guide>=0)GuideDone();
            (*E)->TryGetNumberField(TEXT("worn"),CastPart);
            (*E)->TryGetBoolField(TEXT("blessing"),Blessing);
            Results.Reset();Count++;
            for(auto& Row:(*E)->GetArrayField(TEXT("results"))){
                auto V=Row->AsObject();
                Results.Add(FChoice{V->GetStringField(TEXT("key")),V->GetStringField(TEXT("label"))});
            }
            Begin(Now,(*E)->GetBoolField(TEXT("discovered")),false);
        }
    }
    int Hit(FVector2D P)const{
        if(!Open||Scale<=0)return -1;
        auto V=(P-Origin)/Scale;
        if(Guide>=0 && V.X>=GuideX() && V.X<GuideX()+147 && V.Y>=117 && V.Y<=159){
            if(V.Y<143)return 14;
            return V.X>GuideX()+94?12:13;
        }
        if(Ask>=0){
            if(V.X>=198 && V.X<=296 && V.Y>=56 && V.Y<=73)return V.X<247?9:10;
            return 10;
        }
        if(V.X>=193 && V.X<=302 && V.Y>=16 && V.Y<73)return int((V.Y-16)/19);
        if(!Lab&&V.X>165&&V.X<210&&V.Y>=214&&V.Y<=226)return 11;
        if(V.Y>=215&&V.Y<=227){
            if(V.X<86 && V.X>3)return 3;
            if(V.X>=86 && V.X<164)return 4;
            if(V.X>=164 && V.X<=309 && Lab)return V.X<192?5:V.X<265?6:7;
        }
        if(V.X>=192 && V.X<305 && V.Y>=76 && V.Y<100)return 8;
        return -1;
    }
    void Pref(int Which){
        bool& B=Which==3?Still:Soft;B=!B;
        GConfig->SetBool(TEXT("Ritual"),Which==3?TEXT("ReduceMotion"):TEXT("ReduceFlash"),B,GGameUserSettingsIni);
        GConfig->Flush(false,GGameUserSettingsIni);
    }
};
inline FSession& Local(const UObject* Owner){
    static TWeakObjectPtr<const UObject> Player;
    static FSession R;
    if(Player.Get()!=Owner){Player=Owner;R=FSession();}
    return R;
}
inline FVector2D Cell(int I){
    if(I<2)return FVector2D(I?151:103,59);
    int K=I-2;
    return FVector2D(52+24*(K%9),K>=27?190:123+21*(K/9));
}
}
