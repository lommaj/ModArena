#include "ArenaMode.h"
#include "GoreLab.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Components/StaticMeshComponent.h"

void AArenaMode::RunSwitchTest(float Dt)
{
    CheckTime+=Dt;
    if(CheckTime<.10f) return;
    CheckTime=0;
    auto* P=Players[0].Get();
    auto* Move=P->GetCharacterMovement();
    auto* PC=CastChecked<APlayerController>(P->GetController());
    auto Space=[&](bool Down){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::SpaceBar,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    auto& R=Match->Rules;
    const int32 Mask=R.Switches;
    const int32 Combo=Stage/60;
    const int32 Step=Stage%60;
    ++Stage;
    auto Require=[&](bool Ok,const TCHAR* What){
        if(!Ok) UE_LOG(LogTemp,Error,TEXT("SWITCH %s combo=%d step=%d z=%.1f vz=%.1f"),
            What,Combo,Step,P->GetActorLocation().Z,P->GetVelocity().Z);
    };
    if(Step==0){
        if(Combo==0){
            Require(Mask==0 && Match->Notice.Contains(TEXT("Invalid gameplay switches")),TEXT("reject invalid mask"));
            P->ToggleMenu();
            P->bSwitchMenu=true;
            for(int32 Row=1;Row<=5;++Row) P->SelectMenu(Row);
            Require(P->ChoiceBits==31,TEXT("enable all"));
            for(int32 Row=1;Row<=5;++Row) P->SelectMenu(Row);
            Require(P->ChoiceBits==0,TEXT("disable all"));
            P->ToggleMenu();
        }
        R.Switches=Combo;
        ResetRunner(P);
    }
    if(Step==3){
        Require(Move->IsMovingOnGround(),TEXT("land"));
        Require(FMath::IsNearlyEqual(Move->GravityScale,R.Gravity*((Combo&1)?.55f:1.f)),TEXT("gravity"));
        Space(true);
    }
    if(Step==4){Space(false);Require(P->GetVelocity().Z>0,TEXT("first jump"));}
    if(Step==6) Space(true);
    if(Step==7){
        Space(false);
        const float Threshold=R.JumpSpeed+GetWorld()->GetGravityZ()*Move->GravityScale*.20f;
        Require((P->GetVelocity().Z>Threshold)==bool(Combo&2),TEXT("second jump"));
    }
    if(Step==8 && (Combo&2)) Space(true);
    if(Step==9 && (Combo&2)){
        Space(false);
        Require(P->GetVelocity().Z<R.JumpSpeed+GetWorld()->GetGravityZ()*Move->GravityScale*.15f,TEXT("third jump denied"));
    }
    if(Step==53){
        Require(Move->IsMovingOnGround() && P->JumpCurrentCount==0,TEXT("landing reset"));
        FHitResult Floor;
        const FVector Origin=P->GetActorLocation();
        TraceArenaPulse(Origin,Origin-FVector(0,0,450),P,Floor);
        Require(Floor.bBlockingHit,TEXT("solid floor"));
        R.Switches|=FArenaRules::Penetration;
        FHitResult Wall;
        const bool Crossed=TraceArenaPulse(Origin,Origin-FVector(0,0,450),P,Wall);
        Require(!Crossed && Wall.GetComponent()==Floor.GetComponent(),TEXT("ordinary surface stays solid"));
        R.Switches=Mask;
        Require(!BoostFromContact(P,Floor),TEXT("boost disabled"));
        R.Switches|=FArenaRules::RocketJump;
        Require(BoostFromContact(P,Floor),TEXT("boost enabled"));
    }
    if(Step==54){
        Require(P->GetVelocity().Z>350,TEXT("boost motion"));
    }
    if(Step==55){
        // Simulate a press just before landing after all air jumps have been spent.
        ResetRunner(P);
        P->SetActorLocation(Spawn+FVector(0,0,12));
        Move->SetMovementMode(MOVE_Falling);
        Move->Velocity=FVector(0,0,-220);
        P->JumpCurrentCount=P->JumpMaxCount;
        P->ApplyJumpInput(.01f,true,false);
        Require(P->JumpQueue>0,TEXT("early press queued"));
    }
    if(Step==56){
        Require(P->JumpQueue==0 && P->JumpCurrentCount==1 && P->GetVelocity().Z>0,TEXT("early press consumed on landing"));
        UE_LOG(LogTemp,Display,TEXT("SWITCH ran %s combination=%d"),*R.Title,Combo);
        if(Combo==3){
            UE_LOG(LogTemp,Display,TEXT("SWITCH complete"));
            FPlatformMisc::RequestExit(false);
        }else Stage=(Combo+1)*60;
    }
}

// Each side observes its own character movement. Only input travels to the server.
void AArenaRunner::ObserveJumpProof(float Dt,bool Local)
{
    auto* Movement=GetCharacterMovement();
    if(bProofLanded) return;
    if(Local){
        if(!ProofPresses && !Movement->IsMovingOnGround()) return;
        JumpTestTime+=Dt;
        const bool Press=ProofPresses<3 && JumpTestTime>=ProofPresses*.25f;
        if(Press) ++ProofPresses;
        ApplyJumpInput(Dt,Press,Press);
    }
    if(Movement->IsFalling() && GetVelocity().Z>0)
        ProofJumps=FMath::Max(ProofJumps,JumpCurrentCount);
    if(ProofJumps && Movement->IsMovingOnGround() && (!Local || ProofPresses==3)){
        bProofLanded=true;
        UE_LOG(LogTemp,Display,TEXT("SESSION jump side=%s count=%d reset=%d"),Local?TEXT("client"):TEXT("host"),ProofJumps,JumpCurrentCount);
        if(ProofJumps!=JumpMaxCount || JumpCurrentCount!=0) UE_LOG(LogTemp,Error,TEXT("SESSION jump mismatch"));
        if(Local) ServerProofAck();
    }
}
