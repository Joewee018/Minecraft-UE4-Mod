#include "CrbTest.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "CrbDeathOptions.h"
#include "CrbHost.h"
#include "CrbSigils.h"
#include "CrbRitualFx.h"
#include "CrbGates.h"
#include "CrbFall.h"
#include "ProceduralMeshComponent.h"
#include "CrbPawn.h"
#include "CrbHUD.h"
#include "CrbMenus.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "HighResScreenshot.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "InputCoreTypes.h"
#include "ImageUtils.h"
#include "Containers/Ticker.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"

namespace { const double SpawnX = 0.5, SpawnY = -60.0, SpawnZ = 0.5; }

FCrbTest::FCrbTest(ACrbHost* InHost, const FString& InSuite) : Host(InHost), Suite(InSuite)
{
	FParse::Value(FCommandLine::Get(), TEXT("-CrbReport="), ReportPath);
	FParse::Value(FCommandLine::Get(), TEXT("-CrbShots="), ShotDir);
	ReportPath = ReportPath.TrimQuotes(); ShotDir = ShotDir.TrimQuotes();
	if (ReportPath.IsEmpty()) ReportPath = FPaths::ProjectSavedDir() / TEXT("CrbTestReport.json");
	if (ShotDir.IsEmpty()) ShotDir = FPaths::GetPath(ReportPath) / TEXT("Shots");
	bQuit = FParse::Param(FCommandLine::Get(), TEXT("CrbQuit"));
	Metrics = MakeShared<FJsonObject>();
	Host->bAvatarEnabled = false; // tests start from the vanilla presentation (not saved; the avatar tests toggle it via the menu)
	StartTime = FPlatformTime::Seconds();
	if (Suite == TEXT("visual")) BuildVisual(); else Build();
}

FCrbTest::~FCrbTest()
{
	if (bDelegateBound && GEngine && GEngine->GameViewport) GEngine->GameViewport->OnScreenshotCaptured().RemoveAll(this);
}

void FCrbTest::Add(const FString& Name, TFunction<void()> Begin, TFunction<bool(float)> Update, float Timeout)
{
	FStep S; S.Name = Name; S.Begin = MoveTemp(Begin); S.Update = MoveTemp(Update); S.Timeout = Timeout;
	Steps.Add(MoveTemp(S));
}

void FCrbTest::Wait(float Seconds) { Add(FString::Printf(TEXT("wait %.1fs"), Seconds), [] {}, [Seconds](float T) { return T >= Seconds; }, Seconds + 5); }
void FCrbTest::Pass(const FString& C) { Checks.Add(C); UE_LOG(LogCrb, Display, TEXT("TEST PASS: %s"), *C); }
void FCrbTest::Fail(const FString& C) { Failures.Add(C); UE_LOG(LogCrb, Error, TEXT("TEST FAIL: %s"), *C); }

void FCrbTest::Shot(const FString& Name)
{
	const FString Path = ShotDir / (Name + TEXT(".png"));
	if (!bDelegateBound && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->OnScreenshotCaptured().AddRaw(this, &FCrbTest::OnShot);
		bDelegateBound = true;
	}
	PendingShot = Path;
	FScreenshotRequest::RequestScreenshot(Path, true, false);
	Shots.Add(Path);
}

void FCrbTest::AimAt(double X, double Y, double Z)
{
	const FCrbState& S = Host->GetState();
	const double DX = X - S.X, DY = Y - (S.Y + S.Eye), DZ = Z - S.Z;
	Host->LookYaw = (float)FMath::RadiansToDegrees(FMath::Atan2(-DX, DZ));
	Host->LookPitch = (float)FMath::RadiansToDegrees(FMath::Atan2(DY, FMath::Sqrt(DX * DX + DZ * DZ)));
}

FString FCrbTest::Diag() const
{
	const FCrbState& S = Host->GetState();
	FString Lane;
	for (int32 Z = 0; Z <= 6; ++Z) for (int32 X = -1; X <= 1; ++X) for (int32 Y = -61; Y <= -59; ++Y)
	{
		const int32 Id = Host->World.StateAt(FIntVector(X, Y, Z));
		const FCrbModel* M = Host->World.Model(Id);
		const FString Name = Id == 0 ? FString(TEXT("air")) : (M ? M->State : FString::FromInt(Id));
		const bool bExpected = Y == -61 ? Name.Contains(TEXT("grass_block")) : Id == 0; // floor below, air above
		if (!bExpected) Lane += FString::Printf(TEXT(" (%d,%d,%d)=%s"), X, Y, Z, *Name);
	}
	return FString::Printf(TEXT(" [menuOpen=%d pause=%d death=%d inv=%d mods=%d debug=%d gamemode=%s] [java pos=(%.2f,%.2f,%.2f) yaw=%.0f ground=%d sneak=%d sprint=%d water=%d screen='%s' fixture='%s' sel=%d; lane:%s]"),
		Host->IsMenuOpen(), Host->bPauseOpen, Host->bDeathOpen, Host->bInventoryOpen, Host->bModMenuOpen, Host->bDebugMenuOpen, *S.GameMode,
		S.X, S.Y, S.Z, S.Yaw, S.bOnGround, S.bSneak, S.bSprint, S.bInWater, *S.Screen, *S.Fixture, S.Selected, Lane.IsEmpty() ? TEXT(" clear") : *Lane);
}

bool FCrbTest::ClickAt(const FVector2D& Pos)
{
	if (!FSlateApplication::IsInitialized()) return false;
	FSlateApplication& S = FSlateApplication::Get();
	S.SetCursorPos(Pos);
	const TSet<FKey> Pressed({ EKeys::LeftMouseButton });
	FPointerEvent Move(0, FSlateApplicationBase::CursorPointerIndex, Pos, Pos, TSet<FKey>(), EKeys::Invalid, 0, FModifierKeysState());
	S.ProcessMouseMoveEvent(Move);
	FPointerEvent Down(0, FSlateApplicationBase::CursorPointerIndex, Pos, Pos, Pressed, EKeys::LeftMouseButton, 0, FModifierKeysState());
	S.ProcessMouseButtonDownEvent(nullptr, Down);
	FPointerEvent Up(0, FSlateApplicationBase::CursorPointerIndex, Pos, Pos, TSet<FKey>(), EKeys::LeftMouseButton, 0, FModifierKeysState());
	S.ProcessMouseButtonUpEvent(Up);
	return true;
}

void FCrbTest::PressKey(const FKey& Key)
{
	if (!FSlateApplication::IsInitialized()) return;
	FSlateApplication& S = FSlateApplication::Get();
	S.SetAllUserFocusToGameViewport();
	FKeyEvent E(Key, FModifierKeysState(), 0, false, 0, 0);
	S.ProcessKeyDownEvent(E);
	S.ProcessKeyUpEvent(E);
}

void FCrbTest::OnShot(int32 W, int32 H, const TArray<FColor>& Px)
{
	// Luma statistics over the 3D view (HUD rows excluded) of exactly the frame saved as evidence.
	FLuma L; double Sum = 0; int64 N = 0, Blown = 0, Dark = 0;
	for (int32 Y = H / 10; Y < H * 7 / 10; Y += 2)
		for (int32 X = 0; X < W; X += 2)
		{
			const FColor C = Px[Y * W + X];
			const float Luma = (0.2126f * C.R + 0.7152f * C.G + 0.0722f * C.B) / 255.f;
			Sum += Luma; ++N;
			if (C.R > 250 && C.G > 250 && C.B > 250) ++Blown;
			if (Luma < 0.03f) ++Dark;
		}
	if (N) { L.Mean = Sum / N; L.Blown = (float)Blown / N; L.Dark = (float)Dark / N; L.bOk = true; }
	LastShotLuma = L;
	TArray<FColor> Copy = Px;
	for (FColor& C : Copy) C.A = 255;
	TArray<uint8> Png;
	FImageUtils::CompressImageArray(W, H, Copy, Png);
	if (!PendingShot.IsEmpty()) FFileHelper::SaveArrayToFile(Png, *PendingShot);
	Metrics->SetStringField(TEXT("luma:") + FPaths::GetBaseFilename(PendingShot), FString::Printf(TEXT("mean=%.3f blown=%.4f dark=%.4f"), L.Mean, L.Blown, L.Dark));
	PendingShot.Reset();
}

FCrbTest::FLuma FCrbTest::MeasureViewportUnused()
{
	FLuma L;
	if (!GEngine || !GEngine->GameViewport || !GEngine->GameViewport->Viewport) return L;
	TArray<FColor> Px;
	FViewport* V = GEngine->GameViewport->Viewport;
	const FIntPoint Size = V->GetSizeXY();
	if (!V->ReadPixels(Px) || Px.Num() != Size.X * Size.Y) return L;
	double Sum = 0; int64 N = 0, Blown = 0, Dark = 0;
	for (int32 Y = Size.Y / 10; Y < Size.Y * 7 / 10; Y += 2)
		for (int32 X = 0; X < Size.X; X += 2)
		{
			const FColor C = Px[Y * Size.X + X];
			const float Luma = (0.2126f * C.R + 0.7152f * C.G + 0.0722f * C.B) / 255.f;
			Sum += Luma; ++N;
			if (C.R > 250 && C.G > 250 && C.B > 250) ++Blown;
			if (Luma < 0.03f) ++Dark;
		}
	if (N == 0) return L;
	L.Mean = Sum / N; L.Blown = (float)Blown / N; L.Dark = (float)Dark / N; L.bOk = true;
	return L;
}

void FCrbTest::AddCommand(const FString& Op, TSharedPtr<FJsonObject> Args, TFunction<void(bool, const FCrbResult*)> OnDone, float Timeout)
{
	Add(TEXT("command ") + Op, [this, Op, Args] { PendingId = Host->SendCommand(Op, Args); },
		[this, OnDone, Timeout](float T)
		{
			const FCrbResult* R = Host->FindResult(PendingId);
			if (R) { OnDone(R->bOk, R); return true; }
			if (T > Timeout - 0.1f) { OnDone(false, nullptr); return true; }
			return false;
		}, Timeout + 1);
}

void FCrbTest::AddClickRow(const FString& Key, const FString& Label)
{
	Add(TEXT("click ") + Key, [] {}, [this, Key, Label](float T)
	{
		FVector2D P;
		if (T > 0.15f && CrbMenus::RowCenter(Key, P)) { Check(CrbMenus::ClickRow(Key), FString::Printf(TEXT("%s: clicked menu row '%s' (Slate mouse down/up routed to the button at %.0f, %.0f)"), *Label, *Key, P.X, P.Y)); return true; }
		if (T > 5.f) { Fail(Label + TEXT(": menu row not found: ") + Key); return true; }
		return false;
	}, 8);
}

void FCrbTest::AddKey(const FKey& Key, const FString& Label)
{
	Add(TEXT("key ") + Key.ToString(), [this, Key] { PressKey(Key); }, [](float T) { return T > 0.3f; }, 5);
}

void FCrbTest::AddMovementCheck(const FString& Label)
{
	// Reset to the lane start (Java teleports), face +Z, walk 1.6 s (vanilla walk ~6.9 blocks; >5 required so a
	// partly blocked lane fails), then verify Java motion,
	// fresh pose frames, gait progress and that the vertices handed to the renderer kept changing.
	AddCommand(TEXT("player.reset"), nullptr, [this, Label](bool bOk, const FCrbResult*) { if (!bOk) Fail(Label + TEXT(": player.reset refused")); });
	Add(Label + TEXT(" settle"), [this] { Host->bInputOverride = true; Host->SetMove(0, 0); Host->LookYaw = 0; Host->LookPitch = 0; Host->ViewMode = 1; }, [](float T) { return T > 0.7f; }, 5);
	Add(Label + TEXT(" walk"), [this]
	{
		const FCrbState& S = Host->GetState();
		X0 = S.X; Z0 = S.Z; Seq0 = Host->Avatar.LastSeq; Walk0 = Host->Avatar.LastWalkPos; JavaSeq0 = S.PoseSeq; Hashes.Reset();
		Host->SetMove(1, 0);
	}, [this](float T)
	{
		Hashes.Add(Host->Avatar.LastBodyHash);
		return T > 1.6f;
	}, 6);
	Add(Label + TEXT(" verify"), [this] { Host->SetMove(0, 0); }, [this, Label](float T)
	{
		if (T < 0.15f) return false;
		const FCrbState& S = Host->GetState();
		const double DZ = S.Z - Z0;
		const int32 DSeq = Host->Avatar.LastSeq - Seq0;
		const float Gait = FMath::Abs(Host->Avatar.LastWalkPos - Walk0);
		const bool bThread = S.InputThread == TEXT("Render thread");
		const bool bOk = DZ > 5.0 && DSeq >= 20 && Gait > 1.f && Hashes.Num() >= 10 && Host->Avatar.BodyVertexCount > 0 && bThread;
		Check(bOk, FString::Printf(TEXT("%s: Unreal input moved the Java player %.2f blocks; %d new Java pose frames; gait +%.2f; %d distinct rendered body poses (%d vertices); input applied on '%s'%s"),
			*Label, DZ, DSeq, Gait, Hashes.Num(), Host->Avatar.BodyVertexCount, *S.InputThread, bOk ? TEXT("") : *Diag()));
		Metrics->SetStringField(TEXT("move:") + Label, FString::Printf(TEXT("dz=%.2f poses=%d gait=%.2f distinctBody=%d"), DZ, DSeq, Gait, Hashes.Num()));
		Host->ViewMode = 0;
		return true;
	}, 5);
}

