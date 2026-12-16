#include "CrbPawn.h"
#include "CrbHost.h"
#include "CrbStackActions.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"

ACrbPawn::ACrbPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	Head = CreateDefaultSubobject<USceneComponent>(TEXT("Head"));
	RootComponent = Head;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Head);
	Camera->bUsePawnControlRotation = false;
	Camera->SetFieldOfView(100.f);
	AutoPossessPlayer = EAutoReceiveInput::Player0;
}

template<int32 N> void ACrbPawn::Slot() { if (ACrbHost* H = GetHost()) if (!H->IsCreativeSearch()) H->SelectSlot(N); }

ACrbHost* ACrbPawn::GetHost()
{
	if (!CachedHost.IsValid()) for (TActorIterator<ACrbHost> It(GetWorld()); It; ++It) { CachedHost = *It; break; }
	return CachedHost.Get();
}

void ACrbPawn::SetupPlayerInputComponent(UInputComponent* In)
{
	Super::SetupPlayerInputComponent(In);
	In->BindAxis(TEXT("Forward"), this, &ACrbPawn::OnForward);
	In->BindAxis(TEXT("Right"), this, &ACrbPawn::OnRight);
	In->BindAxis(TEXT("LookYaw"), this, &ACrbPawn::OnYaw);
	In->BindAxis(TEXT("LookPitch"), this, &ACrbPawn::OnPitch);
	In->BindAxis(TEXT("MouseWheel"), this, &ACrbPawn::OnWheel);
	In->BindAction(TEXT("Jump"), IE_Pressed, this, &ACrbPawn::JumpDown);
	In->BindAction(TEXT("Jump"), IE_Released, this, &ACrbPawn::JumpUp);
	In->BindAction(TEXT("Sneak"), IE_Pressed, this, &ACrbPawn::SneakDown);
	In->BindAction(TEXT("Sneak"), IE_Released, this, &ACrbPawn::SneakUp);
	In->BindAction(TEXT("Sprint"), IE_Pressed, this, &ACrbPawn::SprintDown);
	In->BindAction(TEXT("Sprint"), IE_Released, this, &ACrbPawn::SprintUp);
	In->BindAction(TEXT("Primary"), IE_Pressed, this, &ACrbPawn::PrimaryDown);
	In->BindAction(TEXT("Primary"), IE_Released, this, &ACrbPawn::PrimaryUp);
	In->BindAction(TEXT("Secondary"), IE_Pressed, this, &ACrbPawn::SecondaryDown);
	In->BindAction(TEXT("Secondary"), IE_Released, this, &ACrbPawn::SecondaryUp);
	In->BindAction(TEXT("Slot1"), IE_Pressed, this, &ACrbPawn::Slot<0>);
	In->BindAction(TEXT("Slot2"), IE_Pressed, this, &ACrbPawn::Slot<1>);
	In->BindAction(TEXT("Slot3"), IE_Pressed, this, &ACrbPawn::Slot<2>);
	In->BindAction(TEXT("Slot4"), IE_Pressed, this, &ACrbPawn::Slot<3>);
	In->BindAction(TEXT("Slot5"), IE_Pressed, this, &ACrbPawn::Slot<4>);
	In->BindAction(TEXT("Slot6"), IE_Pressed, this, &ACrbPawn::Slot<5>);
	In->BindAction(TEXT("Slot7"), IE_Pressed, this, &ACrbPawn::Slot<6>);
	In->BindAction(TEXT("Slot8"), IE_Pressed, this, &ACrbPawn::Slot<7>);
	In->BindAction(TEXT("Slot9"), IE_Pressed, this, &ACrbPawn::Slot<8>);
	In->BindAction(TEXT("View"), IE_Pressed, this, &ACrbPawn::View);
	In->BindAction(TEXT("Inventory"), IE_Pressed, this, &ACrbPawn::Inventory);
	In->BindAction(TEXT("Mods"), IE_Pressed, this, &ACrbPawn::Mods);
	In->BindAction(TEXT("Debug"), IE_Pressed, this, &ACrbPawn::Debug);
	In->BindAction(TEXT("Lighting"), IE_Pressed, this, &ACrbPawn::Lighting);
	In->BindAction(TEXT("Diagnostics"), IE_Pressed, this, &ACrbPawn::Diagnostics);
	In->BindAction(TEXT("Escape"), IE_Pressed, this, &ACrbPawn::Escape);
	In->BindAction(TEXT("Recall"), IE_Pressed, this, &ACrbPawn::Recall);
	In->BindAction(TEXT("Interact"), IE_Pressed, this, &ACrbPawn::InteractDown);
	In->BindAction(TEXT("Interact"), IE_Released, this, &ACrbPawn::InteractUp);
    for(const FKey& Key : {EKeys::Q,EKeys::G}){
        for(bool Stack : {false,true}){
            FInputKeyBinding Drop(FInputChord(Key,false,Stack,false,false),IE_Pressed);
            Drop.bConsumeInput=false;
            Drop.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this,[this,Stack,Key]{
                auto* H=GetHost();
                if(!H || H->IsMenuOpen() || H->IsMainHandEmpty() || H->IsZombiesActive()
                    || (Key==EKeys::Q && H->IsEldenCombatActive())) return;
                auto Args=MakeShared<FJsonObject>();
                Args->SetBoolField(TEXT("stack"),Stack);
                H->SendCommand(TEXT("item.drop"),Args);
            });
            In->KeyBindings.Add(Drop);
        }
    }
	// Text entry for the creative search tab (letters, digits, space, backspace).
	FInputKeyBinding AnyKey(FInputChord(EKeys::AnyKey), IE_Pressed);
	AnyKey.bConsumeInput = false;
	AnyKey.KeyDelegate.GetDelegateWithKeyForManualSet().BindUObject(this, &ACrbPawn::OnAnyKey);
	In->KeyBindings.Add(AnyKey);
}

