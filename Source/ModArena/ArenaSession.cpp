#include "ArenaMode.h"
#include "FacingWorlds.h"
#include "ArenaFinisher.h"
#if !UE_BUILD_SHIPPING
#include "Conversion/SaltRun.h"
#endif
#include "ArenaProjectileArt.h"
#include "ArenaLagComp.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "ArenaIdentity.h"
#include "ArenaOpponent.h"
#include "ArenaTeamBots.h"
#include "Fortress.h"
#include "Maps/BlockPlan.h"
#include "Conversion/RelayMode.h"
#include "ArenaInstance.h"
#include "GoreLab.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Kismet/GameplayStatics.h"

namespace
{
// Freeze modes use a team-side start, never the ice as a respawn marker.
// Probe the authored start lane first, then the adjacent lanes. A rescue
// remains in live play, so prefer cover and separation from living opponents.
FVector FreezeStart(const AArenaMode& Mode,AArenaRunner* Pawn,int32 Team,FVector Base,FVector Home)
{
    auto* World=Pawn->GetWorld();
    const FVector Ice=Pawn->GetActorLocation();
    FCollisionQueryParams Clear(SCENE_QUERY_STAT(FreezeStart),false,Pawn);
    FCollisionQueryParams Sight=Clear;
    for(const auto& Other:Mode.Players) if(IsValid(Other.Get())) Sight.AddIgnoredActor(Other.Get());
    const auto Capsule=FCollisionShape::MakeCapsule(35.f,89.f);
    FVector Best=Home;
    double BestScore=-DBL_MAX;
    auto Consider=[&](FVector Spot){
        const double Away=FVector::Dist2D(Spot,Ice);
        if(Away<500. || World->OverlapBlockingTestByChannel(Spot,FQuat::Identity,ECC_Pawn,Capsule,Clear)) return;
        for(const auto& Pad:Mode.Pads) if(FVector::Dist2D(Pad,Spot)<140.) return;
        FHitResult Floor;
        if(!World->LineTraceSingleByChannel(Floor,Spot,Spot-FVector(0,0,104),ECC_Pawn,Clear) ||
           Floor.ImpactNormal.Z<.8 || Cast<APawn>(Floor.GetActor()) || !Floor.GetComponent() || Floor.GetComponent()->IsSimulatingPhysics()) return;
        double Safety=0;
        if(Mode.Match->Warmup<=0){
            double Nearest=2400.;
            for(const auto& Other:Mode.Players){
                if(!IsValid(Other.Get()) || Other==Pawn || !Other->Scorecard() || Other->Scorecard()->IsOnlyASpectator()) continue;
                const FVector At=Other->GetActorLocation();
                const double Dist=FVector::Dist2D(Spot,At);
                if(Dist<110.) return;
                if(Other->Frozen || Other->Scorecard()->Team==Team || Other->Health<=0) continue;
                Nearest=FMath::Min(Nearest,Dist);
                const FVector Eye(0,0,46);
                if(!World->LineTraceTestByChannel(At+Eye,Spot+Eye,ECC_Visibility,Sight)) Safety-=400.;
            }
            Safety+=Nearest;
        }
        const double Value=Safety-.24*FVector::Dist2D(Spot,Home);
        if(Value>BestScore){ BestScore=Value; Best=Spot; }
    };
    Consider(Home);
    if(Mode.Match->Warmup>0 && BestScore>-DBL_MAX) return Best;
    for(double X:{0.,-160.,160.,320.,-320.}){
        for(double Y:{0.,-260.,260.,-520.,520.,-780.,780.}){
            Consider(Base+FVector(Team?-X:X,Y,0));
        }
    }
    if(BestScore==-DBL_MAX){
        // The normal pads are crowded. Search the remaining team half for
        // clear floor, still excluding the impact site.
        for(double X=400.;X<FMath::Abs(Base.X)+400.;X+=150.)
            for(double Y=-900.;Y<=900.;Y+=150.) Consider({Team?X:-X,Y,Base.Z});
    }
    return Best;
}

// A respawn or a replacement can arrive while another contestant is standing
// on the authored marker. Check the whole capsule and keep the same arena floor.
FVector HostedDeathmatchStart(const AArenaMode& Mode,AArenaRunner* P,FVector Home)
{
    auto* World=P->GetWorld();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(HostedDeathmatchStart),false,P);
    const auto Capsule=FCollisionShape::MakeCapsule(35.f,89.f);
    auto Clear=[&](const FVector& At){
        return !World->OverlapBlockingTestByChannel(At,FQuat::Identity,ECC_Pawn,Capsule,Query);
    };
    if(Clear(Home)) return Home;
    FCollisionQueryParams Route=Query;
    for(const auto& Other:Mode.Players) if(IsValid(Other.Get())) Route.AddIgnoredActor(Other.Get());
    for(double Radius:{128.,256.,384.}){
        for(int32 I=0;I<8;++I){
            const FVector At=Home+FVector(0,Radius,0).RotateAngleAxis(45.*I,FVector::UpVector);
            if(!Clear(At)) continue;
            FHitResult Floor;
            if(World->LineTraceSingleByChannel(Floor,At,At-FVector(0,0,108),ECC_Pawn,Query) &&
               Floor.ImpactNormal.Z>.7 && !Cast<APawn>(Floor.GetActor()) &&
               !World->LineTraceTestByChannel(Home,At,ECC_Pawn,Route)) return At;
        }
    }
    World->FindTeleportSpot(P,Home,P->GetActorRotation());
    return Home;
}
}

void AArenaPlayer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AArenaPlayer,Frags);
    DOREPLIFETIME(AArenaPlayer,Team);
    DOREPLIFETIME(AArenaPlayer,RookStyle);
    DOREPLIFETIME(AArenaPlayer,bLobbyReady);
    DOREPLIFETIME(AArenaPlayer,bRoomHost);
    DOREPLIFETIME(AArenaPlayer,FeedAfter);
    DOREPLIFETIME(AArenaPlayer,Deaths);
}

void AArenaMode::HandleStartingNewPlayer_Implementation(APlayerController* PC)
{
    if(Match && Match->Ready) AddRunner(PC);
}

