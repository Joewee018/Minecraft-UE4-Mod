// Blender export, in centimetres. Immutable after first load, shared by meshing jobs.
struct FCarvingTri {
    FVector3f V[3];
    uint8 R,G,B,Finish;
};
static_assert(sizeof(FCarvingTri)==40);
// Orthographic samples from the actual Blender surfaces. Dense terrain can
// keep the same pigments and finishes without emitting every buried pebble.
struct FCarvingSkin {
    static constexpr int Res=5;
    struct FSample {
        float Depth=-10000.f;
        FLinearColor Ink=FLinearColor::Black;
        int Finish=72;
    };
    FSample Grid[6][Res][Res];
    static int Axis(int Face){return Face/2;}
    static int FaceFor(const FVector& N){
        const int A=N.GetAbs().GetMax()==FMath::Abs(N.Z)?2:FMath::Abs(N.X)>FMath::Abs(N.Y)?0:1;
        return 2*A+(N[A]>0?1:0);
    }
    void Bake(const TArray<FCarvingTri>& Mesh){
        for(const auto& Tri:Mesh){
            const FVector A(Tri.V[0]), B(Tri.V[1]), C(Tri.V[2]);
            const FVector E=B-A,F=C-A;
            for(int K=0;K<3;K++){
                int I=(K+1)%3,J=(K+2)%3;
                double Det=E[I]*F[J]-F[I]*E[J];
                if(FMath::Abs(Det)<.0001)continue;
                for(int Y=0;Y<Res;Y++){
                    double V=(Y-2)*23.-A[J];
                    if(V<FMath::Min3(0.,E[J],F[J])||V>FMath::Max3(0.,E[J],F[J]))continue;
                    for(int X=0;X<Res;X++){
                        double U=(X-2)*23.-A[I];
                        double P=(U*F[J]-V*F[I])/Det,Q=(E[I]*V-E[J]*U)/Det;
                        if(P<0 || Q<0 || P+Q>1.)continue;
                        for(int Sign:{-1,1}){
                            auto& Sample=Grid[2*K+(Sign>0)][Y][X];
                            float Depth=Sign*(A[K]+P*E[K]+Q*F[K]);
                            if(Depth<=Sample.Depth)continue;
                            Sample.Depth=Depth;
                            Sample.Ink=FLinearColor(Tri.R/255.f,Tri.G/255.f,Tri.B/255.f);
                            Sample.Finish=Tri.Finish;
                        }
                    }
                }
            }
        }
    }
};
struct FBlockLibrary {
    TArray<FString> Names;
    TArray<TArray<FCarvingTri>> Meshes;
    TArray<FCarvingSkin> Skins;
    FBlockLibrary(){
        const FString Folder=FPaths::ProjectContentDir()/TEXT("Lapidary");
        TArray<uint8> Bytes;
        if(!FFileHelper::LoadFileToStringArray(Names,*(Folder/TEXT("blocks.txt"))) || Names.Num()!=150 ||
           !FFileHelper::LoadFileToArray(Bytes,*(Folder/TEXT("blocks.bin"))))return;
        int32 At=0;
        for(int i=0;i<150;++i){
            int32 Count=0;
            if(At+4>Bytes.Num())return;
            FMemory::Memcpy(&Count,Bytes.GetData()+At,4);At+=4;
            if(Count<=0||Count>18000||At+Count*40>Bytes.Num())return;
            auto& Part=Meshes.AddDefaulted_GetRef();
            Part.SetNumUninitialized(Count);
            FMemory::Memcpy(Part.GetData(),Bytes.GetData()+At,Count*40);At+=Count*40;
            Skins.AddDefaulted_GetRef().Bake(Part);
        }
        UE_LOG(LogTemp,Display,TEXT("Lapidary loaded %d Blender models"),Meshes.Num());
    }
    int Index(const FString& State) const {
        int32 Start=State.Find(TEXT("minecraft:"));
        if(Start==INDEX_NONE)return INDEX_NONE;
        Start+=10;
        int32 End=Start;
        while(End<State.Len()&&(FChar::IsAlnum(State[End])||State[End]=='_'))++End;
        return Names.IndexOfByKey(State.Mid(Start,End-Start));
    }
};
static const FBlockLibrary& BlockLibrary(){static const FBlockLibrary Lib;return Lib;}

