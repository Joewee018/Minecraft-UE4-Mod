#pragma once
#include "CoreMinimal.h"
#include "Misc/ConfigCacheIni.h"

namespace CrbParkour {
inline bool& Enabled(){
    static bool On=[]{
        bool Saved=false;
        GConfig->GetBool(TEXT("Crossover.Movement"),TEXT("Parkour"),Saved,GGameUserSettingsIni);
        return Saved;
    }();
    return On;
}
inline void Toggle(){
    Enabled()=!Enabled();
    GConfig->SetBool(TEXT("Crossover.Movement"),TEXT("Parkour"),Enabled(),GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}
}
