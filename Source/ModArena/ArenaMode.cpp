#include "ArenaMode.h"
#include "ArenaFinisher.h"
#include "ArenaAnnouncer.h"
#include "ArenaLagComp.h"
#include "Conversion/CircuitPlay.h"
#include "Conversion/RelayMode.h"
#include "ArenaGear.h"
#include "ArenaCatalog.h"
#include "ArenaOpponent.h"
#include "ArenaTeamBots.h"
#include "ArenaReflex.h"
#include "GoreLab.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWaveProcedural.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"

namespace {
constexpr int ArenaCueSampleRate=24000;
constexpr float CueHertz[]={0,720,82,980,460,155,690,1150,0,1560,1320,920,440};
float CueLength(uint8 Kind){
    switch(Kind){
    case 1: return .065f; // Crisp percussive hitmarker tick
    case 2: return .19f;  // Visceral damage body crunch
    case 3: return .20f;  // Punchy frag confirm
    case 5: return .32f;  // Heavy alt fire
    case 6: return .24f;  // Jump-pad pneumatic turbine whoosh
    case 7: return .22f;  // Crystalline pickup triad
    case 9: return .20f;  // Metallic headshot dink
    case 10: return .34f; // Medal callout power chord
    case 11: return .22f; // Grapple launch + metallic latch + zip
    case 12: return .42f; // Arena powerup surge chord (Quad / Haste / Mega)
    default: return .14f;
    }
}
TArray<int16> CueSamples(uint8 Kind)
{
    const float Hz=CueHertz[Kind],Length=CueLength(Kind);
    TArray<int16> PCM;
    if(Hz<=0.f) return PCM;
    FRandomStream Rand(314+Kind*97);
    const int32 Total=int32(ArenaCueSampleRate*Length);
    PCM.Reserve(Total);
    float LP=0.f;
    for(int32 i=0;i<Total;++i){
        const float T=float(i)/ArenaCueSampleRate;
        const float Life=T/Length;
        const float N=Rand.FRandRange(-1.f,1.f);
        float S=0.f;
        if(Kind==1){
            // Crisp tactile hitmarker tick: tight high-mid click + short crisp double transient.
            const float Click=FMath::Sin(2*PI*1850.f*T)*FMath::Exp(-18.f*Life)+0.55f*N*FMath::Exp(-28.f*Life);
            const float Pop=0.6f*FMath::Sin(2*PI*940.f*T*(1.f-0.25f*Life))*FMath::Exp(-10.f*Life);
            S=(Click+Pop)*0.95f;
        }else if(Kind==2){
            // Visceral damage thud + low-passed impact crunch.
            LP+=0.14f*(N-LP);
            const float Thud=tanhf(2.2f*FMath::Sin(2*PI*95.f*T*(1.f-0.55f*Life)))*FMath::Exp(-5.5f*Life);
            S=(Thud*0.72f+LP*1.35f*FMath::Exp(-7.5f*Life));
        }else if(Kind==3){
            // Punchy frag confirm: tight sub kick + bright fifth confirm ping.
            const float Kick=tanhf(1.8f*FMath::Sin(2*PI*130.f*T*(1.f-0.6f*Life)))*FMath::Exp(-9.f*Life);
            const float Ping=(0.55f*FMath::Sin(2*PI*880.f*T)+0.35f*FMath::Sin(2*PI*1320.f*T))*FMath::Exp(-5.f*Life);
            S=Kick*0.65f+Ping*0.65f;
        }else if(Kind==6){
            // Jump-pad pneumatic turbine whoosh rising smoothly.
            LP+=FMath::Lerp(0.06f,0.48f,Life)*(N-LP);
            const float Whoosh=LP*1.45f*FMath::Sin(PI*Life);
            const float Turbine=0.45f*FMath::Sin(2*PI*(260.f+540.f*Life)*T)*FMath::Exp(-2.8f*Life);
            S=Whoosh+Turbine;
        }else if(Kind==7){
            // Bright shimmering pickup triad (A5 -> C#6 -> E6 arpeggiated chime).
            const float F1=880.f, F2=1108.7f, F3=1318.5f;
            float Chime=0.45f*FMath::Sin(2*PI*F1*T)*FMath::Exp(-5.5f*Life);
            if(Life>0.18f) Chime+=0.42f*FMath::Sin(2*PI*F2*(T-0.18f*Length))*FMath::Exp(-5.0f*(Life-0.18f));
            if(Life>0.36f) Chime+=0.48f*FMath::Sin(2*PI*F3*(T-0.36f*Length))*FMath::Exp(-4.2f*(Life-0.36f));
            S=Chime;
        }else if(Kind==9){
            // Crisp metallic helmet headshot DINK (bell overtones + sharp metallic ping).
            const float Ding=(0.50f*FMath::Sin(2*PI*1680.f*T)+0.32f*FMath::Sin(2*PI*2520.f*T)+0.22f*FMath::Sin(2*PI*3980.f*T))*FMath::Exp(-3.6f*Life);
            const float Snap=0.45f*N*FMath::Exp(-32.f*Life);
            S=tanhf((Ding+Snap)*1.25f);
        }else if(Kind==10){
            // Heroic brassy two-step medal fanfare (D5+A5 -> F#5+D6 power chord).
            const float Root=Life<0.36f?587.3f:740.0f;
            const float Top=Life<0.36f?880.0f:1174.7f;
            const float Raw=0.55f*FMath::Sin(2*PI*Root*T)+0.35f*FMath::Sin(2*PI*Top*T)+0.22f*FMath::Sin(2*PI*Root*2.f*T);
            S=tanhf(Raw*1.6f)*FMath::Exp(-2.6f*Life);
        }else if(Kind==11){
            // Offhand Grapple: pneumatic launch snap -> metallic hook CLANK -> taut cable zip!
            LP+=0.32f*(N-LP);
            const float Launch=0.65f*LP*FMath::Exp(-14.f*Life)+0.55f*FMath::Sin(2*PI*210.f*T*(1.f-0.4f*Life))*FMath::Exp(-12.f*Life);
            float Clank=0.f;
            if(Life>0.16f){
                const float CT=T-0.16f*Length;
                const float CL=(Life-0.16f)/0.84f;
                Clank=(0.55f*FMath::Sin(2*PI*1420.f*CT)+0.38f*FMath::Sin(2*PI*2310.f*CT)+0.30f*N*FMath::Exp(-22.f*CL))*FMath::Exp(-6.5f*CL);
                // Taut cable zip whine rising cleanly
                Clank+=0.26f*FMath::Sin(2*PI*(620.f+980.f*CL)*CT)*FMath::Exp(-3.5f*CL);
            }
            S=tanhf((Launch+Clank)*1.2f);
        }else if(Kind==12){
            // Resonant sci-fi powerup surge: deep sub swell + ascending harmonic fifth shimmer.
            const float Sub=tanhf(2.0f*FMath::Sin(2*PI*(88.f+44.f*Life)*T))*FMath::Exp(-2.2f*Life);
            const float Chord=(0.45f*FMath::Sin(2*PI*(330.f+110.f*Life)*T)+
                0.35f*FMath::Sin(2*PI*(495.f+165.f*Life)*T)+
                0.25f*FMath::Sin(2*PI*(660.f+220.f*Life)*T))*FMath::Exp(-2.8f*Life);
            S=tanhf((Sub*0.65f+Chord*0.80f)*1.3f);
        }else{
            const float Tone=tanhf(1.6f*FMath::Sin(2*PI*Hz*T*(1-.39f*Life)));
            S=(Tone*0.82f+0.18f*N)*FMath::Exp(-5.f*Life);
        }
        const float Edge=FMath::Min(1.f,FMath::Min(i/12.f,(Total-1-i)/64.f));
        PCM.Add(int16(FMath::Clamp(FMath::RoundToInt(S*Edge*18500.f),-31000,31000)));
    }
    return PCM;
}

template<class TGuideStats>
void SnapshotGuides(AArenaMode& Mode,const TGuideStats& Stats)
{
    auto& Views=Mode.Match->Snapshot;
    const int32 Count=Mode.Bots.Num();
    const bool Resized=Views.Num()!=Count;
    Views.SetNum(Count);
    for(int i=0;i<Count;++i){
        auto& Frame=Views[i];
        const FVector Loc=Mode.Bots[i]->Body->GetComponentLocation();
        const float Yaw=Mode.Bots[i]->Body->GetComponentRotation().Yaw;
        const uint8 AimPitch=FRotator::CompressAxisToByte(Stats[i].Aim.PosePitch());
        const bool Down=Stats[i].HP<=0;
        const int32 Life=Stats[i].Life;
        const uint8 Equipped=Stats[i].Bag.Selected;
        const bool Prot=Mode.ProtectedGuide(i);
        const auto& Wounds=Stats[i].Wounds;
        const bool Changed=Resized ||
            FVector::DistSquared(FVector(Frame.Location),Loc)>0.25 ||
            FMath::Abs(FMath::FindDeltaAngleDegrees(Frame.Yaw,Yaw))>0.5f ||
            Frame.AimPitch!=AimPitch || Frame.Down!=Down || Frame.Life!=Life || Frame.Equipped!=Equipped ||
            Frame.bProtected!=Prot || Frame.Wounds.Serial!=Wounds.Serial ||
            Frame.Wounds.Missing!=Wounds.Missing || Frame.Wounds.Life!=Wounds.Life;
        if(!Changed) continue;
        Frame.Location=Loc;
        Frame.Yaw=Yaw;
        Frame.AimPitch=AimPitch;
        Frame.Down=Down;
        Frame.Life=Life;
        Frame.Equipped=Equipped;
        Frame.bProtected=Prot;
        Frame.Wounds=Wounds;
        Views.MarkItemDirty(Frame);
    }
}

void SoundCue(UWorld* World,uint8 Kind,float Volume)
{
    if(!World || !World->AllowAudioPlayback() || !Kind || Kind>=UE_ARRAY_COUNT(CueHertz) || Volume<=0) return;
    static TArray<int16> Cached[UE_ARRAY_COUNT(CueHertz)];
    if(Cached[Kind].IsEmpty()) Cached[Kind]=CueSamples(Kind);
    const auto& PCM=Cached[Kind];
    const float Length=CueLength(Kind);
    USoundWaveProcedural* Wave=nullptr;
    if(auto* State=World->GetGameState<AArenaState>()){
        constexpr int32 PoolCap=8;
        if(State->CueWavePool.Num()<PoolCap){
            State->CueWavePool.Reserve(PoolCap);
            while(State->CueWavePool.Num()<PoolCap){
                auto* W=NewObject<USoundWaveProcedural>(State);
                W->SetSampleRate(ArenaCueSampleRate);
                W->NumChannels=1;
                State->CueWavePool.Add(W);
            }
        }
        const int32 Slot=State->CueWaveCursor++%State->CueWavePool.Num();
        if(!IsValid(State->CueWavePool[Slot])){
            auto* W=NewObject<USoundWaveProcedural>(State);
            W->SetSampleRate(ArenaCueSampleRate);
            W->NumChannels=1;
            State->CueWavePool[Slot]=W;
        }
        Wave=State->CueWavePool[Slot].Get();
        Wave->ResetAudio();
    }else{
        Wave=NewObject<USoundWaveProcedural>();
        Wave->SetSampleRate(ArenaCueSampleRate);
        Wave->NumChannels=1;
    }
    Wave->Duration=Length;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*2);
    if(auto* Audio=UGameplayStatics::SpawnSound2D(World,Wave,.5f*Volume)) Audio->StopDelayed(Length+.02f);
}
}

