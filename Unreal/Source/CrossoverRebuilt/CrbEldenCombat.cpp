// Minecraft x Elden Combat (mod:eldencombat, internal id MinecraftEldenCombat) - a mod of the existing Mods menu.
// Java's crb.ec.EldenCombat owns every combat rule (light / heavy / charged attacks with windup, active and recovery
// frames, combos, stamina, poise, guard, parry, dodge roll i-frames, guard break, stagger, riposte, lock-on targets),
// all on real Minecraft damage, items and mobs. Unreal sends the buttons and presents: the live player with
// native equipment and combat poses, the combat orbit camera with lock-on, the HUD
// (CrbHUD::DrawEldenCombat) and the mod's own debug tools (OpenECMenu; also reachable from the F4 debug menu).
//
// Lifecycle: ON  -> ECStartup: one character mod at a time, create the Steve / weapon / shield components, Java "ec.on",
//                   the "ec" input block starts (attack / use buttons belong to the mod).
//            OFF -> ECShutdown: Java "ec.off" (state, movement modifier, mob staggers, debug dummies removed there), the
//                   input block stops (vanilla attack / use again), components destroyed, camera back to the vanilla
//                   first-person view, HUD / debug tools gone. No restart needed either way.
#include "CrbHost.h"
#include "CrbMenus.h"
#include "CrbPawn.h"
#include "Camera/CameraComponent.h"
#include "Dom/JsonObject.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

void ACrbHost::ToggleEldenCombat()
{
	bEldenCombatEnabled = !bEldenCombatEnabled;
	if (bEldenCombatEnabled) ECStartup(); else ECShutdown();
	SaveConfig();
	SendInput(true);
}

void ACrbHost::SelectEldenStyle(int32 Style)
{
	if (bEldenCombatEnabled && ECStyle == Style) { ToggleEldenCombat(); return; }      // its own row again: off
	if (bEldenCombatEnabled) { ECShutdown(); ECStyle = Style; ECStartup(); SaveConfig(); SendInput(true); return; }   // switch style
	ECStyle = Style;
	ToggleEldenCombat();
}

// Elden Ring style look: a camera post-process grade only (warm, slightly desaturated, vignette) - the world's lighting
// system is not touched. Removed when the mod turns off or switches to the Minecraft style.
void ACrbHost::ApplyECLook(bool bOn)
{
	if (!Pawn || !Pawn->Camera) return;
	FPostProcessSettings& P = Pawn->Camera->PostProcessSettings;
	P.bOverride_ColorSaturation = bOn; P.ColorSaturation = FVector4(0.84f, 0.84f, 0.84f, 1.f);
	P.bOverride_ColorContrast = bOn; P.ColorContrast = FVector4(1.08f, 1.08f, 1.08f, 1.f);
	P.bOverride_ColorGain = bOn; P.ColorGain = FVector4(1.02f, 0.98f, 0.9f, 1.f);
	P.bOverride_ColorGammaShadows = bOn; P.ColorGammaShadows = FVector4(0.98f, 0.98f, 1.04f, 1.f);
	P.bOverride_VignetteIntensity = bOn; P.VignetteIntensity = 0.55f;
	P.bOverride_BloomIntensity = bOn; P.BloomIntensity = 0.9f;
	bECLookApplied = bOn;
}

