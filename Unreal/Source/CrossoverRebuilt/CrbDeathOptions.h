#pragma once
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace CrbDeathOptions
{
    inline bool Testing()
    {
        FString Suite;
        return FParse::Value(FCommandLine::Get(), TEXT("-CrbTest="), Suite);
    }
    inline bool& Enabled()
    {
        static bool Value = [] {
            bool Saved = true;
            if (!Testing()) GConfig->GetBool(TEXT("Crossover.Presentation"), TEXT("DeathAnimations"), Saved, GGameUserSettingsIni);
            return Saved;
        }();
        return Value;
    }
    inline void Toggle()
    {
        Enabled() = !Enabled();
        if (Testing()) return;
        GConfig->SetBool(TEXT("Crossover.Presentation"), TEXT("DeathAnimations"), Enabled(), GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }
}