struct FShard {
    FVector Pos,Vel,Size,Axis;
    FLinearColor Tint;
    double Life,Spin;
};
struct FCarvingFx {
    TArray<FShard> Shards;
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    FIntVector Target=FIntVector::ZeroValue;
    float Amount=0;
    double Last=0;
    bool Dirty=false;
    void Receive(const TSharedPtr<FJsonObject>& J,double Stage){
        Target=FIntVector(int32(J->GetNumberField(TEXT("x"))),int32(J->GetNumberField(TEXT("y"))),int32(J->GetNumberField(TEXT("z"))));
        Dirty=true;
        Amount=float(FMath::Clamp(Stage,0.,1.));
        if(Stage>=0)return;
        const int Id=BlockLibrary().Names.IndexOfByKey(J->GetStringField(TEXT("material")));
        if(!BlockLibrary().Meshes.IsValidIndex(Id))return;
        const auto& Model=BlockLibrary().Meshes[Id];
        const bool Leaf=Id>=37&&Id<=45;
        const bool Timber=(Id>=20&&Id<=36)||Id==70||Id==71||Id==79||Id==80||Id==83||Id==89||Id==90||Id==93;
        const bool Grain=Id==14||Id==15||Id==18||Id==64;
        FRandomStream RNG(int32(GetTypeHash(Target)^uint32(FPlatformTime::Cycles())));
        for(int i=0;i<(Grain?58:Leaf?28:20)&&Shards.Num()<180;++i){
            const auto& Tri=Model[RNG.RandRange(0,Model.Num()-1)];
            FVector V=FVector(Tri.V[0])*.01;
            FVector P=FVector(Target)+FVector(.5)+FVector(-V.Y,V.Z,V.X);
            FVector Speed=(P-FVector(Target)-FVector(.5))*RNG.FRandRange(1.2f,3.2f)+FVector(0,Leaf?.42:1.8,0);
            double S=RNG.FRandRange(.65f,1.55f);
            FVector Radius=(Id>=65&&Id<=69)?FVector(3.7,.47,5.4):Leaf?FVector(5,2,.24):Timber?FVector(1,1,6):Grain?FVector(.85):FVector(3.4,1.6,2.2);
            Shards.Add(FShard{P,Speed,Radius*S,RNG.VRand(),FLinearColor::FromSRGBColor(FColor(Tri.R,Tri.G,Tri.B)),Leaf?1.65:.88,RNG.FRandRange(-12.f,12.f)});
        }
    }
    void Tick(FCrbWorld& World,AActor* Actor,const FCrbCoords& Space){
        if(Dirty||Amount>0){
            FVector P=Space.ToUE(Target.X+.5,Target.Y+.5,Target.Z+.5);
            for(int i=0;i<2;i++)if(auto* Mat=World.GetMaterials()[i])
                Mat->SetVectorParameterValue(TEXT("MineCenter"),FLinearColor(P.X,P.Y,P.Z,Amount));
            Dirty=false;
        }
        double Now=FPlatformTime::Seconds(),Dt=FMath::Clamp(Now-Last,0.,.045);Last=Now;
        if(Shards.IsEmpty())return;
        if(!Mesh.IsValid()){
            auto* Part=NewObject<UProceduralMeshComponent>(Actor);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crb/M_CrbVertexColor.M_CrbVertexColor")));
            Part->RegisterComponent();Mesh=Part;
        }
        TArray<FVector> V,N;TArray<int32> I;TArray<FLinearColor> C;
        for(int i=Shards.Num()-1;i>=0;i--){
            auto& S=Shards[i];
            S.Life-=Dt;
            if(S.Life<=0){Shards.RemoveAtSwap(i);continue;}
            bool Leaf=S.Size.Z<.5;
            S.Vel.Y-=Dt*(Leaf?2.:9.81);
            if(Leaf)S.Vel.X+=Dt*FMath::Sin(S.Life*9.+S.Spin)*3.;
            FVector Next=S.Pos+S.Vel*Dt;
            if(S.Vel.Y<0&&World.IsSolidAt(FIntVector(FMath::FloorToInt(Next.X),FMath::FloorToInt(Next.Y),FMath::FloorToInt(Next.Z)))){
                Next.Y=S.Pos.Y;S.Vel*=.54;S.Vel.Y*=-.5;S.Spin*=.55;
            }
            S.Pos=Next;
            FVector Center=Space.ToUE(Next.X,Next.Y,Next.Z);
            FQuat Rot(S.Axis,S.Spin*S.Life);
            FVector A=Rot.GetAxisX()*S.Size.X,B=Rot.GetAxisY()*S.Size.Y,D=Rot.GetAxisZ()*S.Size.Z;
            FVector Points[]={A,-A,B,-B,D,-D};
            for(int k=0;k<8;k++){
                int32 Base=V.Num();
                FVector Face=(Points[k&1]+Points[2+((k>>1)&1)]+Points[4+(k>>2)]).GetSafeNormal();
                for(int m=0;m<3;m++){
                    V.Add(Center+Points[2*m+((k>>m)&1)]*FMath::Min(1.,S.Life*5.));
                    N.Add(Face);C.Add(S.Tint);
                }
                I.Append({Base,Base+1,Base+2});
            }
        }
        if(V.IsEmpty())Mesh->ClearAllMeshSections();
        else Mesh->CreateMeshSection_LinearColor(0,V,I,N,TArray<FVector2D>(),C,TArray<FProcMeshTangent>(),false);
    }
};
static TMap<FCrbWorld*,FCarvingFx> CarvingEffects;
