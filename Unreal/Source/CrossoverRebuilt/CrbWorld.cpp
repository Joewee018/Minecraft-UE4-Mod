#include "CrbWorld.h"
#include "Engine/World.h"
#include "CrbProtocol.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Actor.h"
#include "Async/Async.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	#include "CrbCarved.inl"
    #include "Lapidary.inl"
    #include "CrbFire.inl"
    static int SurfaceId(const FString& S){
        static const TCHAR* Keys[]={TEXT("grass_block"),TEXT("dirt"),TEXT("cobblestone"),TEXT("stone"),TEXT("_log"),TEXT("_planks"),TEXT("_leaves"),TEXT("sand"),TEXT("iron_ore"),TEXT("diamond_ore"),TEXT("redstone_ore"),TEXT("gold_ore"),TEXT("obsidian"),TEXT("sculk"),TEXT("amethyst"),TEXT("ice"),TEXT("snow"),TEXT("lantern"),TEXT("torch"),TEXT("enchanting_table"),TEXT("crafting_table"),TEXT("furnace"),TEXT("piston"),TEXT("redstone_wire"),TEXT("bricks"),TEXT("short_grass"),TEXT("tall_grass"),TEXT("grass}"),TEXT("_stem"),TEXT("deepslate"),TEXT("magma_block"),TEXT("glass")};
        if(!S.Contains(TEXT("minecraft:")))return 0;
        for(int K=0;K<UE_ARRAY_COUNT(Keys);K++){
            const FString Key(Keys[K]);
            if(S.Contains(Key.StartsWith(TEXT("_")) || K==28?Key:TEXT("minecraft:")+Key))return K+1;
        }
        if(S.Contains(TEXT("_ore")))return 33;
        if(S.Contains(TEXT("stairs"))||S.Contains(TEXT("slab"))||S.Contains(TEXT("fence")))return 6;
        return 0;
    }
    constexpr int32 MaxJobs = 2;
	constexpr int32 MaxAppliesPerTick = 2;
	FORCEINLINE int32 CellIndex(int32 X, int32 Y, int32 Z) { return (Y * 16 + Z) * 16 + X; }

	struct FNeighbor
	{
		bool bValid = false;
		TArray<FCrbModelPtr> Models; // per palette index
		TArray<uint16> Indices;
		TArray<uint8> Light;
		bool bEmpty = true;
	};
	struct FMeshInput
	{
		FIntVector Pos; int32 Revision = 0; int32 ModelVersion = 0;
        uint64 Ticket = 0;
		TArray<FCrbModelPtr> Models; TArray<uint16> Indices; TArray<uint8> Light; bool bEmpty = true;
		TArray<uint8> Water; bool bCapturedWater=false;
        TArray<FColor> CellTints;
        FNeighbor N[6];
	};

    // A continuous world-height curve joins hanging segments even across
    // chunk boundaries. Wall ivy stays against the face it actually grows on.
    static void Ivy(FCrbMeshOut& Out,FVector Center,FIntVector Cell,uint8 Light,FVector Wall,bool Tip){
        const uint32 Key=uint32(Cell.X)*747796405u ^ uint32(Cell.Z)*2891336453u;
        const double Phase=(Key%7919)*.017;
        const bool Hanging=Wall.IsZero();
        const FVector Up(0,0,1);
        const FVector Side=Hanging?FVector(1,0,0):FVector::CrossProduct(Up,Wall);
        const FVector2D Packed(97.+((Light&15)+.5)/16.,((Light>>4)+.5)/16.);
        auto Tri=[&](FVector A,FVector B,FVector C,FLinearColor Color,int Finish){
            const int Start=Out.V[0].Num();
            FVector Normal=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
            for(auto V:{A,B,C}){
                Out.V[0].Add(Center+V);Out.N[0].Add(Normal);
                Out.UV0[0].Add(FVector2D::ZeroVector);Out.UV2[0].Add(FVector2D::ZeroVector);
                Out.UV1[0].Add(Packed+FVector2D(0,Finish));Out.C[0].Add(Color);
            }
            Out.I[0].Append({Start,Start+2,Start+1});
        };
        auto Path=[&](double t){
            double h=Cell.Y+1.-t;
            return Wall*46.+Side*(12.*FMath::Sin(Phase+1.86*h)+3.*FMath::Cos(4.3*h+Phase))+
                (Hanging?FVector(0,9.*FMath::Cos(Phase+2.65*h),0):FVector::ZeroVector)+Up*(50.-100.*t);
        };
        const FLinearColor Bark(.24f,.185f,.08f,.88f);
        FRandomStream Rng(int32(Key+uint32(Cell.Y)*93791u));
        constexpr int Steps=7;
        for(int I=0;I<Steps;++I){
            const FVector A=Path(I/double(Steps)),B=Path((I+1.)/Steps);
            for(auto W:{FVector(1.64,0,0),FVector(0,1.64,0)}){
                Tri(A-W,A+W,B+W,Bark,86);Tri(A-W,B+W,B-W,Bark,86);
            }
            const double Angle=Phase+(I-Cell.Y*Steps)*2.4;
            const FVector Dir=Hanging?FVector(FMath::Cos(Angle),FMath::Sin(Angle),0):
                (Side*((I%2)?1.:-1.)-Wall*.26).GetSafeNormal();
            const FVector Width=Hanging?FVector::CrossProduct(Up,Dir):Up*.88-Wall*.22;
            const double Size=Rng.FRandRange(.68f,1.15f)*(Tip?1.-.085*I:1.);
            const FVector Root=(A+B)*.5, Rib=Root+(Dir*13.-Up*5.)*Size;
            const FVector End=Root+(Dir*22.-Up*23.)*Size;
            const float Hue=Rng.FRandRange(.8f,1.28f);
            const FLinearColor Green(.135f*Hue,.31f*Hue,.087f,.94f);
            for(double Sign:{-1.,1.}){
                FVector Edge=Rib+(Width*Sign*9.-Up*2.-Dir*2.)*Size;
                FVector Lobe=Root+(Width*Sign*6.+Dir*5.+Up*1.4)*Size;
                Tri(Root,Rib,Lobe,Green,58);Tri(Lobe,Rib,Edge,Green,58);Tri(Edge,Rib,End,Green,58);
            }
        }
    }

	FCrbMeshOut BuildMesh(const FMeshInput& In)
	{
		FCrbMeshOut Out; Out.Ticket=In.Ticket; Out.Pos = In.Pos; Out.Revision = In.Revision; Out.ModelVersion = In.ModelVersion;
		if (In.bEmpty) return Out;
        TArray<int32> Families;
        // Normal play follows the active resource stack, including vanilla when disabled.
        static const bool Gallery=FParse::Param(FCommandLine::Get(),TEXT("CrbGallery"))
            || FString(FCommandLine::Get()).Contains(TEXT("-CrbTest=art"));
        for(const auto& Model:In.Models)Families.Add(Gallery&&Model&&!Model->bOptimum?SurfaceId(Model->State):0);
        TArray<int32> Designs;
        const auto& Library=BlockLibrary();
        TArray<bool> Plants;
        for(const auto& Model:In.Models){
            if(!Model){Designs.Add(INDEX_NONE);Plants.Add(false);continue;}
            const auto& State=Model->State;
            const bool Leaf=State.Contains(TEXT("_leaves"));
            int Id=(Leaf || (Gallery&&!Model->bOptimum))?Library.Index(State):INDEX_NONE;
            Designs.Add(Leaf && Id==INDEX_NONE?37:Id);
            Plants.Add((State.Contains(TEXT("grass")) && !State.Contains(TEXT("grass_block"))) ||
                State.Contains(TEXT("fern")) || State.Contains(TEXT("flower")) || State.Contains(TEXT("daisy")) ||
                State.Contains(TEXT("poppy")) || State.Contains(TEXT("dandelion")) || State.Contains(TEXT("orchid")) ||
                State.Contains(TEXT("tulip")) || State.Contains(TEXT("lily_of_the_valley")) || State.Contains(TEXT("allium")) ||
                State.Contains(TEXT("bluet")) || State.Contains(TEXT("rose_bush")) || State.Contains(TEXT("lilac")) || State.Contains(TEXT("peony")));
        }
        int Blades=0, Facets=0, DetailTriangles=0;
        int Population[150]={};
        for(uint16 P:In.Indices)if(Designs.IsValidIndex(P)&&Library.Meshes.IsValidIndex(Designs[P]))++Population[Designs[P]];
		auto Lookup = [&](int32 X, int32 Y, int32 Z, const FCrbModel*& M, uint8& L) -> bool
		{
			if (X >= 0 && X < 16 && Y >= 0 && Y < 16 && Z >= 0 && Z < 16)
			{
				const int32 C = CellIndex(X, Y, Z);
				const uint16 P = In.Indices[C];
				M = In.Models.IsValidIndex(P) ? In.Models[P].Get() : nullptr; L = In.Light[C];
				return true;
			}
			int32 D = -1;
			if (Y < 0) D = 0; else if (Y > 15) D = 1; else if (Z < 0) D = 2; else if (Z > 15) D = 3; else if (X < 0) D = 4; else D = 5;
			const FNeighbor& Nb = In.N[D];
			if (!Nb.bValid) { M = nullptr; L = 0xF0; return false; }
			const int32 C = CellIndex((X + 16) & 15, (Y + 16) & 15, (Z + 16) & 15);
			L = Nb.Light.IsValidIndex(C) ? Nb.Light[C] : 0xF0;
			if (Nb.bEmpty) { M = nullptr; return true; }
			const uint16 P = Nb.Indices[C];
			M = Nb.Models.IsValidIndex(P) ? Nb.Models[P].Get() : nullptr;
			return true;
		};
		for (int32 Y = 0; Y < 16; ++Y) for (int32 Z = 0; Z < 16; ++Z) for (int32 X = 0; X < 16; ++X)
		{
			const int32 C = CellIndex(X, Y, Z);
			const uint16 P = In.Indices[C];
			if (!In.Models.IsValidIndex(P)) { ++Out.Missing; continue; }
			const FCrbModel* M = In.Models[P].Get();
			if (!M) { ++Out.Missing; continue; }
			if (M->bAir || (M->bWaterOnly && In.bCapturedWater) ) continue;
			const uint8 Own = In.Light[C];
            const bool Hanging=M->State.Contains(TEXT("minecraft:cave_vines"));
            if(Hanging || M->State.Contains(TEXT("minecraft:vine}"))){
                const FVector Center=FCrbCoords::DirToUE(FVector(X+.5,Y+.5,Z+.5));
                const FIntVector Cell=In.Pos*16+FIntVector(X,Y,Z);
                if(Hanging && !M->State.Contains(TEXT("berries=true"))){
                    Ivy(Out,Center,Cell,Own,FVector::ZeroVector,!M->State.Contains(TEXT("_plant")));
                    continue;
                }
                if(!Hanging){
                    const TCHAR* Faces[]={TEXT("north=true"),TEXT("south=true"),TEXT("west=true"),TEXT("east=true")};
                    bool Placed=false;
                    for(int F=0;F<4;F++)if(M->State.Contains(Faces[F])){
                        Ivy(Out,Center,Cell,Own,FCrbCoords::NormalToUE(FCrbCoords::DirectionVector(F+2)),false);
                        Placed=true;
                    }
                    if(Placed)continue;
                }
            }
            const int Family=Families[P];
			const int32 L = M->Layer == 2 ? 1 : 0;
			// Neighboring solids hide shared faces, never the entire design.
            const int32 Design=Designs[P];
            const bool HasForm=Library.Meshes.IsValidIndex(Design);
            if(HasForm){
                const FCrbModel* Support=nullptr;uint8 UnderLight=0;
                Lookup(X,Y-1,Z,Support,UnderLight);
                const bool Display=Support&&Support->State.Contains(TEXT("chiseled_polished_blackstone"));
                bool Full=Display || (Design!=56 && Design!=71 && Design!=69 && Design!=80 && Design!=81);
                // Live states retain the authoritative moving geometry.
                if(Design>=79 && Design<100 && (M->State.Contains(TEXT("lit=true"))||M->State.Contains(TEXT("extended=true"))||M->State.Contains(TEXT("open=true"))))Full=false;
                bool Exposed=false, Single=true;
                uint8 Front=Own;
                for(int32 Side=0;Side<6;Side++){
                    const FIntVector Step=FCrbCoords::DirectionInt(Side);
                    const FCrbModel* Neighbor=nullptr;uint8 Value=0;
                    Lookup(X+Step.X,Y+Step.Y,Z+Step.Z,Neighbor,Value);
                    if(Side && Neighbor && !Neighbor->bAir)Single=false;
                    if(Neighbor && Neighbor->bOpaqueCube)continue;
                    Exposed=true;
                    Front=uint8(FMath::Max(Front&15,Value&15)|FMath::Max(Front&240,Value&240));
                }
                if(!Exposed && M->bOpaqueCube)continue;
                const int Cost=Library.Meshes[Design].Num();
                const bool Bush=Design>=37 && Design<=44;
                const uint32 SeedKey=uint32(C)*2654435761u+uint32(In.Pos.X)*747796405u+
                    uint32(In.Pos.Y)*1597334677u+uint32(In.Pos.Z)*2891336453u;
                if(Bush && (!Single || DetailTriangles+Cost>52000) && !Display){
                    // Reconstruct open, double-sided sprays from the Blender pigments
                    // and positions. Stable per-cell orientation, shared ridge vertices.
                    const auto& Form=Library.Meshes[Design];
                    const FVector Center=FCrbCoords::DirToUE(FVector(X+.5,Y+.5,Z+.5));
                    FRandomStream Rng(int32(SeedKey ^ (SeedKey>>15)));
                    const FQuat Pose(FVector::UpVector,Rng.FRandRange(0,6.283185f));
                    const FVector2D Packed(60.+Design+((Front&15)+.5)/16.,((Front>>4)+.5)/16.);
                    const int Count=Design==38?36:30;
                    for(int J=0;J<Count;J++){
                        const auto& T=Form[Rng.RandRange(J*Cost/Count,(J+1)*Cost/Count-1)];
                        const FVector At=Pose.RotateVector(FVector((T.V[0]+T.V[1]+T.V[2])/3.f));
                        const double A=Rng.FRandRange(0,6.283185f);
                        const FVector Dir(FMath::Cos(A),FMath::Sin(A),Rng.FRandRange(-.96f,.64f));
                        const FVector Axis=Dir.GetSafeNormal()*(Design==38?26.:21.);
                        const FVector Wing=FVector(-Dir.Y,Dir.X,Rng.FRandRange(-.65f,.65f))*
                            (T.Finish==86?2.3:Design==38?9.:13.);
                        const FVector Ridge(0,0,T.Finish==86?0.:3.);
                        const FVector Face=FVector::CrossProduct(Axis,Wing).GetSafeNormal();
                        const FVector Delta[]={-Axis,Wing,Ridge,Axis,-Wing};
                        const int Base=Out.V[0].Num();
                        for(const FVector& Offset:Delta){
                            Out.V[0].Add(Center+At+Offset);
                            Out.N[0].Add((Face+.013*Offset).GetSafeNormal());
                            Out.UV0[0].Add(FVector2D::ZeroVector);
                            Out.UV2[0].Add(FVector2D::ZeroVector);
                            Out.UV1[0].Add(Packed+FVector2D(0,T.Finish));
                            Out.C[0].Add(FLinearColor(T.R/255.f,T.G/255.f,T.B/255.f,.9f));
                        }
                        Out.I[0].Append({Base,Base+1,Base+2,Base+2,Base+1,Base+3,
                                         Base,Base+2,Base+4,Base+2,Base+3,Base+4});
                    }
                    continue;
                }
                if(Full && Exposed && DetailTriangles+Cost<=52000 &&
                   (Display || Single || Population[Design]*Cost<=52000)){
                    const FVector Center=FCrbCoords::DirToUE(FVector(X+.5,Y+.5,Z+.5));
                    const auto& Form=Library.Meshes[Design];
                    // Blender authors the ram along +Z and workstations facing -X.
                    // Minecraft north is Unreal -X, east is -Y. Keep the ram upright on walls.
                    FQuat Pose=Bush?FQuat(FVector::UpVector,double(SeedKey%360)*UE_DOUBLE_PI/180.):FQuat::Identity;
                    if(Design==99 || (Design>=84 && Design<=86)){
                        const FString& State=M->State;
                        if(State.Contains(TEXT("facing=south"))) Pose=FQuat(FVector::UpVector,UE_DOUBLE_PI);
                        else if(State.Contains(TEXT("facing=east"))) Pose=FQuat(FVector::UpVector,UE_DOUBLE_HALF_PI);
                        else if(State.Contains(TEXT("facing=west"))) Pose=FQuat(FVector::UpVector,-UE_DOUBLE_HALF_PI);
                        if(Design==99 && !State.Contains(TEXT("facing=up"))){
                            Pose=Pose*FQuat(FVector::RightVector,State.Contains(TEXT("facing=down"))?UE_DOUBLE_PI:-UE_DOUBLE_HALF_PI);
                        }
                    }
                    const int Layer=(Design==19||Design==68||Design==69)?1:0;
                    const FVector2D Packed(60.+Design+((Front&15)+.5)/16.,((Front>>4)+.5)/16.);
                    for(const FCarvingTri& Tri:Form){
                        const FVector A(Tri.V[0]),B(Tri.V[1]),Cpos(Tri.V[2]);
                        const FVector Face=Pose.RotateVector(FVector::CrossProduct(B-A,Cpos-A).GetSafeNormal());
                        const int32 Start=Out.V[Layer].Num();
                        const FLinearColor Pigment(Tri.R/255.f,Tri.G/255.f,Tri.B/255.f,.84f+.16f*FMath::Max(0.,Face.Z));
                        for(int32 K=0;K<3;K++){
                            Out.V[Layer].Add(Center+Pose.RotateVector(FVector(Tri.V[K])));
                            Out.N[Layer].Add(Face);
                            Out.UV0[Layer].Add(FVector2D::ZeroVector);
                            // Preserve book coordinates across chunk boundaries and origin rebases.
                            Out.UV2[Layer].Add(Design==88 ? FVector2D(Tri.V[K].X,Tri.V[K].Y) : FVector2D::ZeroVector);
                            Out.UV1[Layer].Add(Packed+FVector2D(0,Tri.Finish));
                            Out.C[Layer].Add(Pigment);
                        }
                        Out.I[Layer].Append({Start,Start+2,Start+1});
                    }
                    DetailTriangles+=Form.Num();continue;
                }
            }
            const bool Skin=HasForm && M->bOpaqueCube && (Design<79 || Design>=100 || Design==83 || Design==89)
                && Design!=56 && Design!=71 && !M->State.Contains(TEXT("snowy=true"));
            for (const FCrbQuad& Q : M->Quads)
			{
				// The cutout material already draws both sides. Vanilla plant
                // models often export the same card twice with opposite normals.
                if(Plants[P] && Q.Cull<0){
                    bool Repeat=false;
                    for(const FCrbQuad& Prev:M->Quads){
                        if(&Prev==&Q)break;
                        int Same=0;
                        for(const auto& V:Q.Pos)for(const auto& U:Prev.Pos)if(V.Equals(U,.00001)){Same++;break;}
                        if(Same==4){Repeat=true;break;}
                    }
                    if(Repeat)continue;
                }
                uint8 QuadLight = Own;
				if (Q.Cull >= 0)
				{
					const FIntVector D = FCrbCoords::DirectionInt(Q.Cull);
					const FCrbModel* NM = nullptr; uint8 NL = 0xF0;
					Lookup(X + D.X, Y + D.Y, Z + D.Z, NM, NL);
					if (NM && NM->bOpaqueCube) continue;
					// Same translucent block on both sides (water/glass runs): hide the shared face.
					if (NM && (M->Layer == 2 || M->bCullSame) && NM->Id == M->Id) continue;
					QuadLight = NL;
				}
				else if (M->bOpaqueCube)
				{
					const FIntVector D = FCrbCoords::DirectionInt(Q.Face);
					const FCrbModel* NM = nullptr; uint8 NL = 0xF0;
					Lookup(X + D.X, Y + D.Y, Z + D.Z, NM, NL);
					QuadLight = NL;
				}
				const float Block = ((QuadLight & 15) + 0.5f) / 16.f;
				const float Sky = (((QuadLight >> 4) & 15) + 0.5f) / 16.f;
				static const float ShadeByFace[6] = { 0.5f, 1.0f, 0.8f, 0.8f, 0.6f, 0.6f };
				const float Shade = Q.Shade ? ShadeByFace[FMath::Clamp<int32>(Q.Face, 0, 5)] : 1.f;
				const FColor Tint = Q.bCellTint && In.CellTints.IsValidIndex(C) && In.CellTints[C].A ? In.CellTints[C] : Q.Tint;
                const FLinearColor Color(Tint.R / 255.f, Tint.G / 255.f, Tint.B / 255.f, Shade);
				const FVector E1 = Q.Pos[1] - Q.Pos[0], E2 = Q.Pos[2] - Q.Pos[0];
				FVector McN = FVector::CrossProduct(E1, E2).GetSafeNormal();
				if (McN.IsNearlyZero()) McN = FCrbCoords::DirectionVector(Q.Face);
				const FVector Normal = FCrbCoords::NormalToUE(McN);
				// Vanilla "smooth lighting" (AmbientOcclusionFace) for axis-aligned faces on the block boundary:
				// each vertex averages light from the face cell and its two side / one corner neighbours and darkens
				// by 0.2 per occluding opaque cube.
				const bool bSmooth = Q.Cull >= 0 || M->bOpaqueCube;
				const FIntVector D = FCrbCoords::DirectionInt(Q.Face);
				const int32 Axis = D.X != 0 ? 0 : (D.Y != 0 ? 1 : 2);
				const int32 TA = Axis == 0 ? 1 : 0, TB = Axis == 2 ? 1 : 2; // the two tangent axes
				// The installer stitches the 16 connected grass tiles in atlas order.
                // Section origins are multiples of 16, including west and north of zero.
                const bool GrassRepeat=M->bOptimum && Q.Face==1 && M->State.Contains(TEXT("minecraft:grass_block"));
                FVector2D UVLo=Q.UV[0], UVHi=UVLo;
                if(GrassRepeat || Plants[P])for(int N=1;N<4;++N){
                    UVLo.X=FMath::Min(UVLo.X,Q.UV[N].X);
                    UVLo.Y=FMath::Min(UVLo.Y,Q.UV[N].Y);
                    UVHi.X=FMath::Max(UVHi.X,Q.UV[N].X);
                    UVHi.Y=FMath::Max(UVHi.Y,Q.UV[N].Y);
                }
                const int32 Base = Out.V[L].Num();
                if(Skin && Q.Cull>=0){
                    // Skip the grass tint overlay. The scanned side already contains its sod.
                    if(Design==0 && Q.bCellTint && Q.Cull>=2)continue;
                    const int Face=FCarvingSkin::FaceFor(Normal);
                    const int AxisIndex=FCarvingSkin::Axis(Face);
                    const auto& Grid=Library.Skins[Design].Grid[Face];
                    constexpr int R=FCarvingSkin::Res;
                    for(int Row=0;Row<R;Row++)for(int Col=0;Col<R;Col++){
                        const double U=Col/double(R-1), V=Row/double(R-1);
                        const FVector Pt=FCrbCoords::DirToUE(Q.Pos[0]+U*E1+V*(Q.Pos[3]-Q.Pos[0]));
                        const FVector Rel=Pt-FCrbCoords::DirToUE(FVector(.5,.5,.5));
                        auto Bin=[](double Val){return FMath::Clamp(FMath::RoundToInt(Val/25.+2.),0,4);};
                        const auto& Sample=Grid[Bin(Rel[(AxisIndex+2)%3])][Bin(Rel[(AxisIndex+1)%3])];
                        const bool Interior=Row>0 && Col>0 && Row<R-1 && Col<R-1;
                        const double Relief=Interior?FMath::Clamp(double(Sample.Depth)-50.,-2.,2.5):0.;
                        FLinearColor Ink=Sample.Depth>-1000?Sample.Ink:Grid[2][2].Ink;
                        Ink.A=Shade;
                        Out.V[L].Add(FCrbCoords::DirToUE(FVector(X,Y,Z))+Pt+Normal*Relief);
                        Out.N[L].Add(Normal);
                        Out.UV0[L].Add(FVector2D::ZeroVector);
                        Out.UV2[L].Add(FVector2D::ZeroVector);
                        Out.UV1[L].Add(FVector2D(60.+Design+Block,Sky+Sample.Finish));
                        Out.C[L].Add(Ink);
                        int I=Base+Row*R+Col;
                        if(Row && Col)Out.I[L].Append({I-R-1,I-R,I,I-R-1,I,I-1});
                    }
                }else{
				for (int32 K = 0; K < 4; ++K)
				{
					const FVector Local(X + Q.Pos[K].X, Y + Q.Pos[K].Y, Z + Q.Pos[K].Z);
					FVector2D UV1(Block, Sky);
					FLinearColor VC = Color;
					if (bSmooth)
					{
						const float PA = Q.Pos[K][TA], PB = Q.Pos[K][TB];
						int32 A3[3] = { 0, 0, 0 }, B3[3] = { 0, 0, 0 };
						A3[TA] = PA > 0.5f ? 1 : -1; B3[TB] = PB > 0.5f ? 1 : -1;
						const FIntVector SA(A3[0], A3[1], A3[2]), SB(B3[0], B3[1], B3[2]);
						const FIntVector F(X + D.X, Y + D.Y, Z + D.Z);
						const FCrbModel* M0 = nullptr; const FCrbModel* M1 = nullptr; const FCrbModel* M2 = nullptr; const FCrbModel* M3 = nullptr;
						uint8 L0 = 0xF0, L1 = 0xF0, L2 = 0xF0, L3 = 0xF0;
						Lookup(F.X, F.Y, F.Z, M0, L0);
						Lookup(F.X + SA.X, F.Y + SA.Y, F.Z + SA.Z, M1, L1);
						Lookup(F.X + SB.X, F.Y + SB.Y, F.Z + SB.Z, M2, L2);
						const bool O1 = M1 && M1->bOpaqueCube, O2 = M2 && M2->bOpaqueCube;
						Lookup(F.X + SA.X + SB.X, F.Y + SA.Y + SB.Y, F.Z + SA.Z + SB.Z, M3, L3);
						const bool O3 = (O1 && O2) || (M3 && M3->bOpaqueCube);
						const bool O0 = M0 && M0->bOpaqueCube;
						const float Ao = ((O0 ? 0.2f : 1.f) + (O1 ? 0.2f : 1.f) + (O2 ? 0.2f : 1.f) + (O3 ? 0.2f : 1.f)) * 0.25f;
						// Occluders contribute the face cell's light (vanilla blend replaces zeros with the centre).
						const uint8 C0 = QuadLight;
						const uint8 S1 = O1 ? C0 : L1, S2 = O2 ? C0 : L2, S3 = O3 ? C0 : L3;
						const float Bl = ((C0 & 15) + (S1 & 15) + (S2 & 15) + (S3 & 15)) * 0.25f;
						const float Sk = ((C0 >> 4) + (S1 >> 4) + (S2 >> 4) + (S3 >> 4)) * 0.25f;
						UV1 = FVector2D((Bl + 0.5f) / 16.f, (Sk + 0.5f) / 16.f);
						VC.A *= Ao;
					}
					Out.V[L].Add(FCrbCoords::DirToUE(Local));
					Out.N[L].Add(Normal);
					FVector2D AtlasUV=Q.UV[K];
                    if(GrassRepeat){
                        AtlasUV.X=UVLo.X+(UVHi.X-UVLo.X)*((X&3)+Q.Pos[K].X)*.25;
                        AtlasUV.Y=UVLo.Y+(UVHi.Y-UVLo.Y)*((Z&3)+Q.Pos[K].Z)*.25;
                    }
                    // Pull cutout corners inside the sprite by less than a
                    // quarter of a texel at 64x, including at negative origins.
                    if(Plants[P])AtlasUV=FMath::Lerp(AtlasUV,(UVLo+UVHi)*.5,.006);
                    { FVector2D Co, Fi; CrbSplitUV(AtlasUV, Co, Fi); Out.UV0[L].Add(Co); Out.UV2[L].Add(Fi); }
					// Carry the face family in the integral part until upload.
                    UV1.X+=Family;
                    Out.UV1[L].Add(UV1);
					Out.C[L].Add(VC);
				}
				Out.I[L].Append({ Base, Base + 1, Base + 2, Base, Base + 2, Base + 3 });
                }
                const bool Grass=Family==1 && Q.Cull==1;
                const bool Ore=Family>=9 && Family<=12 && Q.Cull>=0;
                if((Grass||Ore) && L==0){
                    int& Extra=Grass?Blades:Facets;
                    if(Extra >= (Grass?2400:6144))continue;
                    uint32 Seed=uint32(C)*2654435761u+uint32(In.Pos.X)*747796405u+uint32(In.Pos.Z)*2891336453u+uint32(Q.Face);
                    Seed^=Seed>>16;
                    if(Grass && (Seed%3)!=0)continue;
                    const FVector Origin=(Out.V[L][Base]+Out.V[L][Base+(Skin?24:2)])*.5;
                    FVector A,B;Normal.FindBestAxisVectors(A,B);
                    const FVector* Cut=Grass?Meadow:OreCut;
                    const int Size=Grass?UE_ARRAY_COUNT(Meadow):UE_ARRAY_COUNT(OreCut);
                    FRandomStream Dice(int32(Seed&0x7fffffff));
                    for(int J=0;J<(Grass?1:4);J++){
                        const FVector Pivot=Origin+A*(Grass?Dice.FRandRange(-30,30):((J&1)?22:-22)+Dice.FRandRange(-11,11))
                            +B*(Grass?Dice.FRandRange(-30,30):((J&2)?22:-22)+Dice.FRandRange(-11,11));
                        const FVector R=A.RotateAngleAxis(Dice.FRand()*360.,Normal),T=FVector::CrossProduct(Normal,R);
                        double Scale=Dice.FRandRange(.69f,1.25f);
                        for(int K=0;K<Size;K+=3){
                            int Start=Out.V[L].Num();
                            FVector F=FVector::CrossProduct(Cut[K+1]-Cut[K],Cut[K+2]-Cut[K]).GetSafeNormal();
                            for(int V=0;V<3;V++){
                                const FVector OffsetCm=Cut[K+V]*Scale;
                                Out.V[L].Add(Pivot+R*OffsetCm.X+T*OffsetCm.Y+Normal*OffsetCm.Z);
                                Out.N[L].Add(Grass?Normal:R*F.X+T*F.Y+Normal*F.Z);
                                Out.UV0[L].Add(FVector2D(Out.UV0[L][Base+V]));
                                Out.UV2[L].Add(FVector2D(Out.UV2[L][Base+V]));
                                Out.UV1[L].Add(FVector2D(Block+Family+40,Sky));
                                Out.C[L].Add(Color);
                            }
                            Out.I[L].Append({Start,Start+1,Start+2});Extra+=3;
                        }
                    }
                }
			}
		}
		// Java supplies fluid heights and collision boundaries only. Average the same
        // four samples on both sides of a chunk edge, including diagonal neighbours.
        Crb::FReader Water(In.Water);
        for(int32 Q=0;Q<In.Water.Num()/20;Q++){
            const int Cell=Water.U16();
            double Depth=Water.U8()/16.;
            int Kind=Water.U8(), Faces=Water.U8();
            float Fx=Water.U8()/254.f,Fz=Water.U8()/254.f;
            int H[9]; for(int& Sample:H) Sample=Water.U8();
            double D[4]; for(double& Value:D) Value=Water.U8()/16.;
            if(Cell>=4096 || Kind<1 || Kind>3 || !H[4]) continue;
            auto& W=Out.Patch;
            FVector Corner[4]; double Edge[4];
            for(int K=0;K<4;K++){
                int X=K==1||K==2, Z=K>=2;
                double Sum=0, Count=0; int Shore=0;
                for(int L:{0,1,3,4}){
                    int V=H[X+3*Z+L];
                    if(!V || V==255){ Shore++;continue; }
                    double Weight=V>=220?4.:1.;
                    Sum+=V*Weight; Count+=Weight;
                }
                Edge[K]=Shore?0.:.42;
                double Height=Sum/(250.*FMath::Max(1.,Count));
                // Where a fall continues from above, the side must reach the
                // shared top plane rather than forming a saw-tooth seam.
                if(!(Faces&1) && H[4]>=249)Height=1.;
                Corner[K]=FVector((Cell&15)+X,(Cell>>8)+Height,((Cell>>4)&15)+Z);
            }
            for(int Face=0;Face<5;Face++){
                if(!(Faces&(1<<Face))) continue;
                int A0=FMath::Max(0,Face-1),A1=(A0+1)%4;
                FVector P[4]={Corner[A0],Corner[A1],Corner[2],Corner[3]};
                if(Face){ P[2]=P[1]; P[3]=P[0]; P[2].Y=P[3].Y=(Cell>>8)-.012; }
                int Base=W.Base.Num(), Div=4;
                FVector N=Face?FCrbCoords::NormalToUE(FVector::CrossProduct(P[1]-P[0],P[3]-P[0]).GetSafeNormal()):FVector::UpVector;
                for(int J=0;J<=Div;J++) for(int I=0;I<=Div;I++){
                    double U=double(I)/Div,V=double(J)/Div;
                    FVector Pt=FMath::Lerp(FMath::Lerp(P[0],P[1],U),FMath::Lerp(P[3],P[2],U),V);
                    double Coast=Face?0.:FMath::Lerp(FMath::Lerp(Edge[0],Edge[1],U),FMath::Lerp(Edge[3],Edge[2],U),V);
                    W.Base.Add(FCrbCoords::DirToUE(Pt));
                    double LocalDepth=Face?Depth:FMath::Lerp(FMath::Lerp(D[0],D[1],U),FMath::Lerp(D[3],D[2],U),V);
                    W.Meta.Add(FVector2D(LocalDepth,Face?-Kind:Kind));
                    W.N.Add(N);
                    W.C.Add(FLinearColor(Fz,1-Fx,Coast,0));
                    if(I<Div && J<Div){
                        int A=Base+J*(Div+1)+I,B=A+Div+1;
                        W.I.Append({A,A+1,B+1,A,B+1,B});
                    }
                }
            }
        }
        // Match CreateMeshSection_LinearColor (linear bytes, four UV sets, default tangent).
        // No UObject access or scene registration on the mesh worker.
        for(int L=0;L<2;++L){
            const int Count=Out.V[L].Num();
            if(!Count)continue;
            auto& Part=* (Out.Packed[L]=MakeShared<FProcMeshSection,ESPMode::ThreadSafe>());
            Part.bEnableCollision=false;
            Part.ProcVertexBuffer.SetNum(Count);
            for(int I=0;I<Count;I++){
                auto& V=Part.ProcVertexBuffer[I];
                V.Position=Out.V[L][I];
                V.Normal=Out.N[L].Num()==Count?Out.N[L][I]:FVector::UpVector;
                V.Color=Out.C[L].Num()==Count?Out.C[L][I].ToFColor(false):FColor::White;
                V.UV0=Out.UV0[L].Num()==Count?Out.UV0[L][I]:FVector2D::ZeroVector;
                V.UV1=Out.UV1[L].Num()==Count?Out.UV1[L][I]:FVector2D::ZeroVector;
                V.UV2=Out.UV2[L].Num()==Count?Out.UV2[L][I]:FVector2D::ZeroVector;
                V.UV3=FVector2D(FMath::FloorToInt(V.UV1.X),FMath::FloorToInt(V.UV1.Y));
                V.UV1-=V.UV3;
                Part.SectionLocalBox+=V.Position;
            }
            const auto& Idx=Out.I[L];
            Part.ProcIndexBuffer.Reserve(Idx.Num());
            for(int I=0;I+2<Idx.Num();I+=3){
                const uint32 A=Idx[I],B=Idx[I+1],C=Idx[I+2];
                if(A>=uint32(Count)||B>=uint32(Count)||C>=uint32(Count)||A==B||A==C||B==C)continue;
                Part.ProcIndexBuffer.Add(A);Part.ProcIndexBuffer.Add(B);Part.ProcIndexBuffer.Add(C);
            }
            Out.V[L].Empty();Out.I[L].Empty();Out.N[L].Empty();Out.C[L].Empty();
            Out.UV0[L].Empty();Out.UV1[L].Empty();Out.UV2[L].Empty();
        }
        return Out;
    }
}

