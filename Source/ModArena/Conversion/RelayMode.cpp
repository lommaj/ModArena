#include "RelayMode.h"
#include "../Fortress.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"

ARelayMode::ARelayMode()
{
    RunnerClass=ARelayRunner::StaticClass();
    HUDClass=ARelayHUD::StaticClass();
}

void ARelayRunner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARelayRunner,bWarden);
}

void ARelayRunner::SelectRole_Implementation(bool Warden)
{
    auto* Mode=GetWorld()->GetAuthGameMode<ARelayMode>();
    if(!Mode || !Mode->Fortress || !Scorecard() || Health!=100 || !Mode->Match || Mode->Match->Winner>=0) return;
    const int Side=Scorecard()->Team;
    if(Side<0 || Side>1 || Mode->Match->Flags.Num()!=2 ||
       Mode->Match->Flags[1-Side].Carrier==Scorecard()->GetPlayerId()) return;
    for(const FVector& Start:Mode->Fortress->Spawns[Side]){
        if(FVector::DistSquared(GetActorLocation(),Start)<=180.*180.){
            bWarden=Warden;
            ForceNetUpdate();
            return;
        }
    }
}

void ARelayRunner::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC || !PC->IsLocalController() || bMenu) return;
    if(PC->WasInputKeyJustPressed(EKeys::One)) SelectRole(false);
    if(PC->WasInputKeyJustPressed(EKeys::Two)) SelectRole(true);
}

void ARelayMode::AdvanceMode(float Dt)
{
    if(!Fortress || Match->Flags.Num()!=2 || Match->Winner>=0 || (Recovery+=Dt)<1.f) return;
    Recovery=FMath::Fmod(Recovery,1.f);
    // A single pulse per defended base, even with multiple wardens.
    bool Active[2]={};
    for(auto& P:Players){
        auto* Defender=Cast<ARelayRunner>(P.Get());
        if(!Defender || !Defender->bWarden || Defender->Health<=0 || !P->Scorecard()) continue;
        const int Side=P->Scorecard()->Team;
        if(Side>=0 && Side<2 && FVector::DistSquared(P->GetActorLocation(),HomeFlags[Side])<600.*600.) Active[Side]=true;
    }
    for(auto& P:Players){
        if(!P->Scorecard() || P->Health<=0 || P->Health>=100) continue;
        const int Side=P->Scorecard()->Team;
        if(Side>=0 && Side<2 && Active[Side] && FVector::DistSquared(P->GetActorLocation(),HomeFlags[Side])<600.*600.)
            P->Health=FMath::Min(P->Health+5,100);
    }
}

bool ARelayMode::CheckTeamRules(AArenaRunner* A,AArenaRunner* B)
{
    auto* W=Cast<ARelayRunner>(A);
    auto* C=Cast<ARelayRunner>(B);
    if(!Fortress || !W || !C || !W->Scorecard() || !C->Scorecard()) return false;
    ResetRunner(W);
    ResetRunner(C);
    W->SelectRole(true);
    C->SelectRole(false);
    UE_LOG(LogTemp,Display,TEXT("RELAY spawn roles=%d,%d at=%s"),W->bWarden,C->bWarden,*W->GetActorLocation().ToString());
    if(!W->bWarden || C->bWarden || W->MovementScale()>=C->MovementScale()) return false;
    W->SetActorLocation(HomeFlags[0]+FVector(0,0,90));
    C->SetActorLocation(HomeFlags[0]+FVector(150,0,90));
    W->SelectRole(false);
    W->Health=C->Health=93;
    AdvanceMode(1.f);
    UE_LOG(LogTemp,Display,TEXT("RELAY hostile pulse=%d,%d"),W->Health,C->Health);
    if(!W->bWarden || W->Health!=98 || C->Health!=93) return false;
    C->Scorecard()->Team=0;
    AdvanceMode(1.f);
    UE_LOG(LogTemp,Display,TEXT("RELAY friendly pulse=%d,%d"),W->Health,C->Health);
    if(W->Health!=100 || C->Health!=98) return false;
    C->Scorecard()->Team=1;
    ResetRunner(W);
    ResetRunner(C);
    UE_LOG(LogTemp,Display,TEXT("RELAY roles verified"));
    return Super::CheckTeamRules(A,B);
}

void ARelayHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* P=Cast<ARelayRunner>(GetOwningPawn());
    auto* State=GetWorld()->GetGameState<AArenaState>();
    if(!Canvas || !P || P->SettingsTimer>0 || P->bMenu || P->bCleanView || !State || State->Winner>=0) return;
    if(State->bFromLobby && (State->bLobbyOpen || P->bFrontTravel || (PlayerOwner && PlayerOwner->IsInputKeyDown(EKeys::Tab)))) return;
    const float Scale=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    const FString RoleText=P->bWarden?TEXT("WARDEN   +5 HP/s at home flag"):TEXT("COURIER   +10% pace");
    DrawRect({.01f,.012f,.02f,.82f},Canvas->SizeX*.5f-320*Scale,99*Scale,640*Scale,34*Scale);
    DrawText(RoleText+TEXT("    |    At spawn     1 Courier    2 Warden"),FLinearColor::White,
        Canvas->SizeX*.5f-306*Scale,106*Scale,GEngine->GetMediumFont(),Scale);
}
