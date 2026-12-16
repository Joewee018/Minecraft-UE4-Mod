#pragma once
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Dom/JsonObject.h"
#include "CrbHost.h"
#include "CrbSurvival.h"

// Slot numbers belong to the open menu. Icons 0..8 and 14..40 always
// represent the hotbar and backpack, including inside a workstation.
namespace CrbStacks {
enum class Action { Outside, Inside, Cancel, Less, More, Half, All, Split, Drop };
struct Button {
    Action Kind;
    float X,Y,W,H;
    const TCHAR* Label;
};
inline constexpr Button Controls[]={
    {Action::Cancel,101,5,11,11,TEXT("x")},
    {Action::Less,7,28,16,15,TEXT("-")}, {Action::More,93,28,16,15,TEXT("+")},
    {Action::Half,7,47,49,12,TEXT("Half")}, {Action::All,60,47,49,12,TEXT("All")},
    {Action::Split,7,64,49,16,TEXT("Split")}, {Action::Drop,60,64,49,16,TEXT("Drop")}
};
struct Panel {
    static constexpr float Width=116,Height=87;
    FVector2D Origin=FVector2D::ZeroVector;
    float Scale=0;
    Action Hit(FVector2D Screen)const{
        if(Scale<=0)return Action::Inside;
        FVector2D P=(Screen-Origin)/Scale;
        if(P.X<0 || P.Y<0 || P.X>=Width || P.Y>=Height)return Action::Outside;
        for(const auto& B:Controls)
            if(P.X>=B.X && P.Y>=B.Y && P.X<B.X+B.W && P.Y<B.Y+B.H)return B.Kind;
        return Action::Inside;
    }
};
struct Selection {
    int32 Menu=0,Slot=-1,Icon=-1,Amount=1;
    FCrbSlot Stack;
    double Started=0;
    bool Open=false;
    Panel Layout;
    FString Request;
    bool Matches(ACrbHost* H)const{
        auto& Bag=CrbSurvival::Local(H);
        const auto& Slots=H->GetState().Slots;
        if(!H->bInventoryOpen || H->IsCreative() || Menu!=Bag.Menu || Slot<0 ||
            Icon!=Bag.Icon(Slot) || !Slots.IsValidIndex(Icon) || !Slots.IsValidIndex(41) || !Slots[41].Id.IsEmpty())return false;
        const auto& Item=Slots[Icon];
        return Item.Id==Stack.Id && Item.Count==Stack.Count && Item.Damage==Stack.Damage && Item.Name==Stack.Name;
    }
    void Adjust(int Delta){Amount=FMath::Clamp(Amount+Delta,1,Stack.Count);}
};
inline Selection& Local(ACrbHost* H){
    static TWeakObjectPtr<ACrbHost> Owner;
    static Selection Data;
    if(Owner.Get()!=H){Owner=H;Data=Selection();}
    return Data;
}
inline void Clear(ACrbHost* H){Local(H)=Selection();}
inline void Place(ACrbHost* H,int32 Target){
    auto Args=MakeShared<FJsonObject>();
    Args->SetNumberField(TEXT("slot"),Target);
    Args->SetNumberField(TEXT("menuId"),CrbSurvival::Local(H).Menu);
    Args->SetNumberField(TEXT("button"),0);
    H->SendCommand(TEXT("inv.click"),Args);
}
inline void Pickup(ACrbHost* H){
    auto& Sel=Local(H);
    if(!Sel.Open && Sel.Matches(H))Place(H,Sel.Slot);
    Clear(H);
}
inline void Choose(ACrbHost* H,Action Kind){
    auto& Sel=Local(H);
    if(!Sel.Open || !Sel.Request.IsEmpty())return;
    if(!Sel.Matches(H)){Clear(H);return;}
    switch(Kind){
        case Action::Outside:case Action::Cancel:Clear(H);return;
        case Action::Less:Sel.Adjust(-1);return;
        case Action::More:Sel.Adjust(1);return;
        case Action::Half:Sel.Amount=(Sel.Stack.Count+1)/2;return;
        case Action::All:Sel.Amount=Sel.Stack.Count;return;
        case Action::Split:if(Sel.Amount>=Sel.Stack.Count)return;break;
        case Action::Drop:break;
        default:return;
    }
    auto Args=MakeShared<FJsonObject>();
    Args->SetNumberField(TEXT("menuId"),Sel.Menu);
    Args->SetNumberField(TEXT("slot"),Sel.Slot);
    Args->SetNumberField(TEXT("amount"),Sel.Amount);
    Args->SetStringField(TEXT("id"),Sel.Stack.Id);
    Args->SetNumberField(TEXT("count"),Sel.Stack.Count);
    Args->SetNumberField(TEXT("damage"),Sel.Stack.Damage);
    Args->SetBoolField(TEXT("drop"),Kind==Action::Drop);
    Sel.Started=FPlatformTime::Seconds();
    Sel.Request=H->SendCommand(TEXT("inv.stack"),Args);
}
// Reserve only stationary left clicks with an empty cursor. Dragging flushes
// the pickup immediately. A second click on the source never picks anything up.
inline bool Click(ACrbHost* H,FVector2D Screen,int Slot,int Button,bool Shift){
    auto& Sel=Local(H);
    auto& Bag=CrbSurvival::Local(H);
    if(Sel.Open){
        Bag.Drag=-1;
        Choose(H,Button==0?Sel.Layout.Hit(Screen):Action::Cancel);
        return true;
    }
    const double Now=FPlatformTime::Seconds();
    if(Sel.Slot>=0){
        if(!Shift && Button==0 && Slot==Sel.Slot && Now-Sel.Started<=.34 && Sel.Matches(H)){
            Sel.Open=true;Sel.Started=Now;Bag.Drag=-1;
            return true;
        }
        Pickup(H);
        Bag.Drag=-1;
        return false;
    }
    if(Shift || Button!=0 || Slot<0 || H->IsCreative())return false;
    int Icon=Bag.Icon(Slot);
    const auto& Slots=H->GetState().Slots;
    if(!((Icon>=0 && Icon<9)||(Icon>=14 && Icon<=40)) || !Slots.IsValidIndex(Icon) ||
       Slots[Icon].Id.IsEmpty() || !Slots.IsValidIndex(41) || !Slots[41].Id.IsEmpty())return false;
    Sel.Slot=Slot;Sel.Icon=Icon;Sel.Stack=Slots[Icon];Sel.Menu=Bag.Menu;
    Sel.Amount=(Sel.Stack.Count+1)/2;Sel.Started=Now;
    return true;
}
inline void Tick(ACrbHost* H){
    auto& Sel=Local(H);
    if(Sel.Slot<0)return;
    double Age=FPlatformTime::Seconds()-Sel.Started;
    if(!Sel.Matches(H)){Clear(H);return;}
    if(!Sel.Request.IsEmpty()){
        if(H->FindResult(Sel.Request) || Age>3.)Clear(H);
        return;
    }
    if(Sel.Open)return;
    const auto& Bag=CrbSurvival::Local(H);
    float X,Y;
    auto* PC=H->GetWorld()->GetFirstPlayerController();
    if(Age>.34 || (Bag.Drag==Sel.Slot && PC && PC->GetMousePosition(X,Y)
        && FVector2D::Distance(FVector2D(X,Y),Bag.Press)>6.))Pickup(H);
}
}