FCrbWorld::~FCrbWorld() { FireFields.Remove(this); for (auto& J : Jobs) if (J.IsValid()) J.Wait(); }

void FCrbWorld::AddReferencedObjects(FReferenceCollector& Collector)
{
	for (UMaterialInstanceDynamic*& M : Mids) if (M) Collector.AddReferencedObject(M);
	for (auto& KV : Sections) if (KV.Value.Mesh) Collector.AddReferencedObject(KV.Value.Mesh);
}

void FCrbWorld::Init(AActor* InOwner, UMaterialInterface* Opaque, UMaterialInterface* Translucent)
{
	Owner = InOwner; BaseOpaque = Opaque; BaseTranslucent = Translucent;
	Mids.SetNum(3);
    if (auto* Mat=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crb/M_CrbHydro.M_CrbHydro")))
        Mids[2]=UMaterialInstanceDynamic::Create(Mat,Owner);
	Mids[0] = BaseOpaque ? UMaterialInstanceDynamic::Create(BaseOpaque, Owner) : nullptr;
	Mids[1] = BaseTranslucent ? UMaterialInstanceDynamic::Create(BaseTranslucent, Owner) : nullptr;
}

void FCrbWorld::Reset()
{
    if(auto* Field=FireFields.Find(this)){
        if(Field->Mesh.IsValid())Field->Mesh->DestroyComponent();
        FireFields.Remove(this);
    }
    if(auto* Fx=CarvingEffects.Find(this)){
        if(Fx->Mesh.IsValid())Fx->Mesh->DestroyComponent();
        CarvingEffects.Remove(this);
        for(int i=0;i<2;i++)if(Mids.IsValidIndex(i)&&Mids[i])Mids[i]->SetVectorParameterValue(TEXT("MineCenter"),FLinearColor::Transparent);
    }
	for (auto& J : Jobs) if (J.IsValid()) J.Wait();
	Jobs.Reset();
	for (auto& KV : Sections) if (KV.Value.Mesh) KV.Value.Mesh->DestroyComponent();
	Flow=CrbWater::FlowGrid(); Waves=CrbWater::Surface(); WaterBodies.Reset(); Sections.Reset(); Models.Reset(); ++ModelVersion; bHasWindow = false;
}

void FCrbWorld::SetAtlas(UTexture* Atlas, UTexture* Lightmap)
{
	for (UMaterialInstanceDynamic* M : Mids) if (M)
	{
		if (Atlas) M->SetTextureParameterValue(TEXT("Atlas"), Atlas);
		if (Lightmap) M->SetTextureParameterValue(TEXT("Lightmap"), Lightmap);
		M->SetScalarParameterValue(TEXT("HasAtlas"), Atlas ? 1.f : 0.f);
	}
}

void FCrbWorld::SetLightingParams(float VanillaWeight, float SunWeight, bool bLightingEnabled)
{
	for (UMaterialInstanceDynamic* M : Mids) if (M)
	{
		M->SetScalarParameterValue(TEXT("VanillaWeight"), VanillaWeight);
		M->SetScalarParameterValue(TEXT("SunWeight"), SunWeight);
		M->SetScalarParameterValue(TEXT("UseLightmap"), bLightingEnabled ? 1.f : 0.f);
	}
}

bool FCrbWorld::OnModel(const TSharedPtr<FJsonObject>& J, const TArray<uint8>& Bin, FString& Error)
{
	int32 Id = -1, Layer = 0, Count = 0, Emit = 0; bool bOpaque = false, bAir = false; FString State;
	if (!J.IsValid() || !J->TryGetNumberField(TEXT("id"), Id) || Id < 0) { Error = TEXT("model id"); ++Rejected; return false; }
	J->TryGetNumberField(TEXT("layer"), Layer); J->TryGetNumberField(TEXT("quads"), Count); J->TryGetNumberField(TEXT("emit"), Emit);
	J->TryGetBoolField(TEXT("opaque"), bOpaque); J->TryGetBoolField(TEXT("air"), bAir); J->TryGetStringField(TEXT("state"), State);
	constexpr int32 QuadBytes = 88;
	if (Count < 0 || Count > MaxQuadsPerModel || Bin.Num() != Count * QuadBytes || Layer < 0 || Layer > 2) { Error = FString::Printf(TEXT("model %d malformed (quads=%d bin=%d)"), Id, Count, Bin.Num()); ++Rejected; return false; }
	if (!Models.Contains(Id) && Models.Num() >= MaxModels) { Error = TEXT("model cache full"); ++Rejected; return false; }
	TSharedPtr<FCrbModel, ESPMode::ThreadSafe> M = MakeShared<FCrbModel, ESPMode::ThreadSafe>();
	J->TryGetBoolField(TEXT("optimum"), M->bOptimum);
    J->TryGetBoolField(TEXT("waterOnly"), M->bWaterOnly);
    J->TryGetBoolField(TEXT("cullSame"), M->bCullSame);
    M->Id = Id; M->State = State.Left(200); M->Layer = (uint8)Layer; M->bOpaqueCube = bOpaque; M->Emission = (uint8)FMath::Clamp(Emit, 0, 15); M->bAir = bAir;
	Crb::FReader R(Bin);
	M->Quads.SetNum(Count);
	for (int32 Q = 0; Q < Count; ++Q)
	{
		FCrbQuad& Quad = M->Quads[Q];
		for (int32 K = 0; K < 4; ++K)
		{
			const float X = R.F32(), Y = R.F32(), Z = R.F32(), U = R.F32(), V = R.F32();
			if (!R.Finite(X) || !R.Finite(Y) || !R.Finite(Z) || FMath::Abs(X) > 3 || FMath::Abs(Y) > 3 || FMath::Abs(Z) > 3 || U < -0.01f || U > 1.01f || V < -0.01f || V > 1.01f)
			{ Error = FString::Printf(TEXT("model %d vertex out of range"), Id); ++Rejected; return false; }
			Quad.Pos[K] = FVector(X, Y, Z); Quad.UV[K] = FVector2D(U, V);
		}
		const uint32 Argb = R.U32();
		Quad.Tint = FColor((Argb >> 16) & 255, (Argb >> 8) & 255, Argb & 255, 255);
		Quad.Cull = R.I8(); Quad.Face = R.I8(); Quad.Shade = R.U8(); Quad.bCellTint = R.U8() != 0;
		if (Quad.Cull < -1 || Quad.Cull > 5 || Quad.Face < 0 || Quad.Face > 5) { Error = TEXT("model direction"); ++Rejected; return false; }
	}
	if (!R.bOk) { Error = TEXT("model truncated"); ++Rejected; return false; }
	int32 FireKind=0;
    if(!J->TryGetNumberField(TEXT("fireKind"),FireKind)){
        FireKind=State.Contains(TEXT("minecraft:fire}"))?1:State.Contains(TEXT("minecraft:soul_fire}"))?2:0;
    }
    if(FireKind==1 || FireKind==2){
        const TArray<TSharedPtr<FJsonValue>>* Faces=nullptr;
        J->TryGetArrayField(TEXT("flameFaces"),Faces);
        if(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Crb/M_CrbFire.M_CrbFire")))
            FireFields.FindOrAdd(this).Register(*M,FireKind,Faces);
        else UE_LOG(LogTemp,Warning,TEXT("Fire volume material unavailable, retaining the block model"));
    }
    Models.Add(Id, M);
	++ModelVersion;
	// Sections waiting for this model will rebuild.
	for (auto& KV : Sections) if (!KV.Value.bEmpty && KV.Value.Palette.Contains(Id)) KV.Value.bDirty = true;
	return true;
}

bool FCrbWorld::OnSection(const TSharedPtr<FJsonObject>& J, const TArray<uint8>& Bin, FString& Error)
{
	int32 SX = 0, SY = 0, SZ = 0, Rev = 0; bool bEmpty = false;
	if (!J.IsValid() || !J->TryGetNumberField(TEXT("sx"), SX) || !J->TryGetNumberField(TEXT("sy"), SY) || !J->TryGetNumberField(TEXT("sz"), SZ)) { Error = TEXT("section coords"); ++Rejected; return false; }
	J->TryGetNumberField(TEXT("rev"), Rev); J->TryGetBoolField(TEXT("empty"), bEmpty);
	if (FMath::Abs(SX) > 2000000 || FMath::Abs(SZ) > 2000000 || SY < -8 || SY > 24) { Error = TEXT("section out of range"); ++Rejected; return false; }
	const FIntVector Pos(SX, SY, SZ);
	if (bHasWindow && (FMath::Abs(SX - WindowCenter.X) > WindowR || FMath::Abs(SZ - WindowCenter.Z) > WindowR || FMath::Abs(SY - WindowCenter.Y) > WindowRY)) return true; // stale, outside window
	TArray<int32> Palette;
	const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
	if (!bEmpty)
	{
		if (!J->TryGetArrayField(TEXT("palette"), Arr) || Arr->Num() == 0 || Arr->Num() > 4096) { Error = TEXT("section palette"); ++Rejected; return false; }
		for (auto& V : *Arr) Palette.Add((int32)V->AsNumber());
	}
	int32 WaterCount=0;
    const bool bWater=!bEmpty && J->TryGetNumberField(TEXT("waterCells"), WaterCount);
    if (WaterCount < 0 || WaterCount > 4096) { Error=TEXT("water count"); ++Rejected; return false; }
    const int32 Expected = (bEmpty ? 0 : 8192) + 4096 + WaterCount*20;
	if (Bin.Num() != Expected) { Error = FString::Printf(TEXT("section payload %d != %d"), Bin.Num(), Expected); ++Rejected; return false; }
	FCrbSection* S = Sections.Find(Pos);
	if (!S)
	{
		if (Sections.Num() >= MaxSections) { Error = TEXT("section cache full"); ++Rejected; return false; }
		S = &Sections.Add(Pos); S->Pos = Pos;
	}
	if (Rev < S->Revision) return true; // older than what we hold
	// Adjacent sections sample only the face they share with this one, including
    // its sky/block light. Compare state IDs, since palette indices can change.
    uint8 ChangedFaces=0x3f;
    if(S->Light.Num()==4096 && bEmpty==S->bEmpty){
        ChangedFaces=0;
        const uint8* LightBytes=Bin.GetData()+(bEmpty?0:8192);
        for(int D=0;D<6;++D){
            const int Edge=(D&1)?15:0;
            for(int I=0;I<256;++I){
                const int U=I&15,V=I>>4;
                const int C=D<2?CellIndex(U,Edge,V):D<4?CellIndex(U,V,Edge):CellIndex(Edge,V,U);
                const int P=bEmpty?0:(Bin[2*C]|(int(Bin[2*C+1])<<8));
                if(LightBytes[C]!=S->Light[C] || (!bEmpty && (!Palette.IsValidIndex(P) || Palette[P]!=S->Palette[S->Indices[C]]))){
                    ChangedFaces|=1<<D;
                    break;
                }
            }
        }
    }
    S->Revision = Rev; S->bEmpty = bEmpty; S->Palette = MoveTemp(Palette);
	S->Indices.SetNumUninitialized(bEmpty ? 0 : 4096);
	if (!bEmpty)
	{
		Crb::FReader R(Bin);
		for (int32 I = 0; I < 4096; ++I)
		{
			const uint16 P = R.U16();
			if (P >= S->Palette.Num()) { Error = TEXT("section index outside palette"); ++Rejected; Sections.Remove(Pos); return false; }
			S->Indices[I] = P;
		}
	}
	S->bCapturedWater=bWater;
    S->Water.Reset();
    if (WaterCount) S->Water.Append(Bin.GetData()+12288,WaterCount*20);
    S->CellTints.Reset();
    const TArray<TSharedPtr<FJsonValue>>* Tints = nullptr;
    if (!bEmpty && J->TryGetArrayField(TEXT("cellTints"), Tints) && Tints->Num() > 0 && Tints->Num() <= 4096)
    {
        S->CellTints.SetNumZeroed(4096);
        for (const auto& Entry : *Tints)
        {
            double Encoded = 0;
            if (!Entry.IsValid() || !Entry->TryGetNumber(Encoded) || !(Encoded >= 0 && Encoded < 68719476736.0)) continue;
            const uint64 V = static_cast<uint64>(Encoded);
            S->CellTints[static_cast<int32>(V >> 24)] = FColor((V >> 16) & 255, (V >> 8) & 255, V & 255, 255);
        }
    }
    if(auto* Field=FireFields.Find(this))Field->Dirty=true;
    S->Light.SetNumUninitialized(4096);
	FMemory::Memcpy(S->Light.GetData(), Bin.GetData() + (bEmpty ? 0 : 8192), 4096);
	S->bDirty = true;
	// Neighbour borders change too.
	for(int D=0;D<6;++D)if(ChangedFaces&(1<<D)){
        if(auto* N=Sections.Find(Pos+FCrbCoords::DirectionInt(D)))N->bDirty=true;
    }
	return true;
}

void FCrbWorld::OnWindow(const TSharedPtr<FJsonObject>& J)
{
	double MiningStage=0;
    if(J.IsValid()&&J->TryGetNumberField(TEXT("mining"),MiningStage)){
        CarvingEffects.FindOrAdd(this).Receive(J,MiningStage);return;
    }
    int32 CX = 0, CY = 0, CZ = 0, R = 4, RY = 3;
	if (!J.IsValid()) return;
	J->TryGetNumberField(TEXT("sx"), CX); J->TryGetNumberField(TEXT("sy"), CY); J->TryGetNumberField(TEXT("sz"), CZ);
	J->TryGetNumberField(TEXT("r"), R); J->TryGetNumberField(TEXT("ry"), RY);
	bool bResetWorld=false;
    if(J->TryGetBoolField(TEXT("resetWorld"),bResetWorld) && bResetWorld)Reset();
    WindowCenter = FIntVector(CX, CY, CZ); WindowR = FMath::Clamp(R, 1, 8); WindowRY = FMath::Clamp(RY, 1, 6); bHasWindow = true;
	for (auto It = Sections.CreateIterator(); It; ++It)
	{
		const FIntVector P = It.Key();
		if (FMath::Abs(P.X - CX) > WindowR || FMath::Abs(P.Z - CZ) > WindowR || FMath::Abs(P.Y - CY) > WindowRY)
		{
			for(int D=0;D<6;D++)if(auto* N=Sections.Find(P+FCrbCoords::DirectionInt(D))) N->bDirty=true;
            if (It.Value().Mesh) It.Value().Mesh->DestroyComponent();
			if(auto* Field=FireFields.Find(this))Field->Dirty=true;
            It.RemoveCurrent();
		}
	}
}

int32 FCrbWorld::StateAt(const FIntVector& B) const
{
	const FCrbSection* S = Sections.Find(FIntVector(B.X >> 4, B.Y >> 4, B.Z >> 4));
	if (!S) return -1;
	if (S->bEmpty) return 0;
	const uint16 P = S->Indices[CellIndex(B.X & 15, B.Y & 15, B.Z & 15)];
	return S->Palette.IsValidIndex(P) ? S->Palette[P] : -1;
}

uint8 FCrbWorld::LightAt(const FIntVector& B) const
{
	const FCrbSection* S = Sections.Find(FIntVector(B.X >> 4, B.Y >> 4, B.Z >> 4));
	if (!S || S->Light.Num() != 4096) return 0xF0;
	return S->Light[CellIndex(B.X & 15, B.Y & 15, B.Z & 15)];
}

bool FCrbWorld::IsSolidAt(const FIntVector& B) const
{
	const int32 Id = StateAt(B);
	if (Id <= 0) return false;
	const FCrbModel* M = Model(Id);
	return M && M->bOpaqueCube;
}

void FCrbWorld::GatherEmitters(const FVector& Near, int32 Max, TArray<TPair<FIntVector, uint8>>& Out) const
{
	TArray<TPair<float, TPair<FIntVector, uint8>>> Found;
	for (const auto& KV : Sections)
	{
		const FCrbSection& S = KV.Value;
		if (S.bEmpty || S.Indices.Num()!=4096) continue;
		const FVector SC(S.Pos.X * 16 + 8, S.Pos.Y * 16 + 8, S.Pos.Z * 16 + 8);
		if (FVector::DistSquared(SC, Near) > 40.f * 40.f) continue;
		TArray<uint8> Emit; Emit.SetNumZeroed(S.Palette.Num()); bool bAny = false;
		for (int32 P = 0; P < S.Palette.Num(); ++P) if (const FCrbModel* M = Model(S.Palette[P])) { Emit[P] = M->Emission; bAny |= M->Emission >= 10; }
		if (!bAny) continue;
		for (int32 C = 0; C < 4096; ++C) if (Emit[S.Indices[C]] >= 10)
		{
			const FIntVector B(S.Pos.X * 16 + (C & 15), S.Pos.Y * 16 + (C >> 8), S.Pos.Z * 16 + ((C >> 4) & 15));
			Found.Add(MakeTuple(FVector::DistSquared(FVector(B) + FVector(0.5f), Near), TPair<FIntVector, uint8>(B, Emit[S.Indices[C]])));
		}
	}
	Found.Sort([](const auto& A, const auto& B) { return A.Key < B.Key; });
	for (int32 I = 0; I < Found.Num() && Out.Num() < Max; ++I) Out.Add(Found[I].Value);
}

int32 FCrbWorld::NumMeshed() const { int32 N = 0; for (auto& KV : Sections) if (KV.Value.MeshedRevision == KV.Value.Revision && !KV.Value.bDirty) ++N; return N; }
int32 FCrbWorld::TotalTriangles() const { int32 N = 0; for (auto& KV : Sections) N += KV.Value.Triangles; return N; }

void FCrbWorld::Schedule(const FCrbCoords& Coords)
{
	if (Jobs.Num() >= MaxJobs) return;
	// Nearest dirty section first.
	const FVector Center = bHasWindow?FVector(WindowCenter):LastAnchorMc/16.f;
    // Only the nearest one or two entries can start this tick.
    const int32 Slots=MaxJobs-Jobs.Num();
    FCrbSection* Dirty[MaxJobs]={};
    double Distance[MaxJobs]={};
    for(auto& KV:Sections){
        auto& Section=KV.Value;
        if(!Section.bDirty || Section.Building)continue;
        const double D=FVector::DistSquared(FVector(Section.Pos),Center);
        for(int32 I=0;I<Slots;++I){
            if(Dirty[I] && D>=Distance[I])continue;
            for(int32 J=Slots-1;J>I;--J){Dirty[J]=Dirty[J-1];Distance[J]=Distance[J-1];}
            Dirty[I]=&Section;Distance[I]=D;break;
        }
    }
    for(FCrbSection* S:Dirty)
    {
        if(!S)break;
		S->bDirty = false;
		FMeshInput In;
		In.Ticket=S->Building=++NextTicket;
        In.Pos = S->Pos; In.Revision = S->Revision; In.ModelVersion = ModelVersion; In.bEmpty = S->bEmpty;
		In.Water=S->Water; In.bCapturedWater=S->bCapturedWater; In.CellTints = S->CellTints; In.Indices = S->Indices; In.Light = S->Light;
		for (int32 Id : S->Palette) In.Models.Add(ModelPtr(Id));
		for (int32 D = 0; D < 6; ++D)
		{
			const FCrbSection* N = Sections.Find(S->Pos + FCrbCoords::DirectionInt(D));
			if (!N) continue;
			FNeighbor& Nb = In.N[D];
			Nb.bValid = true; Nb.bEmpty = N->bEmpty; Nb.Indices = N->Indices; Nb.Light = N->Light;
			for (int32 Id : N->Palette) Nb.Models.Add(ModelPtr(Id));
		}
		Jobs.Add(Async(EAsyncExecution::ThreadPool, [In = MoveTemp(In)]() { return BuildMesh(In); }));
	}
}

void FCrbWorld::Apply(FCrbMeshOut&& Out, const FCrbCoords& Coords)
{
	FCrbSection* S = Sections.Find(Out.Pos);
	if(!S || S->Building!=Out.Ticket)return; // evicted or re-entered the window
    S->Building=0;
    if(S->Revision!=Out.Revision || (S->bDirty && S->Mesh))return;
	const double Start = FPlatformTime::Seconds();
	LastMissing = Out.Missing;
	// Missing models are retried by OnModel. A permanently missing
    // asset must not monopolize both worker slots or clear a valid mesh.
    if(Out.Missing>0 && S->Mesh)return;
	S->Patch=MoveTemp(Out.Patch);
    const bool bHasGeometry = Out.Packed[0] || Out.Packed[1] || S->Patch.Base.Num()>0;
	if (!bHasGeometry)
	{
		if (S->Mesh) { S->Mesh->DestroyComponent(); S->Mesh = nullptr; }
	}
	else
	{
		if (!S->Mesh)
		{
			S->Mesh = NewObject<UProceduralMeshComponent>(Owner);
			S->Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			S->Mesh->bUseAsyncCooking = false;
			S->Mesh->SetCastShadow(true);
			S->Mesh->SetupAttachment(Owner->GetRootComponent());
            S->Mesh->SetWorldLocation(Coords.ToUE(S->Pos.X * 16.0, S->Pos.Y * 16.0, S->Pos.Z * 16.0));
            // Allocate both solid layers once. SetProcMeshSection copies every vertex if
            // passed a populated section, so transfer ownership into the reserved slots.
            S->Mesh->SetProcMeshSection(1,FProcMeshSection{});
            for(int L=0;L<2;++L)S->Mesh->SetMaterial(L,Mids.IsValidIndex(L)?Mids[L]:nullptr);
            S->Mesh->SetMaterial(2,Mids[2]?Mids[2]:Mids[1]);
            S->Mesh->RegisterComponent();
        }
        S->Triangles=S->Patch.I.Num()/3;
        for(int L=0;L<2;++L){
            auto& Target=*S->Mesh->GetProcMeshSection(L);
            if(Out.Packed[L]){
                Target=MoveTemp(*Out.Packed[L]);
                S->Triangles+=Target.ProcIndexBuffer.Num()/3;
            }else Target.Reset();
        }
        // Publish through the last layer. This refreshes the component bounds and scene
        // proxy once, including both transferred layers, and clears any previous water.
        if(!S->Patch.Base.Num())S->Mesh->SetProcMeshSection(2,FProcMeshSection{});
	}
	if (S->Mesh && S->Patch.Base.Num())
    {
        auto& W=S->Patch;
        W.V=W.Base; W.StaticColor=W.C;
        S->Mesh->CreateMeshSection_LinearColor(2,W.V,W.I,W.N,W.Meta,W.C,TArray<FProcMeshTangent>(),false,false);
    }
    if(!bHasGeometry)S->Triangles=0;
	S->MeshedRevision = Out.Revision; S->MeshedModelVersion = Out.ModelVersion;
	const double Elapsed=(FPlatformTime::Seconds()-Start)*1000.;
    if(Elapsed>4.)UE_LOG(LogTemp,Verbose,TEXT("Chunk publish %s %d triangles %.2f ms"),*Out.Pos.ToString(),S->Triangles,Elapsed);
    MaxApplyMs=FMath::Max(MaxApplyMs,Elapsed);
}

void FCrbWorld::Tick(const FCrbCoords& Coords)
{
	if(auto* Field=FireFields.Find(this))Field->Update(*this,Sections,Owner,Coords);
    if(auto* Fx=CarvingEffects.Find(this))Fx->Tick(*this,Owner,Coords);
    // Re-anchor existing components if the anchor moved.
	const FVector Anchor((float)Coords.AX, (float)Coords.AY, (float)Coords.AZ);
	if (!Anchor.Equals(LastAnchorMc, 0.01f))
	{
		LastAnchorMc = Anchor;
		for (auto& KV : Sections) if (KV.Value.Mesh) KV.Value.Mesh->SetWorldLocation(Coords.ToUE(KV.Key.X * 16.0, KV.Key.Y * 16.0, KV.Key.Z * 16.0));
	}
	// Permit one expensive upload to make progress, then defer the second on busy frames.
    const double UploadDeadline=FPlatformTime::Seconds()+.0015;
    int32 Applied = 0;
	for (int32 I = 0; I < Jobs.Num(); )
	{
		if(Applied && (Applied>=MaxAppliesPerTick || FPlatformTime::Seconds()>=UploadDeadline))break;
        if(Jobs[I].IsReady())
		{
			FCrbMeshOut Out = Jobs[I].Get(); Jobs.RemoveAtSwap(I); Apply(MoveTemp(Out), Coords); ++Applied;
		}
		else ++I;
	}
	Schedule(Coords);
}

void FCrbWorld::UpdateWater(double X,double Y,double Z,double Delta)
{
    WaterTime+=Delta;
    if(WaterTime<1.0/32.0) return;
    const double Elapsed=WaterTime;
    WaterTime=0;
    Waves.begin(X,Y,Z);
    Flow.begin(FMath::FloorToInt(X),FMath::FloorToInt(Y),FMath::FloorToInt(Z));
    TArray<FCrbSection*> Nearby;
    for(auto& KV:Sections)
    {
        auto& S=KV.Value;
        auto& W=S.Patch;
        if(!S.Mesh || !W.Base.Num()) continue;
        const bool Near=FMath::Abs(X-(S.Pos.X*16+8))<=20 && FMath::Abs(Z-(S.Pos.Z*16+8))<=20 && FMath::Abs(Y-(S.Pos.Y*16+8))<=26;
        if(!Near)
        {
            if(W.bActive)
            {
                W.bActive=false; W.C=W.StaticColor;
                for(int32 I=0;I<W.N.Num();I++) if(W.Meta[I].Y>0){W.N[I]=FVector::UpVector; W.C[I].A=0;}
                S.Mesh->UpdateMeshSection_LinearColor(2,W.Base,W.N,W.Meta,W.C,TArray<FProcMeshTangent>(),false);
            }
            continue;
        }
        W.bActive=true;
        Nearby.Add(&S);
        Crb::FReader Samples(S.Water);
        for(int Q=0;Q<S.Water.Num()/20;Q++){
            int Index=Samples.U16();Samples.U8();Samples.U8();
            int Mask=Samples.U8();Samples.U8();Samples.U8();
            double Fill=0;
            for(int J=0;J<13;J++){int V=Samples.U8();if(J==4)Fill=FMath::Min(1.,V/250.);}
            Flow.mark(S.Pos.X*16+(Index&15),S.Pos.Y*16+(Index>>8),S.Pos.Z*16+((Index>>4)&15),Fill,(Mask&32)!=0);
        }
        for(int32 I=0;I<W.Base.Num();I++)
        {
            if(W.Meta[I].Y<=0) continue;
            const FVector& P=W.Base[I];
            Waves.mark(S.Pos.X*64-FMath::RoundToInt(P.Y/25.),S.Pos.Z*64+FMath::RoundToInt(P.X/25.),S.Pos.Y*16+P.Z/100.,W.Meta[I].X);
        }
    }
    if(!Nearby.Num()) return;
    for(const auto& B:WaterBodies) Waves.displace(B);
    Flow.step(Elapsed);
    Waves.step(Elapsed);
    for(auto* S:Nearby)
    {
        auto& W=S->Patch;
        for(int32 I=0;I<W.Base.Num();I++)
        {
            if(W.Meta[I].Y<=0) continue;
            const FVector& P=W.Base[I];
            const int32 GX=S->Pos.X*64-FMath::RoundToInt(P.Y/25.), GZ=S->Pos.Z*64+FMath::RoundToInt(P.X/25.);
            const double H=S->Pos.Y*16+P.Z/100.;
            W.V[I]=P;
            W.N[I]=FVector::UpVector;
            const auto* Cell=Waves.get(GX,GZ);
            const auto Liquid=Flow.sample(GX*.25,FMath::FloorToInt(H-.0001),GZ*.25);
            W.C[I]=W.StaticColor[I];
            W.C[I].A=FMath::Max(Liquid.foam,Cell?Cell->foam:0.);
            W.C[I].R=FMath::Clamp(W.C[I].R+float(.16*Liquid.z),0.f,1.f);
            W.C[I].G=FMath::Clamp(W.C[I].G-float(.16*Liquid.x),0.f,1.f);
            if(!Cell || FMath::Abs(Cell->level-H)>0.45) continue;
            // Small wind waves use the same frequency-depth relationship as the disturbance field.
            const double Edge=FMath::Clamp((11.5-FMath::Max(FMath::Abs(GX*.25-X),FMath::Abs(GZ*.25-Z)))*.4,0.,1.);
            const double A=0.009*Edge*FMath::Min(Cell->depth*2.,1.);
            const double K=2.*CrbWater::Pi/4.;
            const double Phase=K*(0.25*(GX*.8+GZ*.6)-FMath::Sqrt(CrbWater::Speed2(1.25))*Waves.seconds);
            const double Slope=A*K*FMath::Cos(Phase);
            W.V[I].Z+=100.*(Waves.sample(GX,GZ,H)+Edge*Liquid.height+A*FMath::Sin(Phase));
            const double DX=(Waves.sample(GX+1,GZ,H)-Waves.sample(GX-1,GZ,H))*2.+Slope*.8;
            const double DZ=(Waves.sample(GX,GZ+1,H)-Waves.sample(GX,GZ-1,H))*2.+Slope*.6;
            W.N[I]=FVector(-DZ,DX,1).GetSafeNormal();
        }
        S->Mesh->UpdateMeshSection_LinearColor(2,W.V,W.N,W.Meta,W.C,TArray<FProcMeshTangent>(),false);
    }
}