void AArenaRunner::ClientHitDirection_Implementation(FVector_NetQuantize10 SourceLocation,uint8 Intensity)
{
    const FVector Origin(SourceLocation);
    const float Strength=FMath::Clamp(float(Intensity)/255.f,.2f,1.f);
    const FVector Here=GetActorLocation();
    const float NewYaw=float(FMath::RadiansToDegrees(FMath::Atan2(Origin.Y-Here.Y,Origin.X-Here.X)));
    for(auto& Existing:DamageArcs){
        const float OldYaw=float(FMath::RadiansToDegrees(FMath::Atan2(Existing.Origin.Y-Here.Y,Existing.Origin.X-Here.X)));
        if(FMath::Abs(FMath::FindDeltaAngleDegrees(OldYaw,NewYaw))<18.f){
            Existing.Origin=Origin;
            Existing.Age=0.f;
            Existing.Strength=FMath::Max(Existing.Strength,Strength);
            return;
        }
    }
    if(DamageArcs.Num()>=6) DamageArcs.RemoveAt(0);
    DamageArcs.Add({Origin,0.f,.95f,Strength});
}

void AArenaRunner::ClientMedal_Implementation(const FString& Title,const FString& Subtitle,uint8 AccentKind)
{
    MedalTitle=Title;
    MedalSub=Subtitle;
    MedalAccent=AccentKind;
    MedalTime=2.2f;
    SoundCue(GetWorld(),10,Volume);
    if(Graphics.AnnouncerEnabled()) ArenaAnnouncer::SpeakForMedal(GetWorld(),Title,Volume);
}

void AArenaState::MulticastChat_Implementation(const FString& Sender,const FString& Message,int32 SenderTeam,bool bTeamOnly)
{
    const FString CleanSender=ArenaLanDiscovery::SanitizeChat(Sender).Left(22);
    const FString CleanMsg=ArenaLanDiscovery::SanitizeChat(Message);
    if(CleanMsg.IsEmpty()) return;
    if(ChatLog.Num()>=6) ChatLog.RemoveAt(0);
    ChatLog.Add({CleanSender.IsEmpty()?FString(TEXT("Player")):CleanSender,CleanMsg,SenderTeam,bTeamOnly,0.f});
}

void AArenaRunner::ClientReceiveChat_Implementation(const FString& Sender,const FString& Message,int32 SenderTeam,bool bTeamOnly)
{
    auto* State=GetWorld()?GetWorld()->GetGameState<AArenaState>():nullptr;
    if(!State) return;
    const FString CleanSender=ArenaLanDiscovery::SanitizeChat(Sender).Left(22);
    const FString CleanMsg=ArenaLanDiscovery::SanitizeChat(Message);
    if(CleanMsg.IsEmpty()) return;
    if(State->ChatLog.Num()>=6) State->ChatLog.RemoveAt(0);
    State->ChatLog.Add({CleanSender.IsEmpty()?FString(TEXT("Player")):CleanSender,CleanMsg,SenderTeam,bTeamOnly,0.f});
}

void AArenaRunner::ServerSendChat_Implementation(const FString& Message,bool bTeamOnly)
{
    auto* State=GetWorld()?GetWorld()->GetGameState<AArenaState>():nullptr;
    if(!State || !Scorecard()) return;
    const FString Clean=ArenaLanDiscovery::SanitizeChat(Message);
    if(Clean.IsEmpty()) return;
    const bool bIsTeamChat=bTeamOnly && State->TeamGame();
    const int32 Team=State->TeamGame()?Scorecard()->Team:-1;
    const FString SenderName=Scorecard()->GetPlayerName();
    if(bIsTeamChat){
        if(auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>()){
            for(AArenaRunner* Other:Mode->Players){
                if(!IsValid(Other) || !Other->Scorecard() || Other->Scorecard()->Team!=Team) continue;
                Other->ClientReceiveChat(SenderName,Clean,Team,true);
            }
        }
        return;
    }
    State->MulticastChat(SenderName,Clean,Team,false);
}

void AArenaRunner::AddCameraShake(float Amount)
{
    if(bStableView || bReduced || EffectsPreset==0) return;
    ShakeTrauma=FMath::Clamp(ShakeTrauma+Amount,0.f,1.f);
}

void AArenaRunner::Feedback_Implementation(uint8 Kind)
{
    // Keep simultaneous health and score events visible through the next action.
    if(Kind==2){ DamageCue=.55f; AddCameraShake(.42f); }
    else if(Kind==7) SupplyCue=.8f;
    else if(Kind==3){ FragCue=.85f; CueTime=0; HitMarkerTier=2; HitMarkerTime=.34f; }
    // The reticle describes this contact. An earlier kill stays visible in
    // the score panel without coloring the next hit as another elimination.
    else if(Kind==9){ HitMarkerTier=1; HitMarkerTime=.30f; Cue=1; CueTime=.55f; }
    else { Cue=Kind; CueTime=.55f; if(Kind==1){ HitMarkerTier=0; HitMarkerTime=.22f; } }
    if(Kind==1 || Kind==3 || Kind==9) Confirm=.22f;
    else if(Kind==8){ Confirm=0; HitMarkerTime=0.f; HitMarkerTier=0; }
    if(Kind==2) Hurt=.32f;
    // Keep the original visual signals. Lobby games play the accepted action
    // once at launch, independently of hit, miss and elimination feedback.
    const auto* State=GetWorld()->GetGameState<AArenaState>();
    if((Kind==4 || Kind==5) && State && State->bFromLobby) return;
    SoundCue(GetWorld(),Kind,Volume);
#if WITH_EDITOR
    if(auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>()) Mode->RecordReviewCue(Kind,Volume);
#endif
}

#if WITH_EDITOR
// Offline review uses the original cue samples on the simulation clock. This
// excludes output-device processing and avoids recording any desktop audio.
void AArenaMode::RecordReviewCue(uint8 Kind,float Volume)
{
    if(!bCueReview || Stage<1 || Stage>480 || !Kind || Kind>=UE_ARRAY_COUNT(CueHertz)) return;
    MixReviewSamples(CueSamples(Kind),Volume*.5f);
}

void AArenaMode::MixReviewSamples(TConstArrayView<int16> Wave,float Gain)
{
    if(!bCueReview || Stage<1 || Stage>480 || Gain<=0.f) return;
    const int32 Offset=(Stage-1)*(ArenaCueSampleRate/60);
    if(CueAudio.IsEmpty()) CueAudio.SetNumZeroed(8*ArenaCueSampleRate);
    for(int32 I=0;I<Wave.Num() && I+Offset<CueAudio.Num();++I){
        CueAudio[Offset+I]=int16(FMath::Clamp(CueAudio[Offset+I]+FMath::RoundToInt(Wave[I]*Gain),-32768,32767));
    }
}
#endif

void AArenaMode::AddOpponent(FVector Start)
{
    if(Match->FreeRun || Match->TeamGame()) return;
    auto* Bot=GetWorld()->SpawnActor<AImpactRig>(RigClass);
    Bot->Origin=Start;
    Bot->Intensity=Match->Rules.Spray;
    int Index=Bots.Add(Bot);
    if((Match->Playlist=="DM" && (Match->bFromLobby || Match->Rules.Title!="SURGE")) ||
       (Match->bFromLobby && Match->Playlist=="INSTAGIB")) Match->BotCards.Add(FIntPoint::ZeroValue);
    Stats.AddDefaulted();
    Guides.Add(nullptr);
    RespawnBot(Index);
}

bool AArenaMode::ProtectedGuide(int32 Index) const
{
    return Stats.IsValidIndex(Index) && Stats[Index].HP>0 && Stats[Index].Grace>0;
}