void AArenaMode::AddRunner(APlayerController* PC)
{
    if(!PC || Cast<AArenaRunner>(PC->GetPawn())) return;
#if WITH_EDITOR
    if(Players.Num()==2 && FParse::Param(FCommandLine::Get(),TEXT("ReactionProof"))){
        if(auto* Observer=PC->GetPlayerState<AArenaPlayer>()){
            Observer->SetIsOnlyASpectator(true);
            PC->SetViewTarget(Players[0]);
            UE_LOG(LogTemp,Display,TEXT("REACTION spectator unpossessed=%d"),!PC->GetPawn());
        }
        return;
    }
    if(ArenaTeams::ActiveBenchmark(*this)){
        // No pawn, roster slot, collision, supply claims or gameplay events.
        auto* Card=PC->GetPlayerState<AArenaPlayer>();
        if(Card) Card->SetIsOnlyASpectator(true);
        UE_LOG(LogTemp,Display,TEXT("RIVAL observer unpossessed=%d spectator=%d"),
            !PC->GetPawn(),Card && Card->IsOnlyASpectator());
        return;
    }
#endif
    // Duel 1v1 Tournament Queue: when two duelists are already active, extra joiners spectate the match.
    if(Match && Match->DuelGame() && !Match->bLobbyOpen && Players.Num()>=2){
        if(auto* Observer=PC->GetPlayerState<AArenaPlayer>()){
            Observer->SetIsOnlyASpectator(true);
            if(IsValid(Players[0])) PC->SetViewTarget(Players[0]);
        }
        return;
    }
    // A disconnect can unpossess the pawn before Logout. Reclaim its low
    // slot now, even if the replacement arrives before the next world tick.
    if(Match->bRunnerDeathmatch) Players.RemoveAll([](const auto& P){
        return !IsValid(P.Get()) || !IsValid(P->GetController()) ||
            P->GetController()->GetPawn()!=P.Get() || P->GetController()->IsActorBeingDestroyed();
    });
    int Slot=0;
    while(Players.ContainsByPredicate([Slot](const auto& P){return P->Slot==Slot;})) ++Slot;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AArenaRunner* P=GetWorld()->SpawnActor<AArenaRunner>(RunnerClass,Spawn,FRotator::ZeroRotator,Params);
    if(!P){UE_LOG(LogTemp,Error,TEXT("ARENA spawn failed")); return;}
    P->Slot=Slot;
    Players.Add(P);
    if(!Runner && (Automated || CourseTest || PhotoTest)) Runner=P;
    PC->Possess(P);
    if(P->Scorecard()) P->Scorecard()->bRoomHost=GetNetMode()==NM_ListenServer && PC->IsLocalController();
    if(Match->TeamGame() && P->Scorecard()){
        P->Scorecard()->Team=ArenaIdentity::PickTeam(Players,P);
    }
    const int32 PreviousSeat=RestoreSeat(P);
    Record(TEXT("participant.join"),P,P->Scorecard()?P->Scorecard()->Team:-1);
    if(PreviousSeat==INDEX_NONE) ResetRunner(P);
    else Record(TEXT("participant.resume"),P,PreviousSeat);
    if(Match->bLobbyOpen) P->GetCharacterMovement()->DisableMovement();
    P->bPractice=Automated || CourseTest || PhotoTest;
#if WITH_EDITOR
    if(bCueReview) P->bPractice=true;
#endif
    if(PC->IsLocalController()){
        P->bSessionTest=P->SupportsLocalSession() && FParse::Param(FCommandLine::Get(),TEXT("LocalUITest"));
        PC->SetViewTarget(P);
        PC->bShowMouseCursor=false;
        PC->SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
        P->LoadViewSettings(P->bPractice);
        if(auto* Instance=GetGameInstance<UArenaInstance>(); Instance && Instance->ReturnMenu){
            Instance->ReturnMenu=false;
            Match->Notice=Instance->Error;
            Instance->Error.Reset();
            if(!Match->bLobbyOpen) P->ToggleMenu();
            UE_LOG(LogTemp,Display,TEXT("LOCAL returned to menu"));
        }
    }
    if(!Match->bLobbyOpen) NotifyRosterChange(true);
    UE_LOG(LogTemp,Display,TEXT("SESSION joined slot=%d players=%d"),Slot,Players.Num());
}

void AArenaMode::Logout(AController* Exiting)
{
    if(auto* Card=Exiting->GetPlayerState<AArenaPlayer>()){
        ReleaseFlags(Card->GetPlayerId(),true);
        Record(TEXT("participant.leave"),nullptr,0,Card->GetPlayerId());
    }
    AArenaRunner* P=Cast<AArenaRunner>(Exiting->GetPawn());
    if(!P){
        const int32 ExitId=Exiting->GetPlayerState<AArenaPlayer>()?Exiting->GetPlayerState<AArenaPlayer>()->GetPlayerId():INDEX_NONE;
        for(const auto& Candidate:Players){
            if(!IsValid(Candidate.Get())) continue;
            if(Candidate->GetController()==Exiting || (ExitId!=INDEX_NONE && Candidate->Scorecard() && Candidate->Scorecard()->GetPlayerId()==ExitId)){
                P=Candidate.Get();
                break;
            }
        }
    }
    if(P){
        if(Players.Remove(P)){
            // Several guests may leave the same side before launch. Repair
            // the waiting roster without changing the host's preferred side.
            if(ArenaTeams::Hosted(*this) && (Match->bLobbyOpen || Match->Warmup>0)){
                int32 Difference=0;
                for(AArenaRunner* Other:Players)
                    if(const auto* Card=Other->Scorecard()) Difference+=(Card->Team==0)-(Card->Team==1);
                for(int32 I=Players.Num()-1;I>=0 && FMath::Abs(Difference)>1;--I){
                    auto* Other=Players[I].Get();
                    auto* Card=Other->Scorecard();
                    if(!Card || Card->bRoomHost || Card->Team!=(Difference>0?0:1)) continue;
                    Card->Team=1-Card->Team;
                    Difference+=Card->Team==0?2:-2;
                    Card->bLobbyReady=false;
                    Card->ForceNetUpdate();
                    Record(TEXT("participant.team"),Other,Card->Team);
                    ResetRunner(Other);
                    if(Match->bLobbyOpen) Other->GetCharacterMovement()->DisableMovement();
                    Match->Notice=TEXT("Teams rebalanced. Check your team and ready up.");
                }
            }
            NotifyRosterChange(false);
        }
    }
    Super::Logout(Exiting);
}

void AArenaMode::ResetRunner(AArenaRunner* P)
{
    FVector Home=Spawn;
    const bool SoloDM=ArenaTeams::SoloDeathmatch(*this);
    const int32 StartSlot=SoloDM?ArenaTeams::PhysicalSlot(*P):P->Slot;
    const int32 Side=Match->TeamGame() && P->Scorecard()?FMath::Clamp(P->Scorecard()->Team,0,1):StartSlot%2;
    if(Side) Home=Match->Layout=="PumpHouse"?FVector(1970,0,92):
        Match->Layout=="Spillway"?FVector(2040,0,92):
        Match->Layout=="Orbital"?FVector(500,520,92):
        Match->Layout=="LongestYard"?FVector(480,-680,92):
        Match->Layout=="CampingGrounds"?FVector(1180,920,92):
        Match->Layout=="SpaceCTF"?FVector(1950,340,172):
        Match->Layout=="Deck16"?FVector(1280,960,92):
        Match->Layout=="FacingWorlds"?FacingWorlds::Start(1.,0)+FVector(0,0,92):
        Match->Layout=="Morpheus"?FVector(520,900,212):FVector(1060,0,92);
    int32 StartIndex=StartSlot/2;
    if(ArenaTeams::Hosted(*this)){
        // Team preferences and reconnects can put consecutive slots on the
        // same side. Give each teammate a distinct start, including bots.
        StartIndex=0;
        for(const AArenaRunner* Other:Players){
            if(Other==P) break;
            if(Other->Scorecard() && Other->Scorecard()->Team==Side) ++StartIndex;
        }
    }
    const FVector TeamBase=Home;
    if(Match->Layout=="FacingWorlds") Home=FacingWorlds::Start(Side?1.:-1.,StartIndex)+FVector(0,0,92);
    else Home.Y+=120*StartIndex;
    if(Match->FreezeGame() && P->Frozen) Home=FreezeStart(*this,P,Side,TeamBase,Home);
    if(SoloDM && Match->Opponents.IsValidIndex(StartSlot-1))
        Home=Match->Opponents[StartSlot-1]+FVector(0,0,92);
    if(Fortress) Home=Fortress->Spawns[Side][StartIndex%Fortress->Spawns[Side].Num()];
    if(Match->bRunnerDeathmatch){
        const auto* Bot=Cast<AArenaTeamController>(P->GetController());
        if(Bot && HostedStarts.IsValidIndex(Bot->HostedStartIndex))
            Home=HostedStarts[Bot->HostedStartIndex]+FVector(0,0,92);
        Home=HostedDeathmatchStart(*this,P,Home);
    }
    const bool Alternate=UseAlternateStart(P,Home);
    if(P->Scorecard()) ReleaseFlags(P->Scorecard()->GetPlayerId(),true);
    Record(TEXT("participant.spawn"),P);
    if(auto* Card=P->Scorecard()) Card->FeedAfter=Match->LastAnnouncement;
    P->RespawnFocus=nullptr;
    P->FallExpires=0;
    P->ResetWounds();
    P->Health=Match->ClanArenaGame()?200:100;
    P->QuadTime=0.f;
    P->HasteTime=0.f;
    P->RegenTime=0.f;
    P->InvisTime=0.f;
    P->BattleSuitTime=0.f;
    P->GuidedMissileId=0;
    P->KillingSpreeCount=0;
    P->TeleportCooldown=0.f;
    P->HazardTickAccum=0.f;
    P->bWallDodgedSinceGround=false;
    P->OverhealDecayAccum=0.f;
    P->bGrappling=false;
    P->bLocalGrappleWanted=false;
    P->GrappleAnchor=FVector::ZeroVector;
    UArenaGear::ResetFor(P);
    P->Grace=1.f;
    P->Shield=0;
    P->UpdateProtectionCue();
    P->Respawn=0;
    P->GetCharacterMovement()->StopMovementImmediately();
    P->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    P->SetActorLocation(Home,false,nullptr,ETeleportType::TeleportPhysics);
    if(LagComp) LagComp->Clear(P);
    P->SetOutCollision(false);
    ResetModeEffects(P,true);
    FRotator Facing(-4,(Alternate?Home.X>0:Side!=0)?180.:0.,0);
    if(Fortress && P->Scorecard() && FMath::IsWithinInclusive(P->Scorecard()->Team,0,1) && BlockPlan::Find(Match->Layout)){
        // Planned maps: look at the point in play, or along the way out of this start, never at a wall.
        const int32 Attack=Fortress->AttackerTeam==1?1:0;
        const auto* Point=Match->AttackDefendGame()?Match->ControlPoints.FindByPredicate([Attack](const auto& CP){ return CP.OwnerTeam!=Attack; }):nullptr;
        if(Point) Facing.Yaw=(FVector(Point->Position)-Home).Rotation().Yaw;
        else for(const auto& Way:Fortress->Exits[P->Scorecard()->Team])
            if(Way.Num()>1 && FVector::Dist2D(Way[0],Home)<100.){ Facing.Yaw=(Way[1]-Way[0]).Rotation().Yaw; break; }
    }
    if(auto* PC=Cast<APlayerController>(P->GetController())){
        PC->SetControlRotation(Facing);
        PC->ClientSetRotation(Facing,true);
    }
}

