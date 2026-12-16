#include "CrbHost.h"
#include "CrbVapor.h"
#include "CrbForecast.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Dom/JsonObject.h"

static TAutoConsoleVariable<int32> WeatherSelect(TEXT("crb.Weather"),0,TEXT("0 auto, 1 clear, 2 rain, 3 lightning, 4 snow, 5 hail, 6 sleet, 7 ice, 8 tornado, 9 hurricane, 10 flood, 11 surge"));
static TAutoConsoleVariable<int32> StormDamage(TEXT("crb.StormDamage"),0,TEXT("Enable persistent weather block edits in project dev worlds"));

static TAutoConsoleVariable<int32> TornadoRating(TEXT("crb.EF"),-1,TEXT("-1 automatic, 0 through 5 gust presets"));
static TAutoConsoleVariable<int32> HurricaneRating(TEXT("crb.Hurricane"),3,TEXT("Hurricane wind category 1 through 5"));
static TAutoConsoleVariable<int32> SeasonSelect(TEXT("crb.Season"),0,TEXT("0 auto, 1 spring, 2 summer, 3 autumn, 4 winter"));

static TAutoConsoleVariable<int32> SnowSelect(TEXT("crb.Snow"),0,TEXT("With weather 4 choose 0 seasonal, 1 powder, 2 wet, 3 refrozen crust"));

