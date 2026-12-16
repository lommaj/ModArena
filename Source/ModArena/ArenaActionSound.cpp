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

void UArenaGearPool::PresentAction(FVector From,int32 SourceId,uint8 Slot,bool Alternate)
{
    const auto* S=Cast<AArenaState>(GetOwner());
    if(!S || !S->HasAuthority() || !S->bFromLobby || S->bLobbyOpen || S->Warmup>0 || S->Winner>=0 ||
       SourceId<0 || From.ContainsNaN() || !ArenaCatalog::Rows(ArenaCatalog::Profile(S)).IsValidIndex(Slot)) return;
    // Each event identifies the committed slot. The observer may hear it
    // after a switch or respawn and should never look up current equipment.
    HearAction(From,SourceId,Slot,Alternate);
}

void UArenaGearPool::HearAction_Implementation(FVector_NetQuantize10 From,int32 SourceId,uint8 Slot,bool Alternate)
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
        ActionVoices->Concurrency.MaxCount=16;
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