void AArenaMode::Award(AArenaRunner* P,int32 Victim)
{
    auto* Card=P->Scorecard();
    if(!Card || Match->Winner>=0 || Match->Warmup>0) return;
    Card->Frags+=PointsForFrag(P);
    FString WeaponTag;
    if(const auto* Gear=P->FindComponentByClass<UArenaGear>()){
        WeaponTag=ArenaCatalog::View(Match,Gear->ConfirmedSlot(),ArenaCatalog::Kit(P)).Name().ToString();
    }
    Match->Announce("frag",Card->GetPlayerId(),Victim,WeaponTag);
    Card->SetScore(Card->Frags);
    Record(TEXT("score.frags"),P,Card->Frags);
    OnFrag(Card->Frags);
    P->Feedback(3);
    if(P->IsPlayerControlled()){
        const double Now=Match->GetServerWorldTimeSeconds();
        if(Now-P->LastFragServerTime<=4.5) ++P->MultiKillStreak;
        else P->MultiKillStreak=1;
        P->LastFragServerTime=Now;
        ++P->KillingSpreeCount;
        const bool bCircuit=ArenaCatalog::IsCircuit(Match);
        if(!bFirstBloodAwarded){
            bFirstBloodAwarded=true;
            P->ClientMedal(TEXT("FIRST BLOOD"),WeaponTag.IsEmpty()?TEXT("OPENING FRAG"):WeaponTag,2);
        }else if(P->MultiKillStreak==2){
            P->ClientMedal(TEXT("DOUBLE KILL"),TEXT("2 RAPID FRAGS"),1);
        }else if(P->MultiKillStreak==3){
            P->ClientMedal(bCircuit?TEXT("MULTI KILL"):TEXT("TRIPLE KILL"),TEXT("3 RAPID FRAGS"),2);
        }else if(P->MultiKillStreak==4){
            P->ClientMedal(bCircuit?TEXT("ULTRA KILL"):TEXT("MEGA KILL"),TEXT("4 RAPID FRAGS"),2);
        }else if(P->MultiKillStreak==5){
            P->ClientMedal(bCircuit?TEXT("MONSTER KILL"):TEXT("UNSTOPPABLE"),TEXT("5 RAPID FRAGS"),2);
        }else if(P->MultiKillStreak>=6){
            P->ClientMedal(bCircuit?TEXT("GODLIKE"):TEXT("UNSTOPPABLE"),FString::Printf(TEXT("%d MULTI-KILL"),P->MultiKillStreak),2);
        }else if(P->KillingSpreeCount==5){
            P->ClientMedal(TEXT("KILLING SPREE"),TEXT("5 FRAGS WITHOUT DYING"),1);
        }else if(P->KillingSpreeCount==10){
            P->ClientMedal(TEXT("RAMPAGE"),TEXT("10 FRAGS WITHOUT DYING"),2);
        }else if(P->KillingSpreeCount==15){
            P->ClientMedal(TEXT("DOMINATING"),TEXT("15 FRAGS WITHOUT DYING"),2);
        }else if(P->KillingSpreeCount==20){
            P->ClientMedal(TEXT("UNSTOPPABLE"),TEXT("20 FRAGS WITHOUT DYING"),2);
        }else if(P->KillingSpreeCount>=25 && P->KillingSpreeCount%5==0){
            P->ClientMedal(TEXT("GODLIKE"),FString::Printf(TEXT("%d FRAG SPREE"),P->KillingSpreeCount),2);
        }
    }
    if(Match->Playlist=="TDM") ScoreTeam(P);
    if(!Match->TeamGame() && Card->Frags>=Match->Rules.Goal){
        Match->Winner=Card->GetPlayerId();
        Match->ForceNetUpdate();
        Record(TEXT("round.win"),P,Card->Frags);
        OnRoundComplete();
    }else if(!Match->TeamGame() && Match->Overtime) ResolveDeadline(Card->GetPlayerId());
}

FVector AArenaMode::HitMomentum(AArenaRunner* P,const FHitResult& Contact,int32 Damage,bool Burst)
{
    auto* Move=P?P->GetCharacterMovement():nullptr;
    if(!Move || !Match || Damage<=0) return FVector::ZeroVector;
    FVector Dir=(FVector(Contact.ImpactPoint)-Contact.TraceStart).GetSafeNormal();
    if(Dir.IsNearlyZero()) Dir=-FVector(Contact.ImpactNormal);
    if(Dir.IsNearlyZero()) return FVector::ZeroVector;
    const double Now=Match->GetServerWorldTimeSeconds();
    if(ArenaCatalog::Profile(Match)==TEXT("salt")){
        // Counter-Strike tagging. No push, a short loss of pace that the
        // movement code recovers over 0.45 seconds.
        if(P->Health<=0) return FVector::ZeroVector;
        int32 Depth=FMath::Clamp(30+Damage*3/4,30,65);
        if(Now<P->TagUntil) Depth=FMath::Max(Depth,int32(P->TagDepth));
        Move->Velocity.X*=1.-Depth*.01;
        Move->Velocity.Y*=1.-Depth*.01;
        P->TagDepth=uint8(Depth);
        P->TagUntil=float(Now+.45);
        P->ForceNetUpdate();
        return FVector::ZeroVector;
    }
    // Quake III g_combat.c: kvel = dir * g_knockback(1000) * min(damage,200) / mass(200)
    // in Quake units. Their 320 u/s run equals our 820 cm/s, so 2.5625 cm per unit.
    const int32 Knock=FMath::Min(Damage,200);
    FVector Kick=Dir*(Knock*5.*2.5625);
    // Keep small hits on the floor. Blasts from below still lift the body.
    const bool Lift=Kick.Z>90.;
    if(!Lift) Kick.Z=0.;
    if(P->Health>0){
        if(Lift) P->LaunchCharacter(Kick,false,false);
        else Move->Velocity+=Kick;
        // pm_time = clamp(2 * knockback, 50, 200) ms with ground friction paused.
        if(!P->Knocked(Now)) P->KnockUntil=float(Now+FMath::Clamp(Knock*2,50,200)*.001);
        P->ForceNetUpdate();
    }
    return Kick;
}

