#include "ArenaMode.h"
#if !UE_SERVER
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundWaveProcedural.h"
#if !UE_BUILD_SHIPPING
#include "Audio.h"
#include "Misc/FileHelper.h"
#endif
#endif

namespace ArenaIce
{
#if !UE_SERVER
constexpr int32 PopRate=24000;

// Damped resonator. A shard keeps its own pitch as it hits the ground
// repeatedly. The next two resonances are inharmonic, as in struck glass.
static void Ring(TArray<float>& Mix,int32 Start,float Hz,float Level,float Lifetime)
{
    const float Angle=UE_TWO_PI*Hz/PopRate;
    const float R=FMath::Exp(-1.f/(PopRate*Lifetime));
    const float A=2.f*R*FMath::Cos(Angle),B=R*R;
    float Last=0,Now=Level*FMath::Sin(Angle);
    const int32 End=FMath::Min(Mix.Num(),Start+int32(6.f*Lifetime*PopRate));
    for(int32 I=Start;I<End;++I){
        Mix[I]+=Now;
        const float Next=A*Now-B*Last;
        Last=Now;
        Now=Next;
    }
}

static void RenderPop(TArray<int16>& Out,int32 Variant)
{
    FRandomStream Rng(8351+Variant*1103);
    TArray<float> Mix;
    Mix.SetNumZeroed(PopRate*1700/1000);

    // Sudden pressure drop, a short splitting snap, then the low rolling
    // impact underneath.
    float Low=0,Air=0,Phase=0;
    for(int32 I=0;I<PopRate/2;++I){
        const float T=float(I)/PopRate;
        const float N=Rng.FRandRange(-1.f,1.f);
        Low+=.048f*(N-Low);
        Air+=.46f*(N-Air);
        Mix[I]=(.92f*(N-Air)+.76f*Air)*FMath::Exp(-58.f*T);
        Phase+=UE_TWO_PI*(54.f+140.f*FMath::Exp(-38.f*T)+620.f*FMath::Exp(-680.f*T))/PopRate;
        Mix[I]+=(.94f*FMath::Sin(Phase)+2.4f*Low)*FMath::Exp(-10.f*T)
                +.83f*Air*FMath::Exp(-16.f*T);
    }
    const int32 Pieces=86;
    for(int32 I=0;I<Pieces;++I){
        const float Delay=FMath::Square(Rng.FRand())*.91f;
        const bool Slab=I%5==0;
        const float Pitch=Slab?Rng.FRandRange(380.f,940.f):Rng.FRandRange(1350.f,4200.f);
        const float Life=Rng.FRandRange(.012f,.035f);
        float Level=Rng.FRandRange(.055f,.17f)*(Slab?1.42f:1.f)/(1.f+Delay*2.8f);
        float Gap=Rng.FRandRange(.083f,.38f);
        int32 Start=int32(Delay*PopRate);
        for(int32 Hit=0;Hit<3;++Hit){
            Ring(Mix,Start,Pitch,Level,Life);
            Ring(Mix,Start,Pitch*1.63f,Level*.61f,Life*.52f);
            Ring(Mix,Start,Pitch*2.34f,Level*.37f,Life*.19f);
            Start+=int32(Gap*PopRate);
            Gap*=.58f;
            Level*=.51f;
        }
    }

    // Short wall reflections and a soft peak ceiling. Leave headroom
    // for a simultaneous weapon report and keep the rescue distinct.
    Out.Reserve(Mix.Num());
    for(int32 I=0;I<Mix.Num();++I){
        if(I>=1031) Mix[I]+=.19f*Mix[I-1031];
        if(I>=1867) Mix[I]-=.11f*Mix[I-1867];
        const float Fade=FMath::Min(1.f,FMath::Min(I/10.f,(Mix.Num()-1-I)/480.f));
        const float X=Mix[I]*1.43f;
        Out.Add(int16(26800.f*Fade*X/FMath::Sqrt(1.f+X*X)));
    }
}

static TConstArrayView<int16> PopPCM(int32 Seed)
{
    // Game thread only. Bound the cache even for a long server session.
    static TArray<int16> Cache[4];
    const int32 Variant=int32((uint32(Seed)*2654435761u)>>30);
    auto& PCM=Cache[Variant];
    if(PCM.IsEmpty()) RenderPop(PCM,Variant);
    return PCM;
}

#if !UE_BUILD_SHIPPING
bool WritePop(const FString& Path,int32 Seed)
{
    const auto PCM=PopPCM(Seed);
    TArray<uint8> Wave;
    SerializeWaveFile(Wave,reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*int32(sizeof(int16)),1,PopRate);
    return FFileHelper::SaveArrayToFile(Wave,*Path);
}
#endif
#endif

void Pop(AArenaRunner& Pawn,const FVector& Center,int32 Seed)
{
#if !UE_SERVER
    auto* World=Pawn.GetWorld();
    if(!World || World->GetNetMode()==NM_DedicatedServer || !World->AllowAudioPlayback()) return;
    const auto* PC=World->GetFirstPlayerController();
    const auto* Local=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(!Local || !FMath::IsFinite(Local->Volume) || Local->Volume<=0) return;
    const auto PCM=PopPCM(Seed);
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(PopRate);
    Wave->NumChannels=1;
    Wave->Duration=float(PCM.Num())/PopRate;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*sizeof(int16));
    auto* Falloff=NewObject<USoundAttenuation>(Wave);
    auto& A=Falloff->Attenuation;
    A.bAttenuate=true;
    A.bSpatialize=true;
    A.AttenuationShape=EAttenuationShape::Sphere;
    A.AttenuationShapeExtents=FVector(300,0,0);
    A.DistanceAlgorithm=EAttenuationDistanceModel::Linear;
    A.FalloffDistance=4850.f;
    A.NonSpatializedRadiusStart=160;
    A.NonSpatializedRadiusEnd=80;
    A.bEnableReverbSend=false;
    static TWeakObjectPtr<USoundConcurrency> Group;
    if(!Group.IsValid()){
        Group=NewObject<USoundConcurrency>();
        Group->Concurrency.MaxCount=4;
        Group->Concurrency.ResolutionRule=EMaxConcurrentResolutionRule::StopQuietest;
    }
    const float Gain=.72f*FMath::Min(1.f,Local->Volume);
    if(auto* Voice=UGameplayStatics::SpawnSoundAtLocation(World,Wave,Center,FRotator::ZeroRotator,Gain,1.f,0.f,Falloff,Group.Get()))
        Voice->StopDelayed(Wave->Duration+.05f);
#endif
}
}

#if WITH_DEV_AUTOMATION_TESTS && !UE_SERVER
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaIcePopTest,"ModArena.Audio.IcePop",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaIcePopTest::RunTest(const FString&)
{
    for(int32 Variant=0;Variant<4;++Variant){
        TArray<int16> Samples;
        ArenaIce::RenderPop(Samples,Variant);
        if(!TestEqual(TEXT("Clip length"),Samples.Num(),40800)) return false;
        TestTrue(TEXT("Zero crossings at both ends"),Samples[0]==0 && Samples.Last()==0);
        int32 Peak=0,Tail=0;
        for(int32 I=0;I<Samples.Num();++I){
            const int32 A=FMath::Abs(int32(Samples[I]));
            Peak=FMath::Max(Peak,A);
            if(I>ArenaIce::PopRate/3) Tail=FMath::Max(Tail,A);
        }
        TestTrue(TEXT("Punchy peak with headroom"),Peak>22000 && Peak<26800);
        TestTrue(TEXT("Audible falling fragments"),Tail>500 && Tail<Peak);
    }
    return true;
}
#endif