void ACrbPawn::OnYaw(float V) { if (ACrbHost* H = GetHost()) H->Look(V * MouseSensitivity, 0); }
void ACrbPawn::OnPitch(float V) { if (ACrbHost* H = GetHost()) H->Look(0, V * MouseSensitivity); }
void ACrbPawn::OnWheel(float V) { if (V != 0) if (ACrbHost* H = GetHost()) H->ScrollWheel(V); }
void ACrbPawn::PrimaryDown() { if (ACrbHost* H = GetHost()) H->PrimaryPressed(true); }
void ACrbPawn::PrimaryUp() { if (ACrbHost* H = GetHost()) H->PrimaryPressed(false); }
void ACrbPawn::SecondaryDown() { if (ACrbHost* H = GetHost()) H->SecondaryPressed(true); }
void ACrbPawn::SecondaryUp() { if (ACrbHost* H = GetHost()) H->SecondaryPressed(false); }
void ACrbPawn::Inventory() { if (ACrbHost* H = GetHost()) { if (H->IsCreativeSearch()) return; /* typed into search */ H->ToggleInventory(); } }

void ACrbPawn::OnAnyKey(FKey Key)
{
	ACrbHost* H = GetHost();
	if (!H || !H->IsCreativeSearch()) return;
	if (Key == EKeys::BackSpace) { H->CreativeBackspace(); return; }
	if (Key == EKeys::SpaceBar) { H->CreativeType(TEXT(" ")); return; }
	const FString Name = Key.GetFName().ToString();
	if (Name.Len() == 1 && FChar::IsAlpha(Name[0])) { H->CreativeType(Name.ToLower()); return; }
	static const TCHAR* Digits[] = { TEXT("Zero"), TEXT("One"), TEXT("Two"), TEXT("Three"), TEXT("Four"), TEXT("Five"), TEXT("Six"), TEXT("Seven"), TEXT("Eight"), TEXT("Nine") };
	for (int32 D = 0; D < 10; ++D) if (Name == Digits[D]) { H->CreativeType(FString::FromInt(D)); return; }
	if (Key == EKeys::Underscore || Key == EKeys::Hyphen) H->CreativeType(TEXT("_"));
}
void ACrbPawn::InteractDown() { if (ACrbHost* H = GetHost()) if (!H->IsCreativeSearch()) H->InteractPressed(true); }
void ACrbPawn::InteractUp() { if (ACrbHost* H = GetHost()) H->InteractPressed(false); }
void ACrbPawn::Recall() { if (ACrbHost* H = GetHost()) if (!H->IsCreativeSearch() && !H->IsMenuOpen() && !H->IsEldenCombatActive()) { if (H->IsZombiesActive()) H->SendCommand(TEXT("zm.reload")); else H->AvatarRecall(); } }
void ACrbPawn::View() { if (ACrbHost* H = GetHost()) H->CycleView(); }
void ACrbPawn::Mods() { if (ACrbHost* H = GetHost()) H->ToggleModMenu(); }
void ACrbPawn::Debug() { if (ACrbHost* H = GetHost()) H->ToggleDebugMenu(); }
void ACrbPawn::Lighting() { if (ACrbHost* H = GetHost()) H->ToggleLighting(); }
void ACrbPawn::Diagnostics() { if (ACrbHost* H = GetHost()) H->ToggleDiagnostics(); }
void ACrbPawn::Escape()
{
	// Vanilla: Esc closes the open screen; otherwise it opens the pause menu (never quits directly).
	ACrbHost* H = GetHost();
	if (!H || H->bDeathOpen) return;
	if(H->bInventoryOpen && CrbStacks::Local(H).Open){CrbStacks::Clear(H);return;}
	if (H->IsMenuOpen()) { H->CloseMenus(); return; }
	H->TogglePause();
}

void ACrbPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (ACrbHost* H = GetHost())
	{
		if (H->bInputOverride) { /* scripted test owns movement */ }
		else
		{
		H->SetMove(Forward, Strafe);
		H->SetButtons(bJump, bSneak, bSprint);
		}
	}
	// Minecraft's 70 degree vertical FOV, expressed as UE's horizontal FOV for the current aspect ratio.
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D Size; GEngine->GameViewport->GetViewportSize(Size);
		if (Size.Y > 0) Camera->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(35.f)) * Size.X / Size.Y)));
	}
}

namespace {
    // Bounds are block coordinates, so an origin rebase cannot move the cutaway.
    struct FRoomView {
        TWeakObjectPtr<ACrbHost> Owner;
        FVector2D Last;
        double Heading=0, Goal=0, Candidate=0, Travel=0;
        uint64 Frame=0;
        bool Update(ACrbHost* H, double Yaw, FVector& Focus, FRotator& Rotation, float& Length){
            const auto& S=H->GetState();
            int X=FMath::FloorToInt(S.X), Y=FMath::FloorToInt(S.Y+.12), Z=FMath::FloorToInt(S.Z);
            auto Structure=[&](int x,int y,int z,bool Roof){
                auto* M=H->World.Model(H->World.StateAt(FIntVector(x,y,z)));
                if(!M || M->bAir || M->bWaterOnly || M->State.Contains(TEXT("_leaves")))return false;
                const FString& Id=M->State;
                if(Id.Contains(TEXT("glass")))return true;
                if(Roof)return (M->bOpaqueCube && !Id.Contains(TEXT("_log"))) || Id.Contains(TEXT("_stairs")) || Id.Contains(TEXT("_slab"));
                return M->bOpaqueCube || Id.Contains(TEXT("_door"));
            };
            auto Covered=[&](int x,int z){
                for(int y=Y+2;y<=Y+10;++y)if(Structure(x,y,z,true))return true;
                return false;
            };
            if(!Covered(X,Z) || int(Covered(X-1,Z))+Covered(X+1,Z)+Covered(X,Z-1)+Covered(X,Z+1)<2)return false;
            auto Wall=[&](int dx,int dz){
                for(int d=1;d<=16;d++){
                    const int x=X+d*dx,z=Z+d*dz;
                    if(!Structure(x,Y+1,z,false))continue;
                    // A single high cabinet or chimney is not the outside wall.
                    if(Structure(x+dz,Y+1,z+dx,false)||Structure(x-dz,Y+1,z-dx,false))return d;
                }
                return 0;
            };
            const int W=Wall(-1,0),E=Wall(1,0),N=Wall(0,-1),B=Wall(0,1);
            if(!W||!E||!N||!B)return false;
            const FVector Mid=H->Coords.ToUE(X+.5+(E-W)*.5,Y,Z+.5+(B-N)*.5);
            const FLinearColor Span((N+B-1)*50.f,(W+E-1)*50.f,245.f);
            for(auto* M:H->World.GetMaterials())if(M){
                M->SetVectorParameterValue(TEXT("RoomMid"),FLinearColor(Mid.X,Mid.Y,Mid.Z));
                M->SetVectorParameterValue(TEXT("RoomSpan"),Span);
            }
            const FVector2D Here(S.Z,-S.X);
            const double Cardinal=90.*FMath::RoundToInt(FRotator::NormalizeAxis(Yaw)/90.);
            const FVector2D Move=Here-Last;
            if(Owner.Get()!=H || Frame+1<GFrameCounter || Move.SizeSquared()>4.){
                Owner=H;Heading=Goal=Candidate=Cardinal;Travel=0.;
                UE_LOG(LogTemp,Display,TEXT("Interior camera at %d %d %d"),X,Y,Z);
            }else{
                if(Candidate!=Cardinal){Travel=0.;Candidate=Cardinal;}
                const double Forward=FVector2D::DotProduct(Move,FVector2D(FRotator(0,Cardinal,0).Vector()));
                Travel=FMath::Max(0.,Travel+Forward);
                if(Travel>.68){Goal=Cardinal;Travel=0.;}
                Heading+=FMath::FindDeltaAngleDegrees(Heading,Goal)*(1.-FMath::Exp(-6.*H->GetWorld()->GetDeltaSeconds()));
            }
            Frame=GFrameCounter;Last=Here;
            Focus=FMath::Lerp(H->Coords.ToUE(S.X,Y,S.Z),Mid,.32)+FVector(0,0,82);
            Rotation=FRotator(-61,Heading,0);
            Length=FMath::Clamp(FMath::Max(Span.R,Span.G)*2.06f,635.f,1250.f);
            return true;
        }
    };
}