void AArenaMode::HurtPlayer(AArenaRunner* P,int32 Damage,AArenaRunner* Attacker,const FHitResult* Contact,bool Heavy,bool Burst,bool PierceArmor,EArenaFatalSource FatalSource,bool bSelfBlast)
{
    if(Match->bRunnerDeathmatch && (!ArenaTeams::Contestant(*this,P) ||
        (Attacker && !ArenaTeams::Contestant(*this,Attacker)))) return;
    if(!AllowContact(P) || P->Health<=0 || Damage<=0 || Match->Winner>=0 || Match->Warmup>0 || !P->Scorecard()) return;
    if(Attacker && Match->TeamGame() && Attacker->Scorecard() && Attacker->Scorecard()->Team==P->Scorecard()->Team) return;
    if(Match->ClanArenaGame() && (Attacker==P || bSelfBlast)) return;
    if(Match->FreezeGame() && P->Shield>0) return;
    if(Attacker && Attacker!=P && Attacker->QuadTime>0.f) Damage=FMath::Min(500,Damage*3);
    if(P->BattleSuitTime>0.f){
        if(Attacker==P || bSelfBlast) return;
        Damage=FMath::Max(1,Damage/2);
    }
    const bool bHeadHit=Contact && Contact->BoneName==TEXT("head") && !Burst;
    if(PierceArmor){
        if(auto* Spy=Cast<ARelayRunner>(P)) Spy->BreakDisguise();
    }
    if(!PierceArmor){
        Damage=FilterDamageHit(P,Damage,bHeadHit);
        if(Damage>0) Damage=UArenaGear::Absorb(P,Damage);
    }
    if(Damage<=0){P->Feedback(2);return;}
    Record(TEXT("impact.damage"),P,FMath::Min(P->Health,Damage));
    P->Health=FMath::Max(0,P->Health-Damage);
    // Leave the original contact intact for momentum and headshot credit.
    const FHitResult* Wound=Contact;
    FHitResult Refined;
    if(!P->Health && Match->bFromLobby && !Match->FreezeGame() && Contact &&
       (FatalSource==EArenaFatalSource::Ordinary || FatalSource==EArenaFatalSource::CloseVolley) &&
       FArenaLagComp::RefineFatalHit(*P,*Contact,Refined)) Wound=&Refined;
    const bool Chest=FatalSource==EArenaFatalSource::CloseVolley && Wound && ArenaFinisher::Chest(*Wound);
    P->Wounds.bShatter=ArenaShatters(FatalSource,P->Health,Match->FreezeGame(),Chest);
    if(Wound && Match->bFromLobby && (!Match->FreezeGame() || P->Health>0)){
        P->RegisterWound(*Wound,Damage,Heavy,Burst || (P->Wounds.bShatter && Chest),float(Match->GetServerWorldTimeSeconds()));
    }
    // The fall already inherits movement. Keep gameplay knockback on living pawns.
    if(P->Health>0 && Attacker!=P && !bSelfBlast && !P->Frozen && Contact && Match->bFromLobby)
        HitMomentum(P,*Contact,Damage,Burst);
    P->Feedback(2);
    if(P->IsPlayerControlled()){
        FVector SourceLoc=FVector::ZeroVector;
        bool bHasSource=false;
        if(IsValid(Attacker) && Attacker!=P){
            SourceLoc=Attacker->GetActorLocation()+FVector(0,0,40);
            bHasSource=true;
        }else if(Contact && !Contact->TraceStart.IsNearlyZero()){
            SourceLoc=Contact->TraceStart;
            bHasSource=true;
        }else if(Contact && !Contact->ImpactNormal.IsNearlyZero()){
            SourceLoc=Contact->ImpactPoint+Contact->ImpactNormal*300.;
            bHasSource=true;
        }
        if(bHasSource) P->ClientHitDirection(SourceLoc,uint8(FMath::Clamp(Damage*2,25,255)));
    }
    if(P->Health) return;
    P->QuadTime=0.f;
    P->HasteTime=0.f;
    P->RegenTime=0.f;
    P->InvisTime=0.f;
    P->BattleSuitTime=0.f;
    P->GuidedMissileId=0;
    P->KillingSpreeCount=0;
    P->OverhealDecayAccum=0.f;
    P->bGrappling=false;
    P->bLocalGrappleWanted=false;
    P->GrappleAnchor=FVector::ZeroVector;
    ResetModeEffects(P,false);
    P->UpdateProtectionCue();
    if(Match->FreezeGame()){FreezeRunner(P,Attacker); return;}
    UArenaGear::ResetFor(P);
    if(ArenaCatalog::IsCircuit(Match)){
        if(Match->DroppedEnforcers.Num()>=6) Match->DroppedEnforcers.RemoveAt(0);
        Match->DroppedEnforcers.Add(P->GetActorLocation()-FVector(0,0,70));
        Match->ForceNetUpdate();
    }
    ReleaseFlags(P->Scorecard()->GetPlayerId(),false);
    ++P->Scorecard()->Deaths;
    Record(TEXT("score.deaths"),P,P->Scorecard()->Deaths);
    P->GetCharacterMovement()->DisableMovement();
    P->Respawn=1.2f;
    if(Match->AttackDefendGame() && Fortress && !Fortress->Stages.IsEmpty()){     // a stage can set its own wait for each side
        const int32 Attack=Fortress->AttackerTeam==1?1:0;
        const int32 Now=Match->ControlPoints.IndexOfByPredicate([Attack](const auto& CP){ return CP.OwnerTeam!=Attack; });
        if(const auto* Rule=Fortress->Stages.FindByPredicate([Now](const FFortressStage& S){ return S.Index==Now; })){
            const float Wait=P->Scorecard()->Team==Attack?Rule->AttackerRespawn:Rule->DefenderRespawn;
            if(Wait>0.f) P->Respawn=Wait;
        }
    }
    if(Match->bFromLobby){
        P->SetOutCollision(true);
        P->FallExpires=Match->GetServerWorldTimeSeconds()+6.;
        P->FallDirection=Contact?FVector(P->Wounds.Direction):IsValid(Attacker)?
            (P->GetActorLocation()-Attacker->GetActorLocation()).GetSafeNormal2D():FVector::ZeroVector;
        if(!Contact){
            P->Wounds.Energy=0;
            P->Wounds.Region=5;
            P->Wounds.Fatal={};
            ++P->Wounds.Serial;
        }
    }
    if(Attacker && Attacker!=P){
        const bool bVictimAirborne=P->GetCharacterMovement() && P->GetCharacterMovement()->IsFalling();
        const bool bHeadFrag=Contact && Contact->BoneName==TEXT("head") && !Burst;
        Award(Attacker,P->Scorecard()->GetPlayerId());
        OnElimination(Attacker,P);
        if(Attacker->IsPlayerControlled() && Attacker->MultiKillStreak<2 && Match->Winner<0){
            if(bHeadFrag) Attacker->ClientMedal(TEXT("HEADSHOT"),TEXT("PRECISION FRAG"),1);
            else if(bVictimAirborne && Burst) Attacker->ClientMedal(TEXT("MID-AIR"),TEXT("AIRSHOT DIRECT"),0);
        }
    }
    P->RespawnFocus=nullptr;
    if(IsValid(Attacker) && Attacker!=P && Attacker->Health>0 && Match->bFromLobby &&
       Match->Playlist=="DM" && Match->Winner<0 && Players.Contains(Attacker)){
        P->RespawnFocus=Attacker;
    }
    P->ForceNetUpdate();
}

