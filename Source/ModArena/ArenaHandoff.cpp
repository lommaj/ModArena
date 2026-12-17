#include "ArenaMode.h"
#include "GoreLab.h"
#include "GameFramework/PlayerController.h"

void AArenaMode::RunHandoff()
{
    if(ProofPhase==5){
        if(Players.IsEmpty()){
            UE_LOG(LogTemp,Display,TEXT("SESSION server complete"));
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    const bool Flag=Match->Flags.Num()==2;
    for(auto& P:Players) if(!P->Scorecard()) return;
    if(ProofPhase==0 && Players.Num()==3){
        auto* Out=Players[0].Get();
        Departing=Out->Scorecard()->GetPlayerId();
        if(Flag){
            Out->SetActorLocation(HomeFlags[1]+FVector(0,0,88));
            UpdateObjectives(0);
        }else{
            Out->SetActorLocation({-580,0,92});
            Players[2]->SetActorLocation({-1120,140,92});
            HurtPlayer(Out,100,Players[1]);
        }
        Match->Notice=TEXT("handoff");
        ProofPhase=1;
    }else if(ProofPhase==1 && Players.Num()==3){
        for(const auto& P:Players) if(!P->bProofAck) return;
        Match->Notice=TEXT("exit-carrier");
        ProofPhase=2;
    }else if(ProofPhase==2 && Players.Num()==2){
        if(Flag && !Match->Flags[1].Home()) UE_LOG(LogTemp,Error,TEXT("SESSION orphaned flag"));
        for(auto& P:Players) if(P->Frozen || P->Scorecard()->GetPlayerId()==Departing)
            UE_LOG(LogTemp,Error,TEXT("SESSION orphaned player"));
        Match->Notice=TEXT("rejoined");
        ProofPhase=3;
    }else if(ProofPhase==3 && Players.Num()==3 && Players[2]->bProofAck){
        AArenaRunner* Late=Players[2];
        AArenaRunner* Guard=Players[0];
        if(Match->PlayerArray.Num()!=3 || Late->Scorecard()->GetPlayerId()==Departing || Late->Frozen ||
           Late->Scorecard()->Team!=0 || Late->Health!=100 || Late->Scorecard()->Frags)
            UE_LOG(LogTemp,Error,TEXT("SESSION late state failed"));
        if(Flag){
            Match->TimeLimit=1;
            UpdateObjectives(0);
            if(!Match->Overtime) UE_LOG(LogTemp,Error,TEXT("SESSION missed overtime"));
            Late->SetActorLocation(HomeFlags[1]+FVector(0,0,88));
            UpdateObjectives(0);
            Late->SetActorLocation(CaptureZones[0]+FVector(0,0,88));
            UpdateObjectives(0);
            if(Match->Winner!=0 || Match->TeamScores.X!=1)
                UE_LOG(LogTemp,Error,TEXT("SESSION overtime capture failed"));
        }else{
            // The replacement remains a full participant between points.
            if(Match->Warmup>0 || Late->ProtectedNow()) return;
            HurtPlayer(Late,100,Guard);
            HurtPlayer(Players[1],100,Guard);
            UpdateFrozen(.1f);
            if(Match->Winner<0) return;
            if(Match->Winner!=1 || Match->TeamScores!=FIntPoint(0,Match->Rules.Goal))
                UE_LOG(LogTemp,Error,TEXT("SESSION freeze finish failed"));
        }
        UE_LOG(LogTemp,Display,TEXT("SESSION team verified %s %s handoff"),*Match->Layout,*Match->Playlist);
        Match->Notice=TEXT("test-complete");
        ProofPhase=5;
    }
}

void AArenaMode::RunRuleCheck(AArenaRunner* A,AArenaRunner* B)
{
    if(!Match->Window || Match->Playlist!="TDM" || Match->Rules.Switches!=15){
        UE_LOG(LogTemp,Error,TEXT("SESSION rule proof requires TDM with glass and all switches"));
        return;
    }
    const FVector Pane=Match->Window->PaneCenter;
    auto Aim=[&](){
        A->SetActorLocation(Pane+FVector(0,-145,-14));
        A->GetController()->SetControlRotation(FRotator(-14,90,0));
        B->SetActorLocation(Pane+FVector(0,145,-14));
    };
    Aim();
    Match->Rules.Switches=0;
    Pulse(A,false);
    if(!Match->PaneBroken || B->Health!=100) UE_LOG(LogTemp,Error,TEXT("SESSION pane failed to stop pulse"));
    Match->PaneBroken=false;
    Match->OnPane();
    Match->Rules.Switches=15;
    Aim();
    A->LastAccepted=-1;
    A->ServerPulse(false);
    A->ServerPulse(false);
    if(!Match->PaneBroken || B->Health!=64) UE_LOG(LogTemp,Error,TEXT("SESSION pane single-hit failed health=%d"),B->Health);
    ResetRunner(A);
    ResetRunner(B);
    Match->PaneBroken=false;
    Match->OnPane();
    A->GetController()->SetControlRotation(FRotator(-85,0,0));
    A->LastAccepted=-1;
    // The base starter has no heavy RPC. Test a real blast contact separately.
    A->ServerPulse(true);
    if(A->LastAccepted!=-1) UE_LOG(LogTemp,Error,TEXT("SESSION starter accepted alternate"));
    FHitResult Floor;
    const FVector From=A->GetActorLocation();
    GetWorld()->LineTraceSingleByChannel(Floor,From,From-FVector(0,0,200),ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(ArenaJumpProof),false,A));
    BoostFromContact(A,Floor);
    auto* Move=A->GetCharacterMovement();
    const FVector First=Move->PendingLaunchVelocity;
    A->ServerPulse(true);
    if(First.Z<900 || !Move->PendingLaunchVelocity.Equals(First))
        UE_LOG(LogTemp,Error,TEXT("SESSION host boost cadence or direction failed"));
    Move->PendingLaunchVelocity=FVector::ZeroVector;
    UE_LOG(LogTemp,Display,TEXT("SESSION switch proof complete %s"),*Match->Layout);
}