void AArenaMode::RespawnBot(int32 Index)
{
    AImpactRig* Bot=AArenaState::NextBotRig(Bots[Index]);
    Bots[Index]=Bot;
    Bot->Model=Index%2;
    Bot->bRelay=false;
    Bot->Rebuild();
    if(Match->bFromLobby) ArenaOpponent::Dress(Bot->Body,Index,-1);
    Bot->Body->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    if(Index>0 || UseDuelAI()) Bot->Body->PlayAnimation(Strafe,true);
    if(Match->bFromLobby){
        Bot->Body->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
        ArenaBotMotion::Update(Bot->Body,FVector::ZeroVector,FVector::ForwardVector);
    }
    Stats[Index]={100,0,(2.f+.65f*Index)*(bHard?.7f:1.f),Stats[Index].Life+1};
    Stats[Index].Aim.Start(Seed,Index,Stats[Index].Life);
    if(Index>0 || UseDuelAI()) SetupGuide(Index);
    if(Match->bFromLobby && (Match->Playlist=="DM" || Match->Playlist=="INSTAGIB")){
        Stats[Index].Grace=1.f;
        Record(TEXT("participant.spawn"),nullptr,0,AArenaState::BotId(Index));
    }
}

int32 AArenaMode::ImpactDamage_Implementation(FName Joint,bool Heavy)
{
    return Joint=="head"?110:(Heavy?105:36);
}

bool AArenaMode::TraceArenaPulse(FVector Start,FVector End,ACharacter* Source,FHitResult& Hit,const AActor* Ignore)
{
    auto* Who=Cast<AArenaRunner>(Source);
    FCollisionQueryParams Q(SCENE_QUERY_STAT(Pulse),false,Source);
    if(Ignore) Q.AddIgnoredActor(Ignore);
    for(AImpactRig* Rig:Bots) if(IsValid(Rig) && (!Who || Rig->Fallen)) Q.AddIgnoredActor(Rig);
    FArenaLagComp::Trace(GetWorld(),Players,LagComp.Get(),Start,End,Source,Hit,Q);
    if(!Match->Window || Hit.GetActor()!=Match->Window || !CanCross(Who)) return false;
    // Only the scripted breakable window may be crossed. World geometry always stops the pulse.
    Q.AddIgnoredActor(Match->Window);
    FArenaLagComp::Trace(GetWorld(),Players,LagComp.Get(),Start,End,Source,Hit,Q);
    return true;
}

int32 AArenaMode::TraceRailBeam(FVector Start,FVector End,ACharacter* Source,TArray<FHitResult>& OutHits,bool& OutBrokeWindow)
{
    OutHits.Reset();
    OutBrokeWindow=false;
    if(!GetWorld() || !Source) return 0;

    auto* SourceRunner=Cast<AArenaRunner>(Source);
    FCollisionQueryParams Q(SCENE_QUERY_STAT(RailBeam),false,Source);
    for(AImpactRig* Rig:Bots) if(IsValid(Rig) && Rig->Fallen) Q.AddIgnoredActor(Rig);
    // A full room can put seven targets before the final wall. Each pass
    // ignores another actor. Restarting at the muzzle avoids skipping thin
    // cover immediately behind a player's collider.
    const int32 MaxPierces=FMath::Max(6,Players.Num()+2);

    for(int32 Step=0;Step<MaxPierces;++Step){
        FHitResult Hit;
        FArenaLagComp::Trace(GetWorld(),Players,LagComp.Get(),Start,End,Source,Hit,Q,false);
        if(!Hit.bBlockingHit) break;

        AActor* HitActor=Hit.GetActor();
        if(Match && Match->Window && HitActor==Match->Window){
            if(SourceRunner && CanCross(SourceRunner)){
                OutBrokeWindow=true;
                Q.AddIgnoredActor(HitActor);
                continue;
            }
            OutHits.Add(Hit);
            break;
        }

        if(AArenaRunner* HitRunner=Cast<AArenaRunner>(HitActor)){
            Q.AddIgnoredActor(HitRunner);
            // Friendly frozen teammates never block or shatter from friendly rail beams.
            const bool bFriendlyFrozen=Match && Match->TeamGame() && HitRunner->Frozen &&
                SourceRunner && SourceRunner->Scorecard() && HitRunner->Scorecard() &&
                SourceRunner->Scorecard()->Team==HitRunner->Scorecard()->Team;
            if(!bFriendlyFrozen){
                OutHits.Add(Hit);
            }
            continue;
        }

        if(AImpactRig* HitRig=Cast<AImpactRig>(HitActor)){
            Q.AddIgnoredActor(HitRig);
            OutHits.Add(Hit);
            continue;
        }

        // Solid world cover always terminates the rail beam.
        OutHits.Add(Hit);
        break;
    }
    return OutHits.Num();
}

bool AArenaMode::BoostFromContact(AArenaRunner* Who,const FHitResult& Hit)
{
    if(!Hit.bBlockingHit || Hit.ImpactNormal.Z<.55 || Cast<APawn>(Hit.GetActor())) return false;
    return BoostFromBlast(Who,Hit.ImpactPoint);
}

bool AArenaMode::BoostFromBlast(AArenaRunner* Who,FVector Center)
{
    if(!(Match->Rules.Switches&FArenaRules::RocketJump) ||
       FVector::DistSquared(Who->GetActorLocation(),Center)>220.*220. ||
       Center.Z>=Who->GetActorLocation().Z-35) return false;
    const FVector Away=(Who->GetActorLocation()-Center).GetSafeNormal2D();
    Who->LaunchCharacter(Away*410.+FVector(0,0,990),false,true);
    return true;
}

void AArenaMode::Pulse(AArenaRunner* Who,bool Heavy)
{
    if(!Match || Match->bLobbyOpen || Match->Winner>=0 || Match->Warmup>0 || !AllowContact(Who) || !Players.Contains(Who) || Who->Health<=0) return;
    FVector Start=Who->Eyes->GetComponentLocation();
    FVector Aim=Who->GetControlRotation().Vector();
    if(Match->bFromLobby && !Heavy && !Who->bReportedRoomAction && GetNetMode()==NM_DedicatedServer &&
       Match->bHumansOnly && Who->Scorecard()){
        Who->bReportedRoomAction=true;
        const auto Pack=ArenaCatalog::Profile(Match);
        if(Pack!=TEXT("arena"))
            UE_LOG(LogTemp,Display,TEXT("ROOM action id=%d pack=%s kit=%d"),Who->Scorecard()->GetPlayerId(),*Pack,ArenaCatalog::Kit(Who));
    }
    const bool bCircuit=ArenaCatalog::IsCircuit(Match);
    if(Match->bFromLobby && (bCircuit || ArenaCatalog::Profile(Match)==TEXT("arena"))){
        const auto* Gear=Who->FindComponentByClass<UArenaGear>();
        const uint8 Core=Gear?Gear->ConfirmedSlot():0;
#if WITH_EDITOR
        // Preserve the per-shot clock for the interval fixture. The public
        // gear.use record has no power-up or trigger fields.
        if(FParse::Param(FCommandLine::Get(),TEXT("PackIntervals")) && Who->Scorecard() && Who->Scorecard()->IsABot()){
            UE_LOG(LogTemp,Display,TEXT("PACK clock actor=%d slot=%d alt=%d haste=%d"),
                Who->Scorecard()->GetPlayerId(),int32(Core),int32(Heavy),int32(Who->HasteTime>0.f));
        }
#endif
        Record(TEXT("gear.use"),Who,Core);
        // Slot zero is an actual catalog weapon in both packs.
        if(PlayCore(Who,Core,Heavy,Start,Aim)) return;
    }
    FHitResult Hit;
    if(Match->BeamGame()){
        const auto& Rail=ArenaCatalog::View(Match,0,0);
        const FVector End=Start+Aim*Rail.BotRange;
        auto* Pool=Match->FindComponentByClass<UArenaGearPool>();
        if(Pool && Who->Scorecard())
            Pool->PresentAction(Start,Who->Scorecard()->GetPlayerId(),ArenaCatalog::Kit(Who),true);
        TArray<FHitResult> RailHits;
        bool BrokeGlass=false;
        {
            FArenaLagComp::FScope RewindScope(LagComp.Get(),Match->GetServerWorldTimeSeconds(),Who,Players);
            TraceRailBeam(Start,End,Who,RailHits,BrokeGlass);
        }
        if(BrokeGlass) BreakWindow();
        // Deliver a single complete shot even when one trigger reaches
        // multiple players. Preserve the hit list for authoritative damage.
        if(Pool){
            const FHitResult* Stop=RailHits.IsEmpty() || Cast<AArenaRunner>(RailHits.Last().GetActor())?
                nullptr:&RailHits.Last();
            Pool->PresentPulse(Who,Start,Stop?FVector(Stop->ImpactPoint):End,
                Stop?FVector(Stop->ImpactNormal):FVector::ZeroVector,true,255,false,Stop);
        }
        bool Announce=true;
        for(const FHitResult& RailHit:RailHits){
            if(Match->Winner>=0) break;
            if(const auto* Target=Cast<AArenaRunner>(RailHit.GetActor())){
                if(Target->Health<=0 || Target->Frozen || Target->ProtectedNow() ||
                   (Match->TeamGame() && Who->Scorecard() && Target->Scorecard() &&
                    Who->Scorecard()->Team==Target->Scorecard()->Team)) continue;
            }
            ResolveCore(Who,true,Start,Aim,RailHit,Rail.Secondary,Announce,255,false,false,true,EArenaFatalSource::Rail);
            Announce=false;
        }
        if(Announce) ResolveCore(Who,true,Start,Aim,FHitResult(),0,true,255,false,false);
        return;
    }
    if(PlayConversionAction(Who,Heavy,Start,Aim)) return;
    if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>(); Pool && Who->Scorecard())
        Pool->PresentAction(Start,Who->Scorecard()->GetPlayerId(),ArenaCatalog::Kit(Who),Heavy);
    bool Through=false;
    {
        FArenaLagComp::FScope RewindScope(LagComp.Get(),Match->GetServerWorldTimeSeconds(),Who,Players);
        Through=TraceArenaPulse(Start,Start+Aim*8000,Who,Hit);
    }