void ACrbPawn::Present(const FVector& Eye, const FRotator& View, int32 ViewMode, ACrbHost* Host, const FTransform& Bob)
{
	SetActorLocation(Eye);
	FRotator CamRot = View;
	FVector Offset = FVector::ZeroVector;
	if (ViewMode != 0)
	{
		// Third-person camera, pulled in against copied Java block data (a ray march; no Unreal collision).
		const FVector Dir = ViewMode == 1 ? -View.Vector() : View.Vector();
		float Dist = 400.f;
		double EX, EY, EZ; Host->Coords.ToMC(Eye, EX, EY, EZ);
		for (float D = 20.f; D <= 400.f; D += 10.f)
		{
			double X, Y, Z; Host->Coords.ToMC(Eye + Dir * D, X, Y, Z);
			if (Host->World.IsSolidAt(FIntVector(FMath::FloorToInt(X), FMath::FloorToInt(Y), FMath::FloorToInt(Z)))) { Dist = FMath::Max(20.f, D - 25.f); break; }
		}
		Offset = Dir * Dist;
		if (ViewMode == 2) CamRot = FRotator(-View.Pitch, View.Yaw + 180.f, 0);
	}
	CameraDistance = Offset.Size();
	// First person: vanilla view bobbing. The world sees the camera moved by Bob^-1 and the hands (camera children,
	// relative transform = Bob) end up exactly where vanilla's bobbed hand pose puts them on screen.
	const FTransform Base(CamRot, Eye + Offset);
	Camera->SetWorldTransform(ViewMode == 0 ? Bob.Inverse() * Base : Base);
}

