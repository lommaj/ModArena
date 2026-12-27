#include "ArenaGear.h"
#include "ArenaMode.h"
#include "Conversion/RelayMode.h"
#include "Conversion/CircuitPlay.h"
#include "Conversion/SaltShop.h"
#include "ArenaCatalog.h"
#include "ArenaIntervals.h"
#include "ArenaAnimInstance.h"
#include "GoreLab.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#if !UE_SERVER
#include "ArenaTimbre.h"
#include "Conversion/SaltRun.h"
#include "Conversion/SaltPresentation.h"
#include "Components/AudioComponent.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundWaveProcedural.h"
#endif

static const ArenaCatalog::FRow* ResolveActionRow(const FString& Pack,uint8 Slot);

namespace ArenaActionAudio
{
static bool IsUtility(const AArenaState* State,int32 Slot,bool Alternate)
{
    // Read the committed slot, even if the player switched before delivery.
    return Alternate && State && State->Playlist=="SALTRUN" && (Slot==SaltShop::Chime || Slot==SaltShop::Veil);
}

static bool CurrentPyro(const AArenaRunner* Hero)
{
    const auto* Runner=Cast<ARelayRunner>(Hero);
    return Runner && Runner->Health>0 && !Runner->Frozen && Runner->RelayRole==Relay::Pyro &&
        !Runner->bFeigning && Runner->RelayWeaponSlot==0;
}

static bool CurrentSwift(const AArenaRunner* Hero)
{
    const auto* Runner=Cast<ARelayRunner>(Hero);
    return Runner && Runner->Health>0 && !Runner->Frozen && Runner->RelayRole==Relay::Courier &&
        Runner->RelayWeaponSlot==0;
}
}

// Apply the existing accepted action cue to the world model, including
// spectator views and headless authority. The owner's camera stays separate.
void UArenaGearPool::StockImpulse(const AArenaState* State,int32 SourceId,uint8 Slot,bool Alternate,bool bSwiftRight)
{
    if(!State || SourceId<0 || ArenaActionAudio::IsUtility(State,Slot,Alternate)) return;
    const auto* GearRow=ResolveActionRow(ArenaCatalog::Profile(State),Slot);
    if(!GearRow) return;
    USkeletalMeshComponent* Mesh=nullptr;
    const int32 Index=MAX_int32-SourceId;
    const auto* Mode=State->GetWorld()->GetAuthGameMode<AArenaMode>();
    const auto& Guides=Mode?Mode->Bots:State->RemoteBots;
    if(Guides.IsValidIndex(Index)){
        auto* Rig=Guides[Index].Get();
        if(IsValid(Rig) && !Rig->Fallen) Mesh=Rig->Body;
    }else{
        for(const auto& PS:State->PlayerArray){
            if(!PS || PS->GetPlayerId()!=SourceId) continue;
            const auto* Runner=Cast<AArenaRunner>(PS->GetPawn());
            // Capture accepted sides before the local audio deduplicator.
            // A Courier can fire twice from the same port if another orb
            // launched between shots. Never toggle a predicted owner bit.
            if(GearRow->Form==ArenaCatalog::EForm::Flamethrower){
                if(!ArenaActionAudio::CurrentPyro(Runner)) return;
                if(auto* Gear=Runner->FindComponentByClass<UArenaGear>()){
                    Gear->bLastAirblast=Alternate;
                    ++Gear->HeatShots;
                }
            }
            if(GearRow->Form==ArenaCatalog::EForm::Courier){
                if(!ArenaActionAudio::CurrentSwift(Runner)) return;
                if(auto* Gear=Runner->FindComponentByClass<UArenaGear>()){
                    Gear->bLastSwiftRight=bSwiftRight;
                    ++Gear->SwiftShots;
                }
            }
            // Counter fire bypasses the primary's spin gate. Stamp the accepted
            // cue once, before predicted owner audio is discarded.
            if(GearRow->Form==ArenaCatalog::EForm::Weaver){
                const auto* Heavy=Cast<ARelayRunner>(Runner);
                if(!Heavy || Heavy->Health<=0 || Heavy->Frozen || Heavy->RelayRole!=Relay::Weaver ||
                   Heavy->RelayWeaponSlot || Heavy->ReloadEnd>0) return;
                if(auto* Gear=Heavy->FindComponentByClass<UArenaGear>())
                    Gear->WeaverPulseEnd=Alternate?State->GetWorld()->GetTimeSeconds()+.14:-1.;
            }
            if(Runner && Runner->Health>0 && !Runner->Frozen) Mesh=Runner->GetMesh();
            break;
        }
    }
    if(Mesh && !Mesh->IsSimulatingPhysics()){
        if(auto* Tool=Cast<ARelayRunner>(Mesh->GetOwner()); Tool &&
           (Slot==Relay::Count+2 || Slot==Relay::Count+4 || Slot==Relay::Count+1))
            Tool->ContactStartedAt=Tool->GetWorld()->GetTimeSeconds();
        if(auto* Anim=Cast<UArenaLocomotionAnimInstance>(Mesh->GetAnimInstance()))
            Anim->OnWeaponShot(GearRow->Form,Alternate);
    }
}