void ACrbHost::UpdateClimate(float Delta)
{
    if(auto* PC=GetWorld()->GetFirstPlayerController(); PC && PC->WasInputKeyJustPressed(EKeys::F9))
        WeatherSelect.AsVariable()->Set((WeatherSelect.GetValueOnGameThread()+1)%12,ECVF_SetByConsole);
    int Mode=ClimateTest?ClimateTest:WeatherSelect.GetValueOnGameThread();
    const double T=State.Tick*.05;
    const bool Jump=FMath::Abs(T-ClimateClock)>2;
    if(Jump){ClimateClock=T; NextImpact=NextFX=0;}
    else ClimateClock+=Delta*FMath::Clamp(1.+T-ClimateClock,0.,1.5);
    double Time=ClimateClock;
    // Repeatable moving pressure cells in world space. Game time is saved by the server.
    double X=State.Z-Time*2.6+WeatherSeed,Z=-State.X-Time*.93;
    double Front=FMath::PerlinNoise2D(FVector2D(X,Z)/410.);
    double Moisture=FMath::PerlinNoise2D(FVector2D(X,Z)/960.);
    double TileX=FMath::RoundToDouble(X/1800.),TileY=FMath::RoundToDouble(Z/1800.);
    double CoreX=X-1800*TileX, CoreY=Z-1800*TileY;
    // Neighbouring viewers share the same moving cell, intensity and lifecycle.
    double Seed=FMath::Abs(FMath::Sin(TileX*17.3+TileY*31.7+WeatherSeed*.217));
    double LocalAge=FMath::Fmod(Time+Seed*814.,180.);
    double Track=FMath::SmoothStep(0.,9.,LocalAge)*(1.-FMath::SmoothStep(157.,180.,LocalAge));
    double LocalFront=Track*FMath::Exp(-FMath::Sqrt(CoreX*CoreX+CoreY*CoreY)/170.);


    double R=FMath::Sqrt(CoreX*CoreX+CoreY*CoreY);
    int Season=SeasonSelect.GetValueOnGameThread();
    double Seasonal=Season?FMath::Sin((Season-1)*PI*.5):FMath::Sin(Time*2*PI/(1200.*28));
    double Temp=AirTemp-6+16*Seasonal+3*FMath::Sin(Time*2*PI/1200.);
    int SnowStyle=SnowTest?SnowTest:SnowSelect.GetValueOnGameThread();
    if(Mode==4) Temp=SnowStyle==1?-13.:SnowStyle==2?.45:SnowStyle==3?-3.:FMath::Min(Temp,-1.);
    if(Mode==7) Temp=-2.5;
    if(Mode==1) Temp=FMath::Max(Temp,8.);
    const auto Forecast=CrbForecast::At(WeatherSeed,State.Tick);
    const double Clearing=Mode?(Mode==1?1.:0.):Forecast.Clear*(1.-State.Rain);
    const double LocalStorm=FMath::Clamp(.14+Front*.95+Moisture*.44,0.,1.);
    const double Basin=FMath::Clamp(.54+.21*Front+.12*Moisture, .42,.76);
    Storm=FMath::Max(State.Rain*.66,(1.-Clearing)*FMath::Lerp(
        FMath::Max(LocalStorm,LocalFront*.91),Basin,Forecast.Wet));
    if(CloudMid)CloudMid->SetVectorParameterValue(TEXT("Clearing"),FLinearColor(Clearing,0,0));
    if(!Mode){
        if(Storm>.74 && R<340 && Temp>22 && Seed>.79) WeatherMode=9;
        else if(Storm>.64 && R<230 && Temp>6 && Seed>.53 && LocalAge<157.) WeatherMode=8;
        else if(Storm<.34) WeatherMode=1;
        else if(Temp<-2 || (Temp<1 && Moisture<-.05)) WeatherMode=4;
        else if(Temp<0) WeatherMode=7;
        else if(Temp<2) WeatherMode=6;

        else WeatherMode=Storm>.94?10:Storm>.85?5:Storm>.68?3:2;
    }else{
        WeatherMode=Mode;
        Storm=Mode==1?0:Mode==11?.42f:Mode==2||Mode==4?.6f:1;
    }
    if(LastMode!=WeatherMode || StormStart>Time){
        StormStart=Time;LastMode=WeatherMode;
        StormX=State.X;StormZ=State.Z+(WeatherMode==8?80.:36.);StormFloor=State.Y;
    }
    double Age=Mode?FMath::Fmod(Time-StormStart,180.):LocalAge;
    if(ClimateTest==8 && GradeTest>=0){
        const double SampleTimes[]={8.,57.,108.};
        Age=SampleTimes[GradeTest/6];
    }
    double Heading=.7+.25*Moisture;
    Breeze=3+Storm*Storm*14; Funnel=0; PeakWind=0;
    if(WeatherMode==8||WeatherMode==9){
        if(Mode){
            CoreX=State.Z-StormZ+(WeatherMode==8?23.:7.)*FMath::Sin(Age*2*PI/360.);
            CoreY=StormX-State.X+(WeatherMode==8?22.*FMath::Sin(Age*2*PI/180.-.9):12.*FMath::Sin(Age*2*PI/180.));
            if(WeatherMode==9) CoreX+=48*FMath::Sin(Age*2*PI/90.);
            R=FMath::Sqrt(CoreX*CoreX+CoreY*CoreY);
        }
        Heading=FMath::Atan2(CoreY,CoreX)+1.92;
    }
    // A world-anchored weather cell drives the material and the local
    // precipitation field. Condensation requires both moisture and lift.
    auto& CellModel=CloudCell;
    CellModel.Center=FVector2D(State.X+CoreY,State.Z-CoreX);
    FIntPoint GroundKey(FMath::FloorToInt(CellModel.Center.X),FMath::FloorToInt(CellModel.Center.Y));
    if(const int* Base=ExposedGround.Find(GroundKey)) StormFloor=*Base*.125;
    CellModel.Ground=StormFloor;
    CellModel.Base=CloudBase;
    CellModel.Radius=WeatherMode==9?310.:WeatherMode==8?236.:360.;
    CellModel.Moisture=FMath::Clamp((Mode?double(Storm):(1.-Clearing)*(.28+Moisture*.45+State.Rain*.44+LocalFront*.72+.37*Forecast.Wet)),0.,1.);
    if(WeatherMode==8||WeatherMode==9)CellModel.Moisture=FMath::Max(CellModel.Moisture,.87);
    CellModel.Updraft=FMath::SmoothStep(.46,.86,CellModel.Moisture)*FMath::SmoothStep(0.,8.,Age)*(1.-FMath::SmoothStep(151.,178.,Age));
    CellModel.Rotation=(WeatherMode==8 && CloudBase>StormFloor+10)?CellModel.Updraft:0.;
    if(WeatherMode!=8 && WeatherMode!=9){
        // Drifting local banks wrap on a smaller lattice than severe cells.
        double DX=Mode?0.:X-480.*FMath::RoundToDouble(X/480.);
        double DZ=Mode?0.:Z-480.*FMath::RoundToDouble(Z/480.);
        CellModel.Center=FVector2D(State.X+DZ,State.Z-DX);
        CoreX=DX;CoreY=DZ;
        if(!Mode)Storm*=FMath::Lerp(FMath::Exp(-(DX*DX+DZ*DZ)/129600.),1.,Forecast.Wet*.92);
    }
    if(WeatherMode==9){
        static constexpr double Winds[]={38,46,54,64,76};
        PeakWind=Winds[FMath::Clamp(HurricaneRating.GetValueOnGameThread(),1,5)-1];
        double Wall=FMath::Pow(FMath::Min(1.,R/32.),2.)*FMath::Exp(-FMath::Max(0.,R-32.)/135.);
        double Band=.5+.5*FMath::Sin(4*Heading+R*.18+Time*.31);
        Storm=FMath::Clamp(Wall+.26*Band*FMath::Min(1.,R/48.),0.,1.);
        Breeze=3+(PeakWind-3)*Wall;
    }
    if(WeatherMode==8){
        static constexpr double GustMPH[]={75,98,123,150,183,215};
        int Grade=GradeTest>=0?GradeTest%6:TornadoRating.GetValueOnGameThread();
        StormGrade=Grade<0?FMath::Clamp(int(Seed*12.)%6,0,5):FMath::Clamp(Grade,0,5);
        // Condensation lowers in pulses. The visible tip can retract
        // even while the rotating updraft continues moving.
        double Lower=.32*FMath::SmoothStep(8.,31.,Age)-.11*FMath::SmoothStep(31.,40.,Age)
            +.42*FMath::SmoothStep(40.,64.,Age)-.13*FMath::SmoothStep(64.,72.,Age)
            +.5*FMath::SmoothStep(72.,96.,Age);
        Funnel=CellModel.Rotation*Lower*(1.-FMath::SmoothStep(126.,158.,Age));
        PeakWind=GustMPH[StormGrade]*.44704;
        double Radius=4.+StormGrade*2.4;
        Breeze=6+(PeakWind-6)*Funnel*FMath::Min(R/Radius,Radius/FMath::Max(R,.01));
        Storm=(.6+.4*Funnel)*FMath::Clamp(1.23-R/300.,.24,1.);
    }
    EyeOffset=(CellModel.Center.Y-Coords.AZ)/72.;
    if(CloudBounds && CloudMid){
        bool Visible=CloudBase>-1000;
        CloudBounds->SetVisibility(Visible);
        if(Visible){
            // The horizontal bounds track the streamed origin. The density
            // samples and vertical bounds remain fixed in world coordinates.
            double Bottom=FMath::Min(StormFloor-10.,CloudBase-30.);
            double Top=CloudBase+80.;
            CloudBounds->SetWorldLocation(Coords.ToUE(Coords.AX,(Bottom+Top)*.5,Coords.AZ));
            CloudBounds->SetWorldScale3D(FVector(3900.,3900.,Top-Bottom));
            CloudMid->SetVectorParameterValue(TEXT("Deck"),FLinearColor(CloudBase-StormFloor,Coords.AY-StormFloor,CellModel.Radius,CellModel.Moisture));
        }
    }
    if(CloudMid)CloudMid->SetVectorParameterValue(TEXT("CloudTrack"),FLinearColor(
        Coords.AZ-Time*2.6+WeatherSeed, -Coords.AX-Time*.93,(Coords.AX-CellModel.Center.X)/72.));
    // Use bounded wind oscillations for particles so a direction change
    // does not multiply an instantaneous gust by the age of the world.
    double PathX=Time*2.6+3.*FMath::Sin(Time*.39);
    double PathY=Time*.93+2.*FMath::Cos(Time*.41);
    World.Waves.rain=WeatherMode==1||WeatherMode==11||WeatherMode==4?0.:Storm;
    WindX=Breeze*FMath::Cos(Heading); WindY=Breeze*FMath::Sin(Heading);
    SkyCycle.update(Storm,CellModel.Moisture,Delta,Jump);
    // Each world owns its field and GPU resource.
    if(CloudMid && CloudBase>-1000){
        constexpr int W=CrbAir::Field::W,H=W*CrbAir::Field::H;
        if(!VaporAtlas){
            auto* Map=UTexture2D::CreateTransient(W,H,PF_B8G8R8A8);
            if(Map){
                Map->SRGB=true;Map->Filter=TF_Bilinear;Map->NeverStream=true;
                Map->AddressX=TA_Clamp;Map->AddressY=TA_Clamp;
                Map->UpdateResource();
                VaporAtlas=Map;
                CloudMid->SetTextureParameterValue(TEXT("VaporMap"),Map);
            }
        }
        if(VaporAtlas && AirGrid.advance(Time,FMath::RoundToInt(State.Z/16.),FMath::RoundToInt(-State.X/16.),
            WindX,WindY,CellModel.Center.Y,-CellModel.Center.X,CellModel.Moisture,CellModel.Rotation)){
            auto* Pixels=new FColor[W*H];
            for(int I=0;I<W*H;I++){
                auto& Q=AirGrid.cells[I];
                Pixels[I]=FLinearColor(Q.cloud*1.25f,Q.vapor,.5f+Q.lift*.055f,FMath::Min(1.f,Q.previous*1.25f)).ToFColorSRGB();
            }
            VaporAtlas->UpdateTextureRegions(0,1,new FUpdateTextureRegion2D(0,0,0,0,W,H),W*4,4,reinterpret_cast<uint8*>(Pixels),
                [](uint8* Data,const FUpdateTextureRegion2D* Regions){delete[] reinterpret_cast<FColor*>(Data);delete Regions;});
        }
        CloudMid->SetVectorParameterValue(TEXT("Grid"),FLinearColor(Coords.AZ-AirGrid.cx*16.,-Coords.AX-AirGrid.cy*16.,VaporAtlas?1.+FMath::Clamp((Time-AirGrid.updated)/.16,0.,1.):0.));
    }
    Tide=.16*FMath::Sin(Time*2*PI/44700.)+(WeatherMode==9?.35*Storm:0.);
    Surge=WeatherMode==11?2.5:WeatherMode==9?Storm*.85:0.;
    double Beat=FMath::Fmod(Time,6.7);
    Flash=(GradeTest<0) && (WeatherMode==3||WeatherMode==8||WeatherMode==9) && (Beat<.09||(Beat>.18&&Beat<.32))?Storm:0;
    if(Time>=NextImpact && WeatherMode!=11 && !ClimateTest && (WeatherMode>1 || StormDamage.GetValueOnGameThread()==1)){
        NextImpact=Time+.8;
        auto Args=MakeShared<FJsonObject>();
        Args->SetNumberField(TEXT("mode"),WeatherMode);
        Args->SetNumberField(TEXT("x"),-WindY);
        Args->SetNumberField(TEXT("z"),WindX);
        Args->SetNumberField(TEXT("rain"),WeatherMode==1?0:Storm);
        Args->SetNumberField(TEXT("temp"),Temp);
        Args->SetNumberField(TEXT("centerX"),State.X+CoreY);
        Args->SetNumberField(TEXT("centerZ"),State.Z-CoreX);
        Args->SetNumberField(TEXT("peak"),PeakWind*Funnel);
        Args->SetNumberField(TEXT("grade"),StormGrade);
        Args->SetBoolField(TEXT("damage"),StormDamage.GetValueOnGameThread()==1);
        SendCommand(TEXT("climate.apply"),Args);
    }
    if(!WeatherFX || Time<NextFX) return;
    double Step=FMath::Clamp(Time-NextFX+.033,.001,.1);
    NextFX=Time+.033;
    TArray<FVector> P,N; TArray<int32> Ind; TArray<FVector2D> UV; TArray<FLinearColor> C;
    FVector Eye=EyeLocationUE(),Right=ViewRotation().RotateVector(FVector::RightVector),Up=FVector::UpVector;
    auto Quad=[&](FVector Center,FVector W,FVector H,FLinearColor Color){
        int A=P.Num();P.Append({Center-W-H,Center+W-H,Center+W+H,Center-W+H});
        Ind.Append({A,A+1,A+2,A,A+2,A+3});
        UV.Append({FVector2D(0,0),FVector2D(1,0),FVector2D(1,1),FVector2D(0,1)});
        for(int I=0;I<4;I++){C.Add(Color);N.Add(Up);}
    };
    FRandomStream Rand(561);
    if(WeatherMode>1 && WeatherMode!=11 && State.EyeSky>=13){
        bool Snow=WeatherMode==4, Pellet=WeatherMode==5||WeatherMode==6;
        auto Wrap=[](double A){return A-18.*FMath::FloorToDouble(A/18.+.5);};
        for(int I=0;I<1700*Storm;I++){
            double Phase=Rand.FRand()*6.28, Size=.48+.74*Rand.FRand();
            double Powder=FMath::Clamp((-Temp-1.)/9.,0.,1.);
            double Speed=Snow?(1.45-.98*Powder)+Size*.62:Pellet?12+Size*3:6+Size*2.2;
            double Drift=Snow?.18:.32;
            FVector D(Wrap(Rand.FRand()*18+PathX*Drift-State.Z),Wrap(Rand.FRand()*18+PathY*Drift+State.X),Wrap(Rand.FRand()*18-Time*Speed-State.Y));
            if(Snow) D+=FVector(.39*FMath::Sin(Phase+Time*1.8),.33*FMath::Cos(Phase+Time*1.4),.13*FMath::Sin(Time*3+Phase));
            FVector Axis(-WindX*Drift,-WindY*Drift,Speed);
            FVector At=Eye+D*100;
            FIntPoint Key(FMath::FloorToInt(State.X-D.Y),FMath::FloorToInt(State.Z+D.X));
            if(auto* Floor=ExposedGround.Find(Key)){
                double Dist=State.Y+State.Eye+D.Z-*Floor*.125;
                if(Dist<0) continue;
                if(!Snow && Dist<.22){
                    Quad(At,Right*2.1,Up*3.4,FLinearColor(.73f,.84f,1,.53f));
                    continue;
                }
            }
            if(D.SizeSquared()<.16) continue;
            Quad(At,Right*((Snow?2.25-1.25*Powder:Pellet?1.9:.56)*Size),Snow||Pellet?Up*((Snow?2.45-1.36*Powder:1.95)*Size):Axis*(.83*Size),FLinearColor(.78f,.89f,1,Snow?.82f:Pellet?.7f:.33f));
        }
    }
    // The full condensation column and wall cloud are part of the sky shader.
    // Keep only airborne debris close to terrain in the local geometry pass.
    double Formation=CellModel.Rotation;
    double Elevation=State.Y+State.Eye-StormFloor;
    if(CloudMid) CloudMid->SetVectorParameterValue(TEXT("Cyclone"),FLinearColor(Formation,StormGrade,Elevation));
    if(WeatherMode==8 && Funnel>.965){
        FVector Base=Eye+FVector(-CoreX,-CoreY,-Elevation)*100.;
        double Width=1.+.42*StormGrade;
        for(int I=0;I<245;I++){
            double AgeDust=FMath::Frac(Time*.49+Rand.FRand());
            double Angle=Rand.FRand()*6.283+Time*(1.4+.14*StormGrade);
            double Radius=(150+230*Rand.FRand())*Width*(.56+AgeDust*.55);
            FVector Dust(Radius*FMath::Cos(Angle),Radius*FMath::Sin(Angle),AgeDust*AgeDust*516*Width);
            float Opacity=.105f*(1.-AgeDust)*FMath::SmoothStep(.965,1.,double(Funnel));
            Quad(Base+Dust,Right*132,Up*113,FLinearColor(.115f,.093f,.071f,Opacity));
            if(I%3==0) Quad(Base+Dust,Right*8,Up*4,FLinearColor(.043f,.035f,.027f,Opacity*4));
        }
    }
    if(Flash>0){
        FVector Prev=Eye+FVector(3600,0,6200);
        for(int I=1;I<=22;I++){
            FVector Next=Prev+FVector(Rand.FRandRange(-160,160),Rand.FRandRange(-175,175),-300);
            Quad((Prev+Next)*.5,Right*16,(Next-Prev)*.89,FLinearColor(1,1,1,1));
            if(I%5==0){
                FVector Node=Next;
                for(int K=0;K<5;K++){
                    FVector Tip=Node+FVector(50,(I%2?1:-1)*Rand.FRandRange(45,180),Rand.FRandRange(-180,-65));
                    Quad((Node+Tip)*.5,Right*8,(Tip-Node)*.82,FLinearColor(.74f,.82f,1,.89f));
                    Node=Tip;
                }
            }
            Prev=Next;
        }
    }
    for(const auto& Body:World.WaterBodies){
        double X0=(Body.x0+Body.x1)*.5,Z0=(Body.z0+Body.z1)*.5;
        auto* Cell=World.Waves.get(FMath::RoundToInt(X0*4),FMath::RoundToInt(Z0*4));
        if(!Cell||Body.y0>Cell->level+.13||Body.y1<Cell->level) continue;
        double Energy=FMath::Min(1.,FMath::Sqrt(Body.vx*Body.vx+Body.vz*Body.vz)*.17+FMath::Abs(Body.vy)*.25);
        if(Energy<.055) continue;
        Rand.Initialize(int(Time*2000)+Spray.Num());
        for(int I=0;I<Energy*9 && Spray.Num()<420;I++){
            double A=Rand.FRand()*6.283,Radius=.45*(Body.x1-Body.x0);
            FVector Radial(FMath::Cos(A),0,FMath::Sin(A));
            FVector Start=FVector(X0,Cell->level+Cell->height,Z0)+Radius*Radial;
            FVector Vel=Radial*(.32+Energy*Rand.FRand()*2.35)+FVector(.15*Body.vx,.83+Energy*Rand.FRand()*3.5,.15*Body.vz);
            Spray.Add(FWaterDrop{Start,Vel,Cell->level,0,.55+Rand.FRand()*1.6});
        }
    }
    for(int I=Spray.Num()-1;I>=0;I--){
        auto& Drop=Spray[I];
        Drop.Age+=Step;
        Drop.Vel.Y-=CrbWater::Gravity*Step;
        Drop.Pos+=Drop.Vel*Step;
        auto* Cell=World.Waves.get(FMath::RoundToInt(Drop.Pos.X*4),FMath::RoundToInt(Drop.Pos.Z*4));
        if(Drop.Age>1.3 || (Drop.Vel.Y<0 && Drop.Pos.Y<Drop.Floor)){
            if(Cell && FMath::Abs(Drop.Floor-Cell->level)<.3){
                Cell->velocity=FMath::Max(-.8,Cell->velocity-.047*Drop.Span);
                Cell->foam=FMath::Min(1.,Cell->foam+.095);
            }
            Spray.RemoveAtSwap(I);continue;
        }
        Quad(Coords.ToUE(Drop.Pos.X,Drop.Pos.Y,Drop.Pos.Z),Right*Drop.Span,Up*(Drop.Span+.48*FMath::Abs(Drop.Vel.Y)),FLinearColor(.71f,.91f,1,.73f));
    }
    if(P.Num()) WeatherFX->CreateMeshSection_LinearColor(0,P,Ind,N,UV,C,TArray<FProcMeshTangent>(),false,false);
    else if(WeatherFX->GetNumSections()) WeatherFX->ClearAllMeshSections();

    if(Time<SurfaceTime+.2 && Time>=SurfaceTime)return;
    double Dt=FMath::Clamp(Time-SurfaceTime,0.,.5);SurfaceTime=Time;
    P.Reset();N.Reset();Ind.Reset();UV.Reset();C.Reset();
    if(Deposits.Num()>96000){
        for(auto It=Deposits.CreateIterator();It;++It)
            if(FMath::Abs(It.Key().X-State.X)>156||FMath::Abs(It.Key().Y-State.Z)>156)It.RemoveCurrent();
    }
    // Previously observed columns keep thawing even when the exposure
    // window changes or a short-lived obstacle obscures the height sample.
    if(Temp>0)for(auto& Pair:Deposits){
        if(ExposedGround.Contains(Pair.Key))continue;
        double Loss=FMath::Min(Pair.Value.Ice,Dt*.00042*Temp);
        double Melt=FMath::Min(Pair.Value.Snow,Dt*.0007*Temp);
        Pair.Value.Ice-=Loss;
        Pair.Value.Snow-=Melt;
        Pair.Value.Water=FMath::Clamp(Pair.Value.Water+Loss+.18*Melt-.00038*Dt,0.,.075);
    }
    for(auto& Pair:ExposedGround){
        auto Key=Pair.Key;
        auto& Amount=Deposits.FindOrAdd(Key);
        double Noise=.5+.5*FMath::PerlinNoise2D(FVector2D(Key.X*.31,Key.Y*.31));
        double Distance=(FVector2D(Key.X,Key.Y)-CellModel.Center).SizeSquared();
        double Coverage=FMath::Exp(-Distance/(CellModel.Radius*CellModel.Radius));
        double Wet=World.Waves.rain*Coverage;
        // Accelerated rates, expressed as metres per simulation second.
        double Powder=FMath::Clamp((-Temp-1.)/9.,0.,1.);
        double Snowfall=WeatherMode==4?Dt*Coverage*(.0038+.004*Powder)*(.6+Noise):0.;
        double Warm=FMath::Max(0.,Temp);
        double Melt=FMath::Min(Amount.Snow,Dt*.0007*Warm);
        double Thaw=FMath::Min(Amount.Ice,Dt*.00042*Warm);
        double Slush=Snowfall*(Temp>-.8?.36:SnowStyle==3?.24:0.);
        double Supply=Amount.Water+Melt*.18+Thaw+Slush+Dt*Wet*(WeatherMode==10?.009:.0024);
        double Freeze=FMath::Min(Supply,Dt*.0013*FMath::Max(0.,-Temp));
        Amount.Snow=FMath::Clamp(Amount.Snow+Snowfall-Slush-Melt,0.,1.42);
        Amount.Ice=FMath::Clamp(Amount.Ice+Freeze-Thaw,0.,.035);
        Amount.Water=FMath::Clamp(Supply-Freeze-Dt*.00038,0.,.075);
        double DX=Key.X+.5-State.X,DZ=Key.Y+.5-State.Z;
        if(Amount.Snow>.001 && DX*DX+DZ*DZ<.52 && FMath::Abs(State.Y-Pair.Value*.125)<.45)
            {
                // Compress the track and push loose snow into its two banks.
                double Loose=Amount.Snow*FMath::Max(0.,.58-Amount.Compaction)*.28;
                for(int Dir:{-1,1})if(auto* Side=Deposits.Find(Key+FIntPoint(Dir,0))){
                    double Share=FMath::Min(.5*Loose,FMath::Max(0.,1.42-Side->Snow));
                    Side->Snow+=Share;Amount.Snow-=Share;
                }
                Amount.Compaction=.58;
            }
        else Amount.Compaction=FMath::Max(0.,Amount.Compaction-Snowfall*9);
        SnowPeak=FMath::Max(SnowPeak,float(Amount.Snow));RainPeak=FMath::Max(RainPeak,float(Amount.Water));
    }
    // Relax steep piles downhill without creating snow. Free liquid
    // takes the same path with a lower threshold and fills hollows.
    for(auto& Entry:ExposedGround){
        auto& Src=Deposits.FindChecked(Entry.Key);
        if(Src.Snow<.002 && Src.Water<.001)continue;
        FIntPoint Down=Entry.Key;
        double Low=Entry.Value*.125+Src.Snow+Src.Water;
        for(FIntPoint Offset:{FIntPoint(1,0),FIntPoint(-1,0),FIntPoint(0,1),FIntPoint(0,-1)}){
            FIntPoint K=Entry.Key+Offset;
            if(auto* Base=ExposedGround.Find(K)){
                auto& Neighbor=Deposits.FindChecked(K);
                double Surface=*Base*.125+Neighbor.Snow+Neighbor.Water;
                if(Surface<Low){Low=Surface;Down=K;}
            }
        }
        if(Down!=Entry.Key){
            auto& Dest=Deposits.FindChecked(Down);
            double Diff=Entry.Value*.125+Src.Snow+Src.Water-Low;
            double Slide=FMath::Min3(Src.Snow,FMath::Max(0.,1.42-Dest.Snow),FMath::Max(0.,Diff-.48)*.18);
            Src.Snow-=Slide;Dest.Snow+=Slide;
            double Flow=FMath::Min3(Src.Water,FMath::Max(0.,.075-Dest.Water),FMath::Max(0.,Diff-.002)*.22);
            Src.Water-=Flow;Dest.Water+=Flow;
        }
    }
    for(auto& Entry:Deposits)Entry.Value.Pack();
    const FIntPoint Feet(FMath::FloorToInt(State.X),FMath::FloorToInt(State.Z));
    double Contact=0;
    if(const int* Bed=ExposedGround.Find(Feet)){
        auto& Pack=Deposits.FindChecked(Feet);
        if(FMath::Abs(State.Y-*Bed*.125)<.45) Contact=Pack.Depth()+Pack.Compaction*Pack.Snow*.43;
    }
    if(Contact>.025 || LastSnowContact>.025){
        auto Args=MakeShared<FJsonObject>();Args->SetNumberField(TEXT("depth"),Contact);
        SendCommand(TEXT("snow.contact"),Args);
    }
    LastSnowContact=Contact;
    if(DepositMid)DepositMid->SetScalarParameterValue(TEXT("RangeM"),TerrainRadius*16.f+8.f);
    int Slice=GroundPhase++%6;
    for(int Pass=0;Pass<2;Pass++){
    P.Reset();N.Reset();Ind.Reset();UV.Reset();C.Reset();
    // One indexed surface per exposed elevation. Neighbouring columns
    // share vertices, including at negative world coordinates.
    TMap<FIntVector,int32> Grid;
    auto Vertex=[&](int GX,int GZ,int Floor){
        FIntVector Id(GX,GZ,Floor);
        if(auto* Found=Grid.Find(Id)) return *Found;
        double X=GX*.25,Z=GZ*.25;
        int X0=FMath::FloorToInt(X-.5),Z0=FMath::FloorToInt(Z-.5);
        double Snow=0,Water=0,Ice=0,Support=0,Physical=0;
        for(int K=0;K<4;K++){
            FIntPoint Key(X0+(K&1),Z0+(K>>1));
            const int* H=ExposedGround.Find(Key);
            const auto* D=Deposits.Find(Key);
            if(!H||!D || FMath::Abs(*H*.125-Floor)>.99)continue;
            double W=(1.-FMath::Abs(X-Key.X-.5))*(1.-FMath::Abs(Z-Key.Y-.5));
            Support+=W; Snow+=W*D->Depth();Water+=W*D->Water;Ice+=W*D->Ice;
            Physical=FMath::Max(Physical,*H*.125-Floor);
        }
        FVector2D Location(X,Z);
        double Drift=FMath::PerlinNoise2D(Location*.76)+.28*FMath::PerlinNoise2D(Location*2.35);
        double Edge=FMath::SmoothStep(.22,1.,Support);
        double Fluff=FMath::Clamp((-Temp-1.)/9.,0.,1.);
        double Height=Physical+Edge*Snow*(1.+(.23+.57*Fluff)*Drift);
        double Film=FMath::Max(0.,Water-.012*(1.+Drift));
        int Index=P.Num();
        P.Add(Coords.ToUE(X,Floor+.009+Ice+FMath::Max(Height,Film),Z));
        UV.Add(Location);
        N.Add(Up);
        float Light=(.28f+.72f*FMath::Clamp(float(State.EyeSky)/15.f,.04f,1.f))*(1-.44f*Storm);
        C.Add(FLinearColor(FMath::Min(1.,Height*5),FMath::Min(1.,Film*4),Light,FMath::Clamp(Ice*145.,0.,1.)));
        Grid.Add(Id,Index);return Index;
    };
    for(auto& Pair:ExposedGround){
        auto Key=Pair.Key;
        int Ring=FMath::Max(FMath::Abs(Key.X-Feet.X),FMath::Abs(Key.Y-Feet.Y));
        if(Pass==0?Ring>15:(Ring<=15 || ((Key.X>>4)%6+6)%6!=Slice))continue;
        int Floor=FMath::FloorToInt(Pair.Value*.125);
        const auto& Amount=Deposits.FindChecked(Key);
        if(Pair.Value==Floor*8 && Amount.Snow<.0001 && Amount.Water<.0001 && Amount.Ice<.0001)continue;
        int Stride=Pass?4:1;
        for(int J=0;J<4;J+=Stride)for(int I=0;I<4;I+=Stride){
            int GX=Key.X*4+I,GZ=Key.Y*4+J;
            int A=Vertex(GX,GZ,Floor),B=Vertex(GX+Stride,GZ,Floor),D=Vertex(GX,GZ+Stride,Floor),E=Vertex(GX+Stride,GZ+Stride,Floor);
            Ind.Append({A,B,E,A,E,D});
        }
    }
    int Section=Pass?Slice+1:0;
    if(P.Num())GroundFX->CreateMeshSection_LinearColor(Section,P,Ind,N,UV,C,TArray<FProcMeshTangent>(),false,false);
    else if(GroundFX->GetNumSections()>Section)GroundFX->ClearMeshSection(Section);
    }
}
