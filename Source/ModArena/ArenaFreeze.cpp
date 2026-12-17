#include "ArenaMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

void AArenaMode::FreezeRunner(AArenaRunner* Victim,AArenaRunner* Source)
{
    if(Victim->Frozen) return;
    Victim->Frozen=true;
    Victim->ThawSeconds=0;
    Victim->Thaw=0;
    Victim->GetCharacterMovement()->DisableMovement();
    Victim->RefreshFrost();
    Victim->ForceNetUpdate();
    Record(TEXT("objective.freeze"),Victim,Victim->Scorecard()->Team);
    if(Source) Source->Feedback(1);
}

void AArenaMode::UpdateFrozen(float Dt)
{
    if(!HasAuthority() || !Match || !Match->FreezeGame() || Match->Winner>=0 ||
        Match->Warmup>0 || Match->bLobbyOpen) return;
    auto Playing=[](const AArenaRunner* P){
        auto* Card=IsValid(P)?P->Scorecard():nullptr;
        return Card && !Card->IsOnlyASpectator() && FMath::IsWithinInclusive(Card->Team,0,1);
    };
    int32 Present[2]={},Active[2]={};
    TArray<AArenaRunner*> Restored;
    for(const auto& P:Players){
        if(!Playing(P)) continue;
        const int32 T=P->Scorecard()->Team;
        ++Present[T];
        P->Shield=FMath::Max(0.f,P->Shield-Dt);
        if(!P->Frozen){++Active[T];continue;}
        bool Near=false;
        for(const auto& Ally:Players){
            if(!Playing(Ally) || Ally->Frozen || Ally->Scorecard()->Team!=T ||
               FVector::DistSquared(P->GetActorLocation(),Ally->GetActorLocation())>180.*180.) continue;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(Thaw),false,P.Get());
            Query.AddIgnoredActor(Ally.Get());
            if(!GetWorld()->LineTraceTestByChannel(P->GetActorLocation(),Ally->GetActorLocation(),ECC_Visibility,Query)){
                Near=true; break;
            }
        }
        P->ThawSeconds=Near?P->ThawSeconds+Dt:0;
        P->Thaw=uint8(FMath::Clamp(P->ThawSeconds*50.f,0.f,100.f));
        if(P->ThawSeconds>=2.f) Restored.Add(P);
    }
    for(auto* P:Restored){
        P->Health=100;
        P->Thaw=0;
        P->ThawSeconds=0;
        P->Shield=1;
        P->Frozen=false;
        P->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
        P->RefreshFrost();
        P->ForceNetUpdate();
        ++Active[P->Scorecard()->Team];
        Record(TEXT("objective.thaw"),P,P->Scorecard()->Team);
    }
    if(!Present[0] || !Present[1] || (Active[0] && Active[1])) return;
    // Resolve after all thaws, once per round, independent of roster order.
    const int Side=Active[0]?0:Active[1]?1:INDEX_NONE;
    if(Side!=INDEX_NONE){
        for(const auto& P:Players){
            if(!Playing(P) || P->Frozen || P->Scorecard()->Team!=Side) continue;
            ScoreTeam(P);
            break;
        }
        // Keep the final frozen poses through results. Rematch creates a
        // fresh world, while earlier rounds keep this roster and score.
        if(Match->Winner>=0) return;
    }
    ++Match->RoundNumber;
    Match->Warmup=2.f;
    Match->Announcements.Reset();
    for(const auto& P:Players){
        if(!Playing(P)) continue;
        P->Frozen=false;
        P->Thaw=0;
        P->ThawSeconds=0;
        P->RefreshFrost();
        P->StopJumping();
        P->PadDelay=P->JumpQueue=0;
        P->LastAccepted=-1;
        ResetRunner(P);
        P->ForceNetUpdate();
    }
    if(Match->PaneBroken){
        PaneReset=0;
        Match->PaneBroken=false;
        Match->OnPane();
    }
    PickupTime=0;
    Match->PickupAvailable=true;
    if(HealthItem) HealthItem->SetVisibility(true,true);
    Match->Announce(Side==INDEX_NONE?FName("ice.draw"):FName("ice.point"),INDEX_NONE,Side);
    Match->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("ICE reset round=%d point=%d score=%d-%d goal=%d"),
        Match->RoundNumber,Side,Match->TeamScores.X,Match->TeamScores.Y,Match->Rules.Goal);
}

void AArenaMode::TestIceRound(AArenaRunner* A,AArenaRunner* B,AArenaRunner* C)
{
    auto Require=[](bool Passed,const TCHAR* Check){
        if(!Passed) UE_LOG(LogTemp,Error,TEXT("SESSION ice failed %s"),Check);
    };
    Require(A->Scorecard()->Team==0 && B->Scorecard()->Team==1 && C->Scorecard()->Team==0,TEXT("teams"));
    A->SetActorLocation({-950,0,92});
    B->SetActorLocation({-450,0,92});
    C->SetActorLocation({-950,120,92});
    B->GetController()->SetControlRotation(FRotator(0,180,0));
    Pulse(B,false);
    Require(A->Frozen==Match->BeamGame(),TEXT("beam variant"));
    if(!A->Frozen) HurtPlayer(A,100,B);
    HurtPlayer(A,100,B);
    UpdateFrozen(1);
    Require(A->Frozen && A->Thaw==50 && !B->Scorecard()->Frags,TEXT("half thaw"));
    UpdateFrozen(1);
    HurtPlayer(A,100,B);
    Require(!A->Frozen && A->Health==100,TEXT("protected"));
    UpdateFrozen(1.1f);
    Require(Match->TeamScores==FIntPoint::ZeroValue && Match->Winner<0 && Match->Rules.Goal>=3,TEXT("early point"));
}
