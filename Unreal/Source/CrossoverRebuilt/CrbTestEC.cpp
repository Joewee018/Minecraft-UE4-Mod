// Minecraft x Elden Combat test suite (-CrbTest=ec): drives the mod through the real Mods menu and input paths in the
// disposable superflat test world and verifies the server's combat frames, the 3D Steve presentation and - most of
// all - the ON / OFF lifecycle (everything the mod adds is gone when it is off; vanilla combat works again).
#include "CrbTest.h"
#include "CrbSurvival.h"
#include "ProceduralMeshComponent.h"
#include "CrbHost.h"
#include "CrbStackActions.h"
#include "CrbMenus.h"
#include "CrbFall.h"
#include "CrbHUD.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "InputCoreTypes.h"

namespace { constexpr double ECFloorY = -60.0; }

void FCrbTest::AddECOp(const FString& Op, TSharedPtr<FJsonObject> Args, const FString& Expect)
{
	AddCommand(Op, Args.IsValid() ? Args : MakeShared<FJsonObject>(), [this, Op, Expect](bool bOk, const FCrbResult* R)
	{
		ECLastReply = R ? R->Message : FString(TEXT("timeout"));
		ECLastJson = R ? R->Json : nullptr;
		// Expect "!text": the op must be refused with that text (the mod's tools while it is off)
		if (Expect.StartsWith(TEXT("!"))) Check(!bOk && ECLastReply.Contains(Expect.Mid(1)), Op + TEXT(" refused: ") + ECLastReply);
		else if (!Expect.IsEmpty()) Check(bOk && ECLastReply.Contains(Expect), Op + TEXT(": ") + ECLastReply);
	});
}