void AArenaState::OnRoomReady()
{
    if(!Ready || HasAuthority()) return;
    SetActorHiddenInGame(false);
    BuildGeometry();
    // Replicated runner pawns already own their mesh, gear and death state.
    // Only snapshot playlists create local presentation rigs at these starts.
    if(bRunnerDeathmatch) Opponents.Reset();
    InstallPane();
    OnFlags();
    OnControlPoints();
    for(FVector Start:Opponents){
        auto* Rig=GetWorld()->SpawnActor<AImpactRig>();
        Rig->Origin=Start;
        Rig->Model=RemoteBots.Num()%2;
        Rig->bRelay=false;
        Rig->Rebuild();
        if(bFromLobby) ArenaOpponent::Dress(Rig->Body,RemoteBots.Num(),-1);
        Rig->Body->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
        RemoteBots.Add(Rig);
        Lives.Add(0);
    }
    OnSnapshots();
    SyncRemoteOrbs();
    UE_LOG(LogTemp,Display,TEXT("SESSION geometry %s targets=%d"),*Layout,RemoteBots.Num());
}

void FArenaBotList::PostReplicatedAdd(const TArrayView<int32> AddedIndices, int32 FinalSize)
{
    if(auto* State=Owner.Get()) State->OnSnapshots();
}

void FArenaBotList::PostReplicatedChange(const TArrayView<int32> ChangedIndices, int32 FinalSize)
{
    if(auto* State=Owner.Get()) State->OnSnapshots();
}

void FArenaBotList::PreReplicatedRemove(const TArrayView<int32> RemovedIndices, int32 FinalSize)
{
    if(auto* State=Owner.Get()) State->OnSnapshots();
}

void FArenaOrbList::PostReplicatedReceive(const FFastArraySerializer::FPostReplicatedReceiveParameters&)
{
    // Fast array removals swap the last entry into a vacant slot. Reconcile
    // once after all additions, removals and corrections have settled.
    if(auto* State=Owner.Get()) State->SyncRemoteOrbs();
}

struct FArenaRemoteFlights
{
    struct FFlight
    {
        TWeakObjectPtr<UStaticMeshComponent> Shape;
        uint8 Kind=0, Flags=0;
        bool Circuit=false;
        float TrailTimer=0;
        ArenaProjectileArt::FBarrelExit Exit;
    };
    TMap<uint32,FFlight> Active;

    void Sync(AArenaState& State, TArray<FArenaOrbView>& Views,
              TArray<TObjectPtr<UStaticMeshComponent>>& Ordered, bool Circuit)
    {
        Ordered.Reset(Views.Num());
        TSet<uint32,DefaultKeyFuncs<uint32>,TInlineSetAllocator<16>> Seen;
        const double Now=State.GetServerWorldTimeSeconds();
        for(auto& View:Views){
            Seen.Add(View.Id);
            auto& Flight=Active.FindOrAdd(View.Id);
            const FVector Pos=View.PredictAt(Now);
            View.Location=Pos;
            const bool Alt=(View.StyleFlags&1)!=0, Shard=(View.StyleFlags&2)!=0, Relay=(View.StyleFlags&4)!=0;
            const bool Dressed=View.Kind>0 || Circuit || Relay || (View.StyleFlags&8)!=0;
            auto* Orb=Flight.Shape.Get();
            if(!Orb || Flight.Kind!=View.Kind || Flight.Flags!=View.StyleFlags || Flight.Circuit!=Circuit){
                if(Orb) ArenaProjectileArt::Retire(Orb);
                const auto Color=Circuit && View.Kind<ArenaCatalog::CircuitSize ? ArenaCatalog::Circuit[View.Kind].Tint :
                    View.Kind>0 && View.Kind<ArenaCatalog::BaseSize ? ArenaCatalog::Base[View.Kind].Tint : FLinearColor(1,.095f,.01f);
                Orb=State.Panel(Pos,FVector(24),Color,12,false);
                Orb->SetStaticMesh(State.Sphere);
                if(Dressed) ArenaProjectileArt::Dress(Orb,&State,View.Kind,Circuit,View.Field,Alt,Shard,Relay);
                Flight={Orb,View.Kind,View.StyleFlags,Circuit,0.f,{}};
                if(Now-View.LaunchTime<.10) Flight.Exit.Player=View.LaunchPlayer;
                Flight.Exit.RightPort=(View.Id&1)!=0;
            }
            Ordered.Add(Orb);
            if(Dressed){
                float NoEmit=1.f;
                if(View.LaunchPlayer==INDEX_NONE){
                    Flight.Exit.Pose.Reset();
                    Flight.Exit.Finished=true;
                }
                ArenaProjectileArt::Update(Orb,&State,Pos,FVector(View.Velocity),View.Kind,Circuit,View.Field,NoEmit,0.f,Alt,Shard,Relay,FVector(View.BeaconNormal),&Flight.Exit);
            }else{
                Orb->SetWorldLocation(Pos);
                Orb->SetWorldScale3D(FVector(View.Field?.75:.24));
            }
        }
        for(auto It=Active.CreateIterator();It;++It){
            if(Seen.Contains(It.Key())) continue;
            if(auto* Orb=It.Value().Shape.Get()) ArenaProjectileArt::Retire(Orb);
            It.RemoveCurrent();
        }
    }
};

void AArenaState::SyncRemoteOrbs()
{
    if(!Ready || HasAuthority()) return;
    if(!RemoteFlights) RemoteFlights=MakeShared<FArenaRemoteFlights>();
    RemoteFlights->Sync(*this,OrbPositions.Items,RemoteOrbs,ArenaCatalog::IsCircuit(this));
}

void AArenaState::TickRemoteOrbs()
{
    if(HasAuthority() || !Ready) return;
    if(OrbPositions.IsEmpty()) return;
    if(RemoteOrbs.Num()!=OrbPositions.Num()) SyncRemoteOrbs();
    const double Now=GetServerWorldTimeSeconds();
    const bool bCircuit=ArenaCatalog::IsCircuit(this);
    const float Dt=GetWorld()?GetWorld()->GetDeltaSeconds():0.016f;
    for(int32 i=0;i<OrbPositions.Num() && i<RemoteOrbs.Num();++i){
        auto& View=OrbPositions[i];
        const FVector Pos=View.PredictAt(Now);
        View.Location=Pos;
        if(auto* Orb=RemoteOrbs[i].Get()){
            const bool bAlt=(View.StyleFlags&1)!=0;
            const bool bShard=(View.StyleFlags&2)!=0;
            const bool bRelay=(View.StyleFlags&4)!=0;
            if(View.Kind>0 || bCircuit || bRelay || (View.StyleFlags&8)!=0){
                auto& Flight=RemoteFlights->Active.FindChecked(View.Id);
                ArenaProjectileArt::Update(Orb,this,Pos,FVector(View.Velocity),View.Kind,bCircuit,View.Field,Flight.TrailTimer,Dt,bAlt,bShard,bRelay,FVector(View.BeaconNormal),&Flight.Exit);
            }else{
                if(!ActiveFalls.IsEmpty() && !View.Field && Dt>0.f &&
                    FVector::DistSquared(Orb->GetComponentLocation(),Pos)<=FMath::Square(FVector(View.Velocity).Size()*Dt*1.5+4.))
                    TraceRemains(Orb->GetComponentLocation(),Pos,Orb,1.35f);
                Orb->SetWorldLocation(Pos);
            }
        }
    }
}