#if !UE_BUILD_SHIPPING
    static const bool bRuleProof=FParse::Param(FCommandLine::Get(),TEXT("RuleProof"));
    if(bRuleProof)
        UE_LOG(LogTemp,Display,TEXT("SESSION rule trace start=%s end=%s through=%d actor=%s comp=%s"),*Start.ToString(),*Hit.ImpactPoint.ToString(),Through,*GetNameSafe(Hit.GetActor()),*GetNameSafe(Hit.GetComponent()));
#endif
    if(Through) BreakWindow();
    if(Heavy && !Match->BeamGame()) BoostFromContact(Who,Hit);
    const bool FixedRifle=Match->FreezeGame() || Match->Rules.Title==TEXT("SURGE");
    if(FixedRifle){
        const auto& Rifle=ArenaCatalog::View(Match,0,0);
        ResolveCore(Who,Heavy,Start,Hit.bBlockingHit?Aim:Aim*(Rifle.BotRange/4000.),Hit,
            Heavy?Rifle.Secondary:Rifle.Primary);
    }else ResolveCore(Who,Heavy,Start,Aim,Hit);
}

void AArenaMode::ResolveCore(ACharacter* Source,bool Heavy,FVector Start,FVector Aim,const FHitResult& Hit,int32 Value,bool Announce,uint8 Origin,bool Burst,bool Draw,bool AllowHeadshot,EArenaFatalSource FatalSource)
{
    if(!IsValid(Source) || !Match || Match->Winner>=0 || Match->bLobbyOpen || Match->Warmup>0) return;
    // Use the weapon that produced the hit. The shooter may have switched
    // slots while a disc was bouncing. Guides and players share this rule.
    const bool Precision=AllowHeadshot && !Burst && !Match->BeamGame() && !Match->FreezeGame() &&
        FArenaLagComp::IsHeadHit(Hit);
    const int32 CircuitHead=Precision && Value>0 && ArenaCatalog::IsCircuit(Match)?
        CircuitPlay::HeadDamage(Origin,Heavy):0;
    const bool bArenaHead=Precision && ArenaCatalog::Profile(Match)==TEXT("arena");
    auto ArenaCritical=[](int32 Body){return FMath::Min(150,FMath::RoundToInt(Body*1.5f));};
    if(CircuitHead) Value=CircuitHead;
    else if(bArenaHead && Value>0) Value=ArenaCritical(Value);
    auto* Who=Cast<AArenaRunner>(Source);
    if(!Who){
        const int32 Index=Guides.IndexOfByKey(Source);
        if(!Stats.IsValidIndex(Index) || Stats[Index].HP<=0) return;
        const FVector Finish=Hit.bBlockingHit?FVector(Hit.ImpactPoint):Start+Aim*4000;
        if(auto* Art=Draw?Match->FindComponentByClass<UArenaGearPool>():nullptr)
            Art->PresentPulse(Source,Start,Finish,Hit.bBlockingHit?FVector(Hit.ImpactNormal):FVector::ZeroVector,
                Heavy,Origin==255?Stats[Index].Bag.Selected:Origin,false,&Hit);
        if(Match->Window && Hit.GetActor()==Match->Window) BreakWindow();
        else if(auto* Target=Cast<AArenaRunner>(Hit.GetActor()); Target && !Target->ProtectedNow() && Value>0)
            BotContact(Index,Target,Value,&Hit,Heavy,Burst,FatalSource);
        return;
    }
    const FVector End=Hit.bBlockingHit?FVector(Hit.ImpactPoint):Start+Aim*4000;
    if(auto* Art=Draw?Match->FindComponentByClass<UArenaGearPool>():nullptr){
        Art->PresentPulse(Who,Start,End,Hit.bBlockingHit?FVector(Hit.ImpactNormal):FVector::ZeroVector,Heavy,Origin,false,&Hit);
    }
    if(Announce) Who->Feedback(Heavy?5:4);
    if(Match->Window && Hit.GetActor()==Match->Window){
        BreakWindow();
        Who->Feedback(1);
        return;
    }
    if(Hit.bBlockingHit && Hit.GetActor() && !Cast<AArenaRunner>(Hit.GetActor()) && !Cast<AImpactRig>(Hit.GetActor())){
        const int32 BuildDmg=Value>0?Value:PlayerContact(Who,Heavy);
        if(DamageModeActor(Who,Hit.GetActor(),BuildDmg,Hit,Heavy)){
            Who->Feedback(1);
            return;
        }
    }
    if(auto* Target=Cast<AArenaRunner>(Hit.GetActor())){
        // Resolve at contact, since the runner may have respawned since launch.
        // The same one-second timer covers every lobby playlist. Freeze
        // modes can also grant protection on thaw. Firing never extends it.
        const auto* RelayShooter=Cast<ARelayRunner>(Who);
        const bool Protected=(Origin!=255 || Match->bFromLobby || RelayShooter) && Target->ProtectedNow();
        const bool Friendly=Match->TeamGame() && Who->Scorecard() && Target->Scorecard() &&
            Who->Scorecard()->Team==Target->Scorecard()->Team;
        if(Target->Health>0 && !Protected && !Friendly){
            // Kite resolves its charged damage in the conversion.
            const bool bKite=RelayShooter && RelayShooter->RelayRole==Relay::Kite;
            const bool bKiteHead=Precision && !Heavy && Value>=Relay::KiteHeadDamage && bKite;
            // Only a direct alternate rifle trace uses the class-contact path.
            // Explicit projectile and splash damage cannot inherit penetration.
            const bool bPierceArmor=bKite && Heavy && !Burst && !Value;
            // Salt supplies the final damage after any penetration loss.
            const bool bSaltHead=Precision && Value>0 && ArenaCatalog::Profile(Match)==TEXT("salt");
            const bool bHeadshot=bArenaHead || CircuitHead>0 || bKiteHead || bSaltHead;
            Who->Feedback(bHeadshot?9:1);
            if(Heavy && !Value && Who!=Target && Who->Scorecard() && Target->Scorecard() &&
                Who->Scorecard()->Team!=Target->Scorecard()->Team) AlternateContact(Who,Target);
            int32 AppliedDamage=Value>0?Value:PlayerContact(Who,Heavy);
            if(!Value && bArenaHead) AppliedDamage=ArenaCritical(AppliedDamage);
            if(bHeadshot && Hit.BoneName.IsNone()){
                FHitResult HeadContact=Hit;
                HeadContact.BoneName=TEXT("head");
                HurtPlayer(Target,AppliedDamage,Who,&HeadContact,Heavy,Burst,bPierceArmor,FatalSource);
            }else HurtPlayer(Target,AppliedDamage,Who,&Hit,Heavy,Burst,bPierceArmor,FatalSource);
        }else if(Announce) Who->Feedback(8);
        return;
    }
    const int Id=Bots.IndexOfByKey(Cast<AImpactRig>(Hit.GetActor()));
    if(Id==INDEX_NONE || Hit.BoneName.IsNone()){
        if(Announce) Who->Feedback(8);
        return;
    }
    AImpactRig* Rig=Bots[Id];
    auto& S=Stats[Id];
    if(S.Grace>0 || S.HP<=0) return;
    const FName Joint=Rig->SelectJoint(Hit.BoneName);
    int Damage=FMath::Clamp(Value>0?Value:ImpactDamage(Joint,Heavy),0,500);
    if(Who && Who->QuadTime>0.f) Damage=FMath::Min(500,Damage*3);
    if(S.Bag.Armor){
        const int32 HealthDamage=ArenaGear::DamageAfterArmor(S.Bag,Damage);
        Record(TEXT("impact.armor"),nullptr,Damage-HealthDamage,AArenaState::BotId(Id));
        Damage=HealthDamage;
    }
    S.HP-=Damage;
    ++Sequence;
    // The same Quake III momentum, or Modern Strike tagging, for snapshot bots.
    const double BotNow=Match->GetServerWorldTimeSeconds();
    if(Damage>0 && Guides.IsValidIndex(Id) && Guides[Id])
        S.Wounds.RememberMotion(float(BotNow),Guides[Id]->GetVelocity());
    if(S.HP>0 && Damage>0 && Guides.IsValidIndex(Id) && Guides[Id] && !Match->FreezeGame()){
        if(auto* Move=Guides[Id]->GetCharacterMovement()){
            FVector Dir=(FVector(Hit.ImpactPoint)-Hit.TraceStart).GetSafeNormal();
            if(Dir.IsNearlyZero()) Dir=-FVector(Hit.ImpactNormal);
            if(ArenaCatalog::Profile(Match)==TEXT("salt")){
                const double Keep=1.-FMath::Clamp(30+Damage*3/4,30,65)*.01;
                Move->Velocity.X*=Keep;
                Move->Velocity.Y*=Keep;
            }else if(!Dir.IsNearlyZero()){
                const int32 Knock=FMath::Min(Damage,200);
                FVector Kick=Dir*(Knock*5.*2.5625);
                const bool Lift=Kick.Z>90.;
                if(!Lift) Kick.Z=0.;
                if(Lift) Guides[Id]->LaunchCharacter(Kick,false,false);
                else Move->Velocity+=Kick;
                Move->GroundFriction=0.f;
                Move->BrakingDecelerationWalking=0.f;
                S.KnockUntil=FMath::Max(S.KnockUntil,float(BotNow+FMath::Clamp(Knock*2,50,200)*.001));
            }
        }
    }
    // Live snapshot rigs still own their hit geometry. Show missing parts on
    // an independent animated pose until the actual elimination.
    Match->Impact(Id,S.Life,Hit.BoneName,Hit.ImpactPoint,Hit.ImpactNormal,Sequence);
    const float Amount=FMath::Clamp(Match->Rules.Spray,1.f,3.f);
    if(GetNetMode()!=NM_DedicatedServer)
        Rig->PresentImpact(FArenaImpact{Hit.BoneName,Hit.ImpactPoint,Hit.ImpactNormal,Amount,Sequence*7919u,Sequence,false});
    Who->Feedback(bArenaHead || CircuitHead>0?9:1);
    if(Damage>0){
        const FVector GuideVel=Guides.IsValidIndex(Id) && Guides[Id]?Guides[Id]->GetVelocity():FVector::ZeroVector;
        S.Wounds.Life=uint16(S.Life);
        const bool Chest=FatalSource==EArenaFatalSource::CloseVolley && ArenaFinisher::Chest(Hit);
        S.Wounds.bShatter=ArenaShatters(FatalSource,S.HP,Match->FreezeGame(),Chest);
        S.Wounds.Contact(nullptr,Hit,Damage,Heavy,Burst || (S.Wounds.bShatter && Chest),float(BotNow),S.WoundProgress,S.HP>0,Rig->Body,S.HP,GuideVel);
        if(S.HP<=0 && Guides.IsValidIndex(Id) && Guides[Id]){
            S.Wounds.Fatal.Velocity=S.Wounds.BeforeHits;
            S.Wounds.Fatal.Airborne=Guides[Id]->GetCharacterMovement()->IsFalling();
        }
        S.Wounds.PresentGuide(Rig,S.HP<=0,S.Wounds.At,Amount,uint32(S.Life)*7919u+uint32(Id));
    }
    if(S.HP>0) return;
    // Dedicated guide rigs have no local death presentation. They must
    // still get out of the way of later shots and movement.
    Rig->Body->SetGenerateOverlapEvents(false);
    Rig->Body->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    Rig->Body->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
    Rig->Body->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
    if(!Rig->Fallen) Rig->Collapse(Aim*(Heavy?485:260)+FVector(0,0,175));
    if(Match->BotCards.IsValidIndex(Id)){
        Record(TEXT("score.deaths"),nullptr,++Match->BotCards[Id].Y,AArenaState::BotId(Id));
    }
    S.Respawn=3.25f;
    // Award can end the round before the next periodic snapshot. Include
    // the final wound and down state in the same update as the result.
    if(GetNetMode()!=NM_Standalone){
        SnapshotGuides(*this,Stats);
        Match->ForceNetUpdate();
    }
    Award(Who,AArenaState::BotId(Id));
}