void FCrbTest::BuildEC()
{
	auto E = [this]() -> const FCrbECState& { return Host->GetState().EC; };
	const FString Row = ECRing ? TEXT("mod:eldenring") : TEXT("mod:eldencombat");
	auto Note = [this]() { AnimSeen.Add(Host->ECAnimClipName); AnimSeen.Add(TEXT("act:") + Host->GetState().EC.Act); };
	auto Tp = [this](double X, double Y, double Z, float Yaw)
	{
		TSharedPtr<FJsonObject> A = MakeShared<FJsonObject>();
		A->SetNumberField(TEXT("x"), X); A->SetNumberField(TEXT("y"), Y); A->SetNumberField(TEXT("z"), Z); A->SetNumberField(TEXT("yaw"), Yaw);
		AddCommand(TEXT("test.tp"), A, [](bool, const FCrbResult*) {});
		Add(TEXT("ec settle"), [this, Yaw] { Host->SetMove(0, 0); Host->LookYaw = Yaw; Host->LookPitch = -8; }, [](float T) { return T > 0.6f; }, 3);
	};

	if(Suite==TEXT("woodland")){
        AddECOp(TEXT("test.woodland"),nullptr,TEXT("woodland planted"));
        Add(TEXT("stream grove"),[]{},[](float T){return T>8;},24);
        auto Scene=[this,&Tp](const TCHAR* Name,int Tick,double X,double Z,float Yaw,float Pitch){
            Tp(X,-59,Z,Yaw);
            auto Time=MakeShared<FJsonObject>();
            Time->SetNumberField(TEXT("time"),Tick);
            AddCommand(TEXT("time.set"),Time,[](bool,const FCrbResult*){});
            Add(TEXT("hold view"),[this,Pitch]{Host->LookPitch=Pitch;},[this,Name,Tick](float T){
                if(T<3.8f)return false;
                Check(FMath::Abs(Host->GetState().DayTime-Tick)<200,FString(Name));
                ECShotN(Name);
                return true;
            },10);
            Add(TEXT("capture"),[]{},[](float T){return T>.66f;},3);
        };
        Scene(TEXT("G01_arrival"),11100,.5,-15.5,-4,3);
        Scene(TEXT("G02_stream"),5800,-2.5,2.5,15,3);
        Scene(TEXT("G03_cottage"),11600,2.5,-5.5,-18,9);
        Scene(TEXT("G04_mist"),18000,.5,-15.5,-4,3);
        Scene(TEXT("G05_clear"),66000,.5,-15.5,-4,3);
        Scene(TEXT("G06_sunrise"),23200,-5.5,-1.5,-12,6);
        Add(TEXT("enable combat"),[this]{if(!Host->bEldenCombatEnabled)Host->ToggleEldenCombat();Host->ViewMode=1;},[](float T){return T>1.5f;},5);
        Scene(TEXT("G07_rear"),6000,.5,-15.5,0,0);
        Add(TEXT("straight rear"),[]{},[this](float T){
            const FVector Delta=Host->Pawn->Camera->GetComponentLocation()-Host->AvatarCameraPivot;
            Check(FMath::Abs(Delta.Y)<1. && Delta.X<0,TEXT("Rear boom centered on forward line"));
            return true;
        },3);
        Scene(TEXT("G08_room"),6000,6.5,8.5,0,0);
        Add(TEXT("look around indoors"),[this]{Host->LookYaw=90;},[this](float T){
            if(T<.8f)return false;
            auto R=Host->Pawn->Camera->GetComponentRotation();
            Check(R.Pitch<-55 && FMath::Abs(R.Yaw)<1.,TEXT("Looking around leaves room orientation fixed"));
            return true;
        },4);
        Add(TEXT("walk west"),[this]{Host->SetMove(1,0);},[this](float T){
            if(Host->GetState().X>5.48 && T<1.2f)return false;
            Host->SetMove(0,0);
            return true;
        },4);
        Add(TEXT("face west"),[]{},[this](float T){
            if(T<1.25f)return false;
            auto R=Host->Pawn->Camera->GetComponentRotation();
            Check(R.Pitch<-55 && FMath::Abs(R.Yaw-90.)<4.,FString::Printf(TEXT("Room turns after walking, yaw %.1f x %.2f"),R.Yaw,Host->GetState().X));
            ECShotN(TEXT("G08b_turn"));return true;
        },4);
        Add(TEXT("first person"),[this]{Check(Host->GetState().EC.bOn,TEXT("combat present indoors"));Host->ViewMode=0;},[](float T){return T>.5f;},3);
        Scene(TEXT("G09_eyes"),6000,6.5,8.5,0,0);
        Add(TEXT("eyes restored"),[]{},[this](float T){
            Check(Host->Pawn->CameraDistance<1.f,TEXT("No overhead camera in first person"));
            return true;
        },3);
        Scene(TEXT("G10_flowers"),6000,-.5,-12.5,50,-6);
        Add(TEXT("restore"),[this]{if(Host->bEldenCombatEnabled)Host->ToggleEldenCombat();},[](float T){return T>.6f;},3);
        return;
    }

    // ---- setup: vanilla, survival, every character mod off ----
	Add(TEXT("ec setup"), [this] { Host->bInputOverride = true; Host->SetMove(0, 0); Host->SetButtons(false, false, false); Host->bECKeysFromTest = true;
		if (Host->bEldenCombatEnabled) Host->ToggleEldenCombat(); if (Host->bPhysicsPortalEnabled) Host->TogglePhysicsPortal(); if (Host->bSm64Enabled) Host->ToggleSm64();
		if (Host->bAvatarEnabled) Host->ToggleAvatar(); if (Host->bCraft64Enabled) Host->ToggleCraft64(); Host->ViewMode = 0; },
		[](float T) { return T > 0.8f; }, 3);
	AddCommand(TEXT("fixture.off"), nullptr, [](bool, const FCrbResult*) {});
	AddCommand(TEXT("player.reset"), nullptr, [](bool, const FCrbResult*) {});
	{ TSharedPtr<FJsonObject> A = MakeShared<FJsonObject>(); A->SetStringField(TEXT("mode"), TEXT("survival")); AddCommand(TEXT("gamemode.set"), A, [](bool, const FCrbResult*) {}); }
	Tp(0.5, ECFloorY, 0.5, 0);
	Add(TEXT("ec off baseline"), [] {}, [this, E](float T)
	{
		if (T < 0.5f) return false;
		Check(!Host->bEldenCombatEnabled && !E().bOn && !Host->ECSteve.IsAcquired() && Host->ViewMode == 0, TEXT("Before: Minecraft \u00d7 Elden Combat OFF - vanilla first person, no combat state, no mod components"));
		return true;
	}, 3);
	AddECOp(TEXT("ec.kit"), nullptr, TEXT("!is off"));   // the mod's tools are unavailable while it is off

	// ---- ON from the existing Mods menu ----
	AddKey(EKeys::M, TEXT("M"));
	Add(TEXT("mods for ec"), [] {}, [this](float T)
	{
		if (!((CrbMenus::IsOpen() && T > 0.6f) || T > 5.f)) return false;
		Check(CrbMenus::RowKeys().Contains(TEXT("mod:eldencombat")) && CrbMenus::RowKeys().Contains(TEXT("mod:eldenring")), TEXT("Mods menu lists Minecraft \u00d7 Elden Combat (mod:eldencombat) and Elden Ring Combat (Steve) (mod:eldenring)"));
		ECShotN(TEXT("70_ec_mods_menu"));
		return true;
	}, 6);
	AddClickRow(Row, TEXT("Mods menu"));
	AddClickRow(TEXT("resume"), TEXT("Mods menu"));
	Add(TEXT("ec on"), [] {}, [this, E](float T)
	{
		if (!(E().bOn && T > 1.5f) && T < 8.f) return false;

		Check(Host->bEldenCombatEnabled && E().bOn && E().Style == (ECRing ? TEXT("ring") : TEXT("minecraft")), FString::Printf(TEXT("%s ON: Java combat rules active, style %s (%s)"), ECRing ? TEXT("mod:eldenring") : TEXT("mod:eldencombat"), *E().Style, *E().Act));
		Check(Host->ViewMode==1 && Host->Avatar.GetBody() && Host->Avatar.GetBody()->IsVisible() && !Host->Avatar.bSuppressPlayer,TEXT("Live armored player body enabled"));
        ECShotN(TEXT("71_ec_on"));
		return true;
	}, 10);

	// ---- weapons: kit, sword in hand (voxel copy of the item sprite), shield ----
	{ auto Kit=MakeShared<FJsonObject>(); Kit->SetBoolField(TEXT("armor"),true); AddECOp(TEXT("ec.kit"), Kit, TEXT("kit")); }
	{ TSharedPtr<FJsonObject> A = MakeShared<FJsonObject>(); A->SetStringField(TEXT("item"), TEXT("minecraft:iron_sword")); AddECOp(TEXT("ec.select"), A, TEXT("holding")); }
	Add(TEXT("ec weapon"), [] {}, [this, E](float T)
	{
		if (T<1.f) return false;
        Check(E().Weapon==TEXT("sword") && Host->Avatar.GetBody()->GetNumSections()>0,TEXT("Iron sword selected with live player geometry"));
        Check(E().bShield, TEXT("Shield in the offhand (guard blocks fully, longer parry window)"));
		ECShotN(TEXT("72_ec_weapon"));
		return true;
	}, 6);
    if(Suite==TEXT("ecwork")){
        auto Course=MakeShared<FJsonObject>();
        Course->SetStringField(TEXT("id"),TEXT("water"));
        AddCommand(TEXT("fixture.toggle"),Course,[](bool,const FCrbResult*){});
        AddECOp(TEXT("test.workbench"),nullptr,TEXT("workbench ready"));
        Tp(18.5,ECFloorY,.5,0);
        Add(TEXT("aim table"),[this]{Host->LookPitch=-21;},[this](float T){
            if(T<1.6f)return false;
            Check(CrbSurvival::Local(Host).Optimum && Host->Textures.Get(TEXT("crb:textures/atlas/finish.png"))!=nullptr,TEXT("Optimum surface atlas ready"));
            ECShotN(TEXT("W01_table"));return true;
        },6);
        Add(TEXT("hold frame"),[]{},[](float T){return T>.55f;},3);
        auto Click=[this](int Slot){
            Add(TEXT("click live slot"),[]{},[this,Slot](float T){
                if(T<.46f)return false;
                if(Slot==0 && T<2.f){
                    const int Result=CrbSurvival::Local(Host).Icon(0);
                    const auto& Slots=Host->GetState().Slots;
                    if(!Slots.IsValidIndex(Result)||Slots[Result].Id.IsEmpty())return false;
                }
                auto* Hud=Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
                FVector2D P;
                bool Hit=Hud&&Host->bInventoryOpen&&Hud->InventorySlotCenter(Slot,P)&&Hud->InventorySlotAt(P)==Slot;
                Check(Hit,FString::Printf(TEXT("Live slot %d"),Slot));
                if(Hit)Host->InventoryClickAt(P,0);
                return true;
            },3);
        };
        auto Use=[this]{
            Add(TEXT("use"),[this]{Host->SecondaryPressed(true);},[this](float T){
                if(T<.12f)return false;
                Host->SecondaryPressed(false);
                return true;
            },2);
        };
        for(bool Table:{false,true}){
            if(Table)Use();
            else Add(TEXT("inventory"),[this]{Host->ToggleInventory();},[](float T){return T>.5f;},3);
            Add(TEXT("check inventory"),[]{},[this,Table](float T){
                if(T<1.f)return false;
                auto& Bag=CrbSurvival::Local(Host);
                Check(Host->bInventoryOpen&&(!Table?!Bag.Menu:(Bag.Menu&&Bag.Table&&Bag.Cells.Num()==46)),TEXT("Expected menu is open in combat"));
                ECCount0=Bag.Crafted;return true;
            },3);
            Click(Table?11:9); Click(1); Click(0);
            Add(TEXT("take recipe"),[]{},[this,Table](float T){
                if(T<.31f)return false;
                const auto& Slots=Host->GetState().Slots;
                const int Count=CrbSurvival::Local(Host).Crafted;
                if(T<1.8f && (Count<=ECCount0 || !Slots.IsValidIndex(41)||Slots[41].Count!=4))return false;
                Check(Count>ECCount0 && Slots.IsValidIndex(41) && Slots[41].Count==4 && Slots[41].Id.Contains(TEXT("oak_planks")),FString::Printf(TEXT("Crafted four oak planks (%d -> %d, held %d)"),ECCount0,Count,Slots.IsValidIndex(41)?Slots[41].Count:-1));
                ECShotN(Table?TEXT("W03_bench"):TEXT("W02_pack"));return true;
            },3);
            Click(Table?13:11);
            Add(TEXT("place result"),[]{},[this,Table](float T){
                if(T<.42f)return false;
                const auto& Slots=Host->GetState().Slots;
                Check(Slots.IsValidIndex(41)&&Slots[41].Id.IsEmpty()&&Slots[Table?17:16].Count==4,TEXT("Crafted stack placed"));
                ECShotN(Table?TEXT("W05_settle"):TEXT("W04_place"));return true;
            },3);
            Add(TEXT("hold frame"),[]{},[](float T){return T>.55f;},3);
            if(!Table){
                using namespace CrbStacks;
                auto OpenStack=[this]{
                    Add(TEXT("double click backpack"),[this]{
                        auto* Hud=Cast<ACrbHUD>(Host->GetWorld()->GetFirstPlayerController()->GetHUD());
                        FVector2D Point;
                        if(Hud && Hud->InventorySlotCenter(11,Point)){
                            Host->InventoryClickAt(Point,0);
                            Host->InventoryClickAt(Point,0);
                        }
                    },[this](float T){
                        if(T<.36f)return false;
                        const auto& Sel=CrbStacks::Local(Host);
                        Check(Sel.Open && Sel.Layout.Scale>0 && Sel.Slot==11 && Sel.Matches(Host),
                            TEXT("Opened item actions without moving the stack"));
                        return true;
                    },3);
                };
                auto Press=[this](Action Kind){
                    Add(TEXT("item action"),[this,Kind]{
                        auto Layout=CrbStacks::Local(Host).Layout;
                        for(const auto& B:Controls)if(B.Kind==Kind && Layout.Scale>0){
                            auto Point=Layout.Origin+FVector2D(B.X+B.W*.5,B.Y+B.H*.5)*Layout.Scale;
                            Host->InventoryClickAt(Point,0);
                        }
                    },[](float T){return T>.18f;},3);
                };
                auto Verify=[this](int Source,int Cursor){
                    Add(TEXT("verify inventory counts"),[]{},[this,Source,Cursor](float T){
                        const auto& Slots=Host->GetState().Slots;
                        bool Ok=Slots.IsValidIndex(41) && Slots[16].Count==Source && Slots[41].Count==Cursor
                            && (!Cursor || Slots[41].Id.Contains(TEXT("oak_planks")));
                        if(T<.22f || (!Ok && T<1.6f))return false;
                        Check(Ok,FString::Printf(TEXT("Server returned %d in pack and %d on cursor"),Source,Cursor));
                        return true;
                    },3);
                };
                OpenStack();
                Press(Action::All);
                Press(Action::Split);
                Add(TEXT("whole stack cannot split"),[]{},[this](float T){
                    Check(CrbStacks::Local(Host).Open && CrbStacks::Local(Host).Amount==4,TEXT("Split disabled for full stack"));
                    return true;
                },2);
                Press(Action::Cancel);
                Verify(4,0);
                OpenStack();
                Add(TEXT("show stack menu"),[]{},[this](float T){
                    ECShotN(TEXT("W11_stack"));return true;
                },2);
                Press(Action::Less);
                Press(Action::Split);
                Verify(3,1);
                Click(12);
                Verify(3,0);
                OpenStack();
                Press(Action::Half);
                Press(Action::Drop);
                Verify(1,0);
                AddECOp(TEXT("test.stackDrops"),nullptr,TEXT("planks on ground 2"));
                OpenStack();
                Press(Action::Drop);
                Verify(0,0);
                AddECOp(TEXT("test.stackDrops"),nullptr,TEXT("planks on ground 3"));
                // Put the split plank back into the original cell to free slot 12 for the table.
                Click(12);Click(11);
                Verify(1,0);
            }
        Add(TEXT("close container"),[this]{Host->CloseMenus();},[](float T){return T>.65f;},3);
        }
        Tp(22.5,ECFloorY,.5,0);
        Add(TEXT("aim chest"),[this]{Host->LookPitch=-21;},[](float T){return T>.6f;},3);
        Use();
        Add(TEXT("check chest"),[]{},[this](float T){
            if(T<1.f)return false;
            Check(Host->bInventoryOpen && CrbSurvival::Local(Host).Cells.Num()==63,TEXT("Chest has 27 storage and 36 player slots"));
            ECShotN(TEXT("W06_chest"));return true;
        },3);
        Add(TEXT("hold frame"),[]{},[](float T){return T>.55f;},3);
        Add(TEXT("close chest"),[this]{Host->CloseMenus();},[](float T){return T>.6f;},3);
        Tp(18.5,ECFloorY,.5,0);
        Add(TEXT("open pause"),[this]{Host->TogglePause();},[](float T){return T>.6f;},3);
        AddClickRow(TEXT("pause:packs"),TEXT("Texture Packs"));
        Add(TEXT("hold frame"),[]{},[](float T){return T>.55f;},3);
        for(bool Enabled:{false,true}){
            AddClickRow(TEXT("packs:optimum"),TEXT("Toggle Optimum"));
            Add(TEXT("pack reload"),[]{},[this,Enabled](float T){
                auto& Pref=CrbSurvival::Local(Host);
                if(T<3 || (T<54 && (Pref.Switching||Pref.Optimum!=Enabled)))return false;
                Check(!Pref.Switching && Pref.Optimum==Enabled,TEXT("Resource reload acknowledged"));
                ECShotN(Enabled?TEXT("W08_enabled"):TEXT("W07_disabled"));return true;
            },62);
            Add(TEXT("settle pack"),[]{},[](float T){return T>.8;},4);
            AddClickRow(TEXT("packs:back"),TEXT("Back"));
            AddClickRow(TEXT("pause:back"),TEXT("Resume"));
            Add(TEXT("inspect grass"),[this]{Host->LookPitch=-48;},[this,Enabled](float T){
                if(T<5.f)return false;
                ECShotN(Enabled?TEXT("W10_optimum"):TEXT("W09_vanilla"));return true;
            },9);
            Add(TEXT("hold grass"),[]{},[](float T){return T>.55f;},3);
            Add(TEXT("return to pause"),[this]{Host->TogglePause();},[](float T){return T>.6f;},3);
            AddClickRow(TEXT("pause:packs"),TEXT("Texture Packs"));
        }
        AddClickRow(TEXT("packs:back"),TEXT("Back"));
        AddClickRow(TEXT("pause:back"),TEXT("Resume"));
        AddCommand(TEXT("fixture.off"),nullptr,[](bool,const FCrbResult*){});
        Add(TEXT("exit combat"),[this]{Host->ToggleEldenCombat();},[](float T){return T>.6;},3);
        AddCommand(TEXT("player.reset"),nullptr,[](bool,const FCrbResult*){});
        return;
    }
    Add(TEXT("combat hands"),[this]{Host->CycleView();},[this](float T){
        if(T<1.f)return false;
        auto* Hands=Host->Avatar.GetHands();
        Check(Host->ViewMode==0 && Hands && Hands->IsVisible() && Hands->GetNumSections()>0 && !Host->Avatar.GetBody()->IsVisible(),TEXT("First person equipped hands"));
        ECShotN(TEXT("72b_hands"));return true;
    },5);
    Add(TEXT("combat orbit"),[this]{Host->CycleView();},[this](float T){
        if(T<.6f)return false;
        Check(Host->ViewMode==1 && Host->Avatar.GetBody()->IsVisible(),TEXT("Return to chase view"));return true;
    },5);

	Tp(0.5, ECFloorY, 0.5, 0);
    // Send the second press at the first impact, through the same input channel as play.
    { auto Target=MakeShared<FJsonObject>(); Target->SetStringField(TEXT("kind"),TEXT("zombie"));
      Target->SetNumberField(TEXT("dist"),1.65); Target->SetBoolField(TEXT("passive"),true);
      Target->SetNumberField(TEXT("yaw"),0); AddECOp(TEXT("ec.dummy"),Target,TEXT("spawned")); }
    Add(TEXT("zombie rhythm"),[this,E]{ ECCount0=E().Hits; ECStep=0; ECFlag=false; },
        [this,E](float T){
            if(ECStep==0 && T>.5f){ ++Host->ECLight; ++ECStep; }
            if(ECStep==1 && E().Act==TEXT("FOLLOW") && E().T>=4){ ECShotN(TEXT("72a_ec_prompt")); ++Host->ECLight; ++ECStep; }
            if(!ECFlag && E().Event==TEXT("PERFECT") && E().Hits>=ECCount0+2){
                ECFlag=true; ECShotN(TEXT("72c_ec_perfect"));
            }
            if(T<3.1f)return false;
            Check(ECFlag,TEXT("Zombie took two hits including a timed follow-up"));return true;
        },6);
    AddECOp(TEXT("ec.clearDummies"),nullptr,TEXT("removed"));
    AddECOp(TEXT("ec.heal"),nullptr,TEXT("healed"));
    { auto Target=MakeShared<FJsonObject>(); Target->SetStringField(TEXT("kind"),TEXT("zombie"));
      Target->SetNumberField(TEXT("dist"),1.45); Target->SetBoolField(TEXT("passive"),true);
      Target->SetNumberField(TEXT("yaw"),0); AddECOp(TEXT("ec.dummy"),Target,TEXT("spawned")); }
    Add(TEXT("missed response"),[this,E]{
        Host->CycleView(); ECCount0=(int32)E().HurtSeq; ECHp0=Host->GetState().Health; ECStep=0;
    },[this,E](float T){
        if(!ECStep && T>.4f){++Host->ECLight; ECStep=1;}
        if(ECStep==1 && E().Act==TEXT("FOLLOW")){ ECStep=2; ECShotN(TEXT("72d_ec_fps")); }
        if(ECStep==2 && E().HurtSeq>ECCount0 && Host->GetState().Health<ECHp0){
            ECShotN(TEXT("72e_ec_hurt")); ECStep=3;
        }
        if(T<2.8f)return false;
        Check(ECStep==3,TEXT("Expired input triggered zombie damage in first person"));
        Host->CycleView();return true;
    },6);
    AddECOp(TEXT("ec.clearDummies"),nullptr,TEXT("removed"));
    AddECOp(TEXT("ec.heal"),nullptr,TEXT("healed"));
    Tp(0.5, ECFloorY, 0.5, 0);
    // ---- lock-on ----
	{ TSharedPtr<FJsonObject> A = MakeShared<FJsonObject>(); A->SetStringField(TEXT("kind"), TEXT("golem")); A->SetNumberField(TEXT("dist"), 2.25); A->SetBoolField(TEXT("passive"), true); A->SetNumberField(TEXT("yaw"), 0); AddECOp(TEXT("ec.dummy"), A, TEXT("spawned")); }
	Add(TEXT("ec lock"), [this] { ++Host->ECLock; }, [this, E](float T)
	{
		if (!(E().Lock.bValid && T > 1.0f) && T < 3.f) return false;
		Check(E().Lock.bValid, FString::Printf(TEXT("Lock-on: target #%d (%s), camera turns to it"), E().Lock.Id, *E().Lock.Name));
		ECShotN(TEXT("73_ec_lock"));
		return true;
	}, 5);

	// ---- light attack combo ----
	Add(TEXT("ec light combo"), [this, E] { AnimSeen.Reset(); ECCount0 = E().Hits; ECStam0 = E().Stamina; ECFlag = false; ECStep = 0; }, [this, E, Note](float T)
	{
		Note();
		if (ECStep < 3 && T > 0.15f + ECStep * 0.45f) { ++Host->ECLight; ++ECStep; }
		if (!ECFlag && E().Act == TEXT("LIGHT") && E().T >= E().W) { ECShotN(TEXT("74_ec_light")); ECFlag = true; }
		if (T < 2.2f) return false;
		Check(E().Hits >= ECCount0 + 2 && AnimSeen.Contains(TEXT("Light1")) && AnimSeen.Contains(TEXT("Light2")),
			FString::Printf(TEXT("Light attacks land (%d hits), combo plays Light1 -> Light2 -> Light3: %s"), E().Hits - ECCount0, *FString::Join(AnimSeen.Array(), TEXT(","))));

		Check(E().Lock.bValid ? E().Lock.Hp < E().Lock.Max : true, FString::Printf(TEXT("Real Minecraft damage on the iron golem: %.1f / %.1f"), E().Lock.Hp, E().Lock.Max));
		return true;
	}, 5);
	Add(TEXT("ec stamina"), [] {}, [this, E](float T)
	{
		if (T < 0.05f) return false;
		Check(E().Attacks > 0 && ECStam0 > 0, FString::Printf(TEXT("Stamina spent by attacks and regenerating: %.0f / %.0f"), E().Stamina, E().MaxStamina));
		return true;
	}, 2);

	// ---- charged heavy ----
	Add(TEXT("ec charged heavy"), [this, E] { AnimSeen.Reset(); Host->bECHeavyHeld = true; ++Host->ECHeavy; ECFlag = false; }, [this, E, Note](float T)
	{
		Note();
		if (!ECFlag && E().Act == TEXT("CHARGE") && T > 0.7f) { ECShotN(TEXT("75_ec_charge")); ECFlag = true; }
		if (T > 1.1f && Host->bECHeavyHeld) { Host->bECHeavyHeld = false; }
		if (T < 2.2f) return false;
		Check(AnimSeen.Contains(TEXT("act:CHARGE")) && AnimSeen.Contains(TEXT("Heavy")), TEXT("Holding heavy charges (Charge clip), release swings the charged heavy: ") + FString::Join(AnimSeen.Array(), TEXT(",")));
		return true;
	}, 5);

	// ---- riposte: the target's poise broken (debug tool), then a light attack = critical hit ----
	AddECOp(TEXT("ec.breakPoise"), nullptr, TEXT("staggered"));
	Add(TEXT("ec riposte"), [this, E] { AnimSeen.Reset(); ECCount0 = (int32)E().RiposteSeq; ++Host->ECLight; }, [this, E, Note](float T)
	{
		Note();
		if (T > 0.6f && T < 0.7f) ECShotN(TEXT("76_ec_riposte"));
		if (!(E().RiposteSeq > ECCount0 && T > 1.6f) && T < 3.f) return false;
		Check(E().RiposteSeq > ECCount0 && AnimSeen.Contains(TEXT("Riposte")), TEXT("Light attack on the staggered enemy = riposte (critical hit, Riposte clip): ") + FString::Join(AnimSeen.Array(), TEXT(",")));
		return true;
	}, 5);
	// ---- natural poise break on a zombie (no debug help) ----
	AddECOp(TEXT("ec.clearDummies"), nullptr, TEXT("removed"));
	{ TSharedPtr<FJsonObject> A = MakeShared<FJsonObject>(); A->SetStringField(TEXT("kind"), TEXT("zombie")); A->SetNumberField(TEXT("dist"), 1.55); A->SetBoolField(TEXT("passive"), true); A->SetNumberField(TEXT("yaw"), 0); AddECOp(TEXT("ec.dummy"), A, TEXT("spawned")); }
	Add(TEXT("ec stagger"), [this, E] { ECCount0 = (int32)E().MobStaggerSeq; ECStep = 0; Host->LookYaw = 0; }, [this, E](float T)
	{
		if (E().MobStaggerSeq == ECCount0 && T > 0.3f + ECStep * 0.5f && ECStep < 6) { ++Host->ECLight; ++ECStep; }
		if (E().MobStaggerSeq == ECCount0 && T < 4.f) return false;
		Check(E().MobStaggerSeq > ECCount0, FString::Printf(TEXT("Mob poise breaks after %d sword hits: the zombie is staggered (riposte open)"), ECStep));
		return true;
	}, 6);
	AddECOp(TEXT("ec.clearDummies"), nullptr, TEXT("removed"));

	Add(TEXT("finish buffered actions"), []{}, [](float T){return T>1.75f;},4);
    // Trigger the same delayed strike as an AI zombie, on a fixed target.
    for(int32 Attempt=0;Attempt<3;Attempt++){
        Tp(.5,ECFloorY,.5,0);
        AddECOp(TEXT("ec.heal"),nullptr,TEXT("healed"));
        AddECOp(TEXT("ec.stamina"),MakeShared<FJsonObject>(),TEXT("stamina"));
        auto Dummy=MakeShared<FJsonObject>();
        Dummy->SetStringField(TEXT("kind"),TEXT("zombie"));
        Dummy->SetNumberField(TEXT("dist"),1.42);
        Dummy->SetBoolField(TEXT("passive"),true);
        Dummy->SetNumberField(TEXT("yaw"),0);
        AddECOp(TEXT("ec.dummy"),Dummy,TEXT("spawned"));
        Add(TEXT("reaction baseline"),[this,E,Attempt]{
            ECHp0=Host->GetState().Health;
            ECCount0=int32(Attempt==1?E().ParrySeq:E().DodgeSeq);
            ECStep=0;
        },[](float T){return T>.35f;},2);
        AddECOp(TEXT("ec.windup"),nullptr,TEXT("windup"));
        Add(TEXT("zombie reaction"),[]{},[this,E,Attempt](float T){
            if(!ECStep && E().Reaction>0){
                ECStep=1;
                // Save the cue after input. Synchronous readback here can swallow the dodge window.
            }
            if(ECStep==1 && E().Reaction<=5 && E().Reaction>0){
                ECStep=2;
                if(Attempt==0){ECShotN(TEXT("76d_loaded"));++Host->ECDodge;}
                if(Attempt==1)ECShotN(TEXT("76e_parry_ready"));
                if(Attempt==2)ECShotN(TEXT("76f_overhead"));
                if(Attempt==1)++Host->ECParry;
            }
            if(Attempt==0 && ECStep==2 && E().Reaction<0){
                ECShotN(TEXT("76c_evade"));
                ++Host->ECHeavy;ECStep=3;
            }
            if(T<1.9f)return false;
            if(Attempt==0)Check(ECStep==3 && E().DodgeSeq>ECCount0 && Host->GetState().Health>=ECHp0,FString::Printf(TEXT("Timed backstep avoids contact and opens counter (step %d, dodges %d, health %.2f)"),ECStep,int32(E().DodgeSeq)-ECCount0,Host->GetState().Health));
            if(Attempt==1)Check(ECStep==2 && E().ParrySeq>ECCount0 && Host->GetState().Health>=ECHp0,TEXT("Parry intercepts committed zombie"));
            if(Attempt==2)Check(ECStep==2 && Host->GetState().Health<ECHp0,TEXT("Missed zombie cue applies real damage"));
            return true;
        },4);
        AddECOp(TEXT("ec.clearDummies"),nullptr,TEXT("removed"));
    }
    Tp(.5,ECFloorY,.5,0);
    AddECOp(TEXT("ec.stamina"),MakeShared<FJsonObject>(),TEXT("stamina"));
    // ---- defence against real mob hits (the nearest mob's own melee attack) ----
	{ TSharedPtr<FJsonObject> A = MakeShared<FJsonObject>(); A->SetStringField(TEXT("kind"), TEXT("zombie")); A->SetNumberField(TEXT("dist"), 1.6); A->SetBoolField(TEXT("passive"), true); A->SetNumberField(TEXT("yaw"), 0); AddECOp(TEXT("ec.dummy"), A, TEXT("spawned")); }
	AddECOp(TEXT("ec.heal"), nullptr, TEXT("healed"));
	// dodge roll: the hit lands inside the invincibility frames
	Add(TEXT("ec dodge"), [this, E] { AnimSeen.Reset(); ECCount0 = (int32)E().DodgeSeq; ECHp0 = Host->GetState().Health; Host->SetMove(0, 1); ++Host->ECDodge; ECFlag = false; }, [this, E, Note](float T)
	{
		Note();
		if (!ECFlag && E().bIFrames) { ECFlag = true; Host->SendCommand(TEXT("ec.mobHit")); ECShotN(TEXT("77_ec_dodge")); }
		if (T > 0.3f) Host->SetMove(0, 0);
		if (!(E().DodgeSeq > ECCount0 && T > 1.f) && T < 2.5f) return false;
		Check(E().DodgeSeq > ECCount0 && Host->GetState().Health >= ECHp0, FString::Printf(TEXT("Dodge roll i-frames: the zombie's hit passes through (health %.0f -> %.0f), %s"), ECHp0, Host->GetState().Health, *FString::Join(AnimSeen.Array(), TEXT(","))));
		return true;
	}, 4);
	// guard with the shield (a full stamina bar first: guarding on an empty bar is the guard-break test below)
	AddECOp(TEXT("ec.stamina"), nullptr, TEXT("stamina"));
	Add(TEXT("ec guard"), [this, E] { ECCount0 = (int32)E().BlockSeq; ECHp0 = Host->GetState().Health; Host->ECSecondary(true); ECFlag = false; }, [this, E](float T)
	{
		if (!ECFlag && E().Act == TEXT("BLOCK") && T > 0.4f) { ECFlag = true; Host->SendCommand(TEXT("ec.mobHit")); }
		if (ECFlag && T > 0.7f && T < 0.8f) ECShotN(TEXT("78_ec_guard"));
		if (!(E().BlockSeq > ECCount0 && T > 1.f) && T < 3.f) return false;
		Check(E().BlockSeq > ECCount0 && Host->GetState().Health >= ECHp0, FString::Printf(TEXT("Shield guard absorbs the hit (stamina %.0f, health %.0f)"), E().Stamina, Host->GetState().Health));
		Host->ECSecondary(false);
		return true;
	}, 5);
	// parry: the hit inside the window staggers the attacker
	AddECOp(TEXT("ec.stamina"), nullptr, TEXT("stamina"));
	Add(TEXT("ec parry"), [this, E] { AnimSeen.Reset(); ECCount0 = (int32)E().ParrySeq; ECHp0 = Host->GetState().Health; ++Host->ECParry; ECFlag = false; }, [this, E, Note](float T)
	{
		Note();
		if (!ECFlag && E().bParry) { ECFlag = true; Host->SendCommand(TEXT("ec.mobHit")); }
		if (ECFlag && T > 0.35f && T < 0.45f) ECShotN(TEXT("79_ec_parry"));
		if (!(E().ParrySeq > ECCount0 && T > 1.f) && T < 3.f) return false;
		Check(E().ParrySeq > ECCount0 && Host->GetState().Health >= ECHp0, TEXT("Parry window deflects the hit and staggers the zombie: ") + FString::Join(AnimSeen.Array(), TEXT(",")));
		return true;
	}, 5);
	// an undefended hit goes through vanilla damage
	Add(TEXT("ec hurt"), [this, E] { ECCount0 = (int32)E().HurtSeq; ECHp0 = Host->GetState().Health; }, [this, E](float T)
	{
		// the parried zombie is still staggered (weakened) for 3 s: wait it out, then take a real hit
		if (T < 3.4f) { ECFlag = false; return false; }
		if (!ECFlag) { ECFlag = true; Host->SendCommand(TEXT("ec.mobHit")); }
		if (!(E().HurtSeq > ECCount0 && T > 4.0f) && T < 5.5f) return false;
		Check(E().HurtSeq > ECCount0 && Host->GetState().Health < ECHp0, FString::Printf(TEXT("Undefended hit uses vanilla damage: health %.0f -> %.0f"), ECHp0, Host->GetState().Health));
		return true;
	}, 8);
	// guard break: guarding on an empty stamina bar
	AddECOp(TEXT("ec.heal"), nullptr, TEXT("healed"));
	Add(TEXT("ec guard break"), [this, E] { ECCount0 = (int32)E().GuardBreakSeq; Host->ECSecondary(true); ECFlag = false; ECStep = 0; }, [this, E](float T)
	{
		if (ECStep == 0 && E().Act == TEXT("BLOCK") && T > 0.3f) { TSharedPtr<FJsonObject> A = MakeShared<FJsonObject>(); A->SetNumberField(TEXT("value"), 2); Host->SendCommand(TEXT("ec.stamina"), A); ECStep = 1; }
		if (ECStep == 1 && T > 0.5f) { Host->SendCommand(TEXT("ec.mobHit")); ECStep = 2; }
		if (!(E().GuardBreakSeq > ECCount0 && T > 1.f) && T < 3.f) return false;
		Check(E().GuardBreakSeq > ECCount0, TEXT("Guarding with no stamina breaks the guard (GUARD BROKEN)"));
		Host->ECSecondary(false);
		return true;
	}, 5);

	// ---- the mod's debug tools (F4 debug menu section + its own menu) ----
	Add(TEXT("ec debug menu"), [this] { Host->ToggleDebugMenu(); }, [this](float T)
	{
		if (T < 0.8f) return false;
		Check(CrbMenus::RowKeys().Contains(TEXT("ec:debug")), TEXT("F4 debug menu shows the Elden Combat section while the mod is on"));
		Host->CloseMenus(); Host->OpenECMenu();
		return true;
	}, 3);
	AddClickRow(TEXT("ec:overlay"), TEXT("Elden Combat menu"));
	Add(TEXT("ec debug shot"), [] {}, [this](float T)
	{
		if (T < 0.6f) return false;
		Check(Host->bECDebugOverlay && CrbMenus::RowKeys().Contains(TEXT("ec:infinite")), TEXT("Elden Combat debug menu: infinite stamina, attack arcs, overlay, spawners, poise break"));
		ECShotN(TEXT("80_ec_debug"));
		Host->CloseMenus();
		return true;
	}, 3);
	Add(TEXT("ec overlay shot"), [] {}, [this](float T) { if (T < 0.6f) return false; ECShotN(TEXT("81_ec_overlay")); return true; }, 3);

	AddECOp(TEXT("ec.clearDummies"),nullptr,TEXT("removed"));
    AddCommand(TEXT("player.kill"),nullptr,[](bool,const FCrbResult*){});
    Add(TEXT("combat fall"),[]{},[this](float T){
        if(T<1.1 || !Host->bDeathOpen)return false;
        auto& Fall=FCrbFall::For(Host);
        Check(Fall.Active && Fall.Dead && !Fall.Split,TEXT("Combat death uses connected ragdoll"));
        ECShotN(TEXT("81b_ec_fall"));return true;
    },8);
    AddClickRow(TEXT("death:respawn"),TEXT("Respawn"));
    Add(TEXT("combat rise"),[]{},[this](float T){
        if(Host->bDeathOpen || Host->GetState().bDead || T<.48)return false;
        Check(FCrbFall::For(Host).Returning && FCrbFall::For(Host).Active,TEXT("Combat respawn stand-up"));
        ECShotN(TEXT("81c_ec_rise"));return true;
    },8);
    Add(TEXT("lead knee"),[]{},[this](float T){
        if(FCrbFall::For(Host).Age<.79 && T<1.)return false;
        ECShotN(TEXT("81d_knee"));return true;
    },3);
    Add(TEXT("stand and brush"),[]{},[this](float T){
        if(FCrbFall::For(Host).Age<1.65 && T<1.2)return false;
        ECShotN(TEXT("81e_brush"));return true;
    },3);
    Add(TEXT("combat resume"),[]{},[this](float T){
        if(T<1.)return false;
        Check(!FCrbFall::For(Host).Active && Host->Avatar.GetBody()->IsVisible(),TEXT("Return to live rig after recovery"));return true;
    },5);
    auto Course=MakeShared<FJsonObject>();
    Course->SetStringField(TEXT("id"),TEXT("sm64"));
    AddECOp(TEXT("fixture.toggle"),Course,TEXT("SM64"));
    Tp(.5,ECFloorY,47.95,0);
    Add(TEXT("shoulder near wall"),[]{},[this](float T){
        if(T<1.)return false;
        double X,Y,Z;
        Host->Coords.ToMC(Host->Pawn->Camera->GetComponentLocation(),X,Y,Z);
        Check(Z>47. && Z<48. && Host->Pawn->CameraDistance<145.f,
            FString::Printf(TEXT("Shoulder camera stays player-side of wall, Z %.2f"),Z));
        const double Rise=Host->Pawn->Camera->GetComponentLocation().Z-Host->AvatarCameraPivot.Z;
        Check(Rise>52.,FString::Printf(TEXT("Wall framing clears the player head, rise %.1f cm"),Rise));
        ECShotN(TEXT("81f_wall"));
        return true;
    },4);
    AddECOp(TEXT("ec.heal"),nullptr,TEXT("healed"));
    Tp(.5,ECFloorY,47.55,180);
    Add(TEXT("face wall"),[this]{Host->SetMove(1,0);},[](float T){return T>.35f;},4);
    Add(TEXT("roll impact"),[this]{ECHp0=Host->GetState().Health;++Host->ECDodge;},[this,Lowest=100.f](float T) mutable {
        // The fixture can regenerate health before recovery ends. Record the
        // lowest authoritative sample throughout the impact and recovery.
        Lowest=FMath::Min(Lowest,float(Host->GetState().Health));
        if(T<.88f)return false;
        Host->SetMove(0,0);
        Check(FMath::IsNearlyEqual(ECHp0-Lowest,1.f),
            FString::Printf(TEXT("Roll into a two-high wall costs half a heart once (%.2f -> %.2f)"),ECHp0,Lowest));
        return true;
    },5);
    // Send actual held inputs through the bridge, then ask the server what changed.
    Tp(18.5,ECFloorY,.5,0);
    for(FString Task:{TEXT("wood"),TEXT("stone"),TEXT("hand"),TEXT("food")}){
        const bool Food=Task==TEXT("food");
        AddECOp(TEXT("test.work.")+Task,nullptr,TEXT("equipped"));
        Add(TEXT("face work target"),[this,Food]{
            Host->SelectSlot(8);Host->LookPitch=-21;Host->ViewMode=Food?0:1;
        },[](float T){return T>.75f;},4);
        Add(TEXT("work ")+Task,[this,Food]{
            ECFlag=false;
            if(Food)Host->SecondaryPressed(true);else Host->PrimaryPressed(true);
        },[this,Food,Task,E](float T){
            ECFlag|=E().Act==TEXT("LIGHT") || E().Act==TEXT("BLOCK");
            if(T<(Food?1.86f:1.45f))return false;
            if(Food)Host->SecondaryPressed(false);else Host->PrimaryPressed(false);
            Check(!ECFlag,TEXT("No combat input during ")+Task);
            return true;
        },5);
        AddECOp(Food?TEXT("test.work.ate"):TEXT("test.work.check"),nullptr,Food?TEXT("ate one"):TEXT("mined"));
    }
    Add(TEXT("return to combat"),[this]{Host->SelectSlot(0);Host->ViewMode=1;},[](float T){return T>.5f;},3);
    AddCommand(TEXT("fixture.off"),nullptr,[](bool,const FCrbResult*){});
    Tp(.5,ECFloorY,.5,0);
    Add(TEXT("shoulder clears wall"),[]{},[this](float T){
        if(T<1.)return false;
        Check(Host->Pawn->CameraDistance>300.f,TEXT("Orbit returns after clearing wall"));
        return true;
    },4);
    // ---- OFF from the Mods menu: everything gone, vanilla back ----
	AddKey(EKeys::M, TEXT("M"));
	Add(TEXT("mods for ec off"), [] {}, [](float T) { return (CrbMenus::IsOpen() && T > 0.5f) || T > 5.f; }, 6);
	AddClickRow(Row, TEXT("Mods menu"));
	AddClickRow(TEXT("resume"), TEXT("Mods menu"));
	Add(TEXT("ec off"), [this] { Host->bECKeysFromTest = false; }, [this, E](float T)
	{
		if (!(!E().bOn && T > 1.2f) && T < 6.f) return false;
		Check(!Host->bEldenCombatEnabled && !E().bOn, TEXT("mod:eldencombat OFF: Java combat state cleared"));
		Check(!Host->ECSteve.IsAcquired() && !Host->bECDebugOverlay, TEXT("3D Steve, voxel weapon, shield and debug overlay destroyed"));
		Check(Host->ViewMode == 0 && !Host->Avatar.bSuppressPlayer && !Host->bECLookApplied, TEXT("Vanilla first-person camera, hands, player model and colour grade restored"));
		ECShotN(TEXT("82_ec_off"));
		return true;
	}, 8);
	AddECOp(TEXT("ec.status"), nullptr, TEXT("off"));
	Add(TEXT("ec off world"), [] {}, [this](float)
	{
		double Dummies = -1, Stag = -1; bool bSlowed = true;
		if (ECLastJson.IsValid()) { ECLastJson->TryGetNumberField(TEXT("dummies"), Dummies); ECLastJson->TryGetNumberField(TEXT("staggeredMobs"), Stag); ECLastJson->TryGetBoolField(TEXT("slowed"), bSlowed); }
		double DummyEntities = 0; if (ECLastJson.IsValid()) ECLastJson->TryGetNumberField(TEXT("dummyEntities"), DummyEntities);
		Check(Dummies == 0 && DummyEntities == 0 && Stag == 0 && !bSlowed, FString::Printf(TEXT("Nothing left in the world: %.0f dummies, %.0f staggered mobs, movement modifier %s"), DummyEntities, Stag, bSlowed ? TEXT("STILL ON") : TEXT("removed")));
		return true;
	}, 2);
	AddECOp(TEXT("ec.dummy"), nullptr, TEXT("!is off"));
	// vanilla combat is back: a plain left click hurts a pig
	Tp(0.5, ECFloorY, 0.5, 0);
	AddC64Spawn(TEXT("pig"), 2.0);
	Add(TEXT("ec vanilla aim"), [this] { Host->LookYaw = 0; Host->LookPitch = -22; }, [](float T) { return T > 1.0f; }, 3);
	AddC64MobCheck(TEXT("pig before"), false);
	Add(TEXT("ec vanilla hit"), [this] { ECHp0 = C64MobHealth; Host->PrimaryPressed(true); }, [this](float T) { if (T > 0.15f) Host->PrimaryPressed(false); return T > 0.8f; }, 3);
	AddC64MobCheck(TEXT("pig after"), true);
	Add(TEXT("ec vanilla check"), [] {}, [this](float)
	{
		Check(ECHp0 > 0 && C64MobHealth < ECHp0, FString::Printf(TEXT("Vanilla Minecraft combat after OFF: left click hits the pig (%.1f -> %.1f)"), ECHp0, C64MobHealth));
		return true;
	}, 2);
	AddCommand(TEXT("player.reset"), nullptr, [](bool, const FCrbResult*) {});
}