void ACrbHost::ECStartup()
{
	// one player-character mod at a time
	if (bSm64Enabled) ToggleSm64();
	if (bAvatarEnabled) ToggleAvatar();
	if (bCraft64Enabled) ToggleCraft64();
	if (bPhysicsPortalEnabled) TogglePhysicsPortal();
	if (Weapon != ECrbWeapon::Hand) SelectWeapon(ECrbWeapon::Hand);
	ViewMode = 1; // Live bridge rig starts in chase view.
	{ TSharedPtr<FJsonObject> A = MakeShared<FJsonObject>(); A->SetStringField(TEXT("style"), ECStyle == 1 ? TEXT("ring") : TEXT("minecraft")); SendCommand(TEXT("ec.on"), A); }
	ApplyECLook(ECStyle == 1);
	ECLastOn = FPlatformTime::Seconds();
	bECStarted = true;
	bECHeavyHeld = bECBlockHeld = false; ECFlick = 0; ECVisualYaw = State.Yaw;
	ECBanner.Reset(); ECHurtFlash = 0; ECSeenEvent = ECSeenDamage = ECSeenHurt = ECSeenBlock = ECSeenDeath = -1;
	LookPitch = FMath::Clamp(LookPitch, -60.f, -14.f);
	StatusLine = TEXT("Combat   F5 view   LMB light   R charge   RMB guard   F parry   C dodge   Q lock");
}

void ACrbHost::ECShutdown()
{
	SendCommand(TEXT("ec.off"));
	ECLastOn = FPlatformTime::Seconds();
	bECStarted = false;
	ApplyECLook(false);
	ECSteve.Release();
	bECHeavyHeld = bECBlockHeld = false; bECDebugOverlay = false; ECFlick = 0;
	ECBanner.Reset(); ECHurtFlash = 0; ECDamageTime = -100;
	if (bECMenuOpen) CloseMenus();
	bECMenuOpen = false;
	ViewMode = 0;
	StatusLine = TEXT("Minecraft \u00d7 Elden Combat off: vanilla Minecraft combat");
}

FString ACrbHost::ECCommand(const FString& Op, const TSharedPtr<FJsonObject>& Args)
{
	if (!IsEldenCombatActive()) return FString();   // the mod's debug tools exist only while it is on
	return SendCommand(Op, Args);
}

void ACrbHost::OpenECMenu()
{
	if (!IsEldenCombatActive()) return;
	CloseMenus();
	bModMenuOpen = true; bECMenuOpen = true;
	CrbMenus::OpenECMenu(this);
	SendInput(true);
}

// ---- input hooks (called from the shared input handlers; false = not the mod's button, vanilla path continues)
bool ACrbHost::ECPrimary(bool bDown)
{
	if (!IsEldenCombatActive() || IsMenuOpen() || bInventoryOpen) return false;
	if (bDown && !bAttackHeld) ++ECLight;
	bAttackHeld = bDown;
	SendInput(true);
	return true;
}
bool ACrbHost::ECSecondary(bool bDown)
{
	if (!IsEldenCombatActive() || IsMenuOpen() || bInventoryOpen) return false;
	if(bDown && !bUseHeld)++UsePresses;
    bECBlockHeld = bDown; bUseHeld = bDown;
	SendInput(true);
	return true;
}
bool ACrbHost::ECLook(float DYaw)
{
	// locked on: the camera tracks the target; a mouse flick switches target (Elden Ring)
	if (!IsEldenCombatActive() || !State.EC.Lock.bValid) return false;
	ECFlick += DYaw;
	if (FMath::Abs(ECFlick) > 30.f) { ++ECSwitch; ECFlick = 0; SendInput(true); }
	return true;
}
bool ACrbHost::ECScroll(float Delta)
{
	if (!IsEldenCombatActive() || !State.EC.Lock.bValid || FMath::IsNearlyZero(Delta)) return false;
	++ECSwitch; SendInput(true);
	return true;
}

