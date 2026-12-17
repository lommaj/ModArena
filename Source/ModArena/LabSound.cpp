#include "LabSound.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

// Short original mono cues for the lab. Use local deterministic streams so
// enabling sound cannot change the random draws in the effects simulation.
void PlayLabSound(UWorld* World, ELabSound Kind)
{
    if(!World || !World->AllowAudioPlayback()) return;
    constexpr int32 Rate=32000;
    const float Duration=Kind==ELabSound::Blast?1.32f:Kind==ELabSound::Glass?.96f:.18f;
    TArray<float> Mix;
    Mix.SetNumZeroed(FMath::RoundToInt(Duration*Rate));
    FRandomStream Random(317+int32(Kind));
    float Low=0,Last=0;
    for(int32 I=0;I<Mix.Num();++I){
        const float T=float(I)/Rate;
        const float N=Random.FRandRange(-1,1);
        Low+=.052f*(N-Low);
        const float High=N-Last;
        Last=N;
        switch(Kind){
        case ELabSound::Blast:
            Mix[I]=.46f*N*FMath::Exp(-32*T)+2.2f*Low*FMath::Exp(-4.9f*T)
                +.52f*FMath::Sin(UE_TWO_PI*(41*T+4.1f*(1-FMath::Exp(-18*T))))*FMath::Exp(-6*T);
            break;
        case ELabSound::Glass:
            Mix[I]=.23f*High*FMath::Exp(-21*T)+.18f*N*FMath::Exp(-38*T);
            break;
        case ELabSound::Impact:
            Mix[I]=.4f*N*FMath::Exp(-56*T)+.5f*FMath::Sin(UE_TWO_PI*(154*T-310*T*T))*FMath::Exp(-33*T);
            break;
        }
    }
    if(Kind==ELabSound::Glass){
        for(int32 Piece=0;Piece<42;++Piece){
            const float Delay=FMath::Square(Random.FRand())*.69f;
            const float Pitch=Random.FRandRange(1140,4850);
            const float Gain=Random.FRandRange(.035f,.115f)*(1-Delay);
            const float Decay=Random.FRandRange(26,64);
            const int32 Start=FMath::RoundToInt(Delay*Rate);
            for(int32 J=0;J<Rate/4;++J){
                const float T=float(J)/Rate;
                const float A=UE_TWO_PI*Pitch*T;
                Mix[Start+J]+=Gain*(FMath::Sin(A)+.4f*FMath::Sin(A*1.61f))*FMath::Exp(-Decay*T);
            }
        }
    }
    TArray<int16> Samples;
    Samples.Reserve(Mix.Num());
    for(int32 I=0;I<Mix.Num();++I){
        const float Fade=FMath::Min(1.f,FMath::Min(I/12.f,(Mix.Num()-I)/320.f));
        Samples.Add(int16(26000.f*Fade*FMath::Clamp(Mix[I],-1.f,1.f)));
    }
    auto* Cue=NewObject<USoundWaveProcedural>();
    Cue->SetSampleRate(Rate);
    Cue->NumChannels=1;
    Cue->Duration=Duration;
    Cue->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    if(auto* Component=UGameplayStatics::SpawnSound2D(World,Cue,.59f))
        Component->StopDelayed(Duration+.02f);
}
