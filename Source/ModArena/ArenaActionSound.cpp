#include "ArenaGear.h"
#include "ArenaMode.h"
#include "ArenaCatalog.h"
#include "Engine/World.h"
#if !UE_SERVER
#include "ArenaTimbre.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundWaveProcedural.h"
#endif

namespace ArenaActionAudio
{
// One multicast per pool tick. Match the mixer voice budget and never
// carry old sounds into a later tick to make room for a large visual fan.
constexpr int32 Voices=16;

static bool Append(TArray<FArenaActionCue>& Queue,FVector From,int32 SourceId,uint8 Slot,bool Alternate)
{
    if(Queue.Num()>=Voices) return false;
    auto& Cue=Queue.AddDefaulted_GetRef();
    Cue.From=From;
    Cue.SourceId=SourceId;
    Cue.Slot=Slot;
    Cue.Alternate=Alternate;
    return true;
}

static void Flush(TArray<FArenaActionCue>& Queue,bool Stop,TFunctionRef<void(const TArray<FArenaActionCue>&)> Send)
{
    if(!Queue.IsEmpty()){
        if(!Stop) Send(Queue);
        Queue.Reset();
    }
}
}

void UArenaGearPool::PresentAction(FVector From,int32 SourceId,uint8 Slot,bool Alternate)
{
    const auto* S=Cast<AArenaState>(GetOwner());
    if(!S || !S->HasAuthority() || !S->bFromLobby || S->bLobbyOpen || S->Warmup>0 || S->Winner>=0 ||
       SourceId<0 || From.ContainsNaN() || !ArenaCatalog::Rows(ArenaCatalog::Profile(S)).IsValidIndex(Slot)) return;
    // Each event identifies the committed slot. The observer may hear it
    // after a switch or respawn and should never look up current equipment.
    const ENetMode Net=S->GetNetMode();
    if(Net!=NM_DedicatedServer) HearAction(From,SourceId,Slot,Alternate);
    if(Net==NM_Standalone) return;
    if(!ArenaActionAudio::Append(PendingActions,From,SourceId,Slot,Alternate)){
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("ActionAudioProof")))
            UE_LOG(LogTemp,Display,TEXT("ACTION_DROP source=%d reason=capacity"),SourceId);
#endif
    }
}

void UArenaGearPool::FlushActionAudio(bool Stop)
{
    ArenaActionAudio::Flush(PendingActions,Stop,[this](const TArray<FArenaActionCue>& Cues){
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("ActionAudioProof")))
            UE_LOG(LogTemp,Display,TEXT("ACTION_BATCH count=%d"),Cues.Num());
#endif
        HearActions(Cues);
        GetOwner()->ForceNetUpdate();
    });
}

void UArenaGearPool::HearActions_Implementation(const TArray<FArenaActionCue>& Cues)
{
    // Listen hosts already played each cue immediately on acceptance.
    if(GetOwner()->GetNetMode()!=NM_Client) return;
    for(const auto& Cue:Cues) HearAction(Cue.From,Cue.SourceId,Cue.Slot,Cue.Alternate);
}

void UArenaGearPool::HearAction(FVector From,int32 SourceId,uint8 Slot,bool Alternate)
{
#if !UE_SERVER
    auto* World=GetWorld();
    const auto* S=Cast<AArenaState>(GetOwner());
    if(!World || !S || World->GetNetMode()==NM_DedicatedServer || S->bLobbyOpen || S->Winner>=0) return;
    const auto* PC=World->GetFirstPlayerController();
    const auto* Me=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(!Me || !Me->Scorecard() || !FMath::IsFinite(Me->Volume) || Me->Volume<=0) return;
    const auto CatalogRows=ArenaCatalog::Rows(ArenaCatalog::Profile(S));
    if(!CatalogRows.IsValidIndex(Slot)) return;
    const bool Local=SourceId==Me->Scorecard()->GetPlayerId();
    const float Gain=FMath::Min(Me->Volume,1.f)*(Local?.46f:.32f);
    const auto Samples=ArenaTimbre::Samples(CatalogRows[Slot].Action,Alternate);
    if(Samples.IsEmpty()) return;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("ActionAudioProof"))){
        UE_LOG(LogTemp,Display,TEXT("ACTION_SOUND source=%d local=%d action=%s alt=%d samples=%d"),
            SourceId,int32(Local),CatalogRows[Slot].Action,int32(Alternate),Samples.Num());
    }
    if(auto* Mode=World->GetAuthGameMode<AArenaMode>(); Mode && FParse::Param(FCommandLine::Get(),TEXT("CueReview"))){
        const float Distance=FVector::Distance(Me->GetActorLocation(),From);
        const float Level=Local?1.f:FMath::Clamp((4000.f-Distance)/3750.f,0.f,1.f);
        Mode->MixReviewSamples(Samples,Gain*Level);
    }