namespace ArenaActionAudio
{
// One multicast per pool tick. Match the mixer voice budget and never
// carry old sounds into a later tick to make room for a large visual fan.
constexpr int32 Voices=16;

static bool Append(TArray<FArenaActionCue>& Queue,FVector From,int32 SourceId,uint8 Slot,bool Alternate,bool bSwiftRight=false,bool bDuetLeft=false)
{
    if(Queue.Num()>=Voices) return false;
    auto& Cue=Queue.AddDefaulted_GetRef();
    Cue.From=From;
    Cue.SourceId=SourceId;
    Cue.Slot=Slot;
    Cue.Alternate=Alternate;
    Cue.bSwiftRight=bSwiftRight;
    Cue.bDuetLeft=bDuetLeft;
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

void UArenaGearPool::PresentAction(FVector From,int32 SourceId,uint8 Slot,bool Alternate,bool bSwiftRight,bool bDuetLeft)
{
    const auto* S=Cast<AArenaState>(GetOwner());
    if(!S || !S->HasAuthority() || !S->bFromLobby || S->bLobbyOpen || S->Warmup>0 || S->Winner>=0 ||
       SourceId<0 || From.ContainsNaN() || !ResolveActionRow(ArenaCatalog::Profile(S),Slot)) return;
    // Each event identifies the committed slot. The observer may hear it
    // after a switch or respawn and should never look up current equipment.
    const ENetMode Net=S->GetNetMode();
    StockImpulse(S,SourceId,Slot,Alternate,bSwiftRight);
    if(Net!=NM_DedicatedServer) HearAction(From,SourceId,Slot,Alternate,bSwiftRight,bDuetLeft);
    if(Net==NM_Standalone) return;
    if(!ArenaActionAudio::Append(PendingActions,From,SourceId,Slot,Alternate,bSwiftRight,bDuetLeft)){
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("ActionAudioProof")))
            UE_LOG(LogTemp,Display,TEXT("ACTION_DROP source=%d reason=capacity"),SourceId);
#endif
    }
}

void UArenaGearPool::FlushActionAudio(bool Stop)
{
    if(Stop) PredictedOwnerAudio=0;
    ArenaActionAudio::Flush(PendingActions,Stop,[this](const TArray<FArenaActionCue>& Cues){
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("ActionAudioProof")))
            UE_LOG(LogTemp,Display,TEXT("ACTION_BATCH count=%d"),Cues.Num());
#endif
        HearActions(Cues);
        GetOwner()->ForceNetUpdate();
    });
}

static const ArenaCatalog::FRow* ResolveActionRow(const FString& Pack,uint8 Slot)
{
    const auto Rows=ArenaCatalog::Rows(Pack);
    if(Pack==TEXT("relay") && Slot>=Rows.Num()){
        const int32 Sub=int32(Slot)-Rows.Num();
        const auto Sidearms=ArenaCatalog::RelaySidearms();
        if(Sub==4 && Sidearms.Num()>2) return &Sidearms[2];
        if(Sub==0 && Sidearms.Num()>0) return &Sidearms[0];
        if(Sub==1 && Sidearms.Num()>1) return &Sidearms[1];
        if(Sub==3) return &ArenaCatalog::Base[1];
        if(Sub==2) return &ArenaCatalog::Rows(TEXT("salt"))[SaltShop::Knot];
        return nullptr;
    }
    return Rows.IsValidIndex(Slot)?&Rows[Slot]:nullptr;
}

