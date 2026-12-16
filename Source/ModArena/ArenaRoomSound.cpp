#include "ArenaGear.h"
#include "ArenaMode.h"
#if !UE_SERVER
#include "ArenaAmbience.h"
#include "Async/Async.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "Engine/World.h"

// One independent stream per local world. No worker has access to the world,
// a component or a sound wave. Travel may retire an unfinished generation.
struct FArenaRoomSound
{
    FString Map;
    TFuture<TArray<int16>> Pending;
    TArray<int16> PCM;
    TWeakObjectPtr<USoundWaveProcedural> Wave;
    TWeakObjectPtr<UAudioComponent> Voice;
    int32 Cursor=0;
    float Level=0;
    double RetryAt=0;
    static constexpr int32 Block=ArenaAmbience::SampleRate*ArenaAmbience::Channels/2;

    explicit FArenaRoomSound(const FString& Id):Map(Id)
    {
        if(*ArenaAmbience::Theme(Id)){
            Pending=Async(EAsyncExecution::ThreadPool,[Id](){
                TArray<int16> Samples;
                ArenaAmbience::Generate(Id,Samples);
                return Samples;
            });
        }
    }
    void Stop()
    {
        if(auto* Audio=Voice.Get()) Audio->Stop();
        Wave.Reset();
        Voice.Reset();
        Level=0;
        Cursor=0;
    }
    void Feed(USoundWaveProcedural* Stream)
    {
        // QueueAudio copies each contiguous block. Keep a generous margin
        // against hitches without continuously allocating on the audio thread.
        const int32 Bytes=Block*int32(sizeof(int16));
        if(Stream->GetAvailableAudioByteCount()>Bytes) return;
        for(int32 I=0;I<2;++I){
            Stream->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()+Cursor),Bytes);
            Cursor=(Cursor+Block)%PCM.Num();
        }
    }
    void Update(UWorld* World,float Target)
    {
        if(Pending.IsValid() && Pending.IsReady()) PCM=Pending.Get();
        if(PCM.Num()!=ArenaAmbience::Frames*ArenaAmbience::Channels || PCM.Num()%Block) return;
        auto* Audio=Voice.Get();
        auto* Stream=Wave.Get();
        if(!Audio || !Stream || !Audio->IsPlaying()){
            if(Target<=0 || World->GetRealTimeSeconds()<RetryAt) return;
            Stop();
            RetryAt=World->GetRealTimeSeconds()+1.;
            Stream=NewObject<USoundWaveProcedural>();
            Stream->SetSampleRate(ArenaAmbience::SampleRate);
            Stream->NumChannels=ArenaAmbience::Channels;
            Stream->Duration=INDEFINITELY_LOOPING_DURATION;
            Feed(Stream);
            Audio=UGameplayStatics::CreateSound2D(World,Stream,1.f,1.f,0.f,nullptr,false,true);
            if(!Audio) return;
            Audio->ComponentTags.Add(TEXT("ArenaEnvironment"));
            Voice=Audio;
            Wave=Stream;
            Level=Target;
            Audio->FadeIn(.25f,Level);
            return;
        }
        Feed(Stream);
        if(!FMath::IsNearlyEqual(Target,Level)){
            Level=Target;
            // A muted stream keeps time, so resuming cannot stack voices.
            Audio->AdjustVolume(.05f,Level);
        }
    }
};
#endif

void UArenaGearPool::UpdateRoomSound(const AArenaState& State)
{
#if !UE_SERVER
    UWorld* World=GetWorld();
    const bool Live=World && State.bFromLobby && State.Ready && !State.bLobbyOpen && State.Winner<0 &&
        World->GetNetMode()!=NM_DedicatedServer && World->AllowAudioPlayback() && !IsRunningCommandlet();
#if WITH_EDITOR
    // Dry cue isolation is a separate mixer regression.
    static const bool Dry=FParse::Param(FCommandLine::Get(),TEXT("ActionMixerProof"));
    if(Dry) return;
#endif
    if(RoomSound && (!Live || RoomSound->Map!=State.Layout)){
        RoomSound->Stop();
        RoomSound.Reset();
    }
    if(!Live) return;
    const auto* PC=World->GetFirstPlayerController();
    const auto* Local=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const float Gain=Local && FMath::IsFinite(Local->Volume)?FMath::Clamp(Local->Volume,0.f,1.f)*.55f:0.f;
    if(!RoomSound && Gain>0) RoomSound=MakeShared<FArenaRoomSound>(State.Layout);
    if(RoomSound) RoomSound->Update(World,Gain);
#endif
}

void UArenaGearPool::EndPlay(const EEndPlayReason::Type Reason)
{
#if !UE_SERVER
    if(RoomSound){
        RoomSound->Stop();
        RoomSound.Reset();
    }
#endif
    Super::EndPlay(Reason);
}