#endif
    if(!World->AllowAudioPlayback()) return;
    if(!Local && !ActionFalloff){
        ActionFalloff=NewObject<USoundAttenuation>(this);
        auto& A=ActionFalloff->Attenuation;
        A.bAttenuate=true;
        A.bSpatialize=true;
        A.AttenuationShape=EAttenuationShape::Sphere;
        A.AttenuationShapeExtents=FVector(250,0,0);
        A.DistanceAlgorithm=EAttenuationDistanceModel::Linear;
        A.FalloffDistance=3750;
        A.NonSpatializedRadiusStart=140;
        A.NonSpatializedRadiusEnd=45;
        A.bEnableReverbSend=false;
        A.bEnableOcclusion=false;
    }
    if(!ActionVoices){
        ActionVoices=NewObject<USoundConcurrency>(this);
        ActionVoices->Concurrency.MaxCount=ArenaActionAudio::Voices;
        ActionVoices->Concurrency.ResolutionRule=EMaxConcurrentResolutionRule::StopQuietest;
    }

    // QueueAudio consumes a copy. Voices need independent cursors even for
    // two overlapping uses of the same cached sound.
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(ArenaTimbre::SampleRate);
    Wave->NumChannels=1;
    Wave->Duration=float(Samples.Num())/ArenaTimbre::SampleRate;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    UAudioComponent* Audio=Local?
        UGameplayStatics::SpawnSound2D(World,Wave,Gain,1.f,0.f,ActionVoices):
        UGameplayStatics::SpawnSoundAtLocation(World,Wave,From,FRotator::ZeroRotator,Gain,1.f,0.f,ActionFalloff,ActionVoices);
    if(Audio) Audio->StopDelayed(Wave->Duration+.05f);
#endif
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaActionBatchTest,"ModArena.Gear.ActionBatch",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaActionBatchTest::RunTest(const FString&)
{
    using namespace ArenaActionAudio;
    TArray<FArenaActionCue> Queue;
    int32 Sends=0;
    auto Capture=[&](const TArray<FArenaActionCue>& Cues){
        ++Sends;
        TestEqual(TEXT("One bounded batch"),Cues.Num(),Voices);
        for(int32 I=0;I<Cues.Num();++I){
            const auto& Cue=Cues[I];
            TestTrue(TEXT("Preserves order, source, location and selected articulation"),
                Cue.From.Equals(FVector(3*I,-I,72)) && Cue.SourceId==256+I &&
                Cue.Slot==I%9 && Cue.Alternate==bool(I%2));
        }
    };
    for(int32 I=0;I<Voices+3;++I){
        const bool Added=Append(Queue,FVector(3*I,-I,72),256+I,uint8(I%9),bool(I%2));
        TestTrue(TEXT("Only excess cues are discarded"),Added==(I<Voices));
    }
    Flush(Queue,false,Capture);
    Flush(Queue,false,Capture);
    TestEqual(TEXT("No second multicast or overflow backlog"),Sends,1);
    TestTrue(TEXT("Next tick takes new cues"),Append(Queue,FVector::ZeroVector,301,1,false));
    Flush(Queue,true,Capture);
    Flush(Queue,false,Capture);
    TestTrue(TEXT("Stop cancels without replay"),Queue.IsEmpty() && Sends==1);
    return true;
}
#endif