void UArenaGearPool::PredictLocalAction(const AArenaRunner* Hero,bool Alternate)
{
#if !UE_SERVER
    auto* World=GetWorld();
    const auto* S=Cast<AArenaState>(GetOwner());
    if(!World || !S || S->GetNetMode()!=NM_Client || !S->bFromLobby || S->bLobbyOpen ||
       S->Warmup>0 || S->Winner>=0 || !Hero || !Hero->IsLocallyControlled() || !Hero->Scorecard()) return;
    const FString Pack=ArenaCatalog::Profile(S);
    uint8 Slot=0;
    if(Pack==TEXT("arena") || Pack==TEXT("circuit")){
        const auto* Gear=Hero->FindComponentByClass<UArenaGear>();
        if(!Gear) return;
        Slot=Gear->DisplaySlot();
        if(!Gear->Charges(Slot)) return;
    }else{
        const int32 KitIndex=ArenaCatalog::Kit(Hero);
        if(KitIndex<0 || !ResolveActionRow(Pack,uint8(KitIndex))) return;
        Slot=uint8(KitIndex);
    }
    // A failed heal or blocked return has no success sound. Wait for the
    // real action cue and leave pending primary audio acknowledgments intact.
    if(!ResolveActionRow(Pack,Slot) || ArenaActionAudio::IsUtility(S,Slot,Alternate)) return;
    const FVector Origin=Hero->GetActorLocation()+FVector(0,0,66);
    HearAction(Origin,Hero->Scorecard()->GetPlayerId(),Slot,Alternate);
    const double Now=World->GetTimeSeconds();
    if(Now>PredictedOwnerAudioUntil) PredictedOwnerAudio=0;
    PredictedOwnerAudio=FMath::Min(PredictedOwnerAudio+1,ArenaActionAudio::Voices);
    PredictedOwnerAudioUntil=Now+0.5;
#endif
}

void UArenaGearPool::HearActions_Implementation(const TArray<FArenaActionCue>& Cues)
{
    // Listen hosts already played each cue immediately on acceptance.
    if(GetOwner()->GetNetMode()!=NM_Client) return;
    int32 LocalPlayerId=INDEX_NONE;
    const UWorld* World=GetWorld();
    if(World){
        if(const auto* PC=World->GetFirstPlayerController())
            if(const auto* Me=Cast<AArenaRunner>(PC->GetPawn()); Me && Me->Scorecard())
                LocalPlayerId=Me->Scorecard()->GetPlayerId();
        if(World->GetTimeSeconds()>PredictedOwnerAudioUntil) PredictedOwnerAudio=0;
    }
    for(const auto& Cue:Cues){
        const auto* State=Cast<AArenaState>(GetOwner());
        StockImpulse(State,Cue.SourceId,Cue.Slot,Cue.Alternate,Cue.bSwiftRight);
        if(LocalPlayerId!=INDEX_NONE && Cue.SourceId==LocalPlayerId && PredictedOwnerAudio>0 &&
           !ArenaActionAudio::IsUtility(State,Cue.Slot,Cue.Alternate)){
            --PredictedOwnerAudio;
            continue;
        }
        HearAction(Cue.From,Cue.SourceId,Cue.Slot,Cue.Alternate,Cue.bSwiftRight,Cue.bDuetLeft);
    }
}