void AArenaState::OnSnapshots()
{
    if(!Ready || HasAuthority()) return;
    if(HealthItem) HealthItem->SetVisibility(PickupAvailable,true);
    for(int i=0;i<FMath::Min(Snapshot.Num(),RemoteBots.Num());++i){
        auto* Rig=RemoteBots[i].Get();
        const auto& S=Snapshot[i];
        if(S.Life!=Lives[i]){
            Lives[i]=S.Life;
            Rig=NextBotRig(Rig);
            RemoteBots[i]=Rig;
            Rig->Rebuild();
            if(bFromLobby) ArenaOpponent::Dress(Rig->Body,i,-1);
            Rig->Body->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
        }
        if(bFromLobby && !S.Down && !Rig->Fallen)
            ArenaBotMotion::Update(Rig->Body,(FVector(S.Location)-Rig->Body->GetComponentLocation())*20,FRotator(0,S.Yaw+90,0).Vector(),
                FRotator::NormalizeAxis(FRotator::DecompressAxisFromByte(S.AimPitch)),false,ArenaCatalog::View(this,S.Equipped,0).Form);
        if(!Rig->Fallen) Rig->Body->SetWorldLocationAndRotation(S.Location,FRotator(0,S.Yaw,0));
        S.Wounds.PresentGuide(Rig,S.Down,float(GetServerWorldTimeSeconds()),Rules.Spray,uint32(S.Life)*7919u+uint32(i));
        if(S.Down && !Rig->Fallen) Rig->Collapse({0,0,80});
    }
    SyncRemoteOrbs();
}

void AArenaState::Impact_Implementation(int32 Id,int32 Life,FName Bone,FVector_NetQuantize10 Point,FVector_NetQuantizeNormal Normal,uint32 Sequence)
{
    if(HasAuthority() || !RemoteBots.IsValidIndex(Id) || Life!=Lives[Id]) return;
    // The unreliable cue is optional. The snapshot carries authoritative
    // missing regions and elimination energy even when this packet is lost.
    RemoteBots[Id]->PresentImpact({Bone,Point,Normal,FMath::Clamp(Rules.Spray,1.f,3.f),Sequence*7919u,Sequence,false});
}

#if WITH_EDITOR
namespace ArenaIceCaptureProof { void Run(AArenaMode& Mode); }
#endif
#if WITH_EDITOR
namespace ArenaHookNet { void Host(AArenaMode& Mode); }
#endif
void AArenaMode::NetProof(float Dt)
{
    ProofTime+=Dt;
    if(ProofTime>75){
        UE_LOG(LogTemp,Error,TEXT("SESSION timeout phase=%d count=%d"),ProofPhase,Players.Num());
        FPlatformMisc::RequestExit(false); return;
    }
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("GrapplePeer"))){
        ArenaHookNet::Host(*this);
        return;
    }
#endif
    if(FParse::Param(FCommandLine::Get(),TEXT("TeamHandoff"))){
        RunHandoff();
        return;
    }
    if(ProofPhase==6 && Players.Num()==1){
        UE_LOG(LogTemp,Display,TEXT("SESSION reconnect window players=1"));
        ProofPhase=7;
    }
    if(ProofPhase==7 && Players.Num()==2 && Players[1]->bProofAck){
        if(Players[0]->Scorecard()->Frags!=1 || Players[1]->Scorecard()->Frags!=0 || Match->PlayerArray.Num()!=2)
            UE_LOG(LogTemp,Error,TEXT("SESSION reconnect duplicate"));
        UE_LOG(LogTemp,Display,TEXT("SESSION reconnect verified"));
        Match->Notice=TEXT("test-complete");
        ProofPhase=5;
    }
    if(ProofPhase==5 && Players.IsEmpty()){
        UE_LOG(LogTemp,Display,TEXT("SESSION server complete"));
        FPlatformMisc::RequestExit(false); return;
    }
#if WITH_EDITOR
    if(Match->Playlist==TEXT("INSTAFREEZECTF")){
        ArenaIceCaptureProof::Run(*this);
        return;
    }
#endif
    if(Match->FreezeGame()){
        if(Players.Num()!=3) return;
        for(auto& P:Players) if(!P->Scorecard()) return;
        // A rapid join can finish the readiness handshake during spawn
        // protection. Test the real rail only after the target is eligible.
        if((ProofPhase==0 || ProofPhase==12) && Match->BeamGame() && Players[0]->ProtectedNow()) return;
        // Keep the observed action in live play instead of simulating the
        // entire thaw and victory in its replication frame.
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("PulseProof"))){
            if(ProofPhase==0){
                Match->Notice=TEXT("pulse-ready");
                ProofPhase=12;
                return;
            }
            if(ProofPhase==12){
                for(auto& P:Players) if(!P->bProofAck) return;
                for(auto& P:Players) P->bProofAck=false;
                Match->Notice.Reset();
                ProofStart=ProofTime;
                ProofPhase=13;
                TestIceRound(Players[0],Players[1],Players[2]);
                return;
            }
            if(ProofPhase==13 && ProofTime-ProofStart<1.f) return;
        }
#endif
        if(ProofPhase==0 || ProofPhase==13){
            if(ProofPhase==0) TestIceRound(Players[0],Players[1],Players[2]);
            // Simultaneous last freezes are a draw, never a point for the
            // first player in the replicated roster. Then play to the goal.
            for(auto& P:Players){P->bProofAck=false; HurtPlayer(P,100);}
            UpdateFrozen(.05f);
            Match->Notice=TEXT("ice-series");
            ProofPhase=14;
        }else if(ProofPhase==14){
            for(const auto& P:Players) if(!P->bProofAck || P->ProtectedNow()) return;
            if(Match->Warmup>0) return;
            for(auto& P:Players) P->bProofAck=false;
            HurtPlayer(Players[0],100,Players[1]); HurtPlayer(Players[2],100,Players[1]);
            UpdateFrozen(.05f);
            if(Match->Winner>=0){
                if(!Players[0]->Frozen || !Players[2]->Frozen || Match->Winner!=1 ||
                   Match->TeamScores!=FIntPoint(0,Match->Rules.Goal) || Players[1]->Scorecard()->Frags)
                    UE_LOG(LogTemp,Error,TEXT("SESSION ice failed series win"));
                Match->Notice=TEXT("ice-ready");
                ProofPhase=11;
                return;
            }
        }else if(ProofPhase==11 && Players[0]->bProofAck && Players[1]->bProofAck && Players[2]->bProofAck){
            UE_LOG(LogTemp,Display,TEXT("SESSION team verified %s %s red=0 blue=%d"),*Match->Layout,*Match->Playlist,Match->TeamScores.Y);
            Match->Notice=TEXT("test-complete");
            ProofPhase=5;
        }
        if(ProofPhase==14){
            // An attack during the break must not change the new roster.
            HurtPlayer(Players[0],100,Players[1]);
            UpdateFrozen(.05f);
            if(Match->Warmup<=0 || Match->TeamScores!=FIntPoint(0,Match->RoundNumber-2) ||
               Players.ContainsByPredicate([](const auto& P){
                   return P->Health!=100 || P->Frozen || P->Thaw || P->ThawSeconds || P->Shield ||
                       P->Scorecard()->Deaths || P->Scorecard()->Frags;
               })) UE_LOG(LogTemp,Error,TEXT("SESSION ice failed reset"));
        }
        return;
    }
    if(Players.Num()!=2) return;
    auto* A=Players[0].Get();
    auto* B=Players[1].Get();
    if(!A->Scorecard() || !B->Scorecard()) return;
    if(FParse::Param(FCommandLine::Get(),TEXT("DmProof"))){CheckDeathmatch(A,B);return;}