void ACrbPawn::PresentOrbit(const FVector& Pivot, const FRotator& View, float Distance)
{
	// Custom Avatar add-on: orbit camera behind the avatar's shoulder; the host already pulled Distance in against
	// copied Java block data.
	SetActorLocation(Pivot);
	const FVector Right = FRotator(0, View.Yaw + 90.f, 0).Vector();
	if(ACrbHost* H=GetHost(); H && H->IsEldenCombatActive() && H->GetState().EC.bOn){
        static FRoomView Room;
        FVector Focus;FRotator Rotation;
        if(Room.Update(H,View.Yaw,Focus,Rotation,CameraDistance)){
            Camera->SetWorldLocationAndRotation(Focus-Rotation.Vector()*CameraDistance,Rotation);
            return;
        }
        // Keep both the boom and the wall fallback in the player's sagittal plane.
        const FVector Aim=View.Vector();
        const double Ease=FMath::SmoothStep(45.,340.,double(Distance))*
            (1.-FMath::SmoothStep(43.,79.,double(FMath::Abs(View.Pitch))));
        const double Since=FPlatformTime::Seconds()-H->ECDamageTime;
        const double Pulse=Since>=0 && Since<.23 ? FMath::Sin(Since*PI/.23)*(1.-Since/.23) : 0.;
        const FVector Offset=-Aim*(Distance-13.*Pulse*Ease)+View.Quaternion().GetAxisZ()*(102.*Ease);
        auto ClearArm=[&](const FVector& Arm){
            const FVector Ray=Arm.GetSafeNormal();
            const double Length=Arm.Size();
            for(double D=10.;D<=Length+10.;D+=10.){
                double X,Y,Z;
                H->Coords.ToMC(Pivot+Ray*D,X,Y,Z);
                const auto* M=H->World.Model(H->World.StateAt(FIntVector(FMath::FloorToInt(X),FMath::FloorToInt(Y),FMath::FloorToInt(Z))));
                if(M && (M->bOpaqueCube || M->State.Contains(TEXT("glass")) ||
                    (M->State.Contains(TEXT("_door[")) && M->State.Contains(TEXT("open=false")))))
                    return Ray*FMath::Max(0.,D-26.);
            }
            return Arm;
        };
        FVector Arm=ClearArm(Offset);
        // If the rear wall collapses the boom, slide above the shoulder.
        // Trace the alternative as well so a ceiling or corner can veto it.
        const double Tight=(1.-FMath::SmoothStep(82.,180.,Arm.Size()))*
            (1.-FMath::SmoothStep(36.,74.,double(FMath::Abs(View.Pitch))));
        if(Tight>0.){
            const FVector Lift=ClearArm(Arm+(FVector::UpVector*FMath::Lerp(146.,94.,FMath::SmoothStep(0.,80.,Arm.Size())))*Tight);
            if(Lift.SizeSquared()>Arm.SizeSquared())Arm=Lift;
        }
        const FVector Eye=Pivot+Arm;
        CameraDistance=Arm.Size();
        Camera->SetWorldLocationAndRotation(Eye,(Pivot+Aim*FMath::Lerp(215.,42.,Tight)-Eye).Rotation());
        return;
    }
    const FVector Loc = Pivot - View.Vector() * Distance + Right * FMath::Min(45.f, Distance * 0.15f);
	CameraDistance = Distance;
	Camera->SetWorldLocationAndRotation(Loc, View);
}