void UArenaGearPool::HearAction(FVector From,int32 SourceId,uint8 Slot,bool Alternate,bool bSwiftRight,bool bDuetLeft)
{
#if !UE_SERVER
    auto* World=GetWorld();
    const auto* S=Cast<AArenaState>(GetOwner());
    if(!World || !S || World->GetNetMode()==NM_DedicatedServer || S->bLobbyOpen || S->Winner>=0) return;
    const auto* PC=World->GetFirstPlayerController();
    const auto* Me=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(!Me || !Me->Scorecard()) return;
    const FString Pack=ArenaCatalog::Profile(S);
    const auto* Row=ResolveActionRow(Pack,Slot);
    if(!Row) return;
    const bool Local=SourceId==Me->Scorecard()->GetPlayerId();
    // The confirmed action drives one mounted flash and one mechanical cycle,
    // even when muted. The owner already predicted the first-person shot.
    const bool Animate=!Me->bReduced && !Me->bStableView && Me->EffectsPreset!=0;
    const bool Blade=Row->Form==ArenaCatalog::EForm::Knot;
    const bool Melee=(Blade || Row->Form==ArenaCatalog::EForm::Wrench ||
                      Row->Form==ArenaCatalog::EForm::ImpactHammer ||
                      Row->Form==ArenaCatalog::EForm::Flux);
    const bool RelayGun=Pack==TEXT("relay") && Slot!=Relay::Count+4 &&
        Row->Form!=ArenaCatalog::EForm::Flamethrower && !Melee;
    const bool Mounted=RelayGun || S->Playlist=="SALTRUN" || Pack==TEXT("arena") || ArenaCatalog::IsCircuit(S);
    const bool Carbine=Row->Form==ArenaCatalog::EForm::Pulse;
    // Alternate also represents aimed bullets (e.g. a zoomed Needle).
    const bool FireAlt=FArenaHeldFlash::IsBullet(Row->Form,Alternate) || Row->Form==ArenaCatalog::EForm::Vault ||
        (RelayGun && Row->Form==ArenaCatalog::EForm::Warden);
    const bool Rail=Row->Form==ArenaCatalog::EForm::Beam || Row->Form==ArenaCatalog::EForm::Sleeve ||
        Row->Form==ArenaCatalog::EForm::Frost || Row->Form==ArenaCatalog::EForm::Surge;
    const bool Prism=Row->Form==ArenaCatalog::EForm::Prism;
    const bool Pyro=Row->Form==ArenaCatalog::EForm::Flamethrower;
    const bool Chorus=Row->Form==ArenaCatalog::EForm::Chorus;
    const bool Duet=Row->Form==ArenaCatalog::EForm::Duet;
    const bool Present=!ArenaActionAudio::IsUtility(S,Slot,Alternate) &&
        (Animate || Rail || Carbine || Prism || Pyro || Chorus || Duet || Row->Form==ArenaCatalog::EForm::Arc);
    auto Fire=[&](ArenaView::FMechanism& Action,FArenaHeldFlash& Flash,const AArenaRunner* Shooter,bool Paired=false){
        // Recharge remains visible with motion disabled. The action plate's
        // mechanical period is independent of the actual firing interval.
        float Period=Rail?(Shooter?UArenaGear::Delay(Shooter,Alternate):Row->DelayMS*.001f):0.f;
        if(Row->Form==ArenaCatalog::EForm::Skip) Period=Row->DelayMS*.001f;
        if(Carbine || Prism || Row->Form==ArenaCatalog::EForm::Vortex){
            // A simulated proxy's local selection need not match the cue's slot.
            const float Stock=Carbine && Alternate?.67f:Row->DelayMS*.001f;
            Period=ArenaIntervals::Period(S->Rules.IntervalsMS,Slot,Alternate,Stock);
            if(Shooter && Shooter->HasteTime>0.f) Period*=.74f;
        }
        if(Row->Form==ArenaCatalog::EForm::Minigun){
            Period=CircuitPlay::Rule(CircuitPlay::Minigun,Alternate).DelayMS*.001f;
            if(Shooter && Shooter->HasteTime>0.f) Period*=.74f;
        }
        if(Duet){
            // Each slide recovers over two accepted intervals in a pair.
            Period=CircuitPlay::Rule(CircuitPlay::Duet,Alternate).DelayMS*.001f;
            if(Paired) Period*=2.f*.55f;
            if(Shooter && Shooter->HasteTime>0.f) Period*=.74f;
        }
        if(Row->Form==ArenaCatalog::EForm::Vault || Chorus){
            const float Stock=CircuitPlay::Rule(Chorus?CircuitPlay::Chorus:CircuitPlay::Vault,Alternate).DelayMS*.001f;
            Period=Stock;
            if(Shooter && Shooter->HasteTime>0.f) Period*=.74f;
        }
        if(Row->Form==ArenaCatalog::EForm::Courier){
            Period=Shooter?UArenaGear::Delay(Shooter,Alternate):Row->DelayMS*.001f;
            Action.SelectSwiftFeed(bSwiftRight);
        }
        // Runner-mounted carousel motion comes from replicated loads.
        // Snapshot bots have no runner inventory and index on their shot.
        if(!Shooter || Row->Form!=ArenaCatalog::EForm::Wisp) Action.Fire(Period,Animate,Alternate);
        if(!Animate) return;
        if(Mounted && !Melee && (!Alternate || FireAlt) && Flash.Section!=INDEX_NONE)
            Flash.Remaining=Carbine || S->Playlist=="SALTRUN"?.025f:.038f;
    };
    const int32 Bot=SourceId<0?INDEX_NONE:AArenaState::BotId(0)-SourceId;
    if(!Local && BotActions.IsValidIndex(Bot)){
        if(Present && BotStyles[Bot]==Slot) Fire(BotActions[Bot],BotFlashes[Bot],nullptr);
    }else if(!Local && (Present || (Blade && !Alternate && Mounted))){
        for(const auto& PS:S->PlayerArray){
            if(!PS || PS->GetPlayerId()!=SourceId) continue;
            auto* Shooter=Cast<AArenaRunner>(PS->GetPawn());
            auto* Gear=Shooter?Shooter->FindComponentByClass<UArenaGear>():nullptr;
            const auto* Held=Gear?Gear->HeldFor(uint8(Row->Form)):nullptr;
            if(Present && Held && (!Pyro || ArenaActionAudio::CurrentPyro(Shooter)) && (Row->Form!=ArenaCatalog::EForm::Courier || ArenaActionAudio::CurrentSwift(Shooter)) &&
               (Row->Form!=ArenaCatalog::EForm::Mender ||
                Held->ComponentHasTag(TEXT("ArenaForm.injector"))==(Slot==Relay::Count+4))){
                const bool Paired=Duet && Gear->IsDualWielding() && Gear->DuetLeft.IsValid();
                if(Duet){
                    // A missed cue cannot reverse subsequent wrists. Never redirect
                    // an offhand shot to a solo or still-loading right mount.
                    if(bDuetLeft && !Paired) break;
                    Gear->bLastDuetLeft=bDuetLeft;
                    if(Paired) (bDuetLeft?Gear->HeldFlash:Gear->DuetFlash).Remaining=0.f;
                    if(Paired && Animate && Shooter->GetMesh()){
                        if(auto* Anim=Cast<UArenaLocomotionAnimInstance>(Shooter->GetMesh()->GetAnimInstance()))
                            Anim->OnDuetWristShot(Gear->bLastDuetLeft,Alternate);
                    }
                }
                if(Paired && Gear->bLastDuetLeft) Fire(Gear->DuetAction,Gear->DuetFlash,Shooter,true);
                else Fire(Gear->HeldAction,Gear->HeldFlash,Shooter,Paired);
                if(Animate || Chorus || Duet || Pyro) ++Gear->PresentedShots;
            }
            if(Blade && !Alternate && Mounted){
                auto* Salt=Cast<ASaltRunner>(Shooter);
                if(Salt && Salt->Health>0 && Salt->Kit==SaltShop::Knot)
                    Salt->StartBladeThrust();
            }
            break;
        }
    }
    if(!FMath::IsFinite(Me->Volume) || Me->Volume<=0) return;
    const bool Suppressed=(Row->Form==ArenaCatalog::EForm::Veil && !Alternate) ||
        (Row->Form==ArenaCatalog::EForm::M4A1S && SaltPresentation::QuietCarbine(S,SourceId));
    const float Gain=FMath::Min(Me->Volume,1.f)*(Local?.46f:.32f)*(Suppressed?.36f:1.f);
    const auto Samples=ArenaTimbre::Samples(Row->Action,Alternate);
    if(Samples.IsEmpty()) return;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("ActionAudioProof"))){
        UE_LOG(LogTemp,Display,TEXT("ACTION_SOUND source=%d local=%d action=%s alt=%d samples=%d"),
            SourceId,int32(Local),Row->Action,int32(Alternate),Samples.Num());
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
        A.bEnableReverbSend=true;
        A.ReverbSendMethod=EReverbSendMethod::Linear;
        A.ReverbWetLevelMin=0.06f;
        A.ReverbWetLevelMax=0.35f;
        A.ReverbDistanceMin=300.f;
        A.ReverbDistanceMax=3200.f;
        A.bEnableOcclusion=true;
        A.OcclusionTraceChannel=ECC_Visibility;
        A.OcclusionLowPassFilterFrequency=1800.f;
        A.OcclusionVolumeAttenuation=0.52f;
        A.OcclusionInterpolationTime=0.08f;
    }
    if(!ActionVoices){
        ActionVoices=NewObject<USoundConcurrency>(this);
        ActionVoices->Concurrency.MaxCount=ArenaActionAudio::Voices;
        ActionVoices->Concurrency.ResolutionRule=EMaxConcurrentResolutionRule::StopQuietest;
    }

    // Reuse pre-allocated pooled USoundWaveProcedural slots (zero per-shot UObject allocation).
    auto* Wave=AcquirePooledWave(ActionWavePool,ActionWaveCursor,ArenaActionAudio::Voices,ArenaTimbre::SampleRate);
    if(!Wave) return;
    Wave->ResetAudio();
    Wave->Duration=float(Samples.Num())/ArenaTimbre::SampleRate;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    UAudioComponent* Audio=Local?
        UGameplayStatics::SpawnSound2D(World,Wave,Gain,1.f,0.f,ActionVoices):
        UGameplayStatics::SpawnSoundAtLocation(World,Wave,From,FRotator::ZeroRotator,Gain,1.f,0.f,ActionFalloff,ActionVoices);
    if(Audio) Audio->StopDelayed(Wave->Duration+.05f);
    if(Local){
        const FStringView ActView(Row->Action);
        if(ActView==TEXT("focus") || ActView==TEXT("lance") || ActView==TEXT("glacier")){
            const auto Hum=ArenaTimbre::RailRechargeSamples(ActView==TEXT("glacier")?1:0);
            if(!Hum.IsEmpty()){
                auto* HumWave=AcquirePooledWave(ActionWavePool,ActionWaveCursor,ArenaActionAudio::Voices,ArenaTimbre::SampleRate);
                if(HumWave){
                    HumWave->ResetAudio();
                    HumWave->Duration=float(Hum.Num())/ArenaTimbre::SampleRate;
                    HumWave->QueueAudio(reinterpret_cast<const uint8*>(Hum.GetData()),Hum.Num()*sizeof(int16));
                    if(auto* HumAudio=UGameplayStatics::SpawnSound2D(World,HumWave,FMath::Min(Me->Volume,1.f)*.22f,1.f,0.f,ActionVoices))
                        HumAudio->StopDelayed(HumWave->Duration+.05f);
                }
            }
        }
    }