void ACrbHost::TickEldenCombat(float Dt)
{
	const FCrbECState& E = State.EC;
	const bool bOn = IsEldenCombatActive();
	const double Now = FPlatformTime::Seconds();
	if (!bOn)
	{
		// OFF: nothing of the mod may stay alive. Java still on (e.g. the toggle was saved off): switch it off too.
		if (E.bOn && Now - ECLastOn > 2.0) { SendCommand(TEXT("ec.off")); ECLastOn = Now; }
		if (ECSteve.IsAcquired()) ECSteve.Release();
		return;
	}
	if (!bECStarted) ECStartup();                       // turned on by the saved config at launch
	// Java restarted / new world: the server forgot the mode; ask again
	const TCHAR* WantStyle = ECStyle == 1 ? TEXT("ring") : TEXT("minecraft");
	if ((!E.bOn || (!E.Style.IsEmpty() && E.Style != WantStyle)) && Connection && Connection->GetState() == ECrbLinkState::Connected && State.bValid && Now - ECLastOn > 2.0)
	{ TSharedPtr<FJsonObject> A = MakeShared<FJsonObject>(); A->SetStringField(TEXT("style"), WantStyle); SendCommand(TEXT("ec.on"), A); ECLastOn = Now; }
	if (ECStyle == 1 && !bECLookApplied) ApplyECLook(true);

	// ---- keys (the mod's own buttons; LMB / RMB come through ECPrimary / ECSecondary)
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && !IsMenuOpen() && !bInventoryOpen && !bECKeysFromTest)
	{
		bool bSend = false;
		if (PC->WasInputKeyJustPressed(EKeys::Gamepad_LeftTrigger)) { ++ECLight; bSend=true; }
        if (PC->WasInputKeyJustPressed(EKeys::R) || PC->WasInputKeyJustPressed(EKeys::Gamepad_RightTrigger)) { ++ECHeavy; bSend = true; }
		const bool bHeavy = PC->IsInputKeyDown(EKeys::R) || PC->IsInputKeyDown(EKeys::Gamepad_RightTrigger);
		if (bHeavy != bECHeavyHeld) { bECHeavyHeld = bHeavy; bSend = true; }
		if (PC->WasInputKeyJustPressed(EKeys::F) || PC->WasInputKeyJustPressed(EKeys::Gamepad_LeftShoulder)) { ++ECParry; bSend = true; }
		if (PC->WasInputKeyJustPressed(EKeys::C) || PC->WasInputKeyJustPressed(EKeys::LeftAlt) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)) { ++ECDodge; bSend = true; }
		if (PC->WasInputKeyJustPressed(EKeys::Q) || PC->WasInputKeyJustPressed(EKeys::MiddleMouseButton)) { ++ECLock; bSend = true; }
		if (bSend) SendInput(true);
	}


	// The bridge owns the response clock. Restore the active style on every exit path.
    if(Pawn && Pawn->Camera){
        auto& BeatGrade=Pawn->Camera->PostProcessSettings;
        const bool Window=E.Act==TEXT("FOLLOW") && !IsMenuOpen() && !bInventoryOpen;
        BeatGrade.bOverride_ColorSaturation=Window || bECLookApplied;
        const float Sat=Window?.39f:(bECLookApplied?.84f:1.f);
        BeatGrade.ColorSaturation=FVector4(Sat,Sat,Sat,1);
    }
    // ---- events -> HUD (banners, damage numbers, flashes)
	if (ECSeenEvent < 0) ECSeenEvent = E.EventSeq;
	if (E.EventSeq != ECSeenEvent)
	{
		ECSeenEvent = E.EventSeq;
		const FString& Ev = E.Event;
		FLinearColor C = FLinearColor::White; bool bShow = true;
		if (Ev == TEXT("YOU DIED")) { ECBanner.Reset(); bShow=false; }
		else if (Ev == TEXT("ENEMY FELLED")) C = FLinearColor(0.93f, 0.78f, 0.38f);
		else if (Ev == TEXT("CRITICAL")) C = FLinearColor(1.f, 0.85f, 0.55f);
		else if (Ev == TEXT("PARRY")) C = FLinearColor(0.6f, 0.85f, 1.f);
		else if (Ev == TEXT("GUARD BROKEN")) C = FLinearColor(1.f, 0.4f, 0.2f);
		else if (Ev == TEXT("STAGGER")) C = FLinearColor(1.f, 0.9f, 0.4f);
		else if (Ev == TEXT("PERFECT") || Ev == TEXT("GUARD COUNTER")) C = FLinearColor(1.f,.76f,.32f);
        else if(Ev==TEXT("MISS") || Ev==TEXT("COUNTERED")) C=FLinearColor(.81f,.18f,.09f);
        else bShow = false;
		if (bShow) { ECBanner = Ev; ECBannerColor = C; ECBannerTime = Now; }
	}
	if (ECSeenDamage < 0) ECSeenDamage = E.DamageSeq;
	if (E.DamageSeq != ECSeenDamage) { ECSeenDamage = E.DamageSeq; ECDamageShown = E.LastDamage; ECDamageAt = Coords.ToUE(E.DX, E.DY, E.DZ); ECDamageTime = Now; }
	if (ECSeenHurt < 0) ECSeenHurt = E.HurtSeq;
	if (E.HurtSeq != ECSeenHurt) { ECSeenHurt = E.HurtSeq; ECHurtFlash = 0.45f; }
	if (ECSeenBlock < 0) ECSeenBlock = E.BlockSeq;
	if (E.BlockSeq != ECSeenBlock) { ECSeenBlock = E.BlockSeq; ECBlockHitTime = Now; }
	if (ECSeenDeath < 0) ECSeenDeath = E.DeathSeq;
	if (E.DeathSeq != ECSeenDeath) { ECSeenDeath = E.DeathSeq; ECDeathTime = Now; }
	ECHurtFlash = FMath::Max(0.f, ECHurtFlash - Dt * 1.4f);
	// Elden-style lagging bars (the lost chunk drains after a moment)
	const float StaminaFrac = E.MaxStamina > 0 ? FMath::Clamp(E.Stamina / E.MaxStamina, 0.f, 1.f) : 0.f;
	const float HpFrac = E.MaxHp > 0 ? FMath::Clamp(E.Hp / E.MaxHp, 0.f, 1.f) : 0.f;
	ECStaminaLag = StaminaFrac > ECStaminaLag ? StaminaFrac : FMath::FInterpConstantTo(ECStaminaLag, StaminaFrac, Dt, 0.6f);
	ECHpLag = HpFrac > ECHpLag ? HpFrac : FMath::FInterpConstantTo(ECHpLag, HpFrac, Dt, 0.35f);

	const FString Sequence=E.Act+FString::Printf(TEXT("%lld"),E.SwingSeq);
    if(Sequence!=ECActKey || E.Tick!=ECSeenTick){
        ECActKey=Sequence; ECSeenTick=E.Tick; ECActT=float(E.T);
    }else ECActT=FMath::Min(ECActT+Dt*20.f,float(E.T+1));
    ECAnimClipName = E.Act == TEXT("LIGHT") ? FString::Printf(TEXT("Light%d"),E.Combo+1) :
        E.Act == TEXT("HEAVY") ? TEXT("Heavy") : E.Act == TEXT("RIPOSTE") ? TEXT("Riposte") : E.Act;
    // The bridge poses the native skin, equipment and hands together.
	double X, Y, Z; PresentedFeet(X, Y, Z);
	const FVector Feet = Coords.ToUE(X, Y, Z);
	if (State.bValid)
	{
		// lock-on camera: turn toward the target (and Steve with it - the input yaw is the camera yaw)
		if (E.Lock.bValid && !IsMenuOpen())
		{
			const FVector Target = Coords.ToUE(E.Lock.X, E.Lock.Y + E.Lock.H * 0.6, E.Lock.Z);
			const FVector From = Feet + FVector(0, 0, 150.f);
			const FRotator R = (Target - From).Rotation();
			LookYaw = FMath::Fmod(LookYaw + FRotator::NormalizeAxis(R.Yaw - LookYaw) * FMath::Clamp(Dt * 9.f, 0.f, 1.f) + 360.f, 360.f);
			LookPitch = FMath::FInterpTo(LookPitch, FMath::Clamp(R.Pitch - (ViewMode==0 ? 0.f : 19.f), -45.f, 25.f), Dt, 6.f);
		}
		if(ViewMode!=0) UpdateOrbitCamera(Feet, ECCameraDistance, Dt);
	}
}
