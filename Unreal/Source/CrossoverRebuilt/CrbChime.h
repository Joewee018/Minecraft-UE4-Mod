#pragma once
#include "Sound/SoundWaveProcedural.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"

namespace CrbRitual {
inline void Chime(UObject* Context,float Pitch,bool Dark){
    if(!Context->GetWorld()->GetAudioDevice().IsValid())return;
    auto* Wave=NewObject<USoundWaveProcedural>();
    constexpr int Rate=24000;
    float Seconds=Dark?2.65f:1.32f;
    Wave->SetSampleRate(Rate);Wave->NumChannels=1;Wave->Duration=Seconds;
    TArray<int16> PCM;PCM.SetNumUninitialized(int(Seconds*Rate));
    FRandomStream Noise(867);float Wind=0,Low=0;
    for(int i=0;i<PCM.Num();i++){
        float Time=i/float(Rate),A=Time*Pitch*2*PI;
        Wind+=.12f*(Noise.FRandRange(-1,1)-Wind);Low+=.045f*(Wind-Low);
        float V=FMath::Sin(A)+.43f*FMath::Sin(1.501f*A)+.23f*FMath::Sin(2.009f*A);
        if(Dark)V+=.85f*FMath::Sin(A*.5f+6*(1-FMath::Exp(-22*Time)))+4*(Wind-Low)*FMath::Square(FMath::Sin(5*Time));
        else V+=.24f*FMath::Sin(A*4.01f)*FMath::Exp(-6*Time);
        PCM[i]=int16(6300*V*FMath::Exp(-2.5f*Time/Seconds)*FMath::Min(1.f,Time*55));
    }
    Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*sizeof(int16));
    if(auto* AC=UGameplayStatics::SpawnSound2D(Context,Wave,.62f))AC->FadeOut(Seconds-.03f,0);
}
}
