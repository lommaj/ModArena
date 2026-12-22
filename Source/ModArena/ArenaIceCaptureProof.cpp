#include "ArenaMode.h"

#if WITH_EDITOR
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"

// Three real clients observe the same carrier, drop, rescue and capture.
// Positioning is scripted. Match ticks handle flag touches and thaw time.
namespace ArenaIceCaptureProof
{
static const TCHAR* const Notices[]={
    TEXT(""),TEXT("ice-flag-taken"),TEXT("ice-flag-dropped"),
    TEXT("ice-flag-rescuing"),TEXT("ice-flag-restored"),TEXT("ice-flag-captured")
};

void Observe(AArenaRunner& Local,AArenaState& S)
{
    const int32 Phase=Local.ProofPresses+1;
    if(Phase>5 || S.Notice!=Notices[Phase] || S.PlayerArray.Num()!=3 || S.Flags.Num()!=2 ||
       S.Winner>=0 || S.TeamScores!=FIntPoint(Phase==5?1:0,0)) return;
    const auto& Flag=S.Flags[1];
    int32 Frozen=0;
    bool Carried=false,Thawing=false;
    for(auto& PS:S.PlayerArray){
        const auto* P=Cast<AArenaRunner>(PS->GetPawn());
        if(!P || !P->Scorecard() || P->Scorecard()->Frags || P->Scorecard()->Deaths) return;
        if(PS->GetPlayerId()==Flag.Carrier && P->Scorecard()->Team==0) Carried=true;
        if(P->Frozen){
            if(P->Scorecard()->Team!=0 || P->Health>0 ||
               FVector::Dist2D(P->GetActorLocation(),Flag.Position)>20.) return;
            ++Frozen;
            Thawing=P->Thaw>=20;
        }else if(P->Health!=100) return;
    }
    if(Frozen!=int32(Phase==2 || Phase==3) || (Phase==1 && !Carried) ||
       (Phase>=2 && Phase<=4 && (Flag.Carrier>=0 || Flag.ReturnAt<=0)) ||
       (Phase==3 && !Thawing) || (Phase==5 && (!Flag.Home() || !S.Flags[0].Home()))) return;
    UE_LOG(LogTemp,Display,TEXT("SESSION ice flag observed phase=%d frozen=%d red=%d"),Phase,Frozen,S.TeamScores.X);
    Local.ProofPresses=Phase;
    Local.ServerProofAck();
}

void Run(AArenaMode& Mode)
{
    auto& S=*Mode.Match;
    if(Mode.ProofPhase==5 || Mode.Players.Num()!=3 || S.Flags.Num()!=2) return;
    for(auto& P:Mode.Players) if(!P->Scorecard() || !P->GetController()) return;
    auto* Carrier=Mode.Players[0].Get();
    auto* Shooter=Mode.Players[1].Get();
    auto* Rescuer=Mode.Players[2].Get();
    auto Fail=[&](const TCHAR* Reason){
        UE_LOG(LogTemp,Error,TEXT("SESSION ice flag failed phase=%d reason=%s"),Mode.ProofPhase,Reason);
        FPlatformMisc::RequestExit(false);
    };
    auto Place=[](AArenaRunner* P,FVector At){
        P->GetCharacterMovement()->StopMovementImmediately();
        P->GetCharacterMovement()->DisableMovement();
        P->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
    };
    auto Publish=[&](int32 Phase){
        for(auto& P:Mode.Players) P->bProofAck=false;
        S.Notice=Notices[Phase];
        Mode.ProofPhase=20+Phase;
        S.ForceNetUpdate();
    };
    const auto& Flag=S.Flags[1];
    const FVector Lane(-720,0,92);
    if(Mode.ProofPhase==0){
        if(Carrier->ProtectedNow() || Shooter->ProtectedNow() || Rescuer->ProtectedNow()) return;
        if(Carrier->Scorecard()->Team!=0 || Shooter->Scorecard()->Team!=1 ||
           Rescuer->Scorecard()->Team!=0 || !S.BeamGame() || !S.CaptureGame()) return Fail(TEXT("roster"));
        Place(Rescuer,Lane+FVector(0,320,0));
        Place(Shooter,Lane+FVector(360,0,0));
        Place(Carrier,Mode.HomeFlags[1]+FVector(0,0,92));
        Mode.UpdateObjectives(0);
        if(Flag.Carrier!=Carrier->Scorecard()->GetPlayerId()) return Fail(TEXT("pickup"));
        Place(Carrier,Lane);
        Mode.UpdateObjectives(0);
        Publish(1);
        return;
    }
    for(auto& P:Mode.Players) if(!P->bProofAck) return;
    switch(Mode.ProofPhase){
    case 21:
        Shooter->GetController()->SetControlRotation((Lane-Shooter->Eyes->GetComponentLocation()).Rotation());
        Shooter->ServerPulse(false);
        if(!Carrier->Frozen || Flag.Carrier>=0 || Flag.ReturnAt<=S.Elapsed ||
           FVector::Dist2D(Flag.Position,Lane)>1. || S.TeamScores!=FIntPoint::ZeroValue)
            return Fail(TEXT("rail did not drop flag"));
        Publish(2);
        break;
    case 22:
        Place(Rescuer,Lane+FVector(0,140,0));
        Mode.ProofStart=Mode.ProofTime;
        Publish(3);
        break;
    case 23:
        if(Carrier->Frozen) return;
        if(Mode.ProofTime-Mode.ProofStart>3.2f || Carrier->Health!=100 || !Carrier->ProtectedNow() ||
           Flag.ReturnAt<=0 || S.TeamScores!=FIntPoint::ZeroValue) return Fail(TEXT("rescue"));
        Publish(4);
        break;
    case 24:
        Place(Rescuer,FVector(Flag.Position)+FVector(0,0,88));
        Mode.UpdateObjectives(0);
        if(Flag.Carrier!=Rescuer->Scorecard()->GetPlayerId()) return Fail(TEXT("recovery"));
        Place(Rescuer,Mode.CaptureZones[0]+FVector(0,0,88));
        Mode.UpdateObjectives(0);
        if(!Flag.Home() || S.TeamScores!=FIntPoint(1,0) || S.Winner>=0) return Fail(TEXT("capture"));
        Publish(5);
        break;
    case 25:
        UE_LOG(LogTemp,Display,TEXT("SESSION team verified %s INSTAFREEZECTF pickup=1 drop=1 thaw=1 capture=1 red=1 blue=0"),*S.Layout);
        S.Notice=TEXT("test-complete");
        S.ForceNetUpdate();
        Mode.ProofPhase=5;
        break;
    }
}
}
#endif
