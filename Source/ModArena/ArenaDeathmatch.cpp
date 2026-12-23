#include "ArenaMode.h"
#include "Components/StaticMeshComponent.h"
#include "GoreLab.h"
#include "UnrealClient.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Controller.h"

void AArenaMode::BotContact(int32 Index,AArenaRunner* P,int32 Amount,const FHitResult* Contact,bool Heavy,bool Burst,EArenaFatalSource FatalSource)
{
    if(!P || P->Health<=0 || Match->Winner>=0 || !Stats.IsValidIndex(Index)) return;
    HurtPlayer(P,Amount,nullptr,Contact,Heavy,Burst,false,FatalSource);
    if(P->Health>0 || !Match->BotCards.IsValidIndex(Index)) return;
    const int32 Frags=++Match->BotCards[Index].X;
    const int32 Id=AArenaState::BotId(Index);
    Match->Announce("frag",Id,P->Scorecard()?P->Scorecard()->GetPlayerId():-1);
    Record(TEXT("score.frags"),nullptr,Frags,Id);
    if(Frags>=Match->Rules.Goal){
        Match->Winner=Id;
        Match->ForceNetUpdate();
        Record(TEXT("round.win"),nullptr,Frags,Id);
        OnRoundComplete();
    }else if(Match->Overtime) ResolveDeadline(Id);
}

void AArenaMode::RestartDeathmatch()
{
    Record(TEXT("round.close"));
    StatsWriter.Reset();
    ResultsDelay=ResultsTime=PickupTime=PaneReset=NextSnapshot=0;
    Match->Winner=-1;
    Match->Elapsed=0;
    Match->Overtime=false;
    Match->Announcements.Reset();
    Match->Warmup=bNetProof?0.f:2.f;
    Match->PickupAvailable=true;
    Match->Notice.Reset();
    bFirstBloodAwarded=false;
    ++Match->RoundNumber;
    BeginStats();
    if(HealthItem) HealthItem->SetVisibility(true,true);
    if(Match->PaneBroken){Match->PaneBroken=false;Match->OnPane();}
    for(auto& Orb:Orbs) if(Orb.Visual.IsValid()) Orb.Visual->DestroyComponent();
    Orbs.Reset();
    Match->OrbPositions.Reset();
    Match->Snapshot.Reset();
    for(auto& Card:Match->BotCards) Card=FIntPoint::ZeroValue;
    for(int32 I=0;I<Bots.Num();++I) RespawnBot(I);
    for(auto& P:Players){
        if(!IsValid(P.Get())) continue;
        auto* Card=P->Scorecard();
        if(!Card) continue;
        Card->Frags=Card->Deaths=0;
        Card->SetScore(0);
        Card->ForceNetUpdate();
        P->LastAccepted=-1;
        P->PadDelay=P->JumpQueue=0;
        P->MultiKillStreak=0;
        P->LastFragServerTime=-100.0;
        Record(TEXT("participant.join"),P,Card->Team);
        ResetRunner(P);
    }
    Match->ForceNetUpdate();
}

void AArenaMode::CheckDeathmatch(AArenaRunner* A,AArenaRunner* B)
{
    if(ProofPhase==5) return;
    if(Match->BotCards.IsEmpty() || Match->Playlist!="DM"){
        UE_LOG(LogTemp,Error,TEXT("SESSION DM requires active opponents"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(!ProofPhase) Match->Notice=TEXT("dm-ready");
    if(!A->bProofAck || !B->bProofAck) return;
    A->bProofAck=B->bProofAck=false;
    switch(ProofPhase++){
    case 0:{
        Match->Rules.Goal=2;
        B->SetActorLocation(Bots[0]->Origin+FVector(-175,0,92));
        B->GetController()->SetControlRotation((Bots[0]->Body->GetBoneLocation("spine_03")-B->Eyes->GetComponentLocation()).Rotation());
        // Exercise a genuine piercing rail for the full-fragment network proof.
        constexpr uint8 PrismSlot=7;
        for(int32 Attempt=0;Attempt<2;++Attempt)
            PlayCore(B,PrismSlot,false,B->Eyes->GetComponentLocation(),B->GetControlRotation().Vector());
        if(B->Scorecard()->Frags!=1 || Match->BotCards[0].Y!=1 || !Stats[0].Wounds.bShatter){
            UE_LOG(LogTemp,Error,TEXT("SESSION DM bot elimination failed"));
            FPlatformMisc::RequestExit(false);
            return;
        }
        Stats[0].Respawn=50;
        BreakWindow();
        PaneReset=50;
        HurtPlayer(B,100,A);
        BotContact(0,A,100);
        BotContact(0,A,100);
        Match->Notice=TEXT("bot-tie");
        break;}
    case 1:
        ResetRunner(A);
        BotContact(0,A,100);
        Award(B);
        if(B->Scorecard()->Frags!=1) UE_LOG(LogTemp,Error,TEXT("SESSION DM post-win score"));
        Match->Notice=TEXT("bot-win");
        break;
    case 2:
        RestartDeathmatch();
        Match->Notice=TEXT("dm-clean");
        break;
    case 3:
        HurtPlayer(B,100,A);
        ResetRunner(B);
        HurtPlayer(B,100,A);
        Match->Notice=TEXT("player-win");
        break;
    case 4:
        UE_LOG(LogTemp,Display,TEXT("SESSION DM rematch verified %s"),*Match->Layout);
        Match->Notice=TEXT("test-complete");
        break;
    }
    Match->ForceNetUpdate();
}

void AArenaMode::ReviewDeathmatch()
{
    if(Bots.IsEmpty() || Match->Layout!="PumpHouse"){
        UE_LOG(LogTemp,Error,TEXT("PREVIEW requires Pump House DM"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    auto* P=Players[0].Get();
    auto* Target=Bots[0].Get();
    const int32 Frame=Stage++-90;
    const int32 Preset=FMath::Max(Frame,0)/52;
    P->bPractice=true;
    P->GetCharacterMovement()->DisableMovement();
    P->SetActorLocation(Target->Origin+FVector(-168,0,92));
    P->GetController()->SetControlRotation(FRotator(-17,0,0));
    P->PlayerFov=84;
    Match->Warmup=0;
    Match->Elapsed=12;
    if(Frame<0) return;
    if(Frame<156){
        const int32 Step=Frame%52;
        if(!Step){
            RespawnBot(0);
            Target=Bots[0].Get();
            Target->Body->SetWorldRotation(FRotator(0,90,0));
            P->EffectsPreset=Preset;
            P->bReduced=Preset==0;
        }
        if(Step==10){
            P->GetController()->SetControlRotation((Target->Body->GetBoneLocation("spine_03")-P->Eyes->GetComponentLocation()).Rotation());
            Pulse(P,true);
            if(P->Scorecard()->Frags!=Preset+1 || Match->BotCards[0].Y!=Preset+1 ||
               Stats[0].Wounds.bShatter || !Target->Fallen || !Target->Removed.IsEmpty())
                UE_LOG(LogTemp,Error,TEXT("PREVIEW outcome mismatch at preset %d"),Preset);
        }
        const FString Name=FString::Printf(TEXT("DmPreviewFrames/Frame%04d.png"),Frame);
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Name,false,false);
    }else if(Frame==158){
        UE_LOG(LogTemp,Display,TEXT("PREVIEW complete frames=156"));
        FPlatformMisc::RequestExit(false);
    }
}
