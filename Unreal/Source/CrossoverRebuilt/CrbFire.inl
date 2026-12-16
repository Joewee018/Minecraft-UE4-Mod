// Game-thread mirror of vanilla fire states. Never schedules or changes a block.
struct FCrbBurn {
    FVector From=FVector::ZeroVector;
    double Born=0, Out=-1;
    float Soot=0;
    int Kind=0;
    bool Settled=false;
};
struct FCrbFireField {
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    TMap<int32,int32> Types;
    TMap<FIntVector,FCrbBurn> Cells;
    bool Dirty=true;
    FVector Anchor=FVector::ZeroVector;
    void Register(FCrbModel& Model,int32 Kind,const TArray<TSharedPtr<FJsonValue>>* Faces){
        // Campfire logs and coals stay textured. Only replace the crossed flame sprites.
        const int32 Original=Model.Quads.Num();
        if(Faces){
            for(int32 I=Faces->Num()-1;I>=0;--I){
                const int32 Face=int32((*Faces)[I]->AsNumber());
                if(Model.Quads.IsValidIndex(Face))Model.Quads.RemoveAt(Face,1,EAllowShrinking::No);
            }
        }else Model.Quads.Reset();
        Types.Add(Model.Id,Kind+(Faces?2:0));
        Dirty=true;
        UE_LOG(LogTemp,Display,TEXT("Fire volume: kind=%d pack=%d camp=%d replaced=%d retained=%d"),
            Kind,int(Model.bOptimum),Faces?1:0,Original-Model.Quads.Num(),Model.Quads.Num());
    }
    void Update(FCrbWorld& World,const TMap<FIntVector,FCrbSection>& Sections,AActor* Owner,const FCrbCoords& Coords){
        if(!Owner||!Owner->GetWorld()||(Types.IsEmpty()&&Cells.IsEmpty()))return;
        const double Now=Owner->GetWorld()->GetTimeSeconds();
        const FVector NextAnchor(Coords.AX,Coords.AY,Coords.AZ);
        bool Changed=!Anchor.Equals(NextAnchor);
        Anchor=NextAnchor;
        if(Dirty){
            Dirty=false;
            TMap<FIntVector,int32> Seen;
            for(const auto& KV:Sections){
                const auto& S=KV.Value;
                if(S.bEmpty||S.Indices.Num()!=4096)continue;
                if(!S.Palette.ContainsByPredicate([this](int32 Id){return Types.Contains(Id);}))continue;
                for(int32 i=0;i<4096;i++){
                    const int32* Kind=Types.Find(S.Palette[S.Indices[i]]);
                    if(Kind)Seen.Add(S.Pos*16+FIntVector(i&15,i>>8,(i>>4)&15),*Kind);
                }
            }
            for(auto& KV:Cells)if(!Seen.Contains(KV.Key)&&KV.Value.Out<0){
                KV.Value.Out=Now;Changed=true;
            }
            for(const auto& KV:Seen){
                const FIntVector B=KV.Key;
                const auto* Old=Cells.Find(B);
                if(Old&&Old->Out<0&&Old->Kind==KV.Value)continue;
                FCrbBurn Flame;
                Flame.Kind=KV.Value;Flame.Born=Now;
                if(Flame.Kind>2)Flame.Soot=.58f;
                // Only previously visible neighbours can be donors, including a just-consumed cell.
                double Best=6.1;
                for(int X=-2;X<=2;X++)for(int Y=-2;Y<=2;Y++)for(int Z=-2;Z<=2;Z++){
                    const FIntVector D(X,Y,Z);
                    int D2=X*X+Y*Y+Z*Z;
                    if(!D2||D2>=Best)continue;
                    const auto* Donor=Cells.Find(B+D);
                    if(!Donor||Donor->Born>=Now|| (Donor->Out>=0&&Now-Donor->Out>.28))continue;
                    Best=D2;Flame.From=FCrbCoords::NormalToUE(FVector(D));
                }
                // Inspect the support and any fuel face to which a wall flame is attached.
                const auto* Fire=World.Model(World.StateAt(B));
                for(int Side=0;Side<6;Side++){
                    static const TCHAR* Attach[]={TEXT(""),TEXT("up=true"),TEXT("north=true"),TEXT("south=true"),TEXT("west=true"),TEXT("east=true")};
                    if(Side&&(!Fire||!Fire->State.Contains(Attach[Side])))continue;
                    const auto* Fuel=World.Model(World.StateAt(B+FCrbCoords::DirectionInt(Side)));
                    if(!Fuel)continue;
                    const FString& S=Fuel->State;
                    const bool Heavy=S.Contains(TEXT("wool"))||S.Contains(TEXT("carpet"))||S.Contains(TEXT("coal"))||S.Contains(TEXT("hay_block"));
                    const bool Wood=S.Contains(TEXT("_log"))||S.Contains(TEXT("_wood"))||S.Contains(TEXT("planks"))||S.Contains(TEXT("bookshelf"))||S.Contains(TEXT("_fence"))||S.Contains(TEXT("barrel"));
                    Flame.Soot=FMath::Max(Flame.Soot,Heavy?.97f:Wood?.78f:S.Contains(TEXT("leaves"))?.38f:0.f);
                }
                UE_LOG(LogTemp,Verbose,TEXT("Fire cell %s kind=%d soot=%.2f reach=%.2f"),*B.ToString(),Flame.Kind,Flame.Soot,Flame.From.Size());
                Cells.Add(B,Flame);Changed=true;
            }
        }
        for(auto It=Cells.CreateIterator();It;++It)if(It.Value().Out>=0&&Now-It.Value().Out>2.4){It.RemoveCurrent();Changed=true;}
        for(auto& KV:Cells)if(!KV.Value.Settled&&Now-KV.Value.Born>3.){
            KV.Value.Settled=true;KV.Value.From=FVector::ZeroVector;Changed=true;
        }
        if(!Changed)return;
        if(Cells.IsEmpty()){if(Mesh.IsValid())Mesh->ClearAllMeshSections();return;}
        if(!Mesh.IsValid()){
            auto* Part=NewObject<UProceduralMeshComponent>(Owner);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetCastShadow(false);
            Part->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crb/M_CrbFire.M_CrbFire")));
            Part->RegisterComponent();Mesh=Part;
        }
        TArray<FVector> Vert;
        TArray<int32> I;
        TArray<FVector2D> XY,ZTime,Flow,Meta;
        TArray<FLinearColor> C;
        for(const auto& KV:Cells){
            const FIntVector& B=KV.Key;
            const auto& F=KV.Value;
            const FVector Root=Coords.ToUE(B.X+.5,B.Y+(F.Kind>2?.34:0.),B.Z+.5);
            const int Base=Vert.Num();
            const float Seed=(GetTypeHash(B)%997)/997.f;
            for(int k=0;k<8;k++){
                FVector P((k&1)?.82:-.82,(k&2)?.82:-.82,(k&4)?3.45:0.);
                // Extend the proxy only toward the donor for the ignition front.
                P+=FVector((k&1)?FMath::Max(0.,F.From.X):FMath::Min(0.,F.From.X),
                           (k&2)?FMath::Max(0.,F.From.Y):FMath::Min(0.,F.From.Y),
                           (k&4)?0.:FMath::Min(0.,F.From.Z));
                Vert.Add(Root+P*100.);
                XY.Emplace(P.X,P.Y);ZTime.Emplace(P.Z,F.Settled?-1.:FMath::Fmod(F.Born,32.));
                Flow.Emplace(F.From.X,F.From.Y);Meta.Emplace(F.From.Z,F.Out<0?-1.:FMath::Fmod(F.Out,32.));
                C.Emplace(F.Soot,(F.Kind==2||F.Kind==4)?1.f:0.f,Seed,1.f);
            }
            // Unreal front faces are clockwise. Shader integrates from the far surface.
            for(int j:{0,1,3,0,3,2,4,6,7,4,7,5,0,4,5,0,5,1,2,3,7,2,7,6,0,2,6,0,6,4,1,5,7,1,7,3})I.Add(Base+j);
        }
        Mesh->CreateMeshSection_LinearColor(0,Vert,I,TArray<FVector>(),XY,ZTime,Flow,Meta,C,TArray<FProcMeshTangent>(),false,false);
    }
};
static TMap<FCrbWorld*,FCrbFireField> FireFields;