#if !UE_BUILD_SHIPPING
    if(ProofPhase<=0 && FParse::Param(FCommandLine::Get(),TEXT("SaltReloadProof"))){
        if(auto* Salt=Cast<ASaltRunMode>(this); Salt && !Salt->RunReloadProof()) return;
    }
    if(ProofPhase<=0 && FParse::Param(FCommandLine::Get(),TEXT("SaltThrowProof"))){
        if(auto* Salt=Cast<ASaltRunMode>(this); Salt && !Salt->RunThrowProof()) return;
    }
#endif
    if(Match->TeamGame()){
        if(ProofPhase==0){
            if(FParse::Param(FCommandLine::Get(),TEXT("JumpProof"))){
                Match->Notice=TEXT("jump-required");
                A->ObserveJumpProof(Dt,false);
                B->ObserveJumpProof(Dt,false);
                if(!A->bProofLanded || !B->bProofLanded || !A->bProofAck || !B->bProofAck) return;
                A->bProofAck=B->bProofAck=false;
                Match->Notice=TEXT("");
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("RuleProof"))) RunRuleCheck(A,B);
            if(!CheckTeamRules(A,B)){
                UE_LOG(LogTemp,Error,TEXT("SESSION team check failed mode=%s"),*Match->Playlist);
                FPlatformMisc::RequestExit(false); return;
            }
            Match->Notice=TEXT("team-ready");
            ProofPhase=10;
        }else if(ProofPhase==10 && A->bProofAck && B->bProofAck){
            UE_LOG(LogTemp,Display,TEXT("SESSION team verified %s %s red=%d blue=%d"),*Match->Layout,*Match->Playlist,Match->TeamScores.X,Match->TeamScores.Y);
            Match->Notice=TEXT("test-complete");
            ProofPhase=5;
        }
        return;
    }
    if(ProofPhase==0){
        if(A->Scorecard()==B->Scorecard() || FMath::Abs(A->GetActorLocation().X-Spawn.X)<40 ||
           FMath::Abs(B->GetActorLocation().X-1060)<40) return;
        if(Match->BeamGame()){
            if(B->ProtectedNow()) return;
            A->SetActorLocation({-950,0,92});
            B->SetActorLocation({-450,0,92});
            A->GetController()->SetControlRotation(FRotator(0,180,0));
            A->ServerPulse(false);
            A->GetController()->SetControlRotation(FRotator(0,0,0));
            A->ServerPulse(false);
            if(B->Health!=100) UE_LOG(LogTemp,Error,TEXT("SESSION beam cooldown failed"));
            A->LastAccepted=-1;
            A->ServerPulse(false);
            if(B->Health>0 || A->Scorecard()->Frags!=1)
                UE_LOG(LogTemp,Error,TEXT("SESSION insta hit failed health=%d frags=%d"),B->Health,A->Scorecard()->Frags);
            ProofPhase=2;return;
        }
        HurtPlayer(A,25); HurtPlayer(B,30);
        ProofStart=ProofTime; ++ProofPhase;
    }else if(ProofPhase==1 && ProofTime-ProofStart>.6f){
        if(A->Health!=75 || B->Health!=70) UE_LOG(LogTemp,Error,TEXT("SESSION independent damage failed"));
        const FVector Supply=HealthItem->GetComponentLocation();
        if(!ClaimSupply(A,Supply) || ClaimSupply(B,Supply) || A->Health!=100 || B->Health!=70)
            UE_LOG(LogTemp,Error,TEXT("SESSION supply contention failed"));
        HurtPlayer(B,100,A); HurtPlayer(B,100,A);
        ++ProofPhase;
    }else if(ProofPhase==2 && B->Health==100){
        HurtPlayer(A,100,B);
        ++ProofPhase;
    }else if(ProofPhase==3 && A->Health==100){
        for(AArenaRunner* P:Players)
            if(P->Scorecard()->Frags!=1 || P->Scorecard()->Deaths!=1)
                UE_LOG(LogTemp,Error,TEXT("SESSION score failed"));
        UE_LOG(LogTemp,Display,TEXT("SESSION server scores verified"));
        Match->Notice=TEXT("scores-ready");
        ++ProofPhase;
    }else if(ProofPhase==4 && A->bProofAck && B->bProofAck){
        if(!bStress){
            Match->Rules.Goal=2;
            Award(A); Award(B);
            if(Match->Winner!=A->Scorecard()->GetPlayerId() || A->Scorecard()->Frags!=2 || B->Scorecard()->Frags!=1)
                UE_LOG(LogTemp,Error,TEXT("SESSION finish order failed"));
            UE_LOG(LogTemp,Display,TEXT("SESSION contention and ordered finish checked"));
        }
        Match->Notice=bStress?TEXT("return-window"):TEXT("test-complete");
        ProofPhase=bStress?6:5;
    }
}

void AArenaRunner::ServerProofAck_Implementation()
{
    if(auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>(); Mode && Mode->bNetProof) bProofAck=true;
#if WITH_EDITOR
    if(auto* State=GetWorld()->GetGameState<AArenaState>(); State && State->Playlist=="CTF" &&
       FParse::Param(FCommandLine::Get(),TEXT("RelayRolesProof"))) bProofAck=true;
    if(auto* State=GetWorld()->GetGameState<AArenaState>(); State && State->Playlist=="SALTRUN" &&
       (FParse::Param(FCommandLine::Get(),TEXT("SaltTransferProof")) ||
        FParse::Param(FCommandLine::Get(),TEXT("SaltFollowProof")) ||
        FParse::Param(FCommandLine::Get(),TEXT("SaltRejoinProof")))) bProofAck=true;
#endif
}

void AArenaMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& ID,FString& ErrorMessage)
{
    Super::PreLogin(Options,Address,ID,ErrorMessage);
    if(!Match && ErrorMessage.IsEmpty()){
        ErrorMessage=TEXT("Server starting up. Please retry in a moment.");
        return;
    }
    const bool ListenDM=ArenaTeams::HostedDeathmatch(*this);
    if((ListenDM || ArenaTeams::Hosted(*this)) && (ErrorMessage.IsEmpty() || ErrorMessage==TEXT("Server full."))){
        if(GetNumPlayers()>=ArenaTeams::HumanSlots(Match->BotSlots))
            ErrorMessage=ListenDM?TEXT("Arena full. All human slots in this Deathmatch room are taken."):
                TEXT("Arena full. All human slots in this team room are taken.");
        else if(UGameplayStatics::GetIntOption(Options,TEXT("SpectatorOnly"),0)!=0)
            ErrorMessage=ListenDM?TEXT("This Deathmatch room requires a player slot."):
                TEXT("This team room requires a player slot.");
    }
    if(Match && Match->bFromLobby && ErrorMessage.IsEmpty()){
        const FString Pack=ArenaCatalog::Profile(Match);
        ArenaCatalog::CheckPeer(Options,ErrorMessage,Pack);
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("CatalogAdmissionProof")))
            UE_LOG(LogTemp,Display,TEXT("CATALOG_ADMIT pack=%s result=%s"),*Pack,ErrorMessage.IsEmpty()?TEXT("accepted"):TEXT("rejected"));