void AArenaMode::QueueBotPulse(int32 Index,FVector Start,FVector Velocity)
{
    auto* Orb=Panel(Start,FVector(24),{1,.095f,.01f},12,false);
    Orb->SetStaticMesh(Match->Sphere);
    Orbs.Add({Orb,Velocity,5,Index,Stats[Index].Life,++NextOrbId});
}

void AArenaMode::SimulateBots(float Dt)
{

    for(int i=0;i<Bots.Num();++i){
        auto& S=Stats[i];
        AImpactRig* Rig=Bots[i];
        if(S.HP<=0){
            S.Respawn-=Dt;
            if(S.Respawn<=0) RespawnBot(i);
            continue;
        }
        // Fall recovery must also run when every possible target is protected.
        if(Guides[i] && Guides[i]->GetActorLocation().Z<-500){
            if(Match->bFromLobby && (Match->Playlist=="DM" || Match->Playlist=="INSTAGIB")){
                Record(TEXT("participant.fall"),nullptr,0,AArenaState::BotId(i));
                RespawnBot(i);
            }
            else SetupGuide(i);
            continue;
        }
        S.Grace=FMath::Max(0.f,S.Grace-Dt);
        if(Guides[i]){
            if(auto* Move=Guides[i]->GetCharacterMovement()){
                const bool Knocked=Match->GetServerWorldTimeSeconds()<S.KnockUntil;
                Move->GroundFriction=Knocked?0.f:8.f;
                Move->BrakingDecelerationWalking=Knocked?0.f:2048.f;
            }
        }
        const FVector Pos=Guides[i]?Guides[i]->GetActorLocation()-FVector(0,0,90.15):Rig->Origin;
        AArenaRunner* Target=nullptr;
        double Best=DBL_MAX;
        for(AArenaRunner* P:Players){
            if(P->Health<=0 || P->ProtectedNow()) continue;
            double Dist=FVector::DistSquared(Pos,P->GetActorLocation());
            if(Dist<Best){Target=P; Best=Dist;}
        }
        // Steer samples visibility only on a think tick. An old sighting is
        // never a grant to track a newly selected opponent through a wall.
        // Keep bots patrolling, collecting pickups, and animating even while
        // the local player is dead/respawning or spawn-protected.
        const bool Scanned=S.Think<=Dt;
        const bool Visible=Steer(i,Target,Dt);
        // Animate from the same tracked direction that fires the shot.
        // Patrol goals are navigation points on the floor, not aim targets.
        auto PoseGuide=[&](double Yaw){
            Rig->Body->SetWorldLocationAndRotation(Pos,FRotator(0,Yaw-90,0));
            if(Match->bFromLobby)
                ArenaBotMotion::Update(Rig->Body,Guides[i]?Guides[i]->GetVelocity():FVector::ZeroVector,
                    FRotator(0,Yaw,0).Vector(),S.Aim.PosePitch(),false,ArenaCatalog::View(Match,S.Bag.Selected,0).Form);
        };
        if(!Target){
            S.Aim.Lose();
            const FVector PatrolDir=Guides[i]?(S.Goal-Pos):FVector::ForwardVector;
            const FRotator PatrolLook=PatrolDir.SizeSquared2D()>4.?PatrolDir.Rotation():FRotator(0,Rig->Body->GetComponentRotation().Yaw+90,0);
            PoseGuide(PatrolLook.Yaw);
            continue;
        }
        const FVector Player=Target->GetActorLocation();
        FVector Dir=Player-Pos;
        const FVector Hand=Pos+FVector(0,0,120);
        const bool Beam=Match->BeamGame();
        const bool CanSee=Visible && !(Guides[i] && S.Intent==EIntent::Cover);
        if(!CanSee || !S.Aim.Tracking(Target->GetUniqueID())) S.Aim.Lose();
        if(Scanned && CanSee)
            S.Aim.Observe(Target->GetUniqueID(),Player,FRotator(0,Rig->Body->GetComponentRotation().Yaw+90,0),bHard,Beam);
        const bool Tracking=S.Aim.Tracking(Target->GetUniqueID());
        const double Lead=bHard && !Beam?FMath::Clamp(Dir.Size2D()/1200.,.12,.42):0.;
        const FRotator Look=Tracking?S.Aim.Track(Dt,Hand,bHard,Beam,Lead):
            (Guides[i]?S.Goal-Pos:Dir).Rotation();
        PoseGuide(Look.Yaw);
        S.Next-=Dt;
        if(S.Next>0 || S.Grace>0 || !Tracking || !S.Aim.Ready()) continue;
        // Seed Hard timing too, so repeated rounds don't follow one fixed rhythm.
        // A short pair followed by a longer opening to reposition. The second
        // orb must still pass the same visibility, cover and grace checks.
        S.FollowUp=bHard && !S.FollowUp;
        S.Next=S.FollowUp?Decisions.FRandRange(.32f,.48f):
            (Match->Rules.BotDelay+.2f*i)*(bHard?Decisions.FRandRange(.72f,.88f):1.f);
        S.Next=FMath::Max(S.Next,S.Aim.Fired(bHard,Beam));
        const FVector V=Look.Vector();
        if(Match->bFromLobby && Match->Playlist=="DM" && UseDuelAI() && Guides[i] &&
           (ArenaCatalog::IsCircuit(Match) || ArenaCatalog::Profile(Match)==TEXT("arena"))){
            const bool bCircuit=ArenaCatalog::IsCircuit(Match);
            S.Bag.Selected=ArenaGear::PickForBot(S.Bag,FVector::Distance(Hand,Player),bCircuit);
            const uint8 Core=S.Bag.Selected;
            if((bCircuit && !CircuitCapacity(Core,false)) || !ArenaGear::Spend(S.Bag,bCircuit)) continue;
            Record(TEXT("gear.use"),nullptr,Core,AArenaState::BotId(i));
            const float Stock=ArenaCatalog::View(Match,Core,0).DelayMS*.001f;
            S.Next=FMath::Max(S.Next,bCircuit?Stock:ArenaIntervals::Period(Match->Rules.IntervalsMS,Core,false,Stock));
            if(PlayCore(Guides[i],Core,false,Hand,V)){
                if(Match->Winner>=0) return;
                continue;
            }
        }
        if(auto* Pool=Match->FindComponentByClass<UArenaGearPool>())
            Pool->PresentAction(Hand,AArenaState::BotId(i),0,Match->BeamGame());
        if(Match->bFromLobby && Match->Playlist=="INSTAGIB"){
            FHitResult Contact;
            FCollisionQueryParams IgnoreRigs;
            for(AImpactRig* Other:Bots) IgnoreRigs.AddIgnoredActor(Other);
            FArenaLagComp::Trace(GetWorld(),Players,LagComp.Get(),Hand,Hand+V*8000,Guides[i],Contact,IgnoreRigs,false);
            const FVector End=Contact.bBlockingHit?Contact.ImpactPoint:Hand+V*8000;
            if(auto* Art=Match->FindComponentByClass<UArenaGearPool>())
                Art->PresentPulse(Guides[i],Hand,End,Contact.bBlockingHit?FVector(Contact.ImpactNormal):FVector::ZeroVector,true,255,false,&Contact);
            if(auto* Victim=Cast<AArenaRunner>(Contact.GetActor()); Victim && !Victim->ProtectedNow() && !bNetProof)
                BotContact(i,Victim,Victim->Health,&Contact,true,false,EArenaFatalSource::Rail);
            if(Match->Winner>=0) return;
            continue;
        }
        QueueBotPulse(i,Hand+V*55,V*(bHard?1200.:565.));
    }
    for(int i=Orbs.Num()-1;i>=0;--i){
        auto& Orb=Orbs[i];
        if(!Orb.Visual.IsValid() || !Stats.IsValidIndex(Orb.OwnerIndex) ||
           Stats[Orb.OwnerIndex].HP<=0 || Stats[Orb.OwnerIndex].Life!=Orb.OwnerLife){
            if(auto* Visual=Orb.Visual.Get()) Visual->DestroyComponent();
            Orbs.RemoveAtSwap(i);
            continue;
        }
        FVector A=Orb.Visual->GetComponentLocation(), B=A+Orb.Velocity*Dt;
        Orb.TTL-=Dt;
        FHitResult Hit;
        FCollisionQueryParams Params;
        for(AImpactRig* Bot:Bots) Params.AddIgnoredActor(Bot);
        bool Blocked=FArenaLagComp::Trace(GetWorld(),Players,LagComp.Get(),A,B,nullptr,Hit,Params,false);
        if(auto* Player=Cast<AArenaRunner>(Hit.GetActor()); Player && !Player->ProtectedNow() && !bNetProof)
            BotContact(Orb.OwnerIndex,Player,14,&Hit);
        if(!Match->ActiveFalls.IsEmpty())
            Match->TraceRemains(A,Blocked?FVector(Hit.ImpactPoint):B,Orb.Visual.Get(),1.35f);
        if(Orb.TTL<=0 || Blocked){
            Orb.Visual->DestroyComponent();
            Orbs.RemoveAtSwap(i);
        }else Orb.Visual->SetWorldLocation(B);
    }
}