void FCrbTest::Build()
{
	// 1. Connection and first world.
	Add(TEXT("connect"), [this] { Host->bInputOverride = true; Host->bSm64Enabled = false; Host->bCraft64Enabled = false; Host->bPhysicsPortalEnabled = false; /* the suites start vanilla; not saved */ }, [this](float T)
	{
		const bool bReady = Host->GetState().bValid && Host->Avatar.FramesReceived > 10 && Host->World.NumMeshed() >= 20 && Host->Textures.Get(TEXT("minecraft:textures/atlas/blocks.png")) != nullptr && !Host->McVersion.IsEmpty();
		if (bReady)
		{
			PoseErrors0 = Host->GetState().PoseErrors;
			Pass(FString::Printf(TEXT("Connected to Minecraft %s (Fabric Loader %s, Fabric API %s, bridge %s, %s); %d sections meshed; block atlas received"), *Host->McVersion, *Host->LoaderVersion, *Host->FabricApiVersion, *Host->BridgeVersion, *Host->Mappings, Host->World.NumMeshed()));
			Metrics->SetStringField(TEXT("minecraft"), Host->McVersion); Metrics->SetStringField(TEXT("loader"), Host->LoaderVersion);
			Metrics->SetStringField(TEXT("fabricApi"), Host->FabricApiVersion); Metrics->SetStringField(TEXT("bridge"), Host->BridgeVersion);
			return true;
		}
		if (T > 280.f) Fail(FString::Printf(TEXT("connect timeout: state=%d avatar=%d meshed=%d atlas=%d status=%s"), Host->GetState().bValid, Host->Avatar.FramesReceived, Host->World.NumMeshed(), Host->Textures.Get(TEXT("minecraft:textures/atlas/blocks.png")) != nullptr, *Host->StatusLine));
		return T > 280.f;
	}, 300);
	if (Suite == TEXT("debugworld"))
    {
        Add(TEXT("inspect debug grid"), [this]{ Host->LookYaw = -40; Host->LookPitch = -22; }, [this](float T)
        {
            if (T < 12.f) return false;
            Check(Host->IsSpectator(), TEXT("Debug world spectator mode"));
            Check(Host->World.NumModels() > 100 && Host->World.NumMeshed() > 20, FString::Printf(TEXT("%d block models and %d meshed sections"), Host->World.NumModels(), Host->World.NumMeshed()));
            Check(Host->Textures.RejectedCount() == 0 && Host->FramesRejected == 0, TEXT("No rejected textures or protocol frames"));
            Check(Host->Textures.Get(Host->GetState().PlayerSkin) != nullptr, TEXT("Current player skin loaded"));
            Shot(TEXT("debug-grid"));
            return true;
        }, 35);
        Wait(1);
        Add(TEXT("finish"), [this] { Finish(); }, [](float) { return true; }, 2);
        return;
    }
    AddCommand(TEXT("world.info"), nullptr, [this](bool bOk, const FCrbResult* R)
	{
		bool bFlat = false, bDisp = false;
		if (R && R->Json.IsValid()) { R->Json->TryGetBoolField(TEXT("superflat"), bFlat); R->Json->TryGetBoolField(TEXT("disposable"), bDisp); }
		Check(bOk && bFlat && bDisp && R->Thread == TEXT("Server thread"), FString::Printf(TEXT("Disposable superflat test world confirmed by Java; world commands ran on '%s'"), R ? *R->Thread : TEXT("?")));
	});
	AddCommand(TEXT("fixture.off"), nullptr, [](bool, const FCrbResult*) {});
	TSharedPtr<FJsonObject> Noon = MakeShared<FJsonObject>(); Noon->SetNumberField(TEXT("time"), 6000);
	AddCommand(TEXT("time.set"), Noon, [](bool, const FCrbResult*) {});
    #include "CrbRitualTest.inl"
    if(Suite==TEXT("worldmenu")){
        auto A=MakeShared<FJsonObject>();A->SetStringField(TEXT("id"),TEXT("fire"));
        AddCommand(TEXT("fixture.toggle"),A,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Fire display fixture"));});
        Add(TEXT("inspect fire"),[this]{Host->ViewMode=0;Host->LookYaw=0;Host->LookPitch=-9;},[this](float T){
            if(T<5)return false;
            for(int X:{-3,-2,2,3}){
                const auto* Model=Host->World.Model(Host->World.StateAt(FIntVector(X,-60,6)));
                const bool Camp=FMath::Abs(X)==3;
                Check(Model && Model->State.Contains(TEXT("fire")) && (Model->Quads.Num()>0)==Camp,
                    FString::Printf(TEXT("Flame replaced and support preserved at x=%d"),X));
            }
            Shot(TEXT("fire-display"));return true;
        },14);
        AddCommand(TEXT("fixture.off"),nullptr,[](bool,const FCrbResult*){});
        AddKey(EKeys::Escape,TEXT("Esc"));
        Wait(.6f);
        AddClickRow(TEXT("pause:title"),TEXT("Main Menu"));
        Add(TEXT("enter selected save"),[]{},[this](float T){
            if(T<1.5f)return false;
            Check(Host->GetState().SaveId==TEXT("CRB-Menu-Test") && !Host->bPauseOpen && Host->World.NumMeshed()>=20,
                TEXT("Returned to title, selected test world and reopened game input"));
            Check(!Host->FramesRejected,TEXT("No rejected bridge frames"));
            Shot(TEXT("selected-save"));return true;
        },15);
        Wait(1);
        Add(TEXT("finish"),[this]{Finish();},[](float){return true;},2);
        return;
    }
    if(Suite==TEXT("survivalui")){
        auto A=MakeShared<FJsonObject>();A->SetStringField(TEXT("id"),TEXT("all"));
        AddCommand(TEXT("fixture.toggle"),A,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Survival fixture"));});
        Add(TEXT("hud"),[this]{Host->ViewMode=0;},[this](float T){
            if(T<6)return false;
            Shot(TEXT("survival"));return true;
        },14);
        AddKey(EKeys::Nine,TEXT("Nine"));
        Add(TEXT("slot9"),[]{},[this](float T){
            if(T<1.f)return false;
            auto* HUD=Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
            Check(HUD&&HUD->Drawn.Selected==8,TEXT("Selected slot 9"));
            Shot(TEXT("slot9"));return true;
        },5);
        AddKey(EKeys::One,TEXT("One"));
        Add(TEXT("slot1"),[]{},[this](float T){
            if(T<1.f)return false;
            auto* HUD=Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
            Check(HUD&&HUD->Drawn.Selected==0,TEXT("Selected slot 1"));
            Shot(TEXT("slot1"));return true;
        },5);
        AddKey(EKeys::E,TEXT("E"));
        struct FPortraitProbe { FTextureResource* First=nullptr;int32 Frames=0,Gaps=0; };
        auto Probe=MakeShared<FPortraitProbe>();
        auto Sample=[this,Probe]{
            auto* Texture=Host->Textures.Get(TEXT("crb:inventory_player"));
            auto* Resource=Texture?Texture->GetResource():nullptr;
            if(!Probe->First)Probe->First=Resource;
            ++Probe->Frames;
            if(!Resource||Resource!=Probe->First||!Resource->SamplerStateRHI.IsValid())++Probe->Gaps;
        };
        Add(TEXT("gear"),[] {},[this,Sample,Probe](float T){
            auto* HUD=Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
            if(!HUD||T<.8f)return false;
            Sample();
            FVector2D P;
            if(Cross(1.f)){
                Check(HUD->Drawn.bInventory,TEXT("Survival inventory"));
                for(int i=0;i<46;i++)Check(HUD->InventorySlotCenter(i,P)&&HUD->InventorySlotAt(P)==i,FString::Printf(TEXT("Target %d"),i));
                Shot(TEXT("equipment"));
            }
            if(Cross(2.f)&&HUD->InventorySlotCenter(5,P))Host->InventoryClickAt(P,0);
            if(Cross(3.f)){
                const auto& Slots=Host->GetState().Slots;
                Check(Slots.IsValidIndex(41)&&Slots[41].Id.Contains(TEXT("helmet")),TEXT("Lift helmet"));
                Shot(TEXT("carried"));
            }
            if(Cross(4.f)&&HUD->InventorySlotCenter(5,P))Host->InventoryClickAt(P,0);
            if(T<5.f)return false;
            const auto& Slots=Host->GetState().Slots;
            Check(Slots.IsValidIndex(41)&&Slots[13].Id.Contains(TEXT("helmet"))&&Slots[41].Id.IsEmpty(),TEXT("Equip helmet"));
            return true;
        },10);
        Add(TEXT("offhand"),[] {},[this,Sample,Probe](float T){
            auto* HUD=Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
            if(!HUD)return false;
            Sample();
            FVector2D P;
            if(Cross(.5f)&&HUD->InventorySlotCenter(45,P))Host->InventoryClickAt(P,0);
            const auto& Slots=Host->GetState().Slots;
            if(Cross(1.4f)){
                Check(Slots.IsValidIndex(41)&&Slots[41].Id.Contains(TEXT("shield"))&&Slots[9].Id.IsEmpty(),TEXT("Lift shield"));
                Shot(TEXT("shield_off"));
            }
            if(Cross(2.3f)&&HUD->InventorySlotCenter(45,P))Host->InventoryClickAt(P,0);
            if(T<3.4f)return false;
            Check(Slots.IsValidIndex(41)&&Slots[9].Id.Contains(TEXT("shield"))&&Slots[41].Id.IsEmpty(),TEXT("Equip shield"));
            Check(Probe->Frames>10&&Probe->Gaps==0,FString::Printf(TEXT("Inventory portrait %d frames, %d missing or rebound"),Probe->Frames,Probe->Gaps));
            Shot(TEXT("shield_on"));
            return true;
        },7);
        AddKey(EKeys::E,TEXT("E"));
        AddCommand(TEXT("fixture.toggle"),A,[](bool,const FCrbResult*){});
        Add(TEXT("finish"),[this]{Finish();},[](float){return true;},2);return;
    }
    if(Suite==TEXT("art")||Suite==TEXT("art2")||Suite==TEXT("art3")){
        auto A=MakeShared<FJsonObject>();A->SetStringField(TEXT("id"),Suite==TEXT("art3")?TEXT("gallery3"):Suite==TEXT("art2")?TEXT("gallery2"):TEXT("gallery"));
        AddCommand(TEXT("fixture.toggle"),A,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Gallery built"));});
        auto View=[this](int Index, bool Row){
            auto T=MakeShared<FJsonObject>();
            T->SetNumberField(TEXT("x"),Row?.5:7.67-3*(Index%5));
            T->SetNumberField(TEXT("y"),-60.);
            T->SetNumberField(TEXT("z"),3.5+5*(Index/5)-(Row?4.15:1.86));
            T->SetNumberField(TEXT("yaw"),Row?0.:32.2);T->SetNumberField(TEXT("pitch"),Row?6.:27.);
            AddCommand(TEXT("test.tp"),T,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Position"));});
            FString Name=(Row?FString(TEXT("row")):FString(TEXT("block")))+FString::Printf(TEXT("%02d"),Index+1);
            float Hold=Row?(Index==0?11.f:1.85f):1.35f;
            Add(Name,[this,Row]{Host->LookYaw=Row?0.f:32.2f;Host->LookPitch=Row?-6.f:-27.f;},[this,Name,Hold,Index](float Elapsed){
                if(Elapsed<Hold)return false;
                Check(Host->World.StateAt(FIntVector(6-3*(Index%5),-59,3+5*(Index/5)))>0 && !Host->FramesRejected,Name);Shot(Name);return true;
            },Hold+12);
        };
        for(int i=0;i<50;i++){
            if(i%5==0)View(i,true);
            View(i,false);
        }
        if(Suite!=TEXT("art")){
            Add(TEXT("finish"),[this]{Finish();},[](float){return true;},2);return;
        }
        View(0,false);
        Add(TEXT("mine grass"),[this]{AimAt(6.5,-58.5,3.5);},[this](float T){
            if(Cross(.6f))Host->PrimaryPressed(true);
            if(Cross(1.02f))Shot(TEXT("fracture"));
            if(Host->World.StateAt(FIntVector(6,-59,3))==0 || T>6.f){
                Host->PrimaryPressed(false);
                Check(T<=6.f,TEXT("Grass broken"));Shot(TEXT("fragments"));return true;
            }
            return false;
        },10);
        Add(TEXT("finish"),[this]{Finish();},[](float){return true;},2);return;
    }
    if(Suite==TEXT("gates")){
        auto StartPool=MakeShared<FJsonObject>();
        StartPool->SetStringField(TEXT("id"),TEXT("water"));
        AddCommand(TEXT("fixture.toggle"),StartPool,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Portal test ground"));});
        auto Demo=[this](int Stage){
            auto A=MakeShared<FJsonObject>();A->SetNumberField(TEXT("stage"),Stage);
            AddCommand(TEXT("gate.demo"),A,[this,Stage](bool Ok,const FCrbResult*){Check(Ok,FString::Printf(TEXT("Gate stage %d"),Stage));});
        };
        auto Capture=[this](int Kind,float After,const TCHAR* Name,float Pitch){
            FString Label(Name);
            Add(Label,[this,Pitch,Label]{
                Host->ClimateTest=1;Host->LookYaw=0;Host->LookPitch=Pitch;
                FCrbGates::For(Host).TestCameraOffset=Label.EndsWith(TEXT("-drift"))?77.f:0.f;
            },[this,Label,Kind,After](float T){
                if(T<After)return false;
                bool Found=FCrbGates::For(Host).Has(Kind);
                if(!Found && T<3.)return false;
                if(Label==TEXT("cosmos") || Label==TEXT("nether")){
                    bool Live=false;
                    for(auto& Pair:FCrbGates::For(Host).Active)
                        if(Pair.Value.Kind==Kind && Pair.Value.RealmVisible)Live=true;
                    if(!Live && T<85.f)return false;
                    Check(Live,Label+TEXT(" destination voxel snapshot visible"));
                }
                Check(Found,Label);
                if(Kind>=4 && Kind<=5 && Found){
                    for(const auto& Pair:FCrbGates::For(Host).Active){
                        const auto& E=Pair.Value;
                        if(E.Kind!=Kind || !E.Mesh.IsValid())continue;
                        const auto* Section=E.Mesh->GetProcMeshSection(0);
                        Check(Section && Section->ProcVertexBuffer.Num()>=1025 && Section->SectionLocalBox.GetSize().GetMin()>25.,
                            TEXT("Eye has three-dimensional geometry"));
                        break;
                    }
                }
                if(Label==TEXT("cosmos")){
                    int Seated=0;
                    for(const auto& Pair:FCrbGates::For(Host).Active){
                        const auto& E=Pair.Value;
                        if(E.Kind==4 && E.Age>1. && FMath::Abs(E.Anchor.Y-FMath::FloorToDouble(E.Anchor.Y)-14.5/16.)<.001) ++Seated;
                    }
                    Check(Seated==12,TEXT("All twelve eyes seated at socket height"));
                }
                Shot(Label);return true;
            },92);
        };
        Demo(0);Wait(3.);
        Demo(1);Capture(1,.62f,TEXT("ignite"),0);Capture(1,1.65f,TEXT("nether"),0);Capture(1,1.94f,TEXT("nether-drift"),0);
        Capture(1,.71f,TEXT("nether-return"),0);
        // Simulate the bridge dimension acknowledgement in the disposable fixture.
        auto PassageShot=[this](int Kind,const TCHAR* Label){
            FString Name(Label);
            Add(Name,[this,Kind]{
                auto& Gates=FCrbGates::For(Host);
                auto Before=Host->GetState();
                Before.Slots.SetNum(14);Before.Selected=0;
                Before.Slots[0].Id=TEXT("minecraft:gold_ingot");
                const auto Gold=FCrbGates::Equipment(Before);
                Before.Slots[12].Id=TEXT("minecraft:diamond_chestplate");
                Check(FCrbGates::Equipment(Before).B>Gold.B,TEXT("Armor affects gate hue"));
                for(const auto& Pair:Gates.Active)if(Pair.Value.Kind==Kind){
                    const auto& A=Pair.Value.Anchor;Before.X=A.X;Before.Y=A.Y;Before.Z=A.Z;
                    auto After=Before;
                    After.Dimension=Kind==3?TEXT("minecraft:the_end"):TEXT("minecraft:the_nether");
                    Gates.Cross(Before,After);break;
                }
            },[this,Kind,Name](float T){
                if(T<.58f)return false;
                auto& G=FCrbGates::For(Host);
                Check(G.Route==Kind && G.Passage.IsValid() && G.TravelTime<2.24,TEXT("Portal passage active"));
                Shot(Name+TEXT("-entry"));return true;
            },5);
            auto Timed=[this,Name](double Target,FString Suffix){
                Add(Name+Suffix,[]{},[this,Name,Target,Suffix](float){
                    auto& G=FCrbGates::For(Host);
                    if(G.TravelTime<Target)return false;
                    Check(G.TravelTime<Target+.4,TEXT("Travel shot timing"));
                    Shot(Name+Suffix);return true;
                },6);
            };
            Timed(2.08,TEXT(""));
            Timed(3.22,TEXT("-fall"));
            Timed(4.83,TEXT("-exit"));
            Wait(1.26);
        };
        PassageShot(1,TEXT("cinder"));
        Demo(2);Capture(5,.48f,TEXT("throweye"),9);Wait(.9);
        Demo(3);Capture(4,.43f,TEXT("socket"),-29);Capture(3,.71f,TEXT("arcs"),-24);
        Capture(3,.35f,TEXT("crown"),-17);Capture(3,2.4f,TEXT("cosmos"),-25);Capture(3,1.f,TEXT("end-drift"),-25);Capture(3,.7f,TEXT("end-return"),-25);Wait(.6);PassageShot(3,TEXT("eclipse"));
        Demo(4);Capture(6,1.2f,TEXT("crystal"),-7);Capture(6,1.f,TEXT("crystal-spin"),-7);
        Demo(5);
        Add(TEXT("crystal removed"),[]{},[this](float T){
            if(T<.45)return false;
            Check(!FCrbGates::For(Host).Has(6),TEXT("Crystal removed with entity"));return true;
        },3);
        AddCommand(TEXT("fixture.off"),nullptr,[](bool,const FCrbResult*){});
        for(int Camera=0;Camera<3;Camera++){
            Add(TEXT("change view"),[this,Camera]{Host->ViewMode=Camera;},[](float T){return T>.5;},3);
            AddCommand(TEXT("test.fall"),nullptr,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Hard hit"));});
            Add(TEXT("falling"),[]{},[this,Camera](float T){
                if(T<.63)return false;
                auto& Rig=FCrbFall::For(Host);
                Check(Rig.Active && Rig.Skin.IsValid() && !Rig.Split,TEXT("Articulated fall"));
                Shot(FString::Printf(TEXT("fall%d"),Camera));return true;
            },4);
            Add(TEXT("rising"),[]{},[this,Camera](float T){
                if(T<1.)return false;
                Shot(FString::Printf(TEXT("rise%d"),Camera));return true;
            },4);
            Wait(1.45);
        }
        AddCommand(TEXT("player.kill"),nullptr,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Death requested in disposable world"));});
        Add(TEXT("death"),[]{},[this](float T){
            if(T<1.1 || !Host->bDeathOpen)return false;
            Check(Host->GetState().bDead,TEXT("Death screen follows server"));Shot(TEXT("embers"));return true;
        },8);
        AddClickRow(TEXT("death:respawn"),TEXT("Respawn"));
        Add(TEXT("return"),[]{},[this](float T){
            if(T<.55 || Host->bDeathOpen || Host->GetState().bDead)return false;
            Check(Host->GetState().Health>0,TEXT("Respawn confirmed"));Shot(TEXT("rebirth"));return true;
        },8);
        Wait(4.5);
        auto Blast=MakeShared<FJsonObject>();Blast->SetBoolField(TEXT("blast"),true);
        AddCommand(TEXT("test.fall"),Blast,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Blast event"));});
        Add(TEXT("separation"),[]{},[this](float T){
            if(T<.85 || !Host->bDeathOpen)return false;
            auto& Rig=FCrbFall::For(Host);
            Check(Rig.Active && Rig.Split && FVector::Distance(Rig.Part[2].P,Rig.Part[3].P)>90.,TEXT("Explosion parts separate"));
            Shot(TEXT("separation"));return true;
        },6);
        AddClickRow(TEXT("death:respawn"),TEXT("Second respawn"));
        Wait(4.5);
        Add(TEXT("open death settings"),[this]{ Host->ToggleModMenu(); },[this](float T){return T>.4 && Host->bModMenuOpen;},3);
        AddClickRow(TEXT("mod:death"),TEXT("Disable death animations"));
        Add(TEXT("close death settings"),[this]{ Host->CloseMenus(); },[](float T){return T>.4;},3);
        AddCommand(TEXT("player.kill"),nullptr,[](bool,const FCrbResult*){});
        Add(TEXT("classic death"),[]{},[this](float T){
            if(T<.7 || !Host->bDeathOpen)return false;
            Check(!CrbDeathOptions::Enabled() && !FCrbFall::For(Host).Active,TEXT("Death menu without ragdoll"));
            Shot(TEXT("classic"));return true;
        },6);
        AddClickRow(TEXT("death:respawn"),TEXT("Classic respawn"));
        Add(TEXT("classic return"),[]{},[this](float T){
            if(T<.7 || Host->bDeathOpen || Host->GetState().bDead)return false;
            Check(!FCrbFall::For(Host).Active && Host->GetState().Health>0,TEXT("Classic respawn without recovery animation"));
            CrbDeathOptions::Toggle();return true;
        },6);
        Wait(2);Add(TEXT("finish"),[this]{Host->ViewMode=0;Finish();},[](float){return true;},2);return;
    }
	if (Suite == TEXT("water") || Suite==TEXT("climate"))
    {
        if(Suite==TEXT("climate")){
            auto SafeMode=MakeShared<FJsonObject>();
            SafeMode->SetStringField(TEXT("mode"),TEXT("creative"));
            AddCommand(TEXT("gamemode.set"),SafeMode,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Isolate weather test from hostile mobs"));});
        }
        TSharedPtr<FJsonObject> Args=MakeShared<FJsonObject>();
        Args->SetStringField(TEXT("id"),TEXT("water"));
        AddCommand(TEXT("fixture.toggle"),Args,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Water basin ready"));});
        Add(TEXT("pool"),[this]{Host->LookYaw=0;Host->LookPitch=-23;},[this](float T){
            if(T<6) return false;
            Check(Host->World.GetMaterials().IsValidIndex(2) && Host->World.GetMaterials()[2]!=nullptr,TEXT("Water material loaded"));
            Check(Host->World.WaterQuads()>=110,TEXT("Surface exported by Java"));
            Check(Host->World.Flow.count()>0,TEXT("Voxel water domain populated"));
            if(Suite==TEXT("climate")){
                Check(Host->CloudMid && Host->CloudBounds && Host->CloudBase>Host->GetState().Y,TEXT("World cloud volume and dimension height"));
                Metrics->SetNumberField(TEXT("cloudBase"),Host->CloudBase);
                Metrics->SetNumberField(TEXT("groundColumns"),Host->ExposedGround.Num());
            }
            double Drift=0;
            for(const auto& Body:Host->World.WaterBodies){
                if(FMath::Abs(Body.x1-Body.x0-1.375)<.001)
                    Drift=FMath::Sqrt(FMath::Square(.5*(Body.x0+Body.x1)+2.5)+FMath::Square(.5*(Body.z0+Body.z1)-4.5));
            }
            Metrics->SetNumberField(TEXT("boatDriftMeters"),Drift);
            Check(Drift>.025 && Drift<9.,TEXT("Unsteered boat moves in the pool"));
            Shot(TEXT("shore")); return true;
        },10);
        if(Suite==TEXT("water")){
            AddCommand(TEXT("float.prepare"),nullptr,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Prepare drop and buoyancy samples"));});
            Wait(.75);
            AddKey(EKeys::Q,TEXT("Drop one"));
            Wait(.65);
            Add(TEXT("drop one"),[]{},[this](float T){
                auto& S=Host->GetState();
                if(T<2 && (!S.Slots.IsValidIndex(S.Selected)||S.Slots[S.Selected].Count!=2))return false;
                Check(S.Slots.IsValidIndex(S.Selected)&&S.Slots[S.Selected].Count==2,TEXT("Q removed one item from three"));
                return true;
            },4);
            auto Stack=MakeShared<FJsonObject>();
            Stack->SetBoolField(TEXT("stack"),true);
            AddCommand(TEXT("item.drop"),Stack,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Drop remaining stack"));});
            Wait(2.);
            AddCommand(TEXT("float.inspect"),nullptr,[this](bool Ok,const FCrbResult* Result){
                Check(Ok && Result && Result->Message.Contains(TEXT("settled")),TEXT("Wood floats, iron sinks, stack removed and water loads received"));
                Shot(TEXT("items"));
            });
        }
        if(Suite==TEXT("climate")){
            AddKey(EKeys::Escape,TEXT("Esc"));
            Wait(.6);
            AddClickRow(TEXT("pause:graphics"),TEXT("Graphics"));
            Add(TEXT("graphics controls"),[]{},[this](float T){
                if(T<.6)return false;
                auto Keys=CrbMenus::RowKeys();
                Check(Keys.Contains(TEXT("EnhancedLighting")) && Keys.Contains(TEXT("ScreenReflections")),TEXT("Graphics controls visible"));
                Shot(TEXT("graphics"));return true;
            },4);
            Wait(.6);
            AddClickRow(TEXT("graphics:back"),TEXT("Graphics"));
            Wait(.4);
            AddClickRow(TEXT("pause:back"),TEXT("Pause"));
        }
        if(Suite==TEXT("climate"))for(int Hour:{11800,17900,6000}){
            auto Clock=MakeShared<FJsonObject>();
            Clock->SetNumberField(TEXT("time"),Hour);
            AddCommand(TEXT("time.set"),Clock,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Lighting clock applied"));});
            Add(TEXT("light pass"),[this]{Host->ClimateTest=1;Host->LookPitch=-11;Host->LookYaw=0;},[this,Hour](float T){
                if(T<2.)return false;
                Shot(FString::Printf(TEXT("light%d"),Hour));return true;
            },6);
            if(Hour==11800){
                Add(TEXT("sunset bank"),[this]{Host->LookYaw=90;Host->LookPitch=14;},[this](float T){
                    if(T<1.6)return false;
                    Shot(TEXT("sunsetbank"));return true;
                },4);
            }
            if(Hour==17900) for(int Frame=0;Frame<2;Frame++){
                Add(TEXT("aurora"),[this]{Host->LookPitch=23;Host->LookYaw=0;},[this,Frame](float T){
                    if(T<2.5)return false;
                    Shot(Frame?TEXT("aurora2"):TEXT("aurora1"));return true;
                },6);
            }
        }
        if(Suite==TEXT("climate")) for(int Mode=1;Mode<=11;Mode++){
            Add(TEXT("weather"),[this,Mode]{Host->ClimateTest=Mode;Host->LookPitch=Mode==8?26:Mode==1?36:Mode==11||Mode==4||Mode==10?-22:12;},[this,Mode](float T){
                if(T<(Mode==4||Mode==10?5.:1.3)) return false;
                Check(Host->WeatherMode==Mode,TEXT("Weather override active"));
                Shot(FString::Printf(TEXT("climate%d"),Mode));return true;
            },6);
        }
        if(Suite==TEXT("climate")){
            for(int Grade=0;Grade<=5;Grade++)for(int Stage=0;Stage<3;Stage++){
                Add(TEXT("tornado"),[this,Grade,Stage]{
                    Host->ClimateTest=8;Host->GradeTest=Grade+Stage*6;
                    Host->LookPitch=36;Host->LookYaw=0;
                },[this,Grade,Stage](float T){
                    if(T<1.)return false;
                    bool Shape=Stage==0?Host->Funnel<.01f:Stage==1?(Host->Funnel>.35f && Host->Funnel<.65f):Host->Funnel>.99f;
                    Check(Host->StormGrade==Grade && Shape && Host->PeakWind>32,TEXT("EF lifecycle stage and gust preset"));
                    Shot(FString::Printf(TEXT("ef%d%s"),Grade,Stage==0?TEXT("_cloud"):Stage==1?TEXT("_lowering"):TEXT("")));return true;
                },6);
            }
            Add(TEXT("deep drift"),[this]{
                Host->GradeTest=-1;Host->ClimateTest=4;Host->SnowTest=1;
                Host->LookPitch=-35;Host->LookYaw=95;
                for(int X=-8;X<=8;X++)for(int Z=-8;Z<=1;Z++)
                    Host->Deposits.FindOrAdd(FIntPoint(X,Z)).Snow=.56;
            },[this](float T){
                if(T<2.)return false;
                Check(Host->LastSnowContact>.24,TEXT("Packed snow contacts player"));
                Check(Host->ExposedGround.Num()>1024,TEXT("Terrain streamed beyond former 25 metre square"));
                Shot(TEXT("drift"));return true;
            },8);
            AddCommand(TEXT("snow.inspect"),nullptr,[this](bool Ok,const FCrbResult* Result){
                Check(Ok && Result && Result->Message.Contains(TEXT("resisting")),TEXT("Server applied transient movement penalty"));
            });
            for(int Type:{1,2,4,3}){
                Add(TEXT("winter surfaces"),[this,Type]{
                    Host->LookYaw=72; Host->LookPitch=-26;Host->GradeTest=-1;
                    Host->Deposits.Reset();Host->SnowTest=Type;Host->ClimateTest=Type==4?7:4;
                },[this,Type](float T){
                    if(T<5.)return false;
                    double Snow=0,Water=0,Ice=0;
                    for(const auto& Pair:Host->Deposits){
                        Snow+=Pair.Value.Snow;Water+=Pair.Value.Water;Ice+=Pair.Value.Ice;
                    }
                    Check(Type==1?Snow>0 && Ice==0:Type==2?Water>0 && Snow>0:Type==3?Ice>0 && Snow>0:Ice>0 && Snow==0,TEXT("Winter surface phase"));
                    Shot(FString::Printf(TEXT("winter%d"),Type));return true;
                },9);
            }
            Add(TEXT("thaw"),[this]{Host->SnowTest=0;Host->GradeTest=-1;Host->ClimateTest=1;Host->LookYaw=0;Host->LookPitch=-23;},[this](float T){
                if(T<6)return false;
                double Residual=0;
                for(const auto& Pair:Host->Deposits)Residual+=Pair.Value.Ice;
                if(Residual>=.01 && T<14)return false;
                Metrics->SetNumberField(TEXT("remainingIce"),Residual);
                Check(Host->SnowPeak>.003 && Host->RainPeak>.005,TEXT("Snow and rainfall accumulated"));
                double MaxSnow=0;
                for(auto& Entry:Host->ExposedGround)if(auto* Amount=Host->Deposits.Find(Entry.Key)) MaxSnow=FMath::Max(MaxSnow,Amount->Snow);
                double Ice=0;
                for(auto& Pair:Host->Deposits) Ice+=Pair.Value.Ice;
                Check(MaxSnow<Host->SnowPeak && Ice<.01,TEXT("Warm weather thawed frozen surface"));
                Shot(TEXT("thaw"));return true;
            },17);
        }
        if(Suite==TEXT("climate")){
            AddCommand(TEXT("player.reset"),nullptr,[this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Reset for wading"));});
        }
        Wait(1);
        Add(TEXT("wade"),[this]{Host->SetMove(1,0);Host->LookPitch=-44;},[this](float T){
            if(Cross(1.55f)) Shot(TEXT("wading"));
            if(T<3.0f) return false;
            Host->SetMove(0,0);
            auto& Sim=Host->World.Waves;
            Metrics->SetNumberField(TEXT("hitboxOverlaps"),Sim.interactions);
            Metrics->SetNumberField(TEXT("peakWaveMetres"),Sim.peak);
            Metrics->SetNumberField(TEXT("maxDisplacedM3"),Sim.maxVolume);
            Metrics->SetNumberField(TEXT("waterQuads"),Host->World.WaterQuads());
            Check(Sim.interactions>0 && Sim.maxVolume>0,TEXT("Minecraft hitbox entered water"));
            Check(Sim.peak>0.001 && Sim.peak<=0.1201,TEXT("Bounded physical wave response"));
            Check(Host->FramesRejected==0 && Host->Avatar.Rejected==0,TEXT("No rejected frames or poses"));
            return true;
        },8);
        if(Suite==TEXT("climate")){
            auto Probe=MakeShared<FJsonObject>();
            Probe->SetNumberField(TEXT("mode"),10);
            Probe->SetNumberField(TEXT("rain"),1);
            Probe->SetNumberField(TEXT("x"),1);
            Probe->SetNumberField(TEXT("z"),2);
            Probe->SetBoolField(TEXT("damage"),true);
            Probe->SetBoolField(TEXT("testOnly"),true);
            AddCommand(TEXT("climate.apply"),Probe,[this](bool Ok,const FCrbResult* R){
                Check(Ok && R && R->Message.StartsWith(TEXT("weather edits ")) && !R->Message.EndsWith(TEXT(" 0")),TEXT("Runoff reached a bank in the disposable basin"));
            });
            Wait(2);
            Add(TEXT("flood"),[this]{Host->LookPitch=-12;},[this](float T){if(T<.7)return false;Shot(TEXT("runoff"));return true;},4);
            auto Fly=MakeShared<FJsonObject>();
            Fly->SetStringField(TEXT("mode"),TEXT("spectator"));
            AddCommand(TEXT("gamemode.set"),Fly,[](bool,const FCrbResult*){});
            for(int Height:{208,247,270}){
                auto Position=MakeShared<FJsonObject>();
                Position->SetNumberField(TEXT("x"),.5);
                Position->SetNumberField(TEXT("y"),Height);
                Position->SetNumberField(TEXT("z"),.5);
                AddCommand(TEXT("test.tp"),Position,[](bool,const FCrbResult*){});
                Add(TEXT("cloud crossing"),[this,Height]{Host->ClimateTest=2;Host->LookPitch=Height==270?-16:0;Host->LookYaw=0;},[this,Height](float T){
                    if(T<2.2)return false;
                    Check(FMath::Abs(Host->GetState().Y-Height)<2,TEXT("Cloud altitude reached"));
                    Shot(FString::Printf(TEXT("vapor%d"),Height));return true;
                },5);
            }
            AddCommand(TEXT("player.reset"),nullptr,[](bool,const FCrbResult*){});
        }
        Wait(1);
        AddCommand(TEXT("fixture.off"),nullptr,[](bool,const FCrbResult*){});
        if(Suite==TEXT("climate")){
            auto Restore=MakeShared<FJsonObject>();
            Restore->SetStringField(TEXT("mode"),TEXT("survival"));
            AddCommand(TEXT("gamemode.set"),Restore,[](bool,const FCrbResult*){});
        }
        Add(TEXT("finish"),[this]{Finish();},[](float){return true;},2);
        return;
    }
    if (Suite == TEXT("motion"))
    {
        TSharedPtr<FJsonObject> Args=MakeShared<FJsonObject>();
        Args->SetStringField(TEXT("id"), TEXT("motion"));
        AddCommand(TEXT("fixture.toggle"), Args, [this](bool Ok,const FCrbResult*){Check(Ok,TEXT("Motion fixture ready"));});
        Add(TEXT("settle"), [this]{Host->LookYaw=-90; Host->LookPitch=-12;}, [](float T){return T>6;}, 10);
        Add(TEXT("pass two pigs"), [this]{Host->SetMove(0,1);},
            [this, Samples=0, Worst=0.0, StartZ=Host->GetState().Z](float T) mutable
        {
            if (Samples==0) StartZ=Host->GetState().Z;
            auto* Mesh=Host->Avatar.GetEntities();
            if (Mesh && Host->Avatar.EntityVertexCount>0)
            {
                int32 Seen=0;
                double MaxDrift=0;
                for(int32 I=0; I<Mesh->GetNumSections(); ++I)
                {
                    if (!Host->Avatar.EntityTextures.IsValidIndex(I) || !Host->Avatar.EntityTextures[I].Contains(TEXT("pig"))) continue;
                    FProcMeshSection* Sec=Mesh->GetProcMeshSection(I);
                    if(!Sec) continue;
                    for(const auto& V: Sec->ProcVertexBuffer)
                    {
                        const double Z=Mesh->GetComponentTransform().TransformPosition(FVector(V.Position)).X/100.0+Host->Coords.AZ;
                        MaxDrift=FMath::Max(MaxDrift,FMath::Min(FMath::Abs(Z-0.5),FMath::Abs(Z-6.5)));
                        Seen|=(Z<3.5?1:2);
                    }
                }
                if (Seen==3) {++Samples; Worst=FMath::Max(Worst,MaxDrift);}
            }
            if(Cross(0.80f)) Shot(TEXT("moving-past-water"));
            if(T<1.65f) return false;
            Host->SetMove(0,0);
            const double Travel=Host->GetState().Z-StartZ;
            Metrics->SetNumberField(TEXT("travelZ"),Travel);
            Metrics->SetNumberField(TEXT("maxPigVertexOffset"),Worst);
            Metrics->SetNumberField(TEXT("samples"),Samples);
            Metrics->SetNumberField(TEXT("waterQuads"),Host->World.WaterQuads());
            Check(Travel>3.5 && Samples>=10, TEXT("Camera crossed both entities' distance ordering"));
            Check(Samples>=10 && Worst<0.8, TEXT("No vertices stretched between the two pigs"));
            Check(Host->World.WaterQuads()>0, TEXT("Client water surface received"));
            Check(!Host->FramesRejected && !Host->Avatar.Rejected,TEXT("No rejected frames or poses"));
            return true;
        }, 8);
        Add(TEXT("view water"), [this]{Host->LookYaw=-130; Host->LookPitch=-20;}, [this](float T){if(T<2) return false; Shot(TEXT("water")); return true;}, 6);
        Wait(1);
        AddCommand(TEXT("fixture.off"),nullptr,[](bool,const FCrbResult*){});
        Add(TEXT("finish"),[this]{Finish();},[](float){return true;},2);
        return;
    }
    if (Suite == TEXT("zombies"))
	{
		BuildGlass();
		BuildZombies();
		BuildMaps();
		Add(TEXT("finish"), [this] { Finish(); }, [](float) { return true; }, 2);
		return;
	}
	if (Suite == TEXT("base"))
    {
        Add(TEXT("inventory preview"), [this] { Host->ToggleInventory(); }, [this](float T)
        {
            if (T < 2.f) return false;
            Check(Host->bInventoryOpen && Host->Textures.Get(Host->GetState().PlayerSkin) != nullptr, TEXT("Inventory opened with current player texture"));
            Shot(TEXT("inventory-preview")); return true;
        }, 8);
        Wait(1);
        Add(TEXT("close inventory"), [this] { Host->ToggleInventory(); }, [](float T){return T > 0.5f;}, 5);
        TSharedPtr<FJsonObject> Shapes = MakeShared<FJsonObject>();
        Shapes->SetStringField(TEXT("id"), TEXT("shapes"));
        AddCommand(TEXT("fixture.toggle"), Shapes, [this](bool Ok,const FCrbResult*){ Check(Ok,TEXT("Block test scene created")); });
        Add(TEXT("grass and block textures"), [this]{Host->LookYaw = -90; Host->LookPitch = -14;}, [this](float T)
        {
            if (T < 5.f) return false;
            Shot(TEXT("grass-and-blocks"));
            Check(Host->Textures.Get(TEXT("minecraft:textures/atlas/chest.png")) != nullptr, TEXT("Chest atlas exported and loaded"));
            Check(Host->Textures.RejectedCount() == 0 && Host->FramesRejected == 0, TEXT("No rejected textures or frames"));
            return true;
        }, 15);
        Wait(1);
        AddCommand(TEXT("fixture.off"), nullptr, [](bool, const FCrbResult*) {});
        BuildGlass();
        Add(TEXT("finish"), [this] { Finish(); }, [](float) { return true; }, 2);
        return;
    }
    if (Suite == TEXT("boot"))
	{
		// quick load check: the packaged game reaches a meshed, lit world with the player state live
		Add(TEXT("boot world"), [this] { Host->ViewMode = 0; Host->LookYaw = 20; Host->LookPitch = -12; }, [this](float T)
		{
			if (T < 3.f) return false;
			Check(Host->GetState().bValid && Host->World.NumMeshed() > 0, FString::Printf(TEXT("Game loaded: player state live, %d sections meshed, %d textures"), Host->World.NumMeshed(), Host->Textures.NumReady()));
			Shot(TEXT("00_boot_world"));
			return true;
		}, 6);
		Add(TEXT("finish"), [this] { Finish(); }, [](float) { return true; }, 2);
		return;
	}
	if (Suite == TEXT("woodland") || Suite == TEXT("ecwork") || Suite == TEXT("ec") || Suite == TEXT("ecring"))
	{
		ECRing = Suite == TEXT("ecring");
		BuildEC();
		Add(TEXT("finish"), [this] { Finish(); }, [](float) { return true; }, 2);
		return;
	}
	if (Suite == TEXT("pp"))
	{
		BuildPP();
		Add(TEXT("finish"), [this] { Finish(); }, [](float) { return true; }, 2);
		return;
	}
	if (Suite == TEXT("craft64"))
	{
		BuildCraft64();
		Add(TEXT("finish"), [this] { Finish(); }, [](float) { return true; }, 2);
		return;
	}
	if (Suite == TEXT("sm64"))
	{
		BuildSm64();
		Add(TEXT("finish"), [this] { Finish(); }, [](float) { return true; }, 2);
		return;
	}
	if (Suite == TEXT("avatar"))
	{
		BuildAvatar();
		Add(TEXT("finish"), [this] { Finish(); }, [](float) { return true; }, 2);
		return;
	}
	AddCommand(TEXT("player.reset"), nullptr, [](bool, const FCrbResult*) {});
	Add(TEXT("daylight view"), [this] { Host->LookYaw = 20; Host->LookPitch = -12; Host->ViewMode = 0; }, [](float T) { return T > 2.5f; }, 5);
	Add(TEXT("daylight shot"), [this] { Shot(TEXT("01_daylight_first_person")); }, [this](float T)
	{
		if (T < 0.5f || !PendingShot.IsEmpty()) return false;
		DayLuma = MeasureViewport();
		Check(DayLuma.bOk && DayLuma.Mean > 0.18f && DayLuma.Mean < 0.85f && DayLuma.Blown < 0.03f, FString::Printf(TEXT("Daylight scene is readable: mean luma %.3f, blown-out %.2f%%, near-black %.2f%%"), DayLuma.Mean, DayLuma.Blown * 100, DayLuma.Dark * 100));
		Metrics->SetNumberField(TEXT("dayLuma"), DayLuma.Mean);
		return true;
	}, 5);

	// 2. Baseline movement + animation before any menu.
	AddMovementCheck(TEXT("Before opening the picker"));
	Add(TEXT("rear shot"), [this] { Host->ViewMode = 1; Host->SetMove(1, 0); }, [this](float T) { if (Cross(0.6f)) Shot(TEXT("02_walking_rear_view")); if (T > 1.0f) { Host->SetMove(0, 0); Host->ViewMode = 0; return true; } return false; }, 5);

	// 3. Debug picker: every fixture on, movement, off, movement; then Resume.
	AddKey(EKeys::F4, TEXT("F4"));
	Add(TEXT("picker open"), [] {}, [this](float T)
	{
		APlayerController* PC = Host->GetWorld()->GetFirstPlayerController();
		if (Host->bDebugMenuOpen && CrbMenus::IsOpen() && Host->Fixtures.Num() > 0 && T > 0.5f)
		{
			Check(PC && PC->bShowMouseCursor, FString::Printf(TEXT("F4 opened the mouse-driven picker with %d superflat fixtures and a visible cursor"), Host->Fixtures.Num()));
			Shot(TEXT("03_debug_picker"));
			return true;
		}
		if (T > 6.f) { Fail(TEXT("F4 did not open the debug picker")); return true; }
		return false;
	}, 8);
	AddClickRow(TEXT("resume"), TEXT("Picker"));
	Add(TEXT("resumed"), [] {}, [this](float T)
	{
		if (T < 0.3f) return false;
		APlayerController* PC = Host->GetWorld()->GetFirstPlayerController();
		Check(!Host->IsMenuOpen() && !CrbMenus::IsOpen() && PC && !PC->bShowMouseCursor, TEXT("Resume closed the picker and hid the cursor"));
		return true;
	}, 4);
	const TArray<FString> FixtureIds = { TEXT("shapes"), TEXT("course"), TEXT("items"), TEXT("hud"), TEXT("lighting"), TEXT("particles"), TEXT("all") };
	for (const FString& Id : FixtureIds)
	{
		for (int32 Pass2 = 0; Pass2 < 2; ++Pass2)
		{
			const bool bOn = Pass2 == 0;
			AddKey(EKeys::F4, TEXT("F4"));
			Add(TEXT("picker ") + Id, [] {}, [this](float T) { return (CrbMenus::IsOpen() && T > 0.4f) || T > 5.f; }, 6);
			AddClickRow(TEXT("fixture:") + Id, FString::Printf(TEXT("Fixture '%s' %s"), *Id, bOn ? TEXT("on") : TEXT("off")));
			Add(TEXT("fixture state ") + Id, [] {}, [this, Id, bOn](float T)
			{
				const bool bMatch = bOn ? Host->ActiveFixture == Id : Host->ActiveFixture.IsEmpty();
				APlayerController* PC = Host->GetWorld()->GetFirstPlayerController();
				if (bMatch && T > 0.8f)
				{
					Check(!Host->IsMenuOpen() && PC && !PC->bShowMouseCursor, FString::Printf(TEXT("Fixture '%s' turned %s by Java; menu closed, cursor hidden, game input restored"), *Id, bOn ? TEXT("on") : TEXT("off (selected again)")));
					return true;
				}
				if (T > 8.f) { Fail(FString::Printf(TEXT("Fixture '%s' did not turn %s (active='%s')"), *Id, bOn ? TEXT("on") : TEXT("off"), *Host->ActiveFixture)); return true; }
				return false;
			}, 10);
			if (bOn && (Id == TEXT("all") || Id == TEXT("shapes")))
				Add(TEXT("fixture shot ") + Id, [this, Id] { Host->LookYaw = -50; Host->LookPitch = -14; }, [this, Id](float T) { if (T > 1.2f) { Shot(TEXT("04_fixture_") + Id); return true; } return false; }, 5);
			AddMovementCheck(FString::Printf(TEXT("Fixture '%s' %s"), *Id, bOn ? TEXT("on") : TEXT("off")));
			if (bOn && Id == TEXT("all"))
				Add(TEXT("all fixture texture budget"), [] {}, [this](float)
				{
					const FCrbState& S = Host->GetState();
					Check(S.PoseErrors == PoseErrors0 && Host->Avatar.Rejected == 0, FString::Printf(TEXT("All-features fixture: pose frames kept flowing (java pose errors %lld, rejected %d, java texture failures %lld%s)"), S.PoseErrors, Host->Avatar.Rejected, S.TextureFailures, S.TextureLastError.IsEmpty() ? TEXT("") : *(TEXT(": ") + S.TextureLastError)));
					return true;
				}, 3);
		}
	}
	AddKey(EKeys::F4, TEXT("F4"));
	Add(TEXT("picker for resume"), [] {}, [](float T) { return T > 0.6f; }, 4);
	AddClickRow(TEXT("resume"), TEXT("Picker"));
	AddMovementCheck(TEXT("After closing the picker with Resume"));

	// 4. Held items: actual Java item models, textured from the Java block atlas.
	TSharedPtr<FJsonObject> Items = MakeShared<FJsonObject>(); Items->SetStringField(TEXT("id"), TEXT("items"));
	AddCommand(TEXT("fixture.toggle"), Items, [this](bool bOk, const FCrbResult* R) { Check(bOk && R && R->Active == TEXT("items"), TEXT("Items fixture on")); });
	AddCommand(TEXT("player.reset"), nullptr, [](bool, const FCrbResult*) {});
	const TArray<int32> Slots = { 0, 1, 2, 3, 5, 6, 8 };
	for (int32 Slot : Slots)
	{
		Add(FString::Printf(TEXT("select slot %d"), Slot + 1), [this, Slot] { Host->bInputOverride = true; Host->ViewMode = 0; Host->LookYaw = 0; Host->LookPitch = 0; Host->SelectSlot(Slot); }, [this, Slot](float T)
		{
			const FCrbState& S = Host->GetState();
			const FString Want = S.Slots.IsValidIndex(Slot) ? S.Slots[Slot].Id : FString();
			const bool bJava = S.Selected == Slot && (Want.IsEmpty() ? Host->Avatar.LastMainHand == TEXT("minecraft:air") : Host->Avatar.LastMainHand == Want);
			if (bJava && T > 1.2f)
			{
				bool bAtlas = false, bFallback = false;
				for (const FString& Tx : Host->Avatar.HandTextures) { bAtlas |= Tx.StartsWith(TEXT("minecraft:textures/atlas/blocks.png")) && !Tx.Contains(TEXT("fallback")); bFallback |= Tx.Contains(TEXT("fallback")); }
				const bool bEmpty = Want.IsEmpty();
				Check(Host->Avatar.HandVertexCount > 0 && Host->Avatar.GetHands()->IsVisible() && !bFallback && (bEmpty || bAtlas), FString::Printf(TEXT("Hotbar %d -> Java main hand '%s': first-person model from Java (%d vertices) textured with %s"), Slot + 1, bEmpty ? TEXT("empty hand") : *Want, Host->Avatar.HandVertexCount, *FString::Join(Host->Avatar.HandTextures, TEXT(", "))));
				Shot(FString::Printf(TEXT("05_held_slot%d_%s"), Slot + 1, bEmpty ? TEXT("empty") : *Want.Replace(TEXT("minecraft:"), TEXT(""))));
				return true;
			}
			if (T > 6.f) { Fail(FString::Printf(TEXT("Hotbar %d did not reach Java (selected=%d mainhand=%s want=%s)"), Slot + 1, S.Selected, *Host->Avatar.LastMainHand, *Want)); return true; }
			return false;
		}, 8);
	}
	Add(TEXT("third person shovel"), [this] { Host->SelectSlot(0); Host->ViewMode = 2; Host->LookPitch = -10; }, [this](float T)
	{
		if (T < 1.5f) return false;
		bool bAtlas = false; for (const FString& Tx : Host->Avatar.BodyTextures) bAtlas |= Tx.StartsWith(TEXT("minecraft:textures/atlas/blocks.png")) && !Tx.Contains(TEXT("fallback"));
		Check(bAtlas && Host->Avatar.BodyVertexCount > 0, FString::Printf(TEXT("Third-person body holds the Java item model textured from the block atlas (%s)"), *FString::Join(Host->Avatar.BodyTextures, TEXT(", "))));
		Shot(TEXT("06_third_person_front_shovel"));
		Host->ViewMode = 0;
		return true;
	}, 6);
	AddCommand(TEXT("fixture.toggle"), Items, [this](bool bOk, const FCrbResult* R) { Check(bOk && R && R->Active.IsEmpty(), TEXT("Items fixture off")); });

	// 4b. Survival mechanics through vanilla code paths, under the all-features fixture (items + hunger 11).
	TSharedPtr<FJsonObject> All = MakeShared<FJsonObject>(); All->SetStringField(TEXT("id"), TEXT("all"));
	AddCommand(TEXT("fixture.toggle"), All, [this](bool bOk, const FCrbResult* R) { Check(bOk && R && R->Active == TEXT("all"), TEXT("All-features fixture on for mechanics (") + (R ? R->Message : FString()) + TEXT(")")); });
	AddCommand(TEXT("player.reset"), nullptr, [](bool, const FCrbResult*) {});
	Add(TEXT("break block"), [this] { Host->ViewMode = 0; Host->SelectSlot(0); }, [this](float T)
	{
		AimAt(-1.5, -60.5, 2.5); // grass block beside the walking lane (x = -2)
		if (T > 0.8f && !Host->bInputOverride) {}
		if (Cross(0.8f)) Host->PrimaryPressed(true);
		const int32 Id = Host->World.StateAt(FIntVector(-2, -61, 2));
		if (T > 1.0f && Id == 0)
		{
			Host->PrimaryPressed(false);
			Pass(FString::Printf(TEXT("Holding left click with the wooden shovel broke the grass block through Java's interaction manager (%.1f s)"), T - 0.85f));
			Shot(TEXT("06b_block_broken"));
			return true;
		}
		if (T > 8.f) { Host->PrimaryPressed(false); Fail(FString::Printf(TEXT("Block was not broken (state %d)"), Id)); return true; }
		return false;
	}, 10);
	Add(TEXT("place block"), [this] { Host->SelectSlot(5); }, [this](float T)
	{
		// Top face centre of the off-lane grass block (-2,-61,1); vanilla places the planks above it at (-2,-60,1).
		// (The old target, the hole's floor, was hidden behind grass (-1,-61,1) from the eye, so the planks landed
		// elsewhere.)
		AimAt(-1.5, -60.0, 1.5);
		if (Cross(0.8f)) Host->SecondaryPressed(true);
		if (Cross(1.1f)) Host->SecondaryPressed(false);
		const FCrbModel* M = Host->World.Model(Host->World.StateAt(FIntVector(-2, -60, 1)));
		if (T > 1.0f && M && M->State.Contains(TEXT("oak_planks")))
		{
			Pass(TEXT("Right click placed oak planks from the hotbar via vanilla useItemOn; Java world updated and re-streamed"));
			Shot(TEXT("06c_block_placed"));
			return true;
		}
		if (T > 6.f) { Fail(TEXT("Block was not placed at (-2,-60,1); hit=") + FString::Printf(TEXT("(%d,%d,%d) face %d"), Host->GetState().Hit.X, Host->GetState().Hit.Y, Host->GetState().Hit.Z, Host->GetState().HitFace) + Diag()); return true; }
		return false;
	}, 8);
	Add(TEXT("eat apple"), [this] { Host->SelectSlot(3); Host->LookPitch = 0; X0 = Host->GetState().Food; }, [this](float T)
	{
		if (Cross(0.6f)) Host->SecondaryPressed(true);
		if (T > 0.7f && Host->GetState().Food > X0)
		{
			Host->SecondaryPressed(false);
			Check(true, FString::Printf(TEXT("Holding right click ate an apple through Java item use: hunger %.0f -> %d"), X0, Host->GetState().Food));
			return true;
		}
		if (Cross(1.2f)) Shot(TEXT("06d_eating_first_person"));
		if (T > 6.f) { Host->SecondaryPressed(false); Fail(TEXT("Apple was not eaten")); return true; }
		return false;
	}, 8);
	Add(TEXT("shield"), [this] { Host->SelectSlot(8); }, [this](float T)
	{
		if (Cross(0.6f)) Host->SecondaryPressed(true);
		if (T > 1.4f)
		{
			Shot(TEXT("06e_shield_raised"));
			Host->SecondaryPressed(false);
			Check(Host->Avatar.HandVertexCount > 0, TEXT("Empty main hand + off-hand shield: holding right click raises the shield (vanilla use), first-person pose updated"));
			return true;
		}
		return false;
	}, 4);

	// 4c. Inventory screen (E): vanilla click semantics through Java.
	AddKey(EKeys::E, TEXT("E"));
	Add(TEXT("inventory open"), [] {}, [this](float T)
	{
		if (T < 0.8f) return false;
		ACrbHUD* HUD = Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
		Check(Host->bInventoryOpen && HUD && HUD->Drawn.bInventory && HUD->Drawn.InventoryIcons > 0, FString::Printf(TEXT("E opened the inventory screen (Minecraft inventory.png) with %d Java item icons"), HUD ? HUD->Drawn.InventoryIcons : 0));
		Shot(TEXT("06f_inventory"));
		return true;
	}, 4);
	Add(TEXT("inventory pick"), [] {}, [this](float T)
	{
		ACrbHUD* HUD = Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
		FVector2D P;
		if (Cross(0.5f) && HUD && HUD->InventorySlotCenter(36, P)) Host->InventoryClickAt(P, 0);
		const FCrbState& S = Host->GetState();
		if (T > 0.8f && S.Slots.IsValidIndex(41) && S.Slots[41].Id == TEXT("minecraft:wooden_shovel")) { Pass(TEXT("Clicking hotbar slot 1 picked the shovel onto the Java cursor")); return true; }
		if (T > 5.f) { Fail(TEXT("Inventory pickup did not reach Java")); return true; }
		return false;
	}, 6);
	Add(TEXT("inventory place"), [] {}, [this](float T)
	{
		ACrbHUD* HUD = Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
		FVector2D P;
		if (Cross(0.5f) && HUD && HUD->InventorySlotCenter(9, P)) Host->InventoryClickAt(P, 0);
		const FCrbState& S = Host->GetState();
		if (T > 0.8f && S.Slots.IsValidIndex(14) && S.Slots[14].Id == TEXT("minecraft:wooden_shovel") && S.Slots[0].Id.IsEmpty() && S.Slots[41].Id.IsEmpty())
		{
			Pass(TEXT("Clicking the first main-inventory slot placed it there (Java server confirmed the move)"));
			Shot(TEXT("06g_inventory_moved"));
			return true;
		}
		if (T > 5.f) { Fail(TEXT("Inventory place did not reach Java")); return true; }
		return false;
	}, 6);
	Add(TEXT("inventory close"), [this] { PressKey(EKeys::E); }, [this](float T)
	{
		if (T < 0.6f) return false;
		APlayerController* PC = Host->GetWorld()->GetFirstPlayerController();
		Check(!Host->bInventoryOpen && PC && !PC->bShowMouseCursor, TEXT("E closed the inventory, hid the cursor and returned game input"));
		return true;
	}, 3);
	AddMovementCheck(TEXT("After mechanics and inventory"));
	AddCommand(TEXT("fixture.toggle"), All, [this](bool bOk, const FCrbResult* R) { Check(bOk && R && R->Active.IsEmpty(), FString::Printf(TEXT("All-features fixture off; inventory and vitals restored (java: ok=%d active='%s' '%s')"), bOk, *Host->ActiveFixture, R ? *R->Message : TEXT("no result"))); });

	// 5. HUD from Java state.
	TSharedPtr<FJsonObject> Hud = MakeShared<FJsonObject>(); Hud->SetStringField(TEXT("id"), TEXT("hud"));
	AddCommand(TEXT("fixture.toggle"), Hud, [](bool, const FCrbResult*) {});
	Add(TEXT("hud values"), [this] { Host->ViewMode = 0; Host->LookPitch = 0; }, [this](float T)
	{
		const FCrbState& S = Host->GetState();
		ACrbHUD* HUD = Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
		if (!HUD || T < 1.5f) return false;
		if ((S.Armor != 15 || FMath::RoundToInt(S.Health) != 13 || S.Food != 11 || S.XpLevel != 7) && T < 8.f) return false;
		const FCrbHudDrawn& D = HUD->Drawn;
		const int32 WantFill = (int32)(S.XpProgress * 183.f);
		const bool bOk = S.Armor == 15 && D.ArmorFull == 7 && D.ArmorHalf == 1 && D.ArmorEmpty == 2 && D.FullHearts == 6 && D.HalfHearts == 1 && D.FoodFull == 5 && D.FoodHalf == 1
			&& D.XpLevel == 7 && FMath::Abs(D.XpFillPixels - WantFill) < 1 && WantFill > 0 && D.bUsedMinecraftSheets && D.HotbarIcons >= 0;
		Check(bOk, FString::Printf(TEXT("HUD shows Java state: health %.0f (%d full + %d half hearts), armor %d (%d full, %d half, %d empty above hearts), food %d (%d+%d), XP level %d with %.0f/182 px progress (%.2f), Minecraft GUI sheets=%d"),
			S.Health, D.FullHearts, D.HalfHearts, S.Armor, D.ArmorFull, D.ArmorHalf, D.ArmorEmpty, S.Food, D.FoodFull, D.FoodHalf, D.XpLevel, D.XpFillPixels, S.XpProgress, D.bUsedMinecraftSheets));
		Check(FMath::IsNearlyEqual(D.Armor.Y, D.Hearts.Y - 10 * D.Scale) && FMath::IsNearlyEqual(D.XpBar.Y, Host->GetWorld()->GetGameViewport()->Viewport->GetSizeXY().Y - 29 * D.Scale, 1.f),
			FString::Printf(TEXT("Armor row sits 10 GUI px above hearts and the XP bar 29 GUI px above the bottom (scale %.0f), as in vanilla"), D.Scale));
		Shot(TEXT("07_hud_armor_xp"));
		return true;
	}, 12);
	AddCommand(TEXT("fixture.toggle"), Hud, [](bool, const FCrbResult*) {});

	// 6. Mod menu and gravity gun.
	AddKey(EKeys::M, TEXT("M"));
	Add(TEXT("mod menu open"), [] {}, [this](float T)
	{
		if (Host->bModMenuOpen && T > 0.5f)
		{
			const TArray<FString> K = CrbMenus::RowKeys();
			Check(K.Contains(TEXT("mod:hand")) && K.Contains(TEXT("mod:gravity_gun")) && !K.Contains(TEXT("mod:orbital_cannon")) && K.Contains(TEXT("mod:herobrine")),
				FString::Printf(TEXT("M opened the mod menu: hand, gravity gun and Herobrine (From The Fog) rows, no orbital cannon (%d rows, %d loaded Fabric mods)"), K.Num(), Host->Mods.Num() - 2));
			Shot(TEXT("08_mod_menu"));
			return true;
		}
		if (T > 5.f) { Fail(TEXT("M did not open the mod menu")); return true; }
		return false;
	}, 6);
	AddClickRow(TEXT("mod:gravity_gun"), TEXT("Mod menu"));
	TSharedPtr<FJsonObject> Shapes = MakeShared<FJsonObject>(); Shapes->SetStringField(TEXT("id"), TEXT("shapes"));
	AddCommand(TEXT("fixture.toggle"), Shapes, [](bool, const FCrbResult*) {});
	AddCommand(TEXT("player.reset"), nullptr, [](bool, const FCrbResult*) {});
	Add(TEXT("gravity equip"), [this] { Host->ViewMode = 0; }, [this](float T)
	{
		if (T < 1.0f) return false;
		AimAt(2.5, -59.5, 3.5);
		if (T < 1.6f) return false;
		Check(Host->Weapon == ECrbWeapon::GravityGun && Host->WeaponEquip >= 1.f && !Host->IsMenuOpen() && Host->GunMesh->IsVisible() && !Host->Avatar.GetHands()->IsVisible(), TEXT("Gravity gun equipped (equip animation finished, Minecraft hand hidden, menu closed)"));
		Shot(TEXT("09_gravity_gun_equipped"));
		return true;
	}, 5);
	Add(TEXT("gravity grab"), [this] { AimAt(2.5, -59.5, 3.5); Host->PrimaryPressed(true); Host->PrimaryPressed(false); }, [this](float T)
	{
		const FCrbState& S = Host->GetState();
		if (S.bGravityHolding && T > 1.0f)
		{
			Check(Host->World.StateAt(FIntVector(2, -60, 3)) == 0 && Host->HeldBlock->IsVisible() && Host->Beam->IsVisible(), FString::Printf(TEXT("Gravity gun: Java removed the block and holds state %d; Unreal shows its baked model, beam and orb"), S.GravityState));
			Shot(TEXT("10_gravity_gun_holding"));
			X0 = S.GravityDistance;
			return true;
		}
		if (T > 6.f) { Fail(TEXT("Gravity gun grab failed: ") + Host->StatusLine); return true; }
		return false;
	}, 8);
	Add(TEXT("gravity wheel"), [this] { Host->ScrollWheel(1); Host->ScrollWheel(1); }, [this](float T)
	{
		if (T < 1.0f) return false;
		Check(Host->GetState().GravityDistance > X0 + 0.5, FString::Printf(TEXT("Scroll wheel changed the Java-held distance %.1f -> %.1f"), X0, Host->GetState().GravityDistance));
		return true;
	}, 4);
	Add(TEXT("gravity release"), [this] { Host->LookYaw -= 35; Host->LookPitch = -20; } /* turn east, away from the walking lane */, [this](float T)
	{
		if (Cross(0.6f)) { Host->PrimaryPressed(true); Host->PrimaryPressed(false); }
		if (T > 0.7f && !Host->GetState().bGravityHolding && T > 1.6f)
		{
			Check(!Host->HeldBlock->IsVisible() && !Host->Beam->IsVisible(), TEXT("Release: Java placed the block back into the world; beam and held model cleared: ") + Host->StatusLine);
			return true;
		}
		if (T > 6.f) { Fail(TEXT("Gravity gun release failed: ") + Host->StatusLine + Diag()); return true; }
		return false;
	}, 8);
	AddCommand(TEXT("fixture.toggle"), Shapes, [](bool, const FCrbResult*) {});
	Add(TEXT("back to hand"), [this] { PressKey(EKeys::One); }, [this](float T)
	{
		if (T < 0.8f) return false;
		Check(Host->Weapon == ECrbWeapon::Hand && !Host->GunMesh->IsVisible() && !Host->Orb->IsVisible() && Host->Avatar.GetHands()->IsVisible(), TEXT("Key 1 switched from the gravity gun back to the normal Minecraft hand; add-on visuals cleaned up"));
		return true;
	}, 4);
	AddMovementCheck(TEXT("After weapons"));

	// 7. Lighting, torches, water, particles.
	TSharedPtr<FJsonObject> Light = MakeShared<FJsonObject>(); Light->SetStringField(TEXT("id"), TEXT("lighting"));
	AddCommand(TEXT("fixture.toggle"), Light, [](bool, const FCrbResult*) {});
	AddCommand(TEXT("player.reset"), nullptr, [](bool, const FCrbResult*) {});
	Add(TEXT("night"), [this] { Host->ViewMode = 0; Host->LookYaw = 15; Host->LookPitch = -18; }, [this](float T)
	{
		if (T < 3.0f) return false;
		if (T < 3.1f) { Shot(TEXT("12_night_torches_water")); return false; }
		if (!PendingShot.IsEmpty() && T < 6.f) return false;
		NightLuma = MeasureViewport();
		bool bWater = false;
		for (int32 X = 3; X <= 6; ++X) { const FCrbModel* M = Host->World.Model(Host->World.StateAt(FIntVector(X, -61, 23))); bWater |= M && M->Layer == 2 && M->State.Contains(TEXT("water")); }
		Check(Host->ActiveTorchLights > 0 && Host->ActiveTorchLights <= Host->MaxTorchLights, FString::Printf(TEXT("Night fixture: %d bounded dynamic torch lights (max %d) from Java light-emitting blocks"), Host->ActiveTorchLights, Host->MaxTorchLights));
		Check(bWater, TEXT("Java water rendered as translucent geometry"));
		Check(NightLuma.bOk && NightLuma.Mean < DayLuma.Mean && NightLuma.Blown < 0.03f, FString::Printf(TEXT("Night is darker than day via Java's light map (luma %.3f vs %.3f) without blown-out faces (%.2f%%)"), NightLuma.Mean, DayLuma.Mean, NightLuma.Blown * 100));
		return true;
	}, 8);
	Add(TEXT("lighting toggle"), [this] { PressKey(EKeys::F12); }, [this](float T)
	{
		if (T < 1.5f) return false;
		if (T < 1.6f) { Shot(TEXT("13_lighting_toggle_base")); return false; }
		if (!PendingShot.IsEmpty() && T < 4.f) return false;
		OffLuma = MeasureViewport();
		Check(!Host->bLightingEnabled && OffLuma.Mean > NightLuma.Mean, FString::Printf(TEXT("F12 lighting toggle switches to base 10000 lux lighting (luma %.3f)"), OffLuma.Mean));
		PressKey(EKeys::F12);
		return true;
	}, 5);
	Add(TEXT("lighting back"), [] {}, [this](float T) { if (T < 1.f) return false; Check(Host->bLightingEnabled, TEXT("F12 restores Minecraft light-map lighting")); return true; }, 3);
	AddCommand(TEXT("fixture.toggle"), Light, [](bool, const FCrbResult*) {});
	TSharedPtr<FJsonObject> Part = MakeShared<FJsonObject>(); Part->SetStringField(TEXT("id"), TEXT("particles"));
	AddCommand(TEXT("fixture.toggle"), Part, [](bool, const FCrbResult*) {});
	Add(TEXT("particles"), [this] { Host->LookYaw = 0; Host->LookPitch = -10; }, [this](float T)
	{
		if (T < 2.5f) return false;
		Check(Host->ParticleCount > 0 && Host->ParticleCount <= 1024 && Host->ParticleDraw <= 2, FString::Printf(TEXT("Java particles rendered: %d sprites in %d draw sections (bounded)"), Host->ParticleCount, Host->ParticleDraw));
		Shot(TEXT("14_particles"));
		return true;
	}, 6);
	AddCommand(TEXT("fixture.toggle"), Part, [](bool, const FCrbResult*) {});

	BuildGameUI();

	// 9. Reconnect and final movement.
	Add(TEXT("reconnect"), [this] { X0 = Host->Link() ? Host->Link()->GetEpoch() : 0; Host->Link()->RequestReconnect(); }, [this](float T)
	{
		if (Host->Link()->GetEpoch() > X0 && Host->GetState().bValid && Host->Avatar.FramesReceived > 5 && T > 2.f)
		{
			Pass(TEXT("Disconnected and reconnected; Java resumed state, world and pose streams"));
			return true;
		}
		if (T > 20.f) { Fail(TEXT("Reconnect failed: ") + Host->StatusLine); return true; }
		return false;
	}, 25);
	AddMovementCheck(TEXT("After reconnect"));
	Add(TEXT("finish"), [this] { Finish(); }, [](float) { return true; }, 2);
}

void FCrbTest::BuildGameUI()
{
	// ---- Pause menu (Esc) ----
	AddCommand(TEXT("player.reset"), nullptr, [](bool, const FCrbResult*) {});
	AddKey(EKeys::Escape, TEXT("Esc"));
	Add(TEXT("pause open"), [] {}, [this](float T)
	{
		if (T < 0.5f) return false;
		const TArray<FString> K = CrbMenus::RowKeys();
		APlayerController* PC = Host->GetWorld()->GetFirstPlayerController();
		Check(Host->bPauseOpen && K.Contains(TEXT("pause:back")) && K.Contains(TEXT("pause:quit")) && PC && PC->bShowMouseCursor, TEXT("Esc opened the Game Menu (Back to Game, Mods, Quit Game) instead of quitting; cursor shown"));
		Shot(TEXT("15_pause_menu"));
		return true;
	}, 4);
	AddClickRow(TEXT("pause:back"), TEXT("Pause"));
	Add(TEXT("pause closed"), [] {}, [this](float T)
	{
		if (T < 0.4f) return false;
		APlayerController* PC = Host->GetWorld()->GetFirstPlayerController();
		Check(!Host->bPauseOpen && !Host->IsMenuOpen() && PC && !PC->bShowMouseCursor, TEXT("Back to Game closed the pause menu and returned game input"));
		return true;
	}, 3);

	// ---- Title + chat from Java (vanilla /title and tellraw) ----
	AddCommand(TEXT("ui.test"), nullptr, [this](bool bOk, const FCrbResult* R) { if (!bOk) Fail(TEXT("ui.test refused: ") + (R ? R->Message : FString())); });
	Add(TEXT("title shown"), [] {}, [this](float T)
	{
		const FCrbState& S = Host->GetState();
		ACrbHUD* HUD = Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
		if (T > 1.0f && S.TitleAlpha > 0.5f && Host->Textures.Get(TEXT("crb:title")) && HUD && HUD->Drawn.bTitle && HUD->Drawn.ChatLines > 0)
		{
			Pass(FString::Printf(TEXT("Java title '%s' / '%s' drawn by Minecraft's font into crb:title and shown (alpha %.2f); chat shows %d line(s): '%s'"),
				*S.TitleText, *S.SubtitleText, S.TitleAlpha, HUD->Drawn.ChatLines, S.Chat.Num() ? *S.Chat[0].Text : TEXT("")));
			Shot(TEXT("16_title_and_chat"));
			return true;
		}
		if (T > 8.f) { Fail(FString::Printf(TEXT("Title/chat not shown (alpha %.2f, texture %d, chat %d)"), S.TitleAlpha, Host->Textures.Get(TEXT("crb:title")) != nullptr, S.Chat.Num())); return true; }
		return false;
	}, 10);

	// ---- Death screen + Respawn ----
	AddCommand(TEXT("player.kill"), nullptr, [this](bool bOk, const FCrbResult* R) { if (!bOk) Fail(TEXT("player.kill refused: ") + (R ? R->Message : FString())); });
	Add(TEXT("death screen"), [] {}, [this](float T)
	{
		const TArray<FString> K = CrbMenus::RowKeys();
		if (Host->bDeathOpen && K.Contains(TEXT("death:respawn")) && T > 0.8f)
		{
			Pass(FString::Printf(TEXT("Java death opened the death screen ('%s', score %d) with a Respawn button"), *Host->GetState().DeathMessage, Host->GetState().Score));
			Shot(TEXT("17_death_screen"));
			return true;
		}
		if (T > 8.f) { Fail(TEXT("Death screen did not open") + Diag()); return true; }
		return false;
	}, 10);
	Add(TEXT("esc on death"), [this] { PressKey(EKeys::Escape); }, [this](float T) { if (T < 0.4f) return false; Check(Host->bDeathOpen && !Host->bPauseOpen, TEXT("Esc does not dismiss the death screen (vanilla)")); return true; }, 3);
	AddClickRow(TEXT("death:respawn"), TEXT("Death screen"));
	Add(TEXT("respawned"), [] {}, [this](float T)
	{
		const FCrbState& S = Host->GetState();
		APlayerController* PC = Host->GetWorld()->GetFirstPlayerController();
		if (!S.bDead && !Host->bDeathOpen && S.Health > 0 && T > 0.5f)
		{
			Check(PC && !PC->bShowMouseCursor, FString::Printf(TEXT("Respawn: Java respawned the player (health %.0f) and the death screen closed"), S.Health));
			return true;
		}
		if (T > 8.f) { Fail(TEXT("Respawn did not complete") + Diag()); return true; }
		return false;
	}, 10);
	AddMovementCheck(TEXT("After respawn"));

	// ---- Creative mode via the debug menu ----
	AddKey(EKeys::F4, TEXT("F4"));
	Add(TEXT("debug menu for creative"), [] {}, [](float T) { return (CrbMenus::IsOpen() && T > 0.5f) || T > 5.f; }, 6);
	AddClickRow(TEXT("gamemode"), TEXT("Debug menu"));
	Add(TEXT("creative on"), [] {}, [this](float T)
	{
		ACrbHUD* HUD = Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
		if (Host->IsCreative() && T > 1.f && HUD)
		{
			if (Host->IsMenuOpen()) Host->CloseMenus();
			Check(HUD->Drawn.HeartContainers == 0 && HUD->Drawn.FoodFull == 0 && HUD->Drawn.bHotbar, TEXT("Debug menu switched Java to creative; HUD hides hearts/hunger/armor/XP and keeps the hotbar (vanilla creative HUD)"));
			return true;
		}
		if (T > 6.f) { Fail(TEXT("Game mode did not switch to creative: ") + Host->StatusLine); return true; }
		return false;
	}, 8);
	AddCommand(TEXT("player.reset"), nullptr, [](bool, const FCrbResult*) {});
	Add(TEXT("creative flight"), [this] { Y0 = Host->GetState().Y; Host->SetButtons(false, false, false); }, [this](float T)
	{
		// Vanilla double-tap jump toggles flying: presses 300 ms apart (inside the 7-tick window), then hold to rise.
		// If Java did not start flying (a missed edge), the double tap is repeated every 1.6 s.
		const float C = FMath::Fmod(T, 1.6f);
		const bool bTap = (C > 0.2f && C < 0.35f) || (C > 0.5f && C < 0.65f);
		const bool bHold = T > 0.85f && C > 0.85f;
		Host->SetButtons(bTap || bHold, false, false);
		const FCrbState& S = Host->GetState();
		if (S.Y > Y0 + 1.5 && !S.bOnGround && T > 1.5f)
		{
			Host->SetButtons(false, false, false);
			Pass(FString::Printf(TEXT("Creative flight: double-tap + hold jump flew the Java player up %.2f blocks"), S.Y - Y0));
			Shot(TEXT("18_creative_flying"));
			return true;
		}
		if (T > 6.2f) { Host->SetButtons(false, false, false); Fail(FString::Printf(TEXT("Creative flight: Java player rose %.2f blocks"), S.Y - Y0) + Diag()); return true; }
		return false;
	}, 8);
	Add(TEXT("land"), [this] { Host->SetButtons(false, true, false); }, [this](float T) { if (T < 2.5f) return false; Host->SetButtons(false, false, false); return true; }, 4);
	AddKey(EKeys::E, TEXT("E"));
	Add(TEXT("creative inventory"), [] {}, [this](float T)
	{
		ACrbHUD* HUD = Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
		int32 Items = 0; for (const auto& I : Host->CreativeItems) Items += !I.Id.IsEmpty();
		if (HUD && HUD->Drawn.bCreative && Host->CreativeTabs.Num() >= 10 && Items > 0 && HUD->Drawn.CreativeIcons > 0 && T > 1.0f)
		{
			Pass(FString::Printf(TEXT("E opened the creative inventory: %d vanilla tabs, '%s' page with %d items (%d total, %d rows to scroll)"), Host->CreativeTabs.Num(), *HUD->Drawn.CreativeTitle, Items, Host->CreativeTotal, Host->CreativeMaxRow));
			Shot(TEXT("19_creative_inventory"));
			return true;
		}
		if (T > 10.f) { Fail(FString::Printf(TEXT("Creative inventory incomplete (tabs %d, items %d, icons %d)"), Host->CreativeTabs.Num(), Items, HUD ? HUD->Drawn.CreativeIcons : -1)); return true; }
		return false;
	}, 12);
	Add(TEXT("creative pick"), [this] { PendingId = Host->CreativeItems.Num() ? Host->CreativeItems[0].Id : FString(); }, [this](float T)
	{
		ACrbHUD* HUD = Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
		FVector2D P;
		if (Cross(0.3f) && HUD && HUD->CreativeCellCenter(0, P)) Host->InventoryClickAt(P, 0);
		const FCrbState& S = Host->GetState();
		if (T > 0.6f && S.Slots.IsValidIndex(41) && S.Slots[41].Id == PendingId && !PendingId.IsEmpty())
		{
			Pass(FString::Printf(TEXT("Clicking the first creative item put a full stack of %s (%d) on the cursor"), *PendingId, S.Slots[41].Count));
			return true;
		}
		if (T > 5.f) { Fail(TEXT("Creative pick did not reach Java: ") + Host->StatusLine); return true; }
		return false;
	}, 6);
	Add(TEXT("creative place"), [] {}, [this](float T)
	{
		ACrbHUD* HUD = Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
		FVector2D P;
		if (Cross(0.3f) && HUD && HUD->CreativeSlotCenter(44, P)) Host->InventoryClickAt(P, 0);
		const FCrbState& S = Host->GetState();
		if (T > 0.6f && S.Slots.IsValidIndex(8) && S.Slots[8].Id == PendingId && S.Slots[41].Id.IsEmpty())
		{
			Pass(FString::Printf(TEXT("Placing it on hotbar slot 9 reached the server (vanilla set-creative-slot): slot 9 = %s x%d"), *PendingId, S.Slots[8].Count));
			return true;
		}
		if (T > 5.f) { Fail(TEXT("Creative place did not reach Java") + Diag()); return true; }
		return false;
	}, 6);
	Add(TEXT("creative scroll"), [this] { X0 = Host->CreativeRow; }, [this](float T)
	{
		if (Cross(0.2f)) Host->ScrollWheel(-1.f);
		if (T < 1.0f) return false;
		Check(Host->CreativeMaxRow == 0 || Host->CreativeRow == (int32)X0 + 1, FString::Printf(TEXT("Mouse wheel scrolled the creative page (row %d -> %d of %d)"), (int32)X0, Host->CreativeRow, Host->CreativeMaxRow));
		return true;
	}, 3);
	Add(TEXT("creative search"), [this]
	{
		int32 Search = -1; for (const auto& Tb : Host->CreativeTabs) if (Tb.Type == TEXT("search")) Search = Tb.Index;
		ACrbHUD* HUD = Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
		FVector2D P; if (HUD && Search >= 0 && HUD->CreativeTabCenter(Search, P)) Host->InventoryClickAt(P, 0);
	}, [this](float T)
	{
		if (Cross(0.5f)) Host->CreativeType(TEXT("diamond"));
		bool bAll = Host->CreativeItems.Num() > 0 && !Host->CreativeItems[0].Id.IsEmpty();
		for (const auto& I : Host->CreativeItems) if (!I.Id.IsEmpty() && !I.Id.Contains(TEXT("diamond")) && !I.Name.Contains(TEXT("Diamond"))) bAll = false;
		if (Host->IsCreativeSearch() && Host->CreativeQuery == TEXT("diamond") && bAll && T > 1.2f)
		{
			Pass(FString::Printf(TEXT("Search tab filtered by typed text 'diamond': %d results, first %s"), Host->CreativeTotal, *Host->CreativeItems[0].Id));
			Shot(TEXT("20_creative_search"));
			return true;
		}
		if (T > 6.f) { Fail(FString::Printf(TEXT("Creative search failed (search tab %d, query '%s', results %d)"), Host->IsCreativeSearch(), *Host->CreativeQuery, Host->CreativeTotal)); return true; }
		return false;
	}, 8);
	Add(TEXT("creative inventory tab"), [this]
	{
		int32 Inv = -1; for (const auto& Tb : Host->CreativeTabs) if (Tb.Type == TEXT("inventory")) Inv = Tb.Index;
		ACrbHUD* HUD = Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
		FVector2D P; if (HUD && Inv >= 0 && HUD->CreativeTabCenter(Inv, P)) Host->InventoryClickAt(P, 0);
	}, [this](float T)
	{
		ACrbHUD* HUD = Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
		FVector2D P;
		// Pick the hotbar-9 stack up and drop it in the Destroy Item slot.
		if (Cross(0.4f) && HUD && HUD->CreativeSlotCenter(44, P)) Host->InventoryClickAt(P, 0);
		if (Cross(1.0f) && HUD && HUD->CreativeDestroyCenter(P)) Host->InventoryClickAt(P, 0);
		const FCrbState& S = Host->GetState();
		if (T > 1.4f && Host->IsCreativeInventoryTab() && S.Slots.IsValidIndex(8) && S.Slots[8].Id.IsEmpty() && S.Slots[41].Id.IsEmpty())
		{
			Pass(TEXT("Survival Inventory tab: picked hotbar slot 9 and the Destroy Item slot deleted it (Java confirmed)"));
			Shot(TEXT("21_creative_inventory_tab"));
			return true;
		}
		if (T > 6.f) { Fail(TEXT("Creative inventory tab / destroy failed") + Diag()); return true; }
		return false;
	}, 8);
	Add(TEXT("creative close"), [this] { PressKey(EKeys::Escape); }, [this](float T) { if (T < 0.5f) return false; Check(!Host->bInventoryOpen, TEXT("Esc closed the creative inventory")); return true; }, 3);
	AddKey(EKeys::F4, TEXT("F4"));
	Add(TEXT("debug menu for survival"), [] {}, [](float T) { return (CrbMenus::IsOpen() && T > 0.5f) || T > 5.f; }, 6);
	AddClickRow(TEXT("gamemode"), TEXT("Debug menu"));
	Add(TEXT("survival on"), [] {}, [this](float T)
	{
		ACrbHUD* HUD = Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
		if (!Host->IsCreative() && Host->GetState().GameMode == TEXT("survival") && T > 1.f && HUD)
		{
			if (Host->IsMenuOpen()) Host->CloseMenus();
			Check(HUD->Drawn.HeartContainers > 0, TEXT("Debug menu switched back to survival; hearts and hunger return"));
			return true;
		}
		if (T > 6.f) { Fail(TEXT("Game mode did not switch back to survival")); return true; }
		return false;
	}, 8);

	// ---- Herobrine (From The Fog) ----
	AddKey(EKeys::M, TEXT("M"));
	Add(TEXT("mods for herobrine"), [] {}, [](float T) { return (CrbMenus::IsOpen() && T > 0.5f) || T > 5.f; }, 6);
	AddClickRow(TEXT("mod:herobrine"), TEXT("Mod menu"));
	Add(TEXT("herobrine menu"), [] {}, [this](float T)
	{
		const TArray<FString> K = CrbMenus::RowKeys();
		bool bInstalled = false; if (Host->HerobrineStatus.IsValid()) Host->HerobrineStatus->TryGetBoolField(TEXT("installed"), bInstalled);
		if (bInstalled && K.Contains(TEXT("herobrine:glowing_eyes")) && K.Contains(TEXT("herobrine:summon:fake")) && T > 0.6f)
		{
			Pass(FString::Printf(TEXT("Herobrine menu shows From The Fog's live settings (%d rows) read from its scoreboard"), K.Num()));
			Shot(TEXT("22_herobrine_menu"));
			return true;
		}
		if (T > 8.f) { Fail(TEXT("Herobrine menu not populated (mod installed in Work\\mc\\mods?)")); return true; }
		return false;
	}, 10);
	Add(TEXT("herobrine toggle read"), [this]
	{
		X0 = -999;
		const TArray<TSharedPtr<FJsonValue>>* O = nullptr;
		if (Host->HerobrineStatus.IsValid() && Host->HerobrineStatus->TryGetArrayField(TEXT("options"), O))
			for (auto& V : *O) if (V->AsObject()->GetStringField(TEXT("key")) == TEXT("glowing_eyes")) X0 = V->AsObject()->GetNumberField(TEXT("score"));
	}, [](float) { return true; }, 2);
	AddClickRow(TEXT("herobrine:glowing_eyes"), TEXT("Herobrine menu"));
	Add(TEXT("herobrine toggle"), [] {}, [this](float T)
	{
		double Now = -999;
		const TArray<TSharedPtr<FJsonValue>>* O = nullptr;
		if (Host->HerobrineStatus.IsValid() && Host->HerobrineStatus->TryGetArrayField(TEXT("options"), O))
			for (auto& V : *O) if (V->AsObject()->GetStringField(TEXT("key")) == TEXT("glowing_eyes")) Now = V->AsObject()->GetNumberField(TEXT("score"));
		if (T > 0.5f && Now != X0 && (Now == 0 || Now == 1))
		{
			Pass(FString::Printf(TEXT("Toggling 'Glowing eyes' ran the mod's own config function: score %.0f -> %.0f"), X0, Now));
			return true;
		}
		if (T > 6.f) { Fail(FString::Printf(TEXT("Herobrine setting did not change (%.0f -> %.0f): %s"), X0, Now, *Host->StatusLine)); return true; }
		return false;
	}, 8);
	Add(TEXT("herobrine menu settle"), [] {}, [](float T) { return T > 0.8f; }, 2);
	AddClickRow(TEXT("herobrine:glowing_eyes"), TEXT("Herobrine menu (restore)"));
	Add(TEXT("herobrine menu settle 2"), [] {}, [](float T) { return T > 0.8f; }, 2);
	AddClickRow(TEXT("herobrine:summon:fake"), TEXT("Herobrine menu"));
	Add(TEXT("herobrine summon"), [this] { Host->LookYaw = 0; Host->LookPitch = 0; }, [this](float T)
	{
		int32 Stands = 0; for (const FString& E : Host->Avatar.EntityTypes()) Stands += E == TEXT("minecraft:armor_stand");
		double Rig = 0; if (Host->HerobrineStatus.IsValid()) Host->HerobrineStatus->TryGetNumberField(TEXT("herobrineEntities"), Rig);
		if (T > 2.0f && Rig > 0 && Stands > 0 && Host->Avatar.EntityVertexCount > 0 && !Host->IsMenuOpen())
		{
			Pass(FString::Printf(TEXT("From The Fog spawned Herobrine 5 blocks ahead (%.0f rig entities on the server); %d armor stands rendered in Unreal through the real entity renderers (%d vertices, textures: %s); menu closed"),
				Rig, Stands, Host->Avatar.EntityVertexCount, *FString::Join(Host->Avatar.EntityTextures, TEXT(", "))));
			Shot(TEXT("23_herobrine"));
			return true;
		}
		if (Cross(1.0f) || Cross(3.0f) || Cross(5.0f)) Host->SendCommand(TEXT("herobrine.status"));
		if (T > 10.f) { Fail(FString::Printf(TEXT("Herobrine not visible (server rig %.0f, armor stands %d, entity vertices %d)"), Rig, Stands, Host->Avatar.EntityVertexCount) + Diag()); return true; }
		return false;
	}, 12);
	Add(TEXT("herobrine third person"), [this] { Host->ViewMode = 1; }, [this](float T) { if (T < 1.2f) return false; Shot(TEXT("24_herobrine_behind_player")); Host->ViewMode = 0; return true; }, 4);
	AddCommand(TEXT("herobrine.clear"), nullptr, [this](bool bOk, const FCrbResult* R)
	{
		double Rig = -1; if (R && R->Json.IsValid()) R->Json->TryGetNumberField(TEXT("herobrineEntities"), Rig);
		Check(bOk && Rig == 0, FString::Printf(TEXT("Remove Herobrine cleared the rig (%.0f left)"), Rig));
	});
	AddMovementCheck(TEXT("After creative and Herobrine"));
	BuildAvatar();
	BuildSm64();
	BuildCraft64();
	BuildPP();
	BuildGlass();
	BuildZombies();
	BuildMaps();
}

void FCrbTest::BuildVisual()
{
	// Side-by-side evidence: for each view, the real Minecraft window captures a vanilla screenshot (Work\mc\screenshots)
	// and a JSON dump of the exported surfaces, while Unreal captures the same moment plus its own surface dump.
	Add(TEXT("connect"), [this] { Host->bInputOverride = true; }, [this](float T)
	{
		const bool bReady = Host->GetState().bValid && Host->Avatar.FramesReceived > 10 && Host->World.NumMeshed() >= 20 && Host->Textures.Get(TEXT("minecraft:textures/atlas/blocks.png")) != nullptr;
		if (bReady) { Pass(TEXT("connected")); return true; }
		if (T > 280.f) { Fail(TEXT("connect timeout")); return true; }
		return false;
	}, 300);
	TSharedPtr<FJsonObject> Noon = MakeShared<FJsonObject>(); Noon->SetNumberField(TEXT("time"), 6000);
	AddCommand(TEXT("time.set"), Noon, [](bool, const FCrbResult*) {});
	TSharedPtr<FJsonObject> Items = MakeShared<FJsonObject>(); Items->SetStringField(TEXT("id"), TEXT("items"));
	AddCommand(TEXT("fixture.off"), nullptr, [](bool, const FCrbResult*) {});
	AddCommand(TEXT("fixture.toggle"), Items, [](bool, const FCrbResult*) {});
	AddCommand(TEXT("player.reset"), nullptr, [](bool, const FCrbResult*) {});
	struct FView { int32 Slot; int32 Mode; const TCHAR* Cam; const TCHAR* Name; };
	const TArray<FView> Views = {
		{ 0, 0, TEXT("first"), TEXT("fp_wooden_shovel") }, { 1, 0, TEXT("first"), TEXT("fp_diamond_sword") }, { 2, 0, TEXT("first"), TEXT("fp_bow") },
		{ 3, 0, TEXT("first"), TEXT("fp_apple") }, { 5, 0, TEXT("first"), TEXT("fp_oak_planks") }, { 6, 0, TEXT("first"), TEXT("fp_golden_pickaxe") },
		{ 8, 0, TEXT("first"), TEXT("fp_empty_hand") }, { 0, 1, TEXT("back"), TEXT("tp_back_shovel") }, { 0, 2, TEXT("front"), TEXT("tp_front_shovel") } };
	for (const FView& V : Views)
	{
		const FString Name = V.Name; const int32 Slot = V.Slot, Mode = V.Mode; const FString Cam = V.Cam;
		Add(TEXT("pose ") + Name, [this, Slot, Mode] { Host->SelectSlot(Slot); Host->ViewMode = Mode; Host->LookYaw = 0; Host->LookPitch = 0; Host->SetMove(0, 0); }, [](float T) { return T > 1.6f; }, 4);
		Add(TEXT("capture ") + Name, [this, Name, Cam]
		{
			TSharedPtr<FJsonObject> A = MakeShared<FJsonObject>(); A->SetStringField(TEXT("name"), Name); A->SetStringField(TEXT("camera"), Cam);
			Host->SendCommand(TEXT("debug.capture"), A);
		}, [this, Name, Mode](float T)
		{
			if (Cross(0.45f))
			{
				Shot(TEXT("ue_") + Name);
				Metrics->SetStringField(TEXT("ue_hands:") + Name, Host->Avatar.DebugSummary(1));
				Metrics->SetStringField(TEXT("ue_body:") + Name, Host->Avatar.DebugSummary(0));
				const FCrbState& St = Host->GetState();
				Metrics->SetStringField(TEXT("ue_env:") + Name, FString::Printf(TEXT("hasSky=%d sky=(%.3f,%.3f,%.3f) fog=(%.3f,%.3f,%.3f) dayTime=%lld windowR=%d meshed=%d lighting=%d"),
					St.bHasSky ? 1 : 0, St.SkyColor.R, St.SkyColor.G, St.SkyColor.B, St.FogColor.R, St.FogColor.G, St.FogColor.B, (long long)St.DayTime,
					Host->World.GetWindowRadius(), Host->World.NumMeshed(), Host->bLightingEnabled ? 1 : 0));
			}
			return T > 1.5f;
		}, 4);
	}
	AddCommand(TEXT("fixture.toggle"), Items, [](bool, const FCrbResult*) {});
	Add(TEXT("finish"), [this] { Host->ViewMode = 0; Finish(); }, [](float) { return true; }, 2);
}

void FCrbTest::Tick(float Dt)
{
	if (bDone) return;
	if (Index < 0 || Index >= Steps.Num()) { Index = 0; Elapsed = 0; if (Steps.Num()) Steps[0].Begin(); }
	FStep& S = Steps[Index];
	PrevElapsed = Elapsed;
	Elapsed += Dt;
	bool bFinished = S.Update(Elapsed);
	if (!bFinished && Elapsed > S.Timeout) { Fail(TEXT("step timed out: ") + S.Name); bFinished = true; }
	if (!bFinished) return;
	if (bDone) return;
	++Index; Elapsed = 0; PrevElapsed = -1.f;
	if (Index < Steps.Num()) { LastStepName = Steps[Index].Name; Steps[Index].Begin(); }
}

void FCrbTest::Finish()
{
	bDone = true;
	Host->bInputOverride = false;
	Host->SetMove(0, 0);
	TSharedRef<FJsonObject> R = MakeShared<FJsonObject>();
	R->SetBoolField(TEXT("passed"), Failures.Num() == 0 && Checks.Num() > 0);
	R->SetStringField(TEXT("suite"), Suite);
	R->SetStringField(TEXT("hostBuild"), Host->BuildId);
	R->SetStringField(TEXT("unreal"), TEXT("5.9"));
	R->SetStringField(TEXT("worldGenerator"), Suite == TEXT("debugworld") ? TEXT("debug") : TEXT("superflat"));
	R->SetNumberField(TEXT("seconds"), FPlatformTime::Seconds() - StartTime);
	TArray<TSharedPtr<FJsonValue>> C, F, S;
	for (const FString& X : Checks) C.Add(MakeShared<FJsonValueString>(X));
	for (const FString& X : Failures) F.Add(MakeShared<FJsonValueString>(X));
	for (const FString& X : Shots) S.Add(MakeShared<FJsonValueString>(FPaths::GetCleanFilename(X)));
	R->SetArrayField(TEXT("checks"), C); R->SetArrayField(TEXT("failures"), F); R->SetArrayField(TEXT("screenshots"), S);
	Metrics->SetNumberField(TEXT("framesHandled"), Host->FramesHandled); Metrics->SetNumberField(TEXT("framesRejected"), Host->FramesRejected);
	Metrics->SetNumberField(TEXT("avatarFramesApplied"), Host->Avatar.FramesApplied); Metrics->SetNumberField(TEXT("avatarRejected"), Host->Avatar.Rejected);
	Metrics->SetNumberField(TEXT("maxSectionApplyMs"), Host->World.MaxApplyMs); Metrics->SetNumberField(TEXT("textures"), Host->Textures.NumReady());
	Metrics->SetNumberField(TEXT("textureMB"), Host->Textures.DecodedBytes() / 1048576.0);
	R->SetObjectField(TEXT("metrics"), Metrics);
	FString Text; TSharedRef<TJsonWriter<>> W = TJsonWriterFactory<>::Create(&Text); FJsonSerializer::Serialize(R, W);
	FFileHelper::SaveStringToFile(Text, *ReportPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	UE_LOG(LogCrb, Display, TEXT("TEST REPORT %s passed=%d checks=%d failures=%d"), *ReportPath, Failures.Num() == 0, Checks.Num(), Failures.Num());
	if (!bQuit) return;
	if (Suite == TEXT("all"))
	{
		// Last check is the real exit path: Esc -> Game Menu -> Quit Game (Java saves and closes Minecraft, then
		// Unreal exits). Tools\TestUnreal.ps1 verifies afterwards that both processes ended and the world was saved.
		UE_LOG(LogCrb, Display, TEXT("TEST quitting through the pause menu"));
		Host->TogglePause();
		TWeakObjectPtr<ACrbHost> WeakHost = Host;
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakHost](float)
		{
			if (WeakHost.IsValid() && !CrbMenus::ClickRow(TEXT("pause:quit"))) WeakHost->QuitGame();
			return false;
		}), 0.8f);
		return;
	}
	UKismetSystemLibrary::QuitGame(Host, Host->GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
}
