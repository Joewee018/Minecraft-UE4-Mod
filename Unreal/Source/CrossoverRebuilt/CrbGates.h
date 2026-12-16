#pragma once
#include "CrbHost.h"
#include "Components/PostProcessComponent.h"
#include "Misc/Crc.h"
#include "ProceduralMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"

// Only the Minecraft snapshot creates an aperture. These non-colliding
// components are presentation, and never initiate dimension changes.
struct FCrbGates {
    struct Effect {
        int Kind=0;
        FVector Beam=FVector::ZeroVector;
        bool Plinth=false;
        double Phase=0.,NextFrame=0.;
        FVector Anchor=FVector::ZeroVector;
        double Width=0,Height=0,Age=0;
        bool Seen=false,Settled=false;
        int32 RealmGeneration=0;
        bool RealmVisible=false;
        FVector RealmOrigin=FVector::ZeroVector;
        FVector Gaze=FVector::UpVector;
        TWeakObjectPtr<UProceduralMeshComponent> Mesh;
        TWeakObjectPtr<UMaterialInstanceDynamic> Material;
        TWeakObjectPtr<UPointLightComponent> Lamp;
        TArray<FVector> Trail;
        FVector Prior=FVector::ZeroVector;
        float Fraction=1.f;
        void Release(){
            if(Mesh.IsValid())Mesh->DestroyComponent();
            if(Lamp.IsValid())Lamp->DestroyComponent();
        }
    };
    TMap<FString,Effect> Active;
    // The outbound effect can be cancelled by walking away. Only the bridge
    // confirming the new dimension commits to the full traversal.
    TWeakObjectPtr<UMaterialInstanceDynamic> Passage;
    FLinearColor Attunement=FLinearColor::Black;
    FLinearColor TravelColor=FLinearColor::Black;
    double TravelTime=10.,Charge=0.,Recent=0.;
    int Route=0;
    static FLinearColor Equipment(const FCrbState& S){
        FLinearColor Sum(0,0,0,0);
        float Weight=0;
        for(int SlotIndex=8;SlotIndex<=13;++SlotIndex){
            const int I=SlotIndex==8?S.Selected:SlotIndex;
            if(!S.Slots.IsValidIndex(I))continue;
            const FString& Id=S.Slots[I].Id;
            if(Id.IsEmpty() || Id==TEXT("minecraft:air"))continue;
            FLinearColor Hue;
            if(Id.Contains(TEXT("netherite")) || Id.Contains(TEXT("obsidian")))Hue={.83f,.035f,.19f};
            else if(Id.Contains(TEXT("gold")) || Id.Contains(TEXT("glowstone")))Hue={1.f,.54f,.045f};
            else if(Id.Contains(TEXT("diamond")) || Id.Contains(TEXT("ice")) || Id.Contains(TEXT("water")))Hue={.04f,.78f,1.f};
            else if(Id.Contains(TEXT("ender")) || Id.Contains(TEXT("emerald")))Hue={.06f,1.f,.52f};
            else if(Id.Contains(TEXT("lava")) || Id.Contains(TEXT("fire")) || Id.Contains(TEXT("flint")) || Id.Contains(TEXT("blaze")))Hue={1.f,.16f,.014f};
            else if(Id.Contains(TEXT("iron")) || Id.Contains(TEXT("chainmail")))Hue={.58f,.69f,1.f};
            else Hue=FLinearColor::MakeFromHSV8(uint8(FCrc::StrCrc32(*Id)&255),180,255);
            const float W=SlotIndex==8?2.f:SlotIndex==9?1.25f:.72f;
            Sum+=Hue*W; Weight+=W;
        }
        if(Weight>0)Sum=Sum*(1.f/Weight);
        Sum.A=FMath::Min(1.f,Weight*.18f);
        return Sum;
    }
    static double Distance(const Effect& E,const FCrbState& S){
        FVector D=(FVector(S.X,S.Y+.86,S.Z)-E.Anchor).GetAbs();
        if(E.Kind==3)return FVector(FMath::Max(0.,D.X-E.Width*.5),FMath::Max(0.,D.Y-.86),FMath::Max(0.,D.Z-E.Height*.5)).Size();
        if(E.Kind==2)Swap(D.X,D.Z);
        return FVector(FMath::Max(0.,D.X-E.Width*.5),FMath::Max(0.,D.Y-E.Height*.5),D.Z).Size();
    }
    void Cross(const FCrbState& Before,const FCrbState& After){
        if(!Before.bValid || Before.bDead || After.bDead || Before.Dimension==After.Dimension)return;
        int Kind=(Before.Dimension==TEXT("minecraft:the_end") || After.Dimension==TEXT("minecraft:the_end"))?3:1;
        if(Kind==1 && Before.Dimension!=TEXT("minecraft:the_nether") && After.Dimension!=TEXT("minecraft:the_nether"))return;
        bool Close=Route==Kind && Recent>0;
        for(const auto& Entry:Active){
            const auto& E=Entry.Value;
            if((Kind==3?E.Kind==3:E.Kind<=2) && Distance(E,Before)<1.65)Close=true;
        }
        if(!Close)return;
        Route=Kind; TravelTime=0.; TravelColor=Equipment(Before);Charge=Recent=0.;
    }
    void Advance(ACrbHost* H,UPostProcessComponent* Post,float Delta){
        const auto& S=H->GetState();
        const double Dt=FMath::Min(.08,double(Delta));
        TravelTime+=Dt;Recent=FMath::Max(0.,Recent-Dt);
        double Nearest=2.; int Candidate=0;
        for(const auto& Entry:Active){
            const auto& E=Entry.Value;
            if(E.Kind>3)continue;
            const double D=Distance(E,S);
            if(D<Nearest){Nearest=D;Candidate=E.Kind==3?3:1;}
        }
        if(S.bDead){Charge=Recent=0.;TravelTime=10.;}
        if(TravelTime<5.6 && (H->IsMenuOpen() || S.HurtTime>0))TravelTime=10.;
        const bool Crossing=TravelTime<5.6;
        if(!Crossing && !S.bDead){
            if(Candidate && Nearest<1.35){Route=Candidate;Recent=1.2;}
            const double Target=Candidate?1.-FMath::SmoothStep(.16,.86,Nearest):0.;
            Charge=FMath::Lerp(Charge,Target,1.-FMath::Exp(-Dt*(Target>Charge?3.6:8.)));
        }
        const bool Show=Crossing || Charge>.005;
        if(Show && !Passage.IsValid()){
            auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crb/M_CrbPassage.M_CrbPassage"));
            if(!Base)return;
            Passage=UMaterialInstanceDynamic::Create(Base,H);
            Post->Settings.WeightedBlendables.Array.Add(FWeightedBlendable(1.f,Passage.Get()));
        }
        if(!Passage.IsValid())return;
        for(auto& Blend:Post->Settings.WeightedBlendables.Array)
            if(Blend.Object.Get()==Passage.Get())Blend.Weight=Show?1.f:0.f;
        if(Show){
            if(Crossing){
                auto* Texture=H->Textures.Get(S.PlayerSkin);
                if(Texture)Passage->SetTextureParameterValue(TEXT("TravelerSkin"),Texture);
                Passage->SetVectorParameterValue(TEXT("Costume"),FLinearColor(Texture?1.f:0.f,S.bSlimSkin?1.f:0.f,0.f));
            }
            Passage->SetVectorParameterValue(TEXT("Journey"),FLinearColor(Route,TravelTime,Charge));
            Passage->SetVectorParameterValue(TEXT("Resonance"),Crossing?TravelColor:Attunement);
        }
    }