#if WITH_EDITOR
namespace ArenaEffectRateProof { void Check(AArenaMode& Mode,float Dt); }
#endif

void AArenaMode::Tick(float Dt)
{
    Super::Tick(Dt);
    if(!Match || !Match->Ready) return;
    if(CoreSim) TickCores(Dt);
#if WITH_EDITOR
    static const bool bEffectRateProof=FParse::Param(FCommandLine::Get(),TEXT("EffectRateProof"));
    static const bool bLobbyProof=FParse::Param(FCommandLine::Get(),TEXT("LobbyProof"));
    static const bool bMatchClockProof=FParse::Param(FCommandLine::Get(),TEXT("MatchClockProof"));
    static const bool bMatchFeedProof=FParse::Param(FCommandLine::Get(),TEXT("MatchFeedProof"));
    static const bool bBotSupplyProof=FParse::Param(FCommandLine::Get(),TEXT("BotSupplyProof"));
    static const bool bRunnerMatchProof=FParse::Param(FCommandLine::Get(),TEXT("RunnerMatchProof"));
    if(bEffectRateProof) ArenaEffectRateProof::Check(*this,Dt);
    if(bLobbyProof) CheckLobby(Dt);
    if(bMatchClockProof) CheckMatchClock(Dt);
    if(bMatchFeedProof) CheckMatchFeed(Dt);
    if(bBotSupplyProof) CheckBotSupply();
    if(GetNetMode()==NM_Standalone && bRunnerMatchProof &&
       Match->Elapsed>.1f && (Match->Winner>=0 || (!Match->BotSlots && Match->Elapsed>=6.f))){
        const bool Active=ArenaTeams::ActiveBenchmark(*this);
        auto* PC=GetWorld()->GetFirstPlayerController();
        auto* Card=PC?PC->GetPlayerState<AArenaPlayer>():nullptr;
        const bool Observer=Card && Card->IsOnlyASpectator() && !PC->GetPawn();
        if(!Card || Active!=Observer || (!Active && !PC->GetPawn()) || !Match->BotCards.IsEmpty() ||
           !Bots.IsEmpty() || !Guides.IsEmpty() || Players.ContainsByPredicate([](const auto& P){
               return !IsValid(P.Get()) || !P->GetController() || !P->Scorecard() ||
                   P->Scorecard()->IsOnlyASpectator() || P->Scorecard()->GetPawn()!=P.Get();
           })){
            UE_LOG(LogTemp,Error,TEXT("RIVAL invalid final roster"));
        }else{
            UE_LOG(LogTemp,Display,TEXT("RIVAL complete players=%d observer=%d winner=%d"),
                Players.Num(),int32(Observer),Match->Winner);
        }
        FPlatformMisc::RequestExit(false);
        return;
    }
#endif
    if(Players.RemoveAll([](const auto& P){return !IsValid(P.Get()) || !P->GetController();})){
        NotifyRosterChange(false);
    }
    if(SuspendRound()){
        if(ListingPort) Heartbeat(Dt);
        return;
    }
    if(GetNetMode()==NM_DedicatedServer && Match->bFromLobby){
#if WITH_EDITOR
        static const bool bDedicatedReplayProof=FParse::Param(FCommandLine::Get(),TEXT("DedicatedReplayProof"));
        if(bDedicatedReplayProof) CheckDedicatedReplay(Dt);
#endif
        // A Freeze intermission is not an initial ready vote.
        if(!Match->FreezeGame() || Match->RoundNumber==1 || Match->Warmup<=0) TickDedicatedLobby(Dt);
    }
    if(GetNetMode()==NM_ListenServer && Match->bFromLobby && !Match->bLobbyOpen && Match->Warmup>0)
        CheckHostedCountdown();
    if(Match->ReturnVote.Active()) UpdateReturnVote();
    Match->SyncMatchPhase();
    if(Match->bLobbyOpen) return;
    if(Match->Flow.Serial){
        AdvanceLifecycle(Match->GetServerWorldTimeSeconds());
        if(Match->Winner<0) bReportedWin=false;
        else if(!bReportedWin){
            bReportedWin=true;
            SignalPhase("MatchWon");
        }
    }
    if(GetNetMode()==NM_DedicatedServer && !bNetProof) UpdateHost(Dt);
    if(ListingPort) Heartbeat(Dt);
    if(bNetProof) NetProof(Dt);
    if(!Match->bFromLobby && !bNetProof && GetNetMode()!=NM_Standalone && HostLimit<=0 && Match->Winner>=0 &&
       Match->Playlist=="DM" && !Match->BotCards.IsEmpty() && (ResultsDelay+=Dt)>=8.f) RestartDeathmatch();
    if(Players.IsEmpty()){
#if WITH_EDITOR
        if(!ArenaTeams::ActiveBenchmark(*this)) return;
#else
        return;
#endif
    }
#if !UE_BUILD_SHIPPING && !UE_SERVER
    if(!Players.IsEmpty() && GetNetMode()==NM_Standalone) ArenaReflex::Check(Players[0]);
#endif
    if(CourseTest && Runner){ RunCourse(Dt); return; }
    if(PhotoTest && Runner){ Survey(Dt); return; }
    if(bBotTest){RunBotTest(Dt);return;}
    if(bSwitchTest){RunSwitchTest(Dt);return;}
    if(bDMReview){ReviewDeathmatch();return;}
    if(bFxTest){RunFxTest(Dt);return;}
    if(bMenuTest){RunMenuTest(Dt);return;}
#if WITH_EDITOR
    if(bCueReview) ReviewCombat(Dt);
#endif
    if(bBotMatch) RunBotMatch(Dt);
    if(Automated && Runner) RunChecks(Dt);
    if(Match->Winner>=0) return;
    if(Match->Warmup>0){
        Match->Warmup=FMath::Max(0.f,Match->Warmup-Dt);
        if(Match->bFromLobby && Match->Warmup==0){
            if(Match->FreezeGame() && Match->RoundNumber>1) Match->Announce("Live");
            else BeginLobbyGame();
        }
        return;
    }
    Match->Elapsed+=Dt;
    ResolveDeadline();
    if(Match->Winner>=0) return;
    if(!Match->FreeRun && (Match->TeamGame() || Match->bRunnerDeathmatch || ArenaTeams::SoloDeathmatch(*this)))
        UpdateTeamBots(Dt);
    if(Match->Winner>=0) return;
    AdvanceMode(Dt);
    if(Match->FreezeGame()){
        UpdateFrozen(Dt);
        if(Match->Warmup>0 || Match->Winner>=0) return;
    }
    if(Match->ClanArenaGame()){
        UpdateClanArena(Dt);
        if(Match->Warmup>0 || Match->Winner>=0) return;
    }
    if(Match->DominationGame()){
        UpdateDomination(Dt);
        if(Match->Winner>=0) return;
    }
    UpdateObjectives(Dt);
    UpdateHazardsAndTeleporters(Dt);
    if(Match->PaneBroken && (PaneReset-=Dt)<=0){
        Match->PaneBroken=false;
        Match->OnPane();
    }
    PickupTime-=Dt;
    for(AArenaRunner* P:Players){
        if(P->Frozen) continue;
        if(P->Health<=0){
            if(!AllowRespawn()) continue;
            P->Respawn-=Dt;
            if(P->Respawn<=0) ResetRunner(P);
            continue;
        }
        P->Grace=FMath::Max(0.f,P->Grace-Dt);
        P->UpdateProtectionCue();
        const FVector Loc=P->GetActorLocation();
        P->PadDelay-=Dt;
        if(!Match->PadLaunches.IsEmpty()){
            for(const auto& PL:Match->PadLaunches){
                auto* Move=P->GetCharacterMovement();
                if(P->PadDelay<=0 && PL.Touches(Move->GetActorFeetLocation())){
                    P->LaunchCharacter(PL.Velocity(Move->GetActorFeetLocation(),Move->GetGravityZ()),true,true);
                    P->Feedback(6);
                    Record(TEXT("movement.pad"),P);
                    P->PadDelay=PL.Duration(Move->GetGravityZ())+.2f;
                    break;
                }
            }
        }else for(FVector Pad:Pads){
            if(P->PadDelay<=0 && Loc.Z<Pad.Z+120 && FVector::Dist2D(Loc,Pad)<115){
                FVector Launch(P->GetVelocity().X*.4f,FMath::Sign(Pad.Y)*480,1270);
                P->LaunchCharacter(Launch,true,true);
                P->Feedback(6);
                Record(TEXT("movement.pad"),P);
                P->PadDelay=.7f;
            }
        }
        if(!Match->ClanArenaGame()) ClaimSupply(P,Loc);
        if(Loc.Z<-600){
            Record(TEXT("participant.fall"),P);
            ResetRunner(P);
        }
    }
    if(HealthItem){
        Match->PickupAvailable=!Match->ClanArenaGame() && PickupTime<=0;
        if(HealthItem->IsVisible()!=Match->PickupAvailable) HealthItem->SetVisibility(Match->PickupAvailable,true);
        HealthItem->SetWorldRotation(FRotator(0,Match->Elapsed*49,0));
    }
    if(GetNetMode()!=NM_Standalone){
        if(!LagComp) LagComp=MakeShared<FArenaLagComp>();
        LagComp->Record(Match->GetServerWorldTimeSeconds(),Players);
    }
    SimulateBots(Dt);
    if(GetNetMode()!=NM_Standalone){
        if((NextSnapshot-=Dt)<=0){
            NextSnapshot=.05f;
            SnapshotGuides(*this,Stats);
        }
        if(!Orbs.IsEmpty() || CoreSim || !Match->OrbPositions.IsEmpty())
            SyncOrbsToState();
    }
}

