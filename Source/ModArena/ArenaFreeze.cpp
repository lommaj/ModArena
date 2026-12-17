#include "ArenaMode.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

void AArenaRunner::RefreshFrost()
{
    if(GetNetMode()==NM_DedicatedServer) return;
    auto* State=GetWorld()->GetGameState<AArenaState>();
    if(!State) return;
    if(Frozen && Frost.IsEmpty()){
        for(int32 I=0;I<9;++I){
            const double Angle=I*40.;
            const double Height=108.+(I*29)%69;
            auto* Shard=State->Panel(GetActorLocation(),FVector(13,16,Height),FLinearColor(.03f,.48f,.84f),1.1f,false);
            Shard->AttachToComponent(GetRootComponent(),FAttachmentTransformRules::KeepWorldTransform);
            Shard->SetRelativeLocationAndRotation(FRotator(0,Angle,0).RotateVector({35,0,-88+Height*.5}),FRotator(-6,Angle,0));
            Shard->SetOwnerNoSee(false);
            Frost.Add(Shard);
        }
    }
    for(auto& S:Frost) if(S) S->SetVisibility(Frozen);
}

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
    int32 Present[2]={},Active[2]={};
    TArray<AArenaRunner*> Restored;
    for(const auto& P:Players){
        if(!P->Scorecard() || !FMath::IsWithinInclusive(P->Scorecard()->Team,0,1)) continue;
        const int32 T=P->Scorecard()->Team;
        ++Present[T];
        P->Shield=FMath::Max(0.f,P->Shield-Dt);
        if(!P->Frozen){++Active[T];continue;}
        bool Near=false;
        for(const auto& Ally:Players){
            if(Ally->Frozen || !Ally->Scorecard() || Ally->Scorecard()->Team!=T ||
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
    if(!Present[0] || !Present[1]) return;
    if(!Active[0] && !Active[1]){
        // Both teams froze on the same tick. Replay instead of choosing by actor order.
        for(auto& P:Players){
            P->Frozen=false; P->Thaw=0; P->ThawSeconds=0; P->RefreshFrost(); ResetRunner(P);
        }
        Match->Warmup=2;
        return;
    }
    if(!Active[0] || !Active[1]){
        for(const auto& P:Players) if(!P->Frozen && P->Scorecard()){ScoreTeam(P);break;}
    }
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
#if WITH_EDITOR
    if(ProofPhase==13 && FParse::Param(FCommandLine::Get(),TEXT("PulseProof"))) return;
#endif
    HurtPlayer(A,100,B); HurtPlayer(C,100,B);
    UpdateFrozen(.05f);
    Require(A->Frozen && C->Frozen && Match->Winner==1 && !B->Scorecard()->Frags,TEXT("team win"));
}
