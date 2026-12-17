#include "ArenaMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

// Called only after a completed rescue or a full-team freeze. Keep the
// original world position for clients even when the round immediately resets.
void AArenaMode::BreakIce(AArenaRunner* Victim)
{
    const FVector Push=Victim->FreezePush.IsNearlyZero()?FVector::ForwardVector:Victim->FreezePush;
    const int32 IceSeed=(uint32(Victim->Scorecard()->GetPlayerId())*7919u+uint32(++Victim->IceSequence)*3571u)&0x7fffffff;
    Victim->BreakEffect(Victim->GetActorLocation()+FVector(0,0,11),Push,IceSeed);
}

void AArenaMode::FreezeRunner(AArenaRunner* Victim,AArenaRunner* Source)
{
    if(Victim->Frozen) return;
    Victim->FreezePush=Source?(Victim->GetActorLocation()-Source->GetActorLocation()).GetSafeNormal2D():FVector::ForwardVector;
    Victim->IceBroken=false;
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
        P->Thaw=uint8(FMath::Clamp(P->ThawSeconds*(100.f/3.f),0.f,100.f));
        if(P->ThawSeconds>=3.f) Restored.Add(P);
    }
    for(auto* P:Restored){
        BreakIce(P);
        Record(TEXT("objective.thaw"),P,P->Scorecard()->Team);
        P->Thaw=0;
        P->ThawSeconds=0;
        P->StopJumping();
        P->PadDelay=P->JumpQueue=0;
        ResetRunner(P);
        P->Frozen=false;
        P->Shield=1;
        P->UpdateProtectionCue();
        P->RefreshFrost();
        P->ForceNetUpdate();
        ++Active[P->Scorecard()->Team];
    }
    if(!Present[0] || !Present[1] || (Active[0] && Active[1])) return;
    // Resolve after all thaws, once per round, independent of roster order.
    const int Side=Active[0]?0:Active[1]?1:INDEX_NONE;
    // Send the actual location before a reset can teleport this pawn.
    // A closeout in a duel also gets a full burst without another shot.
    for(const auto& P:Players)
        if(Playing(P) && P->Frozen) BreakIce(P);
    if(Side!=INDEX_NONE){
        for(const auto& P:Players){
            if(!Playing(P) || P->Frozen || P->Scorecard()->Team!=Side) continue;
            ScoreTeam(P);
            break;
        }
        // Keep final elimination state through results.
        if(Match->Winner>=0){
            for(auto& P:Players) if(Playing(P) && P->Frozen){
                P->IceBroken=true;
                P->RefreshFrost();
                P->ForceNetUpdate();
            }
            return;
        }
    }
    ++Match->RoundNumber;
    Match->Warmup=2.f;
    Match->Announcements.Reset();
    // Place surviving players first so the alternate ice starts cannot
    // overlap their assigned home positions.
    for(bool WasFrozen:{false,true}) for(const auto& P:Players){
        if(!Playing(P) || P->Frozen!=WasFrozen) continue;
        P->IceBroken=false;
        P->Thaw=0;
        P->ThawSeconds=0;
        P->StopJumping();
        P->PadDelay=P->JumpQueue=0;
        P->LastAccepted=-1;
        ResetRunner(P);
        P->Frozen=false;
        P->UpdateProtectionCue();
        P->RefreshFrost();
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
    UpdateFrozen(1.5f);
    Require(A->Frozen && A->Thaw==50 && !B->Scorecard()->Frags,TEXT("half thaw"));
    const FVector Ice=A->GetActorLocation();
    UpdateFrozen(1.5f);
    Require(A->GetActorLocation().X<0 && FVector::Dist2D(A->GetActorLocation(),Ice)>=500. &&
        FVector::Dist2D(A->GetActorLocation(),C->GetActorLocation())>=110.,TEXT("separate return"));
    HurtPlayer(A,100,B);
    Require(!A->Frozen && A->Health==100,TEXT("protected"));
    UpdateFrozen(1.1f);
    Require(Match->TeamScores==FIntPoint::ZeroValue && Match->Winner<0 && Match->Rules.Goal>=3,TEXT("early point"));
}
