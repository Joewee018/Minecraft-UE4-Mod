#pragma once
#include "CrbHost.h"
#include "CrbDeathOptions.h"
#include "CrbPawn.h"
#include "Camera/CameraComponent.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

// A presentation-only six-body puppet. Sockets are solved in centimetres
// on a fixed clock against the loaded terrain, leaving server movement intact.
struct FCrbFall {
    struct Body {
        FVector P=FVector::ZeroVector,Vel=FVector::ZeroVector,Spin=FVector::ZeroVector;
        FQuat Q=FQuat::Identity;
    } Part[6];
    TWeakObjectPtr<UProceduralMeshComponent> Skin;
    TWeakObjectPtr<UMaterialInstanceDynamic> Mat;
    bool Dead=false,Split=false,Blast=false,Active=false,Returning=false;
    double Age=0,Rest=0,Accum=0,PreviousHP=-1,Lockout=0;
    FVector Base=FVector::ZeroVector;
    FQuat Facing=FQuat::Identity;
    static TMap<ACrbHost*,FCrbFall>& All(){static TMap<ACrbHost*,FCrbFall> Cache;return Cache;}
    static FCrbFall& For(ACrbHost* H){return All().FindOrAdd(H);}
    static void Release(ACrbHost* H){
        if(auto* F=All().Find(H))if(F->Skin.IsValid())F->Skin->DestroyComponent();
        All().Remove(H);
    }
    static FVector Stand(int I){
        static const FVector P[]={{0,0,112.5},{0,0,175},{0,-37.5,112.5},{0,37.5,112.5},{0,-12.5,37.5},{0,12.5,37.5}};
        return P[I];
    }
    static FVector Extent(int I){return I==1?FVector(25):FVector(12.5,I==0?25:12.5,37.5);}
    void Begin(ACrbHost* H,bool Explode,bool Rise){
        const auto& S=H->GetState();
        Base=H->Coords.ToUE(S.X,S.Y,S.Z);
        Facing=FRotator(0,H->ViewRotation().Yaw,0).Quaternion();
        Active=true;Returning=Rise;Age=Rest=Accum=0;Split=Explode;
        FRandomStream Random(int32(S.Tick%2147483647));
        const double Side=Random.FRand()>.5f?1.:-1.;
        for(int I=0;I<6;I++){
            Body& B=Part[I];
            B=Body{}; B.P=Facing.RotateVector(Stand(I)); B.Q=Facing;
            if(Rise){
                B.Q=Facing*FRotator(-84.,0,0).Quaternion();
                B.P=Facing.RotateVector(FVector(Stand(I).Z-99,Stand(I).Y,Extent(I).X+5.));
                continue;
            }
            FVector Impulse=FCrbCoords::DirToUE(FVector(S.VX,S.VY,S.VZ)).GetClampedToMaxSize(30.)*8.;
            FVector Local(115.+Random.FRandRange(-55,55),Side*58.+Stand(I).Y,55.+Random.FRand()*52);
            if(I>=4)Local*=.19;
            if(S.bDead && !Explode){
                // Carry the last horizontal hit through the hips. Give the feet less
                // travel so the torso pitches over before the first ground contact.
                FVector Away=Impulse.GetSafeNormal2D();
                if(Away.IsNearlyZero())Away=Facing.RotateVector(FVector(-1.,Side*.23,0.)).GetSafeNormal();
                Impulse=Away*(FMath::Clamp(Impulse.Size2D(),142.,230.)*(I>=4?.72:1.));
                Impulse.Z=I>=4?158.:211.;
                Local=FVector(Random.FRandRange(-12,12),Stand(I).Y*.82,Random.FRandRange(-15,15));
            }
            if(Explode)Local=FVector(Random.FRandRange(-280,280),Stand(I).Y*7.+Random.FRandRange(-85,85),Random.FRandRange(210,435));
            B.Vel=Impulse+Facing.RotateVector(Local);
            B.Spin=Facing.RotateVector(FVector(Random.FRandRange(-1,1),I<2?2.6:Random.FRandRange(-4,4),Side*.9));
            if(S.bDead && !Explode && I<2)
                B.Spin=FVector::CrossProduct(FVector::UpVector,Impulse.GetSafeNormal2D())*3.3+FVector(0,0,Side*.92);
            if(Explode)B.Spin=Random.VRand()*Random.FRandRange(4,10);
        }
    }
    static void Turn(Body& B,const FVector& W){
        double R=W.Size();
        if(R>1.e-6) B.Q=(FQuat(W/R,R)*B.Q).GetNormalized();
    }
    void Step(ACrbHost* H,double Dt){
        FVector Prior[6];
        for(int I=0;I<6;I++){
            Body& B=Part[I];Prior[I]=B.P;
            B.Vel.Z-=981.*Dt;B.P+=B.Vel*Dt;
            Turn(B,B.Spin*Dt);B.Spin*=.989;
        }
        for(int Pass=0;Pass<6;Pass++){
            if(!Split)for(int I=1;I<6;I++){
                Body& T=Part[0];Body& B=Part[I];
                FVector A=I==1?FVector(0,0,37.5):FVector(0,Stand(I).Y,I>=4?-37.5:32.);
                FVector L=T.Q.RotateVector(A);
                FVector R=B.Q.RotateVector(FVector(0,0,I==1?-25.:I>=4?37.5:32.));
                FVector Error=(T.P+L)-(B.P+R);
                B.P+=Error*.56;T.P-=Error*.24;
                Turn(B,FVector::CrossProduct(R,Error)*(.16/R.SizeSquared()));
                Turn(T,FVector::CrossProduct(L,-Error)*(.08/L.SizeSquared()));
                const double Limit=I==1?.79:I>=4?1.54:2.36;
                double Angle=T.Q.AngularDistance(B.Q);
                if(Angle>Limit)B.Q=FQuat::Slerp(T.Q,B.Q,Limit/Angle);
            }
            for(int I=0;I<6;I++){
                Body& B=Part[I];
                FVector E=Extent(I);
                FVector Span=B.Q.GetAxisX().GetAbs()*E.X+B.Q.GetAxisY().GetAbs()*E.Y+B.Q.GetAxisZ().GetAbs()*E.Z;
                // Stop the launch at walls. Test each horizontal axis independently
                // so a glancing impact can slide along the wall.
                if(Pass==0 && Dead && !Split){
                    for(int Axis=0;Axis<2;Axis++){
                        const double Travel=B.P[Axis]-Prior[I][Axis];
                        if(FMath::Abs(Travel)<.001)continue;
                        FVector Tip=B.P;
                        Tip[Axis]+=FMath::Sign(Travel)*Span[Axis];
                        double TX,TY,TZ;H->Coords.ToMC(Base+Tip,TX,TY,TZ);
                        if(H->World.IsSolidAt(FIntVector(FMath::FloorToInt(TX),FMath::FloorToInt(TY),FMath::FloorToInt(TZ)))){
                            B.P[Axis]=Prior[I][Axis]-.15*Travel;
                            B.Spin*=.81;
                        }
                    }
                }
                // The highest supporting block immediately below the body's centre.
                double X,Y,Z;H->Coords.ToMC(Base+B.P,X,Y,Z);
                int BX=FMath::FloorToInt(X),BZ=FMath::FloorToInt(Z);
                int BY=FMath::FloorToInt(Y-Span.Z*.01);
                if(H->World.IsSolidAt(FIntVector(BX,BY,BZ))){
                    double Depth=(BY+1-Y)*100.+Span.Z;
                    if(Depth>.001 && Depth<85.){
                        B.P.Z+=Depth;
                        if(Pass==0){
                            B.Spin*=.81;
                            B.P.X=FMath::Lerp(Prior[I].X,B.P.X,.82);
                            B.P.Y=FMath::Lerp(Prior[I].Y,B.P.Y,.82);
                        }
                    }
                }
                if(B.P.Z< -1950.)B.P.Z=-1950.;
            }
        }
        for(int I=0;I<6;I++)Part[I].Vel=((Part[I].P-Prior[I])/Dt).GetClampedToMaxSize(735.);
    }
    void Draw(ACrbHost* H,UMaterialInterface* Parent,bool First,const FVector* Bend){
        if(!Skin.IsValid()){
            auto* M=NewObject<UProceduralMeshComponent>(H);
            M->SetupAttachment(H->GetRootComponent());M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            M->SetCastShadow(true);M->RegisterComponent();Skin=M;
            Mat=UMaterialInstanceDynamic::Create(Parent,H);M->SetMaterial(0,Mat.Get());
        }
        auto* Texture=H->Textures.Get(H->GetState().PlayerSkin);
        if(Texture)Mat->SetTextureParameterValue(TEXT("Tex"),Texture);
        Mat->SetScalarParameterValue(TEXT("HasTexture"),Texture?1.f:0.f);
        Mat->SetScalarParameterValue(TEXT("Bright"),.86f);
        Mat->SetScalarParameterValue(TEXT("EmissiveScale"),3183.f);
        Mat->SetScalarParameterValue(TEXT("VanillaWeight"),.62f);
        Mat->SetScalarParameterValue(TEXT("SunWeight"),.46f);
        TArray<FVector> V,N;TArray<FVector2D> UV;TArray<int32> Index;TArray<FLinearColor> Color;
        static const int Atlas[6][2]={{16,16},{0,0},{32,48},{40,16},{16,48},{0,16}};
        // The live rig continues to render to a hidden mesh during recovery. Its
        // front quads give us actual bone orientation, including yaw and idle sway.
        const double Match=Returning && !First?FMath::SmoothStep(1.88,2.39,Age):0.;
        const FProcMeshSection* Live=nullptr;
        auto* Mesh=H->Avatar.GetBody();
        if(Match>0 && Mesh)for(int Section=0;Section<H->Avatar.BodyTextures.Num();Section++){
            if(H->Avatar.BodyTextures[Section]==H->GetState().PlayerSkin){
                Live=Mesh->GetProcMeshSection(Section);break;
            }
        }
        for(int I=0;I<6;I++){
            if(First && I==1)continue;
            const bool Joint=Bend && I>=2;
            for(int Segment=0; Segment<(Joint?2:1); ++Segment){
            Body B=Part[I];
            FVector E=Extent(I);
            if(Joint){
                FVector Root=Part[0].P+Part[0].Q.RotateVector(FVector(0,Stand(I).Y,I>=4?-37.5:32.));
                FVector A=Segment?Bend[I]:Root, End=Segment?B.P:Bend[I];
                B.P=(A+End)*.5;
                B.Q=FRotationMatrix::MakeFromZY(A-End,Facing.GetAxisY()).ToQuat();
                E.Z=(A-End).Size()*.5+1.;
            }
            bool Slim=(I==2 || I==3)&&H->GetState().bSlimSkin;
            if(Slim)E.Y=9.375;

            int D=I==1?8:4,W=I<=1?8:Slim?3:4,Ht=Joint?6:I==1?8:12;
            if(Live){
                const auto& Vert=Live->ProcVertexBuffer;
                const double U=Atlas[I][0]+D+.5*W, V0=Atlas[I][1]+D+Segment*Ht;
                for(int J=0;J+3<Vert.Num();J+=4){
                    FVector2D MidUV(0,0);
                    for(int K=0;K<4;K++)MidUV+=Vert[J+K].UV0*16.;
                    if(FMath::Abs(MidUV.X-U)>.15 || MidUV.Y<=V0-.1 || MidUV.Y>=V0+Ht+.1)continue;
                    FVector Corner[4]{};
                    int Mask=0;
                    for(int K=0;K<4;K++){
                        const auto& P=Vert[J+K];
                        int Id=(P.UV0.X*64>U?1:0)+(P.UV0.Y*64>MidUV.Y?2:0);
                        Corner[Id]=P.Position;Mask|=1<<Id;
                    }
                    if(Mask!=15)continue;
                    FVector Side=(Corner[0]+Corner[2]-Corner[1]-Corner[3])*.25;
                    FVector Up=(Corner[0]+Corner[1]-Corner[2]-Corner[3])*.25;
                    FVector Center=(Corner[0]+Corner[1]+Corner[2]+Corner[3])*.25;
                    if(Joint && Up.Size()>26.){Up*=.5;Center+=Up*(Segment?-1.:1.);}
                    if(Up.Size()<7. || Side.Size()<5.)continue;
                    FQuat Target=FRotationMatrix::MakeFromZY(Up,Side).ToQuat();
                    double Depth=Side.Size()*D/W;
                    FVector Dest=Mesh->GetComponentLocation()-Base+Center-Target.GetAxisX()*Depth;
                    B.P=FMath::Lerp(B.P,Dest,Match);
                    B.Q=FQuat::Slerp(B.Q,Target,Match);
                    E=FMath::Lerp(E,FVector(Depth,Side.Size(),Up.Size()),Match);
                    break;
                }
            }
            FVector X=B.Q.GetAxisX()*E.X,Y=B.Q.GetAxisY()*E.Y,Z=B.Q.GetAxisZ()*E.Z;
            auto Face=[&](FVector O,FVector Right,FVector Up,int A,int B0,int Width,int Height){
                if(Height==6)B0+=6*Segment;
                FVector Center=B.P+O;
                const int J=V.Num();
                V.Append({Center-Right+Up,Center+Right+Up,Center+Right-Up,Center-Right-Up});
                for(int L=0;L<4;L++){
                    N.Add(O.GetSafeNormal());Color.Add(FLinearColor::White);
                    UV.Add(FVector2D((Atlas[I][0]+A+((L==1||L==2)?Width:0))/64.,(Atlas[I][1]+B0+(L>=2?Height:0))/64.));
                }
                Index.Append({J,J+1,J+2,J,J+2,J+3});
            };
            Face(X,-Y,Z,D,D,W,Ht);Face(-X,Y,Z,D+W+D,D,W,Ht);
            Face(Y,X,Z,0,D,D,Ht);Face(-Y,-X,Z,D+W,D,D,Ht);
            Face(Z,-Y,-X,D,0,W,D);Face(-Z,-Y,X,D+W,0,W,D);
            }
        }
        Skin->SetVisibility(true);Skin->SetWorldLocation(Base);
        Skin->CreateMeshSection_LinearColor(0,V,Index,N,UV,Color,TArray<FProcMeshTangent>(),false,false);
    }
    bool Tick(ACrbHost* H,ACrbPawn* Pawn,UMaterialInterface* Parent,float Delta,int Mode){
        const auto& S=H->GetState();
        const double Hit=PreviousHP-S.Health;
        PreviousHP=S.Health;Lockout=FMath::Max(0.,Lockout-Delta);
        if (!CrbDeathOptions::Enabled() && (S.bDead || Dead || Returning)) {
            Dead=S.bDead;
            Active=Returning=Split=false;
            if (Skin.IsValid()) Skin->SetVisibility(false);
            return false;
        }
        if(H->IsEldenCombatActive()) { if(S.bDead && !Dead) Begin(H,false,false); }
        else if(S.bDead && (!Dead || (Blast && !Split))) Begin(H,Blast,false);
        if(Dead && !S.bDead) Begin(H,false,true);
        else if(!H->IsEldenCombatActive() && !Active && !S.bDead && Lockout<=0 && Hit>0 && (Hit>=6 || (S.HurtTime>0 && S.VX*S.VX+S.VZ*S.VZ>.35)))Begin(H,false,false);
        Dead=S.bDead;
        if(!Active)return false;
        Age+=Delta;
        double Wait=Returning?0.:1.07;
        bool First=Mode==0;
        if(!Dead && Age>Wait+(Returning?2.42:1.33)){
            Active=false;Lockout=.5;if(Skin.IsValid())Skin->SetVisibility(false);return false;
        }
        FVector Bend[6]{};
        if(Returning){
            Base=H->Coords.ToUE(S.X,S.Y,S.Z);
            Facing=FRotator(0,H->ViewRotation().Yaw,0).Quaternion();
            auto Ease=[this](double A,double B){return FMath::SmoothStep(A,B,Age);};
            double Push=Ease(.04,.65), Rise=Ease(.79,1.46);
            double Sweep=Ease(.045,.84);
            double RearAngle=-81.*(1.-Ease(.045,.46));
            double HipHeight=12.5+37.5*FMath::Cos(FMath::DegreesToRadians(RearAngle))+25.*Rise;
            double Brush=Ease(1.26,1.56)*(1.-Ease(1.74,2.11));
            // Let the knees absorb extension, then settle through a small exhale.
            double Settle=Ease(1.31,1.56)*(1.-Ease(1.56,1.96));
            HipHeight-=2.4*Settle;
            double Lean=78.-38.*Push-40.*Rise+5.*Brush-3.*Settle;
            FVector Hip((-21.+15.*Push)*(1.-Rise), -3.*(Push-Rise),HipHeight);
            FQuat Spine=FRotator(-Lean,0,0).Quaternion();
            Body& T=Part[0];
            T.Q=Facing*Spine;
            T.P=Facing.RotateVector(Hip)+T.Q.GetAxisZ()*37.5;
            Part[1].Q=Facing*FRotator(-Lean*.55-13.*Brush,-22.*Brush,0).Quaternion();
            Part[1].P=T.P+T.Q.GetAxisZ()*37.5+Part[1].Q.GetAxisZ()*25.;
            // Contact targets in facing space. Plant the palms before pulling the left foot under the hip.
            for(int I=2;I<6;++I){
                bool Arm=I<4;
                double Y=Stand(I).Y;
                FVector Root=Hip+Spine.RotateVector(FVector(0,Y,Arm?69.5:0.));
                FVector Goal;
                if(Arm){
                    double Release=I==2?Ease(.37,.93):Ease(.56,1.07);
                    Goal=FMath::Lerp(FVector(54,Y,11),Root+FVector(0,0,-74),Release);
                    Goal.Z=FMath::Max(11.,Goal.Z);
                    if(I==3){
                        // Arc in front of the chest and keep the reach inside the elbow limit.
                        double Stroke=Ease(1.55,1.84);
                        Goal=FMath::Lerp(Goal,FVector(25,-22.-5.*Stroke,142.-21.*Stroke),Brush);
                        Goal.X+=24.*FMath::Sin(PI*Brush);
                    }
                }else{
                    // Sagittal hinge, continuous from prone through kneeling. The rear
                    // knee supports the pelvis while the lead leg folds underneath.
                    double Degrees=I==4 ? FMath::Lerp(-81.,68.,Sweep)*(1.-Rise)
                                         : RearAngle+18.*FMath::Sin(PI*Rise);
                    double Angle=FMath::DegreesToRadians(Degrees);
                    FVector Knee=Root+37.5*FVector(FMath::Sin(Angle),0,-FMath::Cos(Angle));
                    double Heel=11.8*(1.-Rise);
                    double Vertical=FMath::Clamp(Knee.Z-Heel,0.,37.5);
                    double Back=FMath::Sqrt(FMath::Max(0.,37.5*37.5-Vertical*Vertical));
                    FVector Foot=Knee-FVector(Back,0,Vertical);
                    if(I==4 && Age>.69){
                        // Plant the leading foot under the final stance. Solve on the
                        // forward branch only once the knee has passed the hip.
                        Foot.X=FMath::Lerp(Foot.X,0.,Ease(.69,.82));
                        FVector Chord=Foot-Root;
                        double Bow=FMath::Sqrt(FMath::Max(0.,1406.25-.25*Chord.SizeSquared()));
                        Knee=Root+.5*Chord+FVector(-Chord.Z,0,Chord.X).GetSafeNormal()*Bow;
                    }
                    Bend[I]=Facing.RotateVector(Knee);
                    Part[I].P=Facing.RotateVector(Foot);
                    continue;
                }
                FVector Axis=(Goal-Root).GetSafeNormal();
                double Reach=FMath::Clamp((Goal-Root).Size(),.01,74.5);
                FVector Pole(-.82,Y*.019,-.24);
                if(I==3)Pole=FMath::Lerp(Pole,FVector(.25,.9,-1.),Ease(1.18,1.45)*(1.-Ease(1.87,2.16)));
                FVector Side=(Pole-Axis*FVector::DotProduct(Pole,Axis)).GetSafeNormal();
                FVector Mid=Root+Axis*(Reach*.5)+Side*FMath::Sqrt(1406.25-Reach*Reach*.25);
                Mid.Z=FMath::Max(12.,Mid.Z);
                Bend[I]=Facing.RotateVector(Mid);
                Part[I].P=Facing.RotateVector(Root+Axis*Reach);
            }
        }else if(Age<Wait || Dead){
            if(Age<4.5){
                Accum+=FMath::Min(.1f,Delta);
                while(Accum>=1./90.){Step(H,1./90.);Accum-=1./90.;}
            }
        }else{
            const FVector Feet=H->Coords.ToUE(S.X,S.Y,S.Z);
            FVector DeltaBase=Feet-Base;
            for(auto& B:Part)B.P-=DeltaBase;
            Base=Feet;
            Facing=FRotator(0,H->ViewRotation().Yaw,0).Quaternion();
            double Time=Age-Wait;
            for(int I=0;I<6;I++){
                Body& B=Part[I];
                double Delay=I==1?0.:I>=4?.23:.11;
                double Phase=FMath::SmoothStep(Delay,1.25,Time);
                double Brace=FMath::Sin(Phase*PI);
                FVector Target=Stand(I);
                Target.X+=Brace*(I==2?37.:I==3?18.:I==1?25.:10.);
                Target.Z-=Brace*(I==2||I==3?59.:I>=4?9.:26.);
                FQuat Goal=Facing*FRotator(Brace*(I==1?-12.:I>=4?28.:-27.),0,0).Quaternion();
                double Blend=1.-FMath::Exp(-Delta*(5.+Phase*18.)*FMath::SmoothStep(Delay,Delay+.22,Time));
                B.P=FMath::Lerp(B.P,Facing.RotateVector(Target),Blend);
                B.Q=FQuat::Slerp(B.Q,Goal,Blend);
            }
        }
        Draw(H,Parent,First,Returning?Bend:nullptr);
        double Mix=Dead?1.:1.-FMath::SmoothStep(Wait+.78,Wait+1.32,Age);
        FRotator Look=H->ViewRotation();
        FVector Pivot=Base+(First?Part[1].P+Part[1].Q.GetAxisX()*12.:Part[0].P);
        if(First){
            // Keep the first-person view clear of the grounded torso. Blast
            // fragments move independently, so the eye stays near the impact.
            Pivot=Split?Base+FVector(0,0,102.-54.*FMath::SmoothStep(0.,1.3,Age)):
                Pivot+FVector(0,0,26.*Mix)-Look.Vector()*27.*Mix;
            double Roll=FMath::SmoothStep(.05,.71,Age);
            if(Returning)Roll=1.;
            FRotator BodyView=Part[1].Q.Rotator();
            Look.Roll=FMath::Clamp(BodyView.Roll,-26.,26.)*Mix*Roll;
            Look.Pitch=FMath::Lerp(Look.Pitch,-52.-9.*FMath::Sin(Age*4.),Mix*Roll);
            Pivot=FMath::Lerp(H->EyeLocationUE(),Pivot,Mix);
        }else{
            Look.Pitch=FMath::Lerp(Look.Pitch,Mode==1?-16.:16.,Mix);
            Look.Yaw+=Mix*19.*FMath::SmoothStep(.0,2.4,Age);
            Pivot=FMath::Lerp(H->EyeLocationUE(),Pivot,Mix);
        }
        Pawn->Present(Pivot,Look,Mode,H,FTransform::Identity);
        if(Returning && !First && H->IsEldenCombatActive() && Age>1.36 && Pawn->Camera){
            // Settle into the same shoulder shot as the live rig before release.
            const FTransform RiseView=Pawn->Camera->GetComponentTransform();
            Pawn->PresentOrbit(H->AvatarCameraPivot,H->ViewRotation(),H->AvatarCameraDistance);
            FTransform Blended;
            Blended.Blend(RiseView,Pawn->Camera->GetComponentTransform(),FMath::SmoothStep(1.36,2.33,Age));
            Pawn->Camera->SetWorldTransform(Blended);
        }
        return true;
    }
};