    static TMap<ACrbHost*,FCrbGates>& Hosts(){static TMap<ACrbHost*,FCrbGates> All;return All;}
    static FCrbGates& For(ACrbHost* H){return Hosts().FindOrAdd(H);}
    static void Reset(ACrbHost* H){
        if(auto* Found=Hosts().Find(H)){
            for(auto& Pair:Found->Active)Pair.Value.Release();
            if(Found->Passage.IsValid())if(auto* Post=H->FindComponentByClass<UPostProcessComponent>())
                Post->Settings.WeightedBlendables.Array.RemoveAll([Found](const FWeightedBlendable& B){return B.Object.Get()==Found->Passage.Get();});
        }
        Hosts().Remove(H);
    }
    bool Has(int Kind) const {
        for(auto& Pair:Active)if(Pair.Value.Kind==Kind && Pair.Value.Material.IsValid())return true;
        return false;
    }
    void Read(ACrbHost* H,const TSharedPtr<FJsonObject>& J){
        const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
        if(!J->TryGetArrayField(TEXT("gates"),Rows))return;
        for(auto& Pair:Active)Pair.Value.Seen=false;
        for(const auto& Row:*Rows){
            const TArray<TSharedPtr<FJsonValue>>* Fields=nullptr;
            if(!Row->TryGetArray(Fields)||Fields->Num()<8)continue;
            const auto& A=*Fields;
            FString Id=A[0]->AsString();
            const int Type=int(A[1]->AsNumber());
            if(Type<1 || Type>6 || Id.IsEmpty())continue;
            auto& E=Active.FindOrAdd(Id);
            E.Seen=true;
            E.Kind=Type;
            if(Type<=3){
                E.RealmGeneration=A.Num()==12?int32(A[8]->AsNumber()):0;
                if(E.RealmGeneration>0)E.RealmOrigin=FVector(A[9]->AsNumber(),A[10]->AsNumber(),A[11]->AsNumber());
            }
            if(Type==6){
                E.Plinth=A.Num()>8 && A[8]->AsBool();
                E.Beam=A.Num()==12?FVector(A[11]->AsNumber(),-A[9]->AsNumber(),A[10]->AsNumber())*100.:FVector::ZeroVector;
                E.Phase=(FCrc::StrCrc32(*Id)%628)*.01;
            }
            E.Prior=FMath::Lerp(E.Prior,E.Anchor,double(E.Fraction));
            E.Fraction=Type==5 && E.Mesh.IsValid()?0.f:1.f;
            E.Anchor=FVector(A[2]->AsNumber(),A[3]->AsNumber(),A[4]->AsNumber());
            const double W=A[5]->AsNumber(),B=A[6]->AsNumber();
            if(Type==5 && (!E.Trail.Num()||FVector::DistSquared(E.Trail.Last(),E.Anchor)>.001)){
                E.Trail.Add(E.Anchor);
                if(E.Trail.Num()>16)E.Trail.RemoveAt(0);
            }
            if(!E.Mesh.IsValid()){
                auto* Mat=LoadObject<UMaterialInterface>(nullptr,Type==6?TEXT("/Game/Crb/M_CrbCrystal.M_CrbCrystal"):TEXT("/Game/Crb/M_CrbGate.M_CrbGate"));
                if(!Mat)continue;
                auto* M=NewObject<UProceduralMeshComponent>(H);
                M->SetupAttachment(H->GetRootComponent());
                M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                M->SetCastShadow(false);M->SetTranslucentSortPriority(3);
                E.Material=UMaterialInstanceDynamic::Create(Mat,H);
                M->SetMaterial(0,E.Material.Get());M->RegisterComponent();E.Mesh=M;
                E.Age=FMath::Clamp(A[7]->AsNumber(),0.,30.);
                auto* L=NewObject<UPointLightComponent>(H);
                L->SetupAttachment(H->GetRootComponent());L->SetMobility(EComponentMobility::Movable);
                L->SetCastShadows(false);L->SetUseInverseSquaredFalloff(false);
                L->SetAttenuationRadius(Type==6?395.f:Type<4?540.f:195.f);
                L->SetLightColor(Type==6?FLinearColor(1.f,.045f,.45f):Type<3?FLinearColor(.55f,.036f,1.f):FLinearColor(.03f,1.f,.66f));
                L->SetIntensity(0);L->RegisterComponent();E.Lamp=L;
            }
            if(W!=E.Width || B!=E.Height){
                E.Width=W;E.Height=B;
                E.Settled=false;
            }
        }
        for(auto It=Active.CreateIterator();It;++It)if(!It.Value().Seen){It.Value().Release();It.RemoveCurrent();}
    }
    // Flat normals preserve the cut faces. Independent orbital frames rotate
    // around the floating heart while the foot and beam endpoint stay fixed.
    static void Crystal(Effect& E){
        const double t=E.Age+E.Phase;
        FVector Z=FVector::UpVector;
        FVector Heart=Z*(116.+10.*FMath::Sin(t*1.92)+2.6*FMath::Sin(t*3.84+.7));
        TArray<FVector> P,N;
        TArray<int32> I;
        TArray<FVector2D> UV;
        auto Face=[&](FVector A,FVector B,FVector C,FVector D,int Type){
            int K=P.Num();
            FVector Normal=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
            P.Append({A,B,C,D});
            N.Append({Normal,Normal,Normal,Normal});
            UV.Append({FVector2D(Type+.01,0),FVector2D(Type+.99,0),FVector2D(Type+.99,1),FVector2D(Type+.01,1)});
            I.Append({K,K+2,K+1,K,K+3,K+2});
        };
        auto Cut=[&](FVector Center,FQuat Rotation,int Sides,double Radius,double H,int Type){
            const double Level[]={-1.,-.24,.04,.64,1.};
            const double Size[]={.026,.86,1.,.66,.035};
            auto PointAt=[&](int Row,int Column){
                double A=(Column+(Row%2)*.5)*2.*UE_DOUBLE_PI/Sides;
                double R=Radius*Size[Row];
                return Center+Rotation.RotateVector(FVector(R*FMath::Cos(A),R*FMath::Sin(A),H*Level[Row]));
            };
            for(int J=0;J<4;J++)for(int K=0;K<Sides;K++){
                auto A=PointAt(J,K),B=PointAt(J,K+1),C=PointAt(J+1,K+1),D=PointAt(J+1,K);
                Face(A,B,C,C,Type);Face(A,C,D,D,Type);
            }
        };
        auto Ring=[&](FVector Center,FQuat Q,int Sides,double Radius,double W,double H,int Type){
            auto At=[&](int K,double R,double Height){
                double A=2.*UE_DOUBLE_PI*K/Sides;
                return Center+Q.RotateVector(FVector(R*FMath::Cos(A),R*FMath::Sin(A),Height));
            };
            for(int K=0;K<Sides;K++){
                double R=Radius+W,L=Radius-W;
                Face(At(K,R,-H),At(K+1,R,-H),At(K+1,R,H),At(K,R,H),Type);
                Face(At(K,R,H),At(K+1,R,H),At(K+1,L,H),At(K,L,H),Type);
                Face(At(K,L,H),At(K+1,L,H),At(K+1,L,-H),At(K,L,-H),Type);
                Face(At(K,L,-H),At(K+1,L,-H),At(K+1,R,-H),At(K,R,-H),Type);
            }
        };
        FQuat Spin=FRotator(9.*FMath::Sin(t),t*39.,10.*FMath::Cos(t*.7)).Quaternion();
        Cut(Heart,Spin,8,38.,61.,0);
        Cut(Heart,FRotator(0,-t*65.,0).Quaternion(),6,16.,37.,1);
        for(int K=0;K<2;K++){
            FQuat Q=FRotator(58.+K*47.,t*(K?26.:-29.)+K*90.,t*18.).Quaternion();
            Ring(Heart,Q,4,83.+K*9.,2.3,1.9,2);
            Ring(Heart,Q,4,78.+K*9.,.52,.55,3);
        }
        for(int K=0;K<8;K++){
            double A=t*.57+K*UE_DOUBLE_PI*.25;
            FVector Orbit(72.*FMath::Cos(A),72.*FMath::Sin(A),23.*FMath::Sin(A*2.+t));
            Cut(Heart+Orbit,FRotator(22.,K*45.+t*90.,8.).Quaternion(),4,4.4,9.+3.*FMath::Cos(A*3.),3);
        }
        if(E.Plinth){
            Ring(Z*6.,FRotator(0,45.,0).Quaternion(),4,34.,33.98,6.,4);
            Ring(Z*13.,FQuat::Identity,12,39.,1.3,1.,3);
        }
        if(!E.Beam.IsNearlyZero()){
            FVector X,Y;
            (E.Beam-Heart).GetSafeNormal().FindBestAxisVectors(X,Y);
            for(auto Axis:{X,Y})Face(Heart-Axis*13.,Heart+Axis*13.,E.Beam+Axis*13.,E.Beam-Axis*13.,5);
        }
        TArray<FLinearColor> Color;TArray<FProcMeshTangent> Tangents;
        auto* Section=E.Mesh->GetProcMeshSection(0);
        if(!Section || Section->ProcVertexBuffer.Num()!=P.Num())
            E.Mesh->CreateMeshSection_LinearColor(0,P,I,N,UV,Color,Tangents,false,false);
        else E.Mesh->UpdateMeshSection_LinearColor(0,P,N,UV,Color,Tangents,false);
        E.Material->SetVectorParameterValue(TEXT("Gem"),FLinearColor(t,Heart.Z,0.f));
        if(E.Lamp.IsValid())E.Lamp->SetWorldLocation(E.Mesh->GetComponentLocation()+Heart);
    }
    static void Build(Effect& E,FVector View,FVector Eye){
        TArray<FVector> P;
        TArray<int32> Tris;
        TArray<FVector2D> UV;
        auto Quad=[&](FVector A,FVector B,FVector C,FVector D,double U,double V,double Next){
            int I=P.Num();
            P.Append({A,B,C,D});
            UV.Append({FVector2D(U,V),FVector2D(U+1,V),FVector2D(U+1,Next),FVector2D(U,Next)});
            Tris.Append({I,I+1,I+2,I,I+2,I+3});
        };
        FVector U=E.Kind==1?FVector::RightVector:FVector::ForwardVector;
        FVector V=E.Kind==3?FVector::RightVector:FVector::UpVector;
        U*=50.*E.Width;V*=50.*E.Height;
        const double T=E.Age;
        // The sphere is fixed in world axes. Longitude and latitude drive the
        // cornea shader independently of the direction of the camera.
        if(E.Kind>=4){
            constexpr int X=40,Y=24;
            const double R=E.Kind==4?20.:14.;
            for(int J=0;J<=Y;J++){
                const double Lat=(double(J)/Y-.5)*UE_DOUBLE_PI;
                for(int I=0;I<=X;I++){
                    const double Lon=2.*UE_DOUBLE_PI*I/X;
                    const double Rad=R*FMath::Cos(Lat);
                    P.Add(FVector(Rad*FMath::Cos(Lon),Rad*FMath::Sin(Lon),R*FMath::Sin(Lat)));
                    UV.Add(FVector2D(4.+double(I)/X,double(J)/Y));
                    if(I<X && J<Y){
                        int K=J*(X+1)+I;
                        Tris.Append({K,K+X+1,K+1,K+1,K+X+1,K+X+2});
                    }
                }
            }
        }else{
            // Keep the tessellation for the material waves after ignition.
            // Displace the membrane itself. Pin the perimeter to the frame.
            const FVector Axis=FVector::CrossProduct(U,V).GetSafeNormal();
            constexpr int Steps=36;
            for(int J=0;J<=Steps;J++)for(int I=0;I<=Steps;I++){
                double X=I/double(Steps),Y=J/double(Steps),A=X*2.-1.,B=Y*2.-1.;
                double D=FMath::Sqrt(A*A+B*B);
                double Time=T-(E.Kind==3?1.23:.95);
                double Wave=E.Kind==3?
                    38.*FMath::Exp(-6.*Time*Time-3.*D*D)+9.*FMath::Sin(D*15.-Time*10.)*FMath::Exp(-2.*Time*Time):
                    24.*FMath::Sin(8.*B-10.*T+2.*FMath::Sin(A*3.+T))*FMath::Exp(-2.*Time*Time);
                P.Add(U*A+V*B+Axis*(Wave*(1.-A*A)*(1.-B*B)));
                UV.Add(FVector2D(X,Y));
                int K=J*(Steps+1)+I;
                if(I<Steps && J<Steps)Tris.Append({K,K+Steps+1,K+1,K+1,K+Steps+1,K+Steps+2});
            }
        }
        if(E.Kind<=3 && T<3.7){
            const bool End=E.Kind==3;
            FVector Axis=FVector::CrossProduct(U,V).GetSafeNormal();
            for(int Strand=0;Strand<12;Strand++){
                int Side=Strand/3,N=Strand%3-1;
                FVector Start=FVector(200,N*100,15.525).RotateAngleAxis(Side*90.,FVector::UpVector);
                const double Delay=.035*((Strand*5)%12);
                const double Head=FMath::SmoothStep(Delay,Delay+1.08,T);
                const double Tail=FMath::SmoothStep(Delay+.83,Delay+1.84,T);
                if(Head-Tail<.001)continue;
                auto At=[&](double F){
                    double S=FMath::Sin(UE_DOUBLE_PI*F);
                    if(End){
                        double Sweep=F*F*(120.+33.*FMath::Sin(Strand*1.7+T));
                        return Start.RotateAngleAxis(Sweep,FVector::UpVector)*(1.-F)
                            +FVector(0,0,(48.+21.*FMath::Cos(Strand*4.+T*2.))*S+F*(38.+50.*(1.-FMath::SmoothStep(1.25,1.88,T))));
                    }
                    double Phase=Strand*2.4+F*4.+T*2.;
                    return V*(F*2.-1.)+U*((Strand%2?1.:-1.)*(.91-.43*S)+.16*S*FMath::Sin(Phase))
                         +Axis*(S*FMath::Sin(Phase)*FMath::Min(60.,U.Size()*.52));
                };
                FVector Left=FVector::ZeroVector,Right=FVector::ZeroVector;
                for(int I=0;I<=32;I++){
                    double F=I/32.,Q=FMath::Lerp(Tail,Head,F);
                    FVector C=At(Q);
                    FVector R=FVector::CrossProduct(At(Q+.002)-At(Q-.002),C-Eye).GetSafeNormal()
                        *((2.4+Strand%4)*FMath::Sin(UE_DOUBLE_PI*F));
                    if(I)Quad(Left,Right,C+R,C-R,2,F-1./32.,F);
                    Left=C-R;Right=C+R;
                }
            }
        }
        if(E.Kind<3){
            // Separate surfaces at both faces of the obsidian surround.
            const FVector Axis=FVector::CrossProduct(U,V).GetSafeNormal();
            const FVector W=U+U.GetSafeNormal()*84.,B=V+V.GetSafeNormal()*84.;
            for(double Sign:{-1.,1.}){
                const FVector O=Axis*(Sign*50.9);
                Quad(O-W-B,O+W-B,O+W+B,O-W+B,12.,0.,1.);
                const FVector Near=Axis*(Sign*74.);
                Quad(Near-W-B,Near+W-B,Near+W+B,Near-W+B,14.,0.,1.);
            }
        }
        if(E.Kind==3){
            // A permanent vertical veil sits just inside the four frame edges.
            for(int Side=0;Side<4;Side++){
                FVector A=(Side%2?V:U)*(Side<2?1.:-1.);
                FVector B=(Side%2?U:V)*.99;
                FVector Lift(0,0,68.);
                Quad(A-B,A+B,A+B+Lift,A-B+Lift,6.,0.,1.);
            }
            if(T>.62 && T<3.28){
                double Open=FMath::SmoothStep(.62,1.48,T);
                double Close=FMath::SmoothStep(1.72,3.28,T);
                double Power=Open*(1.-Close);
                for(int Ring=0;Ring<3;Ring++){
                    auto Orbit=[&](double F){
                        double Angle=(2.*UE_DOUBLE_PI)*F+T*(Ring%2?-1.7:1.4);
                        double Radius=(136.-Ring*36.)*Power;
                        return FVector(Radius*FMath::Cos(Angle),Radius*FMath::Sin(Angle),
                            Power*(60.+Ring*43.+12.*FMath::Sin(Angle+Ring*2.+T*1.9)));
                    };
                    FVector Lift(0,0,8.*Power);
                    for(int I=0;I<96;I++){
                        FVector A=Orbit(I/96.),B=Orbit((I+1)/96.);
                        Quad(A-Lift,A+Lift,B+Lift,B-Lift,8.,I/96.,(I+1)/96.);
                    }
                }
                FVector Top(0,0,Power*720.);
                for(int I=0;I<16;I++){
                    FVector A=FVector(8.*Power,0,0).RotateAngleAxis(22.5*I,FVector::UpVector);
                    FVector B=A.RotateAngleAxis(22.5,FVector::UpVector);
                    Quad(A,B,B*.24+Top,A*.24+Top,10.,0.,1.);
                }
            }
        }
        if(E.Kind==5){
            auto Local=[&](int I){auto D=E.Trail[I]-FMath::Lerp(E.Prior,E.Anchor,double(E.Fraction));if(I==E.Trail.Num()-1)D=FVector::ZeroVector;return FVector(D.Z,-D.X,D.Y)*100.;};
            for(int I=1;I<E.Trail.Num();I++){
                FVector A=Local(I-1),B=Local(I);
                FVector R=FVector::CrossProduct(B-A,View).GetSafeNormal()*15.;
                Quad(A-R,A+R,B+R,B-R,2,(I-1.)/(E.Trail.Num()-1.),double(I)/(E.Trail.Num()-1.));
            }
        }
        E.Mesh->CreateMeshSection_LinearColor(0,P,Tris,TArray<FVector>(),UV,TArray<FLinearColor>(),TArray<FProcMeshTangent>(),false,false);
    }
    // Near-field motion lives in a second mesh section. Keep the membrane
    // and its continuous material animation static after the opening settles.
    // Only the disposable gate suite sets this lateral camera offset.
    float TestCameraOffset=0.f;
    static void Wisps(Effect& E,FVector Eye){
        const bool End=E.Kind==3;
        FVector Across=E.Kind==1?FVector::RightVector:FVector::ForwardVector;
        FVector Up=End?FVector::RightVector:FVector::UpVector;
        FVector Normal=FVector::CrossProduct(Across,Up).GetSafeNormal();
        TArray<FVector> Vert;
        TArray<FVector2D> UV;
        TArray<int32> Indices;
        const double T=E.Age,Fade=FMath::SmoothStep(.46,1.51,T)*(1.-FMath::SmoothStep(860.,1250.,Eye.Size()));
        int Count=End?39:56;
        for(int n=0;n<Count;n++){
            const double seed=E.Phase+n*2.399963;
            const double time=FMath::Frac(T*(End?.19+.012*(n%6):.38+.024*(n%7))+n*.618034);
            const double strength=Fade*FMath::Sin(time*UE_DOUBLE_PI);
            if(strength<.025)continue;
            const double face=n%2?1.:-1.;
            FVector prev=FVector::ZeroVector;
            int steps=End?12:5;
            for(int j=0;j<=steps;j++){
                const double f=double(j)/steps;
                const double a=time-(1.-f)*(End?.12:.044);
                FVector point;
                if(End){
                    const double spin=seed+3.45*a;
                    const double r=FMath::Min(E.Width,E.Height)*43.*(1.-.89*a);
                    point=Across*(r*FMath::Cos(spin))+Up*(r*FMath::Sin(spin))
                        +Normal*((34.+14.*(n%5))*FMath::Sin(a*UE_DOUBLE_PI)+2.);
                }else{
                    const double width=E.Width*47.;
                    const double sweep=width*FMath::Cos(seed)+7.*FMath::Sin(seed+7*a);
                    point=Across*sweep+Up*(E.Height*(a*111.-48.)+10.*FMath::Sin(seed+5*a))
                        +Normal*(face*(6.+(32.+13*(n%6))*FMath::Sin(a*UE_DOUBLE_PI)));
                }
                if(j>0){
                    FVector tangent=FVector::CrossProduct(point-prev,Eye-point).GetSafeNormal();
                    double w=(End?3.7:3.1)*strength*(.7+.2*(n%4));
                    FVector l=tangent*(w*(.2+.8*(j-1.)/steps)),r=tangent*(w*(.2+.8*f));
                    int id=Vert.Num();
                    Vert.Append({prev-l,prev+l,point+r,point-r});
                    UV.Append({FVector2D(2.,(j-1.)/steps),FVector2D(3.,(j-1.)/steps),FVector2D(3.,f),FVector2D(2.,f)});
                    Indices.Append({id,id+1,id+2,id,id+2,id+3});
                }
                prev=point;
            }
        }
        // Paired brush strokes with a narrow hot core. Each ribbon tapers
        // independently so the wake curves around the rim in world space.
        const double Contact=End?1.56:1.34;
        const double Beat=T-Contact;
        const double Windup=FMath::SmoothStep(-.79,-.14,Beat)*(1.-FMath::SmoothStep(-.14,.055,Beat));
        const double Burst=FMath::Exp(-FMath::Square((Beat-.106)*5.1));
        const double HalfW=50.*E.Width,HalfH=50.*E.Height;
        auto Ribbon=[&](auto Path,int Segments,double Width){
            int First=Vert.Num();
            for(int s=0;s<=Segments;s++){
                double f=double(s)/Segments;
                FVector C=Path(f);
                FVector tangent=Path(f+.003)-C;
                double taper=FMath::Sin(f*UE_DOUBLE_PI)*(.42+.91*f);
                FVector edge=FVector::CrossProduct(tangent,Eye-C).GetSafeNormal()*(Width*taper);
                Vert.Add(C-edge);Vert.Add(C+edge);
                UV.Append({FVector2D(2.,f),FVector2D(3.,f)});
                if(s){
                    int j=First+s*2;
                    Indices.Append({j-2,j-1,j+1,j-2,j+1,j});
                }
            }
        };
        if(Fade>.01){
            for(int i=0;i<6;i++){
                double sign=i%2?1.:-1.;
                double clock=T*(End?.186:.336)+.34*(i/2)+.068*sign;
                double cycle=FMath::Frac(clock);
                double weight=FMath::Sin(cycle*UE_DOUBLE_PI);
                double pulse=1.+Windup*1.1+Burst*1.9;
                for(int strand=0;strand<2;strand++){
                    auto Path=[&](double f){
                        double sweep=double(strand)*.066;
                        if(End){
                            double angle=T*(i<4?1.35:-1.12)+i*2.41+f*(1.84+.47*weight)+sweep;
                            double crest=FMath::Sin(3.*angle-T*2.71+i*.7);
                            double radius=.83+.083*crest-.27*Windup+.26*Burst+.03*strand;
                            double h=14.+(19.+9.*(i%3))*weight+17.*crest+f*18.+Burst*40.;
                            return Across*(radius*HalfW*FMath::Cos(angle))+Up*(radius*HalfH*FMath::Sin(angle))+Normal*h;
                        }
                        double y=2.*(cycle*1.45-.43+.49*f)-1.;
                        double twist=5.1*y-3.9*T+.7*i+sweep*2.;
                        double x=.906+.086*FMath::Sin(twist)+.065*FMath::Sin(twist*2.34)+sweep;
                        x*=1.-.31*Windup+.23*Burst;
                        return Across*(sign*x*HalfW)+Up*(HalfH*y)+Normal*((i%3==1?-1.:1.)*(26.+16.*FMath::Sin(twist*.69)+Burst*34.));
                    };
                    Ribbon(Path,22,(strand?1.85:5.1)*Fade*pulse*weight);
                }
            }
            // The crown breaks into short streaks only on opening.
            if(Beat>-.08 && Beat<.83){
                double q=FMath::SmoothStep(-.08,.83,Beat);
                for(int n=0;n<32;n++){
                    double a=n*2.399963;
                    auto Shard=[&](double f){
                        double r=.46+(q+.15*f)*(.53+.079*(n%7));
                        double angle=a+.21*f*q;
                        return Across*(HalfW*r*FMath::Cos(angle))+Up*(HalfH*r*FMath::Sin(angle))
                              +Normal*((End||n%2?1.:-1.)*(12.+q*(51.+n%6*12.)+f*14.));
                    };
                    Ribbon(Shard,4,Fade*4.5*(1.-q));
                }
            }
        }
        // Billows have independent depth, drift and expansion. Fade by
        // contracting the mesh at each end of life, with no collision.
        if(Fade>.01)for(int puff=0;puff<36;puff++){
            const double seed=puff*2.399963+E.Phase;
            const double age=FMath::Frac(T*(.204+.018*(puff%6))+puff*.618034);
            const double swell=FMath::Sin(age*UE_DOUBLE_PI);
            const double span=Fade*swell*(22.+age*38.+(puff%4)*5.);
            const double phase=seed+age*3.7;
            FVector center;
            if(End){
                const double a=seed+age*1.44;
                const double radius=.85+.14*FMath::Sin(phase)+.12*age;
                center=Across*(radius*HalfW*FMath::Cos(a))+Up*(radius*HalfH*FMath::Sin(a))
                    +Normal*(8.+age*(49.+13.*(puff%6)));
            }else{
                const double sideOffset=(puff%2?1.:-1.)*(HalfW*.93+16.*FMath::Sin(phase));
                center=Across*sideOffset+Up*(HalfH*(age*2.45-1.18))
                    +Normal*((puff%4<2?1.:-1.)*(16.+32.*swell+13.*FMath::Cos(phase)));
            }
            const FVector dir=(Eye-center).GetSafeNormal();
            const FVector right=FVector::CrossProduct(dir,FMath::Abs(dir.Z)>.95?Across:FVector::UpVector).GetSafeNormal();
            const FVector horizontal=right.RotateAngleAxis(18.*FMath::Sin(phase)+puff*49.,dir)*span;
            const FVector vertical=FVector::CrossProduct(horizontal,dir)*1.23;
            int id=Vert.Num();
            Vert.Append({center-horizontal-vertical,center+horizontal-vertical,center+horizontal+vertical,center-horizontal+vertical});
            double uvBase=16.+2.*(puff%8);
            UV.Append({FVector2D(uvBase+.001,0),FVector2D(uvBase+.999,0),FVector2D(uvBase+.999,1),FVector2D(uvBase+.001,1)});
            Indices.Append({id,id+1,id+2,id,id+2,id+3});
        }
        E.Mesh->SetMaterial(1,E.Material.Get());
        E.Mesh->CreateMeshSection_LinearColor(1,Vert,Indices,TArray<FVector>(),UV,TArray<FLinearColor>(),TArray<FProcMeshTangent>(),false,false);
    }
    void Tick(ACrbHost* H,const FCrbCoords& Coords,float Dt,UPostProcessComponent* Post){
        Advance(H,Post,Dt);
        if(Active.IsEmpty())return;
        auto* Cam=UGameplayStatics::GetPlayerCameraManager(H,0);
        if(!Cam)return;
        const auto& State=H->GetState();
        Attunement=FMath::Lerp(Attunement,Equipment(State),1.f-FMath::Exp(-Dt*6.f));
        int Lights=0;
        for(auto& Pair:Active){
            auto& E=Pair.Value;
            if(!E.Material.IsValid() || !E.Mesh.IsValid())continue;
            E.Fraction=FMath::Min(1.f,E.Fraction+Dt*20.f);
            const auto Render=FMath::Lerp(E.Prior,E.Anchor,double(E.Fraction));
            const FVector Pos=Coords.ToUE(Render.X,Render.Y,Render.Z);
            const FVector Eye=Cam->GetCameraLocation()-Pos;
            if(E.Kind==6){
                E.Mesh->SetWorldLocation(Pos);
                E.Age+=Dt;
                if(E.Age>=E.NextFrame){
                    Crystal(E);
                    E.NextFrame=E.Age+(Eye.SizeSquared()>2500.*2500.?.067:0.);
                }
                if(E.Lamp.IsValid())E.Lamp->SetIntensity(Eye.SizeSquared()<1800.*1800. && Lights++<5?5100.f+640.f*FMath::Sin(float(E.Age)*3.f):0.f);
                continue;
            }
            FVector Location=Pos;
            if(E.Kind>=4){
                const double T=E.Age;
                if(E.Kind==4)Location.Z+=58.*(1.-FMath::SmoothStep(.0,.54,T))+5.*FMath::Sin(FMath::Clamp((T-.54)*13.,0.,UE_DOUBLE_PI));
                const FVector Look=Eye.GetSafeNormal();
                const double Follow=E.Kind==4?FMath::SmoothStep(.16,.94,T):1.;
                FVector Goal=FMath::Lerp(FVector::UpVector,Look,Follow);
                Goal.Z=FMath::Max(.14,Goal.Z);
                if(E.Kind==5)Goal=Look;
                E.Gaze=FMath::Lerp(E.Gaze,Goal.GetSafeNormal(),1.-FMath::Exp(-Dt*11.)).GetSafeNormal();
                E.Material->SetVectorParameterValue(TEXT("FocusDirection"),FLinearColor(E.Gaze.X,E.Gaze.Y,E.Gaze.Z));
            }
            E.Mesh->SetWorldLocation(Location);
            if(!E.Settled || E.Kind==5){
                Build(E,Eye.GetSafeNormal(),Eye);
                E.Settled=E.Kind==4 || E.Age>=3.7;
            }
            E.Age+=Dt;
            if(E.Kind<=3){
                const auto* Data=E.RealmGeneration>0?H->Textures.Find(
                    E.Kind==3?TEXT("crb:realm_end"):TEXT("crb:realm_nether")):nullptr;
                const bool Ready=Data && Data->Generation==E.RealmGeneration && Data->Texture &&
                    Data->Width==512 && Data->Height==512;
                if(Ready){
                    E.Material->SetTextureParameterValue(TEXT("RealmMap"),Data->Texture);
                    E.Material->SetVectorParameterValue(TEXT("RealmOrigin"),
                        FLinearColor(E.RealmOrigin.X,E.RealmOrigin.Y,E.RealmOrigin.Z));
                }else if(E.RealmVisible){
                    E.Material->SetVectorParameterValue(TEXT("RealmOrigin"),FLinearColor::Black);
                }
                E.RealmVisible=Ready;
            }
            if(E.Kind<=3 && E.Age>=E.NextFrame){
                if(Eye.SizeSquared()<1250.*1250.)Wisps(E,Eye);
                else if(E.Mesh->GetNumSections()>1 && E.Mesh->GetProcMeshSection(1) && !E.Mesh->GetProcMeshSection(1)->ProcVertexBuffer.IsEmpty())
                    E.Mesh->ClearMeshSection(1);
                E.NextFrame=E.Age+(Eye.SizeSquared()>720.*720.?.05:.024);
            }
            E.Material->SetVectorParameterValue(TEXT("Gate"),FLinearColor(E.Kind,E.Age,E.Width/E.Height));
            if(E.Kind<3){
                const float Nearness=float(1.-FMath::SmoothStep(.35,6.5,Distance(E,State)));
                const float Weight=Nearness*FMath::Min(1.f,Attunement.A*1.6f);
                FLinearColor Tint=FMath::Lerp(FLinearColor(.52f,.024f,1.f),Attunement,Weight);
                E.Material->SetVectorParameterValue(TEXT("Resonance"),Tint);
                const double Across=E.Kind==1?State.X-E.Anchor.X:State.Z-E.Anchor.Z;
                E.Material->SetVectorParameterValue(TEXT("Approach"),FLinearColor(Nearness,Across/E.Width,(State.Y+State.Eye-E.Anchor.Y)/E.Height));
                E.Material->SetVectorParameterValue(TEXT("Aperture"),FLinearColor(E.Width,E.Height,Weight));
                if(E.Lamp.IsValid()){
                    const float Ember=.5f+.27f*FMath::Sin(float(E.Age)*2.31f)+.19f*FMath::Cos(float(E.Age)*3.16f);
                    FLinearColor Coal=FMath::Lerp(FLinearColor(.6f,.087f,.023f),FLinearColor(1.f,.255f,.054f),Ember);
                    E.Lamp->SetLightColor(FMath::Lerp(Coal,Tint,.19f*Weight));
                }
            }
            if(E.Lamp.IsValid()){
                if(E.Kind==3)E.Lamp->SetLightColor(FLinearColor(.53f,.37f,.28f));
                E.Lamp->SetWorldLocation(Pos+(E.Kind==3?FVector(0,0,64):FVector::ZeroVector));
                const double Peak=E.Kind==3?1.23:E.Kind==4?.48:.83;
                const double Pulse=FMath::Exp(-FMath::Square((E.Age-Peak)*3.4));
                const double Base=E.Kind<3?.57:E.Kind==3?.29:E.Kind==5?.2:0.;
                const double Power=(Base*(1.+.09*FMath::Sin(E.Age*4.14)+.052*FMath::Cos(E.Age*7.7))+Pulse*1.08)*(E.Kind<4?9000.:3400.);
                E.Lamp->SetIntensity(Eye.SizeSquared()<1800.*1800. && Lights++<5?float(Power):0.f);
            }
        }
    }
};