bool AArenaMode::ClaimSupply(AArenaRunner* P,FVector Position)
{
    if(!HealthItem || PickupTime>0 ||
        FVector::Distance(Position,HealthItem->GetComponentLocation())>=100) return false;
    const int32 Gain=ArenaGear::SupplyGain(Match->Layout,P->Health);
    if(!Gain) return false;
    Record(TEXT("pickup.health"),P,Gain);
    P->Health+=Gain;
    PickupTime=ArenaGear::SupplyDelay(Match->Layout);
    if(Match->Layout=="FacingWorlds"){
        P->OverhealDecayAccum=0.f;
        P->ClientMedal(TEXT("BIG KEG OF HEALTH"),FString::Printf(TEXT("+%d HEALTH"),Gain),0);
        P->ForceNetUpdate();
    }
    P->Feedback(7);
    return true;
}

void AArenaMode::RunChecks(float Dt)
{
    if(Stage==10 || Stage==11){
        const bool Field=Stage==11;
        if(Runner->bFieldCamera!=Field) Runner->SetFieldCamera(Field);
        if(CheckTime>0 && !Runner->Eyes->GetComponentRotation().Equals(Runner->GetControlRotation(),.1))
            UE_LOG(LogTemp,Error,TEXT("ARENA rapid aim failed field=%d"),Field);
        Runner->GetController()->SetControlRotation(FRotator(42*FMath::Sin(21*CheckTime),CheckTime*690.,0));
    }
    // Ignore startup shader stalls until the character has actually settled.
    if(Stage==0 && !Runner->GetCharacterMovement()->IsMovingOnGround()){
        if((Lap+=FMath::Min(Dt,.05f))>5.f){
            UE_LOG(LogTemp,Error,TEXT("ARENA startup floor timeout"));
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    CheckTime+=FMath::Min(Dt,.1f);
    if(CheckTime<.4f) return;
    CheckTime=0;
    UE_LOG(LogTemp,Display,TEXT("ARENA check %d at %s score=%d"),Stage,*Runner->GetActorLocation().ToString(),Runner->Scorecard()->Frags);
    if(Match->Layout=="PumpHouse" && (Stage==0 || Stage==12 || Stage==17)){
        FHitResult Obstacle;
        const FCollisionQueryParams Q(SCENE_QUERY_STAT(GalleryPass),false,Runner);
        const bool Blocked=GetWorld()->SweepSingleByChannel(Obstacle,{430,1390,92},{970,1390,92},
            FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34,88),Q);
        if(Blocked || Match->PaneBroken!=(Stage==12)){
            UE_LOG(LogTemp,Error,TEXT("ARENA gallery blocked stage=%d by %s"),Stage,*GetNameSafe(Obstacle.GetComponent()));
        }else{
            UE_LOG(LogTemp,Display,TEXT("ARENA gallery clear stage=%d broken=%d"),Stage,Match->PaneBroken);
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ArenaShots")) && (Stage==0 || Stage==2 || Stage==6 || Stage==17 || Stage==18))
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Arena%d.png"),Stage),true,false);
    auto Input=[&](const FKey& Key,bool Down){
        auto* PC=CastChecked<APlayerController>(Runner->GetController());
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    switch(Stage++){
    case 0:{
        auto& R=Match->Rules;
        FVector V=UArenaMovement::Accelerate({R.Speed,0,0},{0,1,0},false,.01f,R);
        FVector Diagonal=FVector::ZeroVector;
        for(int i=0;i<120;++i) Diagonal=UArenaMovement::Accelerate(Diagonal,{1,1,0},true,1.f/120,R);
        if(FMath::Abs(Diagonal.Size2D()-R.Speed)>.01) UE_LOG(LogTemp,Error,TEXT("ARENA diagonal acceleration failed"));
        if(V.Size2D()<=R.Speed || !Runner->GetCharacterMovement()->IsMovingOnGround() || Bots.Num()!=4)
            UE_LOG(LogTemp,Error,TEXT("ARENA movement or spawn failed"));
        break;
    }
    case 1: Pulse(Runner,true); break;
    case 2:
        if(Runner->Scorecard()->Frags!=1 || !Bots[0]->Fallen) UE_LOG(LogTemp,Error,TEXT("ARENA impact failed"));
        Runner->Jump();
        break;
    case 3:
        if(Runner->GetActorLocation().Z<115) UE_LOG(LogTemp,Error,TEXT("ARENA jump failed"));
        Runner->StopJumping(); Runner->SetActorLocation(Pads[0]+FVector(0,0,94));
        break;
    case 4:
        if(Runner->GetActorLocation().Z<260) UE_LOG(LogTemp,Error,TEXT("ARENA pad failed"));
        break;
    case 5: Runner->GetCharacterMovement()->StopMovementImmediately(); Runner->SetActorLocation(Spawn); break;
    case 6:
        Runner->bPractice=false;
        // Exercise the local view controls without saving over player preferences.
        Runner->SetFieldCamera(false);
        Input(EKeys::F6,true);
        Input(EKeys::F7,true);
        Input(EKeys::W,true);
        break;
    case 7:
        if(!Runner->bFieldCamera || !Runner->bCleanView ||
           !Runner->Eyes->GetComponentRotation().Equals(Runner->GetControlRotation(),.1) ||
           !FMath::IsNearlyEqual(Runner->Eyes->FieldOfView,Match->Rules.Fov))
            UE_LOG(LogTemp,Error,TEXT("ARENA camera toggle or aim failed"));
        Input(EKeys::F6,false);
        Input(EKeys::F7,false);
        Input(EKeys::LeftBracket,true);
        Input(EKeys::I,true);
        Input(EKeys::Hyphen,true);
        if(Runner->GetVelocity().Size2D()<Match->Rules.Speed*.85f)
            UE_LOG(LogTemp,Error,TEXT("ARENA forward input failed"));
        Input(EKeys::W,false);
        Input(EKeys::SpaceBar,true);
        break;
    case 8:
        if(!Runner->bInvertPitch || !FMath::IsNearlyEqual(Runner->LookScale,1.6f) ||
           !FMath::IsNearlyEqual(Runner->Eyes->FieldOfView,FMath::Max(80.f,Match->Rules.Fov-2.f)))
            UE_LOG(LogTemp,Error,TEXT("ARENA view controls failed"));
        Input(EKeys::LeftBracket,false);
        Input(EKeys::I,false);
        Input(EKeys::Hyphen,false);
        Input(EKeys::F7,true);
        Input(EKeys::BackSpace,true);
        if(Runner->GetActorLocation().Z<115)
            UE_LOG(LogTemp,Error,TEXT("ARENA jump input failed"));
        Input(EKeys::SpaceBar,false);
        Runner->GetCharacterMovement()->StopMovementImmediately();
        Runner->Health=45;
        Runner->SetActorLocation(HealthItem->GetComponentLocation()+FVector(0,0,27));
        break;
    case 9:
        Input(EKeys::F7,false);
        Input(EKeys::BackSpace,false);
        if(Runner->bCleanView || Runner->bInvertPitch || Runner->PlayerFov!=0 ||
           !FMath::IsNearlyEqual(Runner->LookScale,1.7f))
            UE_LOG(LogTemp,Error,TEXT("ARENA view reset failed"));
        Runner->bPractice=true;
        if(PickupTime<=0 || Runner->Health<=45 || HealthItem->IsVisible())
            UE_LOG(LogTemp,Error,TEXT("ARENA pickup failed"));
        Runner->SetActorLocation(Spawn);
        break;
    case 11:
        if(Stats[0].HP<=0) UE_LOG(LogTemp,Error,TEXT("ARENA respawn failed"));
        Runner->ToggleMenu();
        Runner->SelectMenu(7);
        Runner->SelectMenu(8,-1);
        Runner->SelectMenu(9,-1);
        if(!Runner->bMenu || !Runner->bContrast || !Runner->bReduced || Runner->Volume>.71f)
            UE_LOG(LogTemp,Error,TEXT("ARENA menu input failed"));
        Runner->ToggleMenu();
        if(Match->Window){
            FHitResult Hit;
            const FVector P=Match->Window->PaneCenter;
            if(!GetWorld()->LineTraceSingleByChannel(Hit,P-FVector(0,90,0),P+FVector(0,90,0),ECC_Visibility) ||
                Hit.GetActor()!=Match->Window) UE_LOG(LogTemp,Error,TEXT("ARENA glass trace failed"));
            const int32 SavedBits=Match->Rules.Switches;
            Match->Rules.Switches=0;
            if(TraceArenaPulse(P-FVector(0,90,0),P+FVector(0,90,0),Runner,Hit) || Hit.GetActor()!=Match->Window)
                UE_LOG(LogTemp,Error,TEXT("ARENA solid glass rule failed"));
            Match->Rules.Switches=FArenaRules::Penetration;
            if(!TraceArenaPulse(P-FVector(0,90,0),P+FVector(0,90,0),Runner,Hit) || Hit.GetActor()==Match->Window)
                UE_LOG(LogTemp,Error,TEXT("ARENA pass through rule failed"));
            Match->Rules.Switches=SavedBits;
            Match->Window->BlastCenter=P+Match->Window->PaneNormal*36.;
            if(Match->Window->Transmission(P)!=1.f ||
               Match->Window->Transmission(Match->Window->BlastCenter-FVector(0,0,480))!=0.f)
                UE_LOG(LogTemp,Error,TEXT("ARENA blast occlusion failed"));
            BreakWindow();
        }
        break;
    case 12:{
        if(Match->Window){
            if(!Match->PaneBroken || !Match->Window->Released || Match->Window->WaveRadius<120) UE_LOG(LogTemp,Error,TEXT("ARENA glass release failed"));
            PaneReset=.01f;
        }
        const int32 Deaths=Runner->Scorecard()->Deaths;
        HurtPlayer(Runner,150);
        HurtPlayer(Runner,150);
        if(Runner->Health || Runner->Scorecard()->Deaths!=Deaths+1) UE_LOG(LogTemp,Error,TEXT("ARENA repeated damage failed"));
        break;
    }
    case 15:
        Runner->GetController()->SetControlRotation(FRotator(-4,0,0));
        Runner->GetCharacterMovement()->StopMovementImmediately();
        Runner->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        Runner->SetActorLocation(Spawn+FVector(0,0,4));
        Runner->GetCharacterMovement()->Velocity.Z=-300;
        Runner->bPractice=false;
        Runner->JumpQueue=.12f;
        break;
    case 16:{
        if(Runner->GetActorLocation().Z<Spawn.Z+15) UE_LOG(LogTemp,Error,TEXT("ARENA jump buffer failed"));
        if(Runner->Health<=0 || Match->PaneBroken || (Match->Window && (!Match->Window->Glass.IsValid() ||
                Match->Window->Released || Match->Window->RingTime>0 || Match->Window->Blasted ||
                Match->Window->Flare.IsValid() || !Match->Window->Sparks.IsEmpty())))
            UE_LOG(LogTemp,Error,TEXT("ARENA reset failed"));
        // Trigger normal world recovery and wait a tick window for floor contact.
        Runner->SetActorLocation({0,0,-720},false,nullptr,ETeleportType::TeleportPhysics);
        Runner->GetCharacterMovement()->Velocity={800,0,-1250};
        break;
    }
    case 17:{
        const bool Recovered=Runner->GetActorLocation().Equals(Spawn,6.) &&
            Runner->GetCharacterMovement()->IsMovingOnGround() && Runner->Health==100 &&
            Runner->Grace>0 && Runner->GetVelocity().IsNearlyZero(1.) &&
            Runner->Scorecard()->Deaths==1 && Runner->Scorecard()->Frags==1;
        if(!Recovered){ UE_LOG(LogTemp,Error,TEXT("ARENA fall recovery failed")); }
        else { UE_LOG(LogTemp,Display,TEXT("ARENA fall recovery passed")); }
        // Reproduce simultaneous notifications after a rapid action sequence.
        // Use the same local presentation path, independent of match scoring.
        Runner->Feedback(1);
        if(Runner->Confirm<=0 || Runner->Cue!=1) UE_LOG(LogTemp,Error,TEXT("ARENA contact feedback failed"));
        Runner->Feedback(3);
        Runner->Feedback(7);
        Runner->Feedback(2);
        Runner->Feedback(8);
        if(Runner->Confirm!=0 || Runner->Cue!=8 || Runner->CueTime<=0 ||
            Runner->DamageCue<=0 || Runner->SupplyCue<=0 || Runner->FragCue<=0){
            UE_LOG(LogTemp,Error,TEXT("ARENA conflicting miss indicator confirm=%.3f"),Runner->Confirm);
        }else{ UE_LOG(LogTemp,Display,TEXT("ARENA immediate miss cleared marker")); }
        break;
    }
    case 18:{
        if(Runner->Cue!=8 || Runner->CueTime<=0 || Runner->SupplyCue<=0 || Runner->DamageCue<=0 || Runner->FragCue<=0){
            UE_LOG(LogTemp,Error,TEXT("ARENA overlapping feedback failed"));
        }else{
            UE_LOG(LogTemp,Display,TEXT("ARENA overlapping feedback passed"));
        }
        break;
    }
    case 19:{
        TSet<uint32> AudioSignatures;
        int32 ExpectedCues=0;
        for(uint8 K=1;K<UE_ARRAY_COUNT(CueHertz);++K){
            if(CueHertz[K]<=0.f) continue;
            ++ExpectedCues;
            const auto Wave=CueSamples(K);
            if(Wave.Num()!=int32(ArenaCueSampleRate*CueLength(K)) || !Wave.ContainsByPredicate([](int16 V){return V>5000;})){
                UE_LOG(LogTemp,Error,TEXT("ARENA missing audio cue %d"),K);
            }
            AudioSignatures.Add(FCrc::MemCrc32(Wave.GetData(),Wave.Num()*sizeof(int16)));
        }
        if(AudioSignatures.Num()!=ExpectedCues){ UE_LOG(LogTemp,Error,TEXT("ARENA duplicate cue")); }
        UE_LOG(LogTemp,Display,TEXT("ARENA sounds unique=%d"),AudioSignatures.Num());
        const int32 Goal=Match->Rules.Goal;
        for(int i=0;i<Goal+1;++i) Award(Runner);
        if(Runner->Scorecard()->Frags!=Goal || Match->Winner!=Runner->Scorecard()->GetPlayerId())
            UE_LOG(LogTemp,Error,TEXT("ARENA winner failed"));
        UE_LOG(LogTemp,Display,TEXT("ARENA complete"));
        FPlatformMisc::RequestExit(false); break;
    }
    }
}

void AArenaMode::RunFxTest(float Dt)
{
    auto* P=Players[0].Get();
    P->bPractice=true;
    if((CheckTime+=Dt)<.42f || Bots.IsEmpty()) return;
    CheckTime=0;
    if(Stage==0){
        Match->Warmup=1;
        HurtPlayer(P,100);
        Award(P);
        if(P->Health!=100 || P->Scorecard()->Frags!=0) UE_LOG(LogTemp,Error,TEXT("PRESET warm-up changed outcome"));
        Match->Warmup=0;
        Match->Rules.Goal=16;
    }
    const int Preset=Stage%4;
    auto* Previous=Bots[0].Get();
    RespawnBot(0);
    auto* Rig=Bots[0].Get();
    if(Stage && (Rig==Previous || !Match->Remains.Contains(Previous) ||
        Previous->Body->GetCollisionResponseToChannel(ECC_Visibility)!=ECR_Ignore))
        UE_LOG(LogTemp,Error,TEXT("PRESET previous life lost or targetable"));
    P->EffectsPreset=Preset;
    P->bReduced=Preset==0;
    if(!Rig->SoftPieces.IsEmpty() || Rig->Effects.Num()>24 || Rig->DropMeshes.Num() || Rig->Stains.Num() || Rig->Flying.Num())
        UE_LOG(LogTemp,Error,TEXT("PRESET respawn retained effects"));
    // Play the same contact and seed at each intensity on a fresh rig.
    const FVector Point=Rig->Body->GetBoneLocation(TEXT("lowerarm_l"));
    const float Amount=P->EffectScale(Match->Rules.Spray);
    const FArenaImpact Event{TEXT("lowerarm_l"),Point,FVector(-1,0,0),Amount,7919u,++Sequence,true};
    if(!Rig->PresentImpact(Event) || Rig->PresentImpact(Event) || Rig->Removed.Num()!=1)
        UE_LOG(LogTemp,Error,TEXT("PRESET presentation replay"));
    const int Before=P->Scorecard()->Frags;
    if(Before!=Stage) UE_LOG(LogTemp,Error,TEXT("PRESET presentation changed score"));
    P->GetController()->SetControlRotation((Rig->Body->GetBoneLocation("spine_03")-P->Eyes->GetComponentLocation()).Rotation());
    Pulse(P,true);
    Pulse(P,true);
    if(P->Scorecard()->Frags!=Before+1) UE_LOG(LogTemp,Error,TEXT("PRESET duplicate elimination"));
    // The explicit arm cut above remains, but a lethal Pulse round cannot
    // turn the remaining body into a full set of fragments.
    if(Stats[0].Wounds.bShatter || !Rig->Fallen || Rig->Removed.Num()!=1)
        UE_LOG(LogTemp,Error,TEXT("PRESET ordinary death mismatch preset=%d removed=%d"),Preset,Rig->Removed.Num());
    const int Count=Rig->Effects.Num()+Rig->DropMeshes.Num()+Rig->Stains.Num();
    if(Stage<4) FXComponents=FMath::Max(FXComponents,Count);
    if(Count>FXComponents+4) UE_LOG(LogTemp,Error,TEXT("PRESET component growth"));
    UE_LOG(LogTemp,Display,TEXT("PRESET id=%d seed=7919 components=%d frags=%d"),Preset,Count,P->Scorecard()->Frags);
    if(++Stage==16){
        UE_LOG(LogTemp,Display,TEXT("PRESET complete"));
        FPlatformMisc::RequestExit(false);
    }
}