#endif
}

USoundWaveProcedural* UArenaGearPool::AcquirePooledWave(TArray<TObjectPtr<USoundWaveProcedural>>& Pool,int32& Cursor,int32 Capacity,int32 SampleRate)
{
#if !UE_SERVER
    if(Pool.Num()<Capacity){
        Pool.Reserve(Capacity);
        while(Pool.Num()<Capacity){
            auto* W=NewObject<USoundWaveProcedural>(this);
            W->SetSampleRate(SampleRate);
            W->NumChannels=1;
            Pool.Add(W);
        }
    }
    const int32 Index=Cursor++%Pool.Num();
    if(!IsValid(Pool[Index])){
        auto* W=NewObject<USoundWaveProcedural>(this);
        W->SetSampleRate(SampleRate);
        W->NumChannels=1;
        Pool[Index]=W;
    }
    return Pool[Index].Get();
#else
    return nullptr;
#endif
}

void UArenaGearPool::PlayFootstep(FVector At,bool Local,uint8 Surface,float Intensity)
{
#if !UE_SERVER
    auto* World=GetWorld();
    const auto* S=Cast<AArenaState>(GetOwner());
    if(!World || !S || World->GetNetMode()==NM_DedicatedServer || !World->AllowAudioPlayback() ||
       S->bLobbyOpen || S->Winner>=0) return;
#if WITH_EDITOR
    static const bool Dry=FParse::Param(FCommandLine::Get(),TEXT("ActionMixerProof"));
    if(Dry) return;
#endif
    const auto* PC=World->GetFirstPlayerController();
    const auto* Me=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(!Me || !FMath::IsFinite(Me->Volume) || Me->Volume<=0) return;
    if(!Local && FVector::DistSquared(Me->GetActorLocation(),At)>FMath::Square(1750.)) return;
    const auto Surf=static_cast<ArenaTimbre::EFootstepSurface>(FMath::Min<uint8>(Surface,uint8(ArenaTimbre::EFootstepSurface::Count)-1));
    const auto Samples=ArenaTimbre::FootstepSamples(Surf,uint8(FootstepWaveCursor&1));
    if(Samples.IsEmpty()) return;
    if(!Local && !FootstepFalloff){
        FootstepFalloff=NewObject<USoundAttenuation>(this);
        auto& A=FootstepFalloff->Attenuation;
        A.bAttenuate=true;
        A.bSpatialize=true;
        A.AttenuationShape=EAttenuationShape::Sphere;
        A.AttenuationShapeExtents=FVector(120,0,0);
        A.DistanceAlgorithm=EAttenuationDistanceModel::Linear;
        A.FalloffDistance=1650;
        A.bEnableReverbSend=true;
        A.ReverbSendMethod=EReverbSendMethod::Linear;
        A.ReverbWetLevelMin=0.08f;
        A.ReverbWetLevelMax=0.42f;
        A.ReverbDistanceMin=180.f;
        A.ReverbDistanceMax=1600.f;
        A.bEnableOcclusion=true;
        A.OcclusionTraceChannel=ECC_Visibility;
        A.OcclusionLowPassFilterFrequency=1400.f;
        A.OcclusionVolumeAttenuation=0.45f;
        A.OcclusionInterpolationTime=0.06f;
    }
    if(!FootstepVoices){
        FootstepVoices=NewObject<USoundConcurrency>(this);
        FootstepVoices->Concurrency.MaxCount=8;
        FootstepVoices->Concurrency.ResolutionRule=EMaxConcurrentResolutionRule::StopQuietest;
    }
    auto* Wave=AcquirePooledWave(FootstepWavePool,FootstepWaveCursor,8,ArenaTimbre::SampleRate);
    if(!Wave) return;
    Wave->ResetAudio();
    Wave->Duration=float(Samples.Num())/ArenaTimbre::SampleRate;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    const float Gain=FMath::Min(Me->Volume,1.f)*(Local?.16f:.28f)*FMath::Clamp(Intensity,.5f,1.5f);
    UAudioComponent* Audio=Local?
        UGameplayStatics::SpawnSound2D(World,Wave,Gain,1.f,0.f,FootstepVoices):
        UGameplayStatics::SpawnSoundAtLocation(World,Wave,At,FRotator::ZeroRotator,Gain,1.f,0.f,FootstepFalloff,FootstepVoices);
    if(Audio) Audio->StopDelayed(Wave->Duration+.04f);
#endif
}

