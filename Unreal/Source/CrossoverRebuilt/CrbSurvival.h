#pragma once
#include "CoreMinimal.h"

// The bridge has one local player. Keep mouse capture and air tied to its lifetime.
namespace CrbSurvival {
    struct FLocal {
        float Air=1;
        FVector2D Gaze=FVector2D::ZeroVector;
        bool Submerged=false;
        int32 Drag=-1;
        FVector2D Press=FVector2D::ZeroVector;
        double Opened=0;
        bool Optimum=false,Installed=false,Switching=false;
        int Version=-1;
        double Requested=0;
        struct FCell { FVector2D Pos; int32 Icon; };
        TArray<FCell> Cells;
        FString Title;
        int32 Menu=0,Closing=0,Height=0;
        bool Table=false;
        int Crafted=0,CraftMenu=0;
        double ClosingSince=0;
        int Icon(int Slot) const{
            if(Menu)return Cells.IsValidIndex(Slot)?Cells[Slot].Icon:-1;
            return Slot==0?46:Slot<=4?41+Slot:Slot<=8?18-Slot:Slot<=35?5+Slot:Slot==45?9:Slot-36;
        }
    };
    inline FLocal& Local(const UObject* Owner){
        static TWeakObjectPtr<const UObject> Player;
        static FLocal Data;
        if(Player.Get()!=Owner){Player=Owner;Data=FLocal();}
        return Data;
    }
}