#endif
    }
    if(ErrorMessage.IsEmpty() && bCommunityRequested){
        if(ActiveCommunityPin.IsEmpty()) ErrorMessage=UArenaInstance::CommunityUnavailable;
        else if(!ActiveCommunityPin.Equals(UGameplayStatics::ParseOption(Options,TEXT("ArenaCommunity")),ESearchCase::CaseSensitive))
            ErrorMessage=ActiveCommunityPlan.Mismatch(UGameplayStatics::ParseOption(Options,TEXT("ArenaBases")));
    }
    if(!ErrorMessage.IsEmpty()) {
#if WITH_EDITOR
        UE_LOG(LogTemp,Display,TEXT("COMMUNITY_ADMIT result=rejected"));
#endif
        return;
    }
    int32 MaxPlayers=0;
    FString Hash;
    if(FParse::Value(FCommandLine::Get(),TEXT("ArenaMaxPlayers="),MaxPlayers) && MaxPlayers>0 && GetNumPlayers()>=MaxPlayers)
        ErrorMessage=TEXT("Arena full. Choose another host or wait for a free slot.");
    else if(FParse::Value(FCommandLine::Get(),TEXT("RequireProfileHash="),Hash) &&
        !Hash.Equals(UGameplayStatics::ParseOption(Options,TEXT("ArenaRulesHash")),ESearchCase::IgnoreCase))
        ErrorMessage=TEXT("Profile mismatch. Install the host's rules version and reconnect.");
#if WITH_EDITOR
    UE_LOG(LogTemp,Display,TEXT("COMMUNITY_ADMIT result=%s"),ErrorMessage.IsEmpty()?TEXT("accepted"):TEXT("rejected"));
#endif
}

void AArenaState::InstallPane()
{
    if(Layout!="PumpHouse" && Layout!="Spillway" && Layout!="Saltworks") return;
    if(!Window) Window=GetWorld()->SpawnActor<AImpactRig>();
    // Leave the lower gallery through lane (Y 1390) clear, including the frame feet.
    const FVector Center=Layout=="Saltworks"?FVector(1050,2490,104):Layout=="PumpHouse"?FVector(700,1515,104):FVector(-1470,1570,104);
    Window->BuildArenaPane(Center,FRotator(0,-90,0));
    if(PaneBroken) OnPane();
}

void AArenaState::OnPane()
{
    if(!Window) return;
    if(!PaneBroken){ InstallPane(); return; }
    if(Playlist=="SALTRUN"){
        // A penetrating round fractures the pane without a lab explosion.
        Window->BreakPane(Window->PaneCenter,true);
        return;
    }
    Window->BlastAt(Window->PaneCenter+Window->PaneNormal*36.);
    Window->BreakPane(Window->PaneCenter,true,true);
}

void AArenaMode::BreakWindow()
{
    if(!Match || !Match->Window || Match->PaneBroken) return;
    Match->PaneBroken=true;
    PaneReset=8;
    Match->OnPane();
    Match->ForceNetUpdate();
}

void AArenaRunner::ServerReturnProof_Implementation()
{
    if(auto* M=GetWorld()->GetAuthGameMode<AArenaMode>(); M && M->bNetProof && M->ProofPhase==7)
        bProofAck=true;
}

void AArenaMode::UpdateHost(float Dt)
{
    if(Match->Winner>=0) ResultsTime+=Dt;
    if((HostCheck-=Dt)>0) return;
    HostCheck=.25f;
    const bool Stop=!StopMarker.IsEmpty() && IFileManager::Get().FileExists(*StopMarker);
    if(!Stop && !(HostLimit>0 && (GetWorld()->GetTimeSeconds()>=HostLimit || ResultsTime>=5))) return;
    UE_LOG(LogTemp,Display,TEXT("HOST graceful exit map=%s reason=%s"),*Match->Layout,Stop?TEXT("operator"):TEXT("rotation"));
    FPlatformMisc::RequestExit(false);
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaVFX.h"
#include "Engine/Engine.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFlightVisualTest,"ModArena.Gear.FlightVisuals",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaFlightVisualTest::RunTest(const FString&)
{
    AArenaState* State=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts())
        if(auto* World=Context.World(); Context.WorldType==EWorldType::Game && World && World->GetNetMode()==NM_Standalone)
            State=World->GetGameState<AArenaState>();
    if(!State || !State->Alloy || !State->Sphere){AddError(TEXT("Needs isolated game world"));return false;}
    FArenaRemoteFlights Flights;
    TArray<FArenaOrbView> Views;
    TArray<TObjectPtr<UStaticMeshComponent>> Ordered;
    auto Sync=[&](){Flights.Sync(*State,Views,Ordered,false);};
    for(uint8 Kind:{4,5,8}){
        auto& V=Views.AddDefaulted_GetRef();
        V.Id=100+Kind;
        V.Kind=Kind;
        V.Origin=FVector(0,0,160);
        V.Velocity=FVector(1200,0,0);
        V.LaunchTime=State->GetServerWorldTimeSeconds();
    }
    Sync();
    auto* Grenade=Ordered[0].Get();
    auto* Rocket=Ordered[1].Get();
    auto* Plasma=Ordered[2].Get();
    TestEqual(TEXT("Comet canister"),GetNameSafe(Grenade->GetStaticMesh()),FString("SM_Proj_Grenade"));
    TestEqual(TEXT("Vortex warhead"),GetNameSafe(Rocket->GetStaticMesh()),FString("SM_Proj_Rocket"));
    TestTrue(TEXT("Plasma hides placeholder"),Plasma->GetComponentScale().GetMax()<=.0011);
    TArray<USceneComponent*> Parts;
    Plasma->GetChildrenComponents(false,Parts);
    bool Shell=false;
    for(auto* Part:Parts){
        if(auto* Mesh=Cast<UProceduralMeshComponent>(Part))
            Shell=Mesh->GetNumSections()==2 && Mesh->GetMaterial(0) &&
                Mesh->GetMaterial(0)->GetBlendMode()==BLEND_Translucent;
    }
    TestTrue(TEXT("Translucent shell and separate hot core"),Shell);
    Flights.Active.FindChecked(108).TrailTimer=.021f;
    Views.RemoveAtSwap(0);
    Sync();
    TestTrue(TEXT("Removing first item preserves both surviving models"),Ordered.Num()==2 &&
        Ordered[0]==Plasma && Ordered[1]==Rocket && !IsValid(Grenade));
    TestTrue(TEXT("Trail follows network id"),Flights.Active.Num()==2 &&
        Flights.Active.FindChecked(108).TrailTimer==.021f);
    Views[0].Id=122;
    Views[0].Kind=4;
    Sync();
    TestTrue(TEXT("Same count replacement retires old children"),!IsValid(Plasma) &&
        GetNameSafe(Ordered[0]->GetStaticMesh())==TEXT("SM_Proj_Grenade") && Flights.Active.FindChecked(122).TrailTimer==0);
    for(auto* Part:Parts) TestFalse(TEXT("Light and chassis retired"),IsValid(Part));
    Views.Reset();
    Sync();
    TestTrue(TEXT("Empty replication clears flight state"),Ordered.IsEmpty() && Flights.Active.IsEmpty() && !IsValid(Rocket));

    FArenaNiagaraPool FX;
    for(bool Reduced:{true,false}){
        FX.SpawnSmokePuff(State,FVector::ZeroVector,-FVector::UnitX(),FLinearColor::White,1,Reduced);
        TestEqual(TEXT("Reduced effects suppress smoke"),FX.Smokes.Num(),Reduced?0:1);
    }
    FX.Update(.05f,false);
    if(!FX.Smokes.Num() || !FX.Smokes[0].Puff.IsValid()) return false;
    auto* Smoke=FX.Smokes[0].Puff.Get();
    TestTrue(TEXT("Translucent exhaust never uses the opaque sphere"),Smoke->IsVisible() &&
        Smoke->GetStaticMesh()!=State->Sphere && Smoke->GetMaterial(0)->GetBlendMode()==BLEND_Translucent &&
        Smoke->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
    FX.Update(.6f,false);
    TestFalse(TEXT("Exhaust expires"),Smoke->IsVisible());
    Smoke->DestroyComponent();
    return !HasAnyErrors();
}
#endif