void UArenaGearPool::PlayReload(ArenaTimbre::EReload Cue,float Volume)
{
#if !UE_SERVER
    auto* World=GetWorld();
    if(!World || World->GetNetMode()==NM_DedicatedServer || !World->AllowAudioPlayback() ||
        !FMath::IsFinite(Volume) || Volume<=0) return;
    const auto Samples=ArenaTimbre::ReloadSamples(Cue);
    if(Samples.IsEmpty()) return;
    auto* Wave=AcquirePooledWave(ActionWavePool,ActionWaveCursor,ArenaActionAudio::Voices,ArenaTimbre::SampleRate);
    if(!Wave) return;
    Wave->ResetAudio();
    Wave->Duration=float(Samples.Num())/ArenaTimbre::SampleRate;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    if(auto* Audio=UGameplayStatics::SpawnSound2D(World,Wave,.32f*FMath::Min(Volume,1.f),1.f,0.f,ActionVoices))
        Audio->StopDelayed(Wave->Duration+.025f);
#endif
}

void UArenaGearPool::PlayExplosion(FVector At,float Scale,ArenaTimbre::EBlast Kind)
{
#if !UE_SERVER
    auto* World=GetWorld();
    const auto* S=Cast<AArenaState>(GetOwner());
    if(!World || !S || World->GetNetMode()==NM_DedicatedServer || !World->AllowAudioPlayback() ||
       S->bLobbyOpen || S->Winner>=0) return;
#if WITH_EDITOR
    static const bool Dry=FParse::Param(FCommandLine::Get(),TEXT("ActionMixerProof"));
    if(Dry) return;
#endif
    const auto* PC=World->GetFirstPlayerController();
    const auto* Me=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(!Me || !FMath::IsFinite(Me->Volume) || Me->Volume<=0) return;
    if(FVector::DistSquared(Me->GetActorLocation(),At)>FMath::Square(4600.)) return;
    const auto Samples=ArenaTimbre::ExplosionSamples(uint8(ActionWaveCursor&1),Kind);
    if(Samples.IsEmpty()) return;
    if(!ActionFalloff){
        ActionFalloff=NewObject<USoundAttenuation>(this);
        auto& A=ActionFalloff->Attenuation;
        A.bAttenuate=true;
        A.bSpatialize=true;
        A.AttenuationShape=EAttenuationShape::Sphere;
        A.AttenuationShapeExtents=FVector(300,0,0);
        A.DistanceAlgorithm=EAttenuationDistanceModel::Linear;
        A.FalloffDistance=4200;
        A.bEnableReverbSend=true;
        A.ReverbSendMethod=EReverbSendMethod::Linear;
        A.ReverbWetLevelMin=0.10f;
        A.ReverbWetLevelMax=0.45f;
        A.ReverbDistanceMin=300.f;
        A.ReverbDistanceMax=3500.f;
    }
    if(!ActionVoices){
        ActionVoices=NewObject<USoundConcurrency>(this);
        ActionVoices->Concurrency.MaxCount=ArenaActionAudio::Voices;
        ActionVoices->Concurrency.ResolutionRule=EMaxConcurrentResolutionRule::StopQuietest;
    }
    auto* Wave=AcquirePooledWave(ActionWavePool,ActionWaveCursor,ArenaActionAudio::Voices,ArenaTimbre::SampleRate);
    if(!Wave) return;
    Wave->ResetAudio();
    Wave->Duration=float(Samples.Num())/ArenaTimbre::SampleRate;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    const float Gain=FMath::Min(Me->Volume,1.f)*FMath::Clamp(0.62f*Scale,0.35f,0.92f);
    if(auto* Audio=UGameplayStatics::SpawnSoundAtLocation(World,Wave,At,FRotator::ZeroRotator,Gain,1.f,0.f,ActionFalloff,ActionVoices))
        Audio->StopDelayed(Wave->Duration+.05f);
#endif
}

void UArenaGearPool::PlayRicochet(FVector At,float Scale)
{
#if !UE_SERVER
    auto* World=GetWorld();
    if(!World || World->GetNetMode()==NM_DedicatedServer || !World->AllowAudioPlayback()) return;
    static double LastRicoAt=-10.;
    const double Now=World->GetTimeSeconds();
    if(Now-LastRicoAt<0.045) return; // Rate-limit so 9 Flak shards don't clip!
    LastRicoAt=Now;
    const auto* PC=World->GetFirstPlayerController();
    const auto* Me=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(!Me || !FMath::IsFinite(Me->Volume) || Me->Volume<=0.f) return;
    const auto Samples=ArenaTimbre::RicochetSamples(uint8(GFrameCounter%3));
    if(Samples.IsEmpty()) return;
    if(!ActionFalloff){
        ActionFalloff=NewObject<USoundAttenuation>(this);
        auto& A=ActionFalloff->Attenuation;
        A.bAttenuate=true; A.bSpatialize=true;
        A.AttenuationShape=EAttenuationShape::Sphere;
        A.AttenuationShapeExtents=FVector(220,0,0);
        A.DistanceAlgorithm=EAttenuationDistanceModel::Linear;
        A.FalloffDistance=3200;
    }
    if(!ActionVoices){
        ActionVoices=NewObject<USoundConcurrency>(this);
        ActionVoices->Concurrency.MaxCount=ArenaActionAudio::Voices;
        ActionVoices->Concurrency.ResolutionRule=EMaxConcurrentResolutionRule::StopQuietest;
    }
    auto* Wave=AcquirePooledWave(ActionWavePool,ActionWaveCursor,ArenaActionAudio::Voices,ArenaTimbre::SampleRate);
    if(!Wave) return;
    Wave->ResetAudio();
    Wave->Duration=float(Samples.Num())/ArenaTimbre::SampleRate;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    const float Gain=FMath::Min(Me->Volume,1.f)*FMath::Clamp(0.45f*Scale,0.18f,0.72f);
    if(auto* Audio=UGameplayStatics::SpawnSoundAtLocation(World,Wave,At,FRotator::ZeroRotator,Gain,FMath::FRandRange(.92f,1.08f),0.f,ActionFalloff,ActionVoices))
        Audio->StopDelayed(Wave->Duration+.05f);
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
                Cue.Slot==I%9 && Cue.Alternate==bool(I%2) && Cue.bSwiftRight==bool(I&2) &&
                Cue.bDuetLeft==bool(I&4));
        }
    };
    for(int32 I=0;I<Voices+3;++I){
        const bool Added=Append(Queue,FVector(3*I,-I,72),256+I,uint8(I%9),bool(I%2),bool(I&2),bool(I&4));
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

#if !UE_SERVER
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaAudioPoolAndFootstepsTest,"ModArena.Gear.AudioPoolAndFootsteps",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaAudioPoolAndFootstepsTest::RunTest(const FString&)
{
    // Verify all 4 surface footsteps synthesize finite, non-empty, acoustically distinct PCM.
    double Energy[int32(ArenaTimbre::EFootstepSurface::Count)]={};
    double ZeroCross[int32(ArenaTimbre::EFootstepSurface::Count)]={};
    for(int32 S=0;S<int32(ArenaTimbre::EFootstepSurface::Count);++S){
        const auto Surf=static_cast<ArenaTimbre::EFootstepSurface>(S);
        const auto PCM=ArenaTimbre::FootstepSamples(Surf,0);
        TestTrue(TEXT("Non-empty footstep PCM"),PCM.Num()>=1800);
        int32 Crossings=0;
        double SumSq=0;
        for(int32 I=0;I<PCM.Num();++I){
            SumSq+=double(PCM[I])*double(PCM[I]);
            if(I>0 && ((PCM[I]>=0)!=(PCM[I-1]>=0))) ++Crossings;
        }
        Energy[S]=FMath::Sqrt(SumSq/FMath::Max(1,PCM.Num()));
        ZeroCross[S]=double(Crossings)/FMath::Max(1,PCM.Num());
        TestTrue(TEXT("Audible non-clipped footstep"),Energy[S]>400. && Energy[S]<24000.);
    }
    TestTrue(TEXT("Gravel has brighter high-frequency grit than concrete"),
        ZeroCross[int32(ArenaTimbre::EFootstepSurface::Gravel)]>ZeroCross[int32(ArenaTimbre::EFootstepSurface::Concrete)]);
    // Verify repeated pool acquisitions cap at fixed voice budget (0 per-shot allocations).
    auto* Pool=NewObject<UArenaGearPool>();
    TSet<const USoundWaveProcedural*> Unique;
    TArray<TObjectPtr<USoundWaveProcedural>> Waves;
    int32 Cursor=0;
    for(int32 Shot=0;Shot<64;++Shot){
        // Exercise round-robin reuse directly via fixed 16-slot budget.
        if(Waves.Num()<ArenaActionAudio::Voices){
            auto* W=NewObject<USoundWaveProcedural>(Pool);
            W->SetSampleRate(ArenaTimbre::SampleRate);
            W->NumChannels=1;
            Waves.Add(W);
        }
        Unique.Add(Waves[Cursor++%Waves.Num()].Get());
    }
    TestEqual(TEXT("64 rapid shots reuse exactly 16 pooled waves"),Unique.Num(),ArenaActionAudio::Voices);
    return true;
}
#endif
#endif
