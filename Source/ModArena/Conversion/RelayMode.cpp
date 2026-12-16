#include "RelayMode.h"
#include "RelayInsignia.h"
#include "RelayFilm.h"
#include "../Fortress.h"
#include "../ArenaCatalog.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Kismet/GameplayStatics.h"

ARelayState::ARelayState()
{
#if WITH_EDITOR
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=FParse::Param(FCommandLine::Get(),TEXT("RelayRolesProof"));
#endif
}
#if WITH_EDITOR
namespace RelayRolesProof { void Check(ARelayMode* Mode,AArenaState& State,float Dt); }
void ARelayState::Tick(float Dt)
{
    Super::Tick(Dt);
    if(FParse::Param(FCommandLine::Get(),TEXT("RelayRolesProof")))
        RelayRolesProof::Check(GetWorld()->GetAuthGameMode<ARelayMode>(),*this,Dt);
}
#endif

ARelayMode::ARelayMode()
{
    GameStateClass=ARelayState::StaticClass();
    RunnerClass=ARelayRunner::StaticClass();
    HUDClass=ARelayHUD::StaticClass();
}

void ARelayMode::ConfigureMatch()
{
    Super::ConfigureMatch();
    bFullCrew=GetNetMode()==NM_Standalone && Match->bFromLobby && !Match->FreeRun &&
        UGameplayStatics::GetIntOption(OptionsString,TEXT("RelayCrew"),0)==1;
}

bool ARelayMode::UseAlternateStart(AArenaRunner* P,FVector& Location) const
{
    if(!bFullCrew || !Fortress || !P->Scorecard()) return false;
    const int32 Team=P->Scorecard()->Team;
    if(!FMath::IsWithinInclusive(Team,0,1)) return false;
    const auto& Starts=Fortress->Spawns[Team];
    if(Starts.IsEmpty()) return false;
    const int32 Seat=P->Slot/2;
    Location=Starts[Seat%Starts.Num()];
    // Stagger additional players toward the open route from each start.
    if(Seat>=Starts.Num()) Location.X+=FMath::Sign(-Location.X)*92.*(Seat/Starts.Num());
    return true;
}

void ARelayRunner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARelayRunner,RelayRole);
    DOREPLIFETIME(ARelayRunner,HasteUntil);
    DOREPLIFETIME(ARelayRunner,BarrierUntil);
    DOREPLIFETIME(ARelayRunner,Barrier);
    DOREPLIFETIME_CONDITION(ARelayRunner,ReadyAt,COND_OwnerOnly);
}

void ARelayRunner::SelectRole_Implementation(uint8 Choice)
{
    auto* Mode=GetWorld()->GetAuthGameMode<ARelayMode>();
    if(Choice==RelayRole || !Mode || !Mode->Fortress || !Scorecard() || !Mode->Match ||
       Mode->Match->Winner>=0 || !Mode->Players.Contains(this)) return;
    if(Choice>=Relay::Count){
        if(!Scorecard()->IsABot()) RoleDenied();
        return;
    }
    const int Side=Scorecard()->Team;
    if(Side<0 || Side>1 || Mode->Match->Flags.Num()!=2) return;
    if(Health==100 && !Frozen && Mode->Match->Flags[1-Side].Carrier!=Scorecard()->GetPlayerId()){
        for(const FVector& Start:Mode->Fortress->Spawns[Side]){
            if(FVector::DistSquared(GetActorLocation(),Start)>180.*180.) continue;
            Mode->ResetModeEffects(this,false);
            RelayRole=Choice;
            Mode->Record(TEXT("relay.role"),this,RelayRole);
            ForceNetUpdate();
            return;
        }
    }
    if(!Scorecard()->IsABot()) RoleDenied();
}

void ARelayRunner::Tick(float Dt)
{
    Super::Tick(Dt);
    RelayInsignia::Update(*this);
    auto* PC=Cast<APlayerController>(GetController());
    const auto* State=GetWorld()->GetGameState<AArenaState>();
#if WITH_EDITOR
    if(State && Scorecard() && State->bFromLobby && State->Elapsed>.3f && State->Winner<0 &&
       GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("RelayObserve"))){
        const bool Show=Scorecard()->IsABot() && Health>0;
        const int32 Sample=(int32(Show)<<4)|(int32(Health>0)<<3)|int32(RelayRole);
        if(Sample!=ReviewState){
            if(!RelayInsignia::Verify(*this,Show)){
                UE_LOG(LogTemp,Error,TEXT("RELAY dress failure id=%d role=%d show=%d"),Scorecard()->GetPlayerId(),int(RelayRole),int(Show));
            }else{
                UE_LOG(LogTemp,Display,TEXT("RELAY dress id=%d role=%d show=%d alive=%d"),Scorecard()->GetPlayerId(),int(RelayRole),int(Show),int(Health>0));
            }
            ReviewState=Sample;
        }
    }
#endif
    if(!PC || !PC->IsLocalController() || bMenu || !State || State->bLobbyOpen || State->Winner>=0 ||
       bFrontTravel || Health<=0 || PC->IsInputKeyDown(EKeys::Tab)) return;
    if(PC->WasInputKeyJustPressed(EKeys::E) && SupportReady()) ServerSupport();
    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
    for(uint8 I=0;I<UE_ARRAY_COUNT(Keys);++I) if(PC->WasInputKeyJustPressed(Keys[I])){SelectRole(I);break;}
}

void ARelayMode::AdvanceMode(float Dt)
{
#if WITH_EDITOR
    RelayFilm::Tick(*this,Dt);
#endif
    if(!Fortress || Match->Flags.Num()!=2 || Match->Winner>=0) return;
    for(auto& P:Players){
        if(auto* R=Cast<ARelayRunner>(P.Get()); R && R->Barrier && R->BarrierUntil<=Match->Elapsed){
            R->Barrier=0;
            R->BarrierUntil=0;
            R->ForceNetUpdate();
        }
    }
    if((Recovery+=Dt)<1.f) return;
    Recovery=FMath::Fmod(Recovery,1.f);
    // A single pulse per defended base, even with multiple wardens.
    bool Active[2]={};
    for(auto& P:Players){
        auto* Defender=Cast<ARelayRunner>(P.Get());
        if(!Defender || Defender->RelayRole!=Relay::Warden || Defender->Health<=0 || !P->Scorecard()) continue;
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
    UE_LOG(LogTemp,Display,TEXT("RELAY spawn roles=%d,%d at=%s"),W->RelayRole,C->RelayRole,*W->GetActorLocation().ToString());
    if(!W->RelayRole || C->RelayRole || W->MovementScale()>=C->MovementScale()) return false;
    W->SetActorLocation(HomeFlags[0]+FVector(0,0,90));
    C->SetActorLocation(HomeFlags[0]+FVector(150,0,90));
    W->SelectRole(false);
    W->Health=C->Health=93;
    AdvanceMode(1.f);
    UE_LOG(LogTemp,Display,TEXT("RELAY hostile pulse=%d,%d"),W->Health,C->Health);
    if(!W->RelayRole || W->Health!=98 || C->Health!=93) return false;
    C->Scorecard()->Team=0;
    AdvanceMode(1.f);
    UE_LOG(LogTemp,Display,TEXT("RELAY friendly pulse=%d,%d"),W->Health,C->Health);
    if(W->Health!=100 || C->Health!=98) return false;
    // Same-side support reaches both runners, never damages a teammate,
    // and cannot refill an already spent barrier on a repeated request.
    W->ServerSupport();
    C->ServerSupport();
    if(W->Barrier!=25 || C->Barrier!=25 || W->HasteUntil<=Match->Elapsed || C->HasteUntil<=Match->Elapsed ||
       W->MovementScale()<1.f || C->MovementScale()<1.3f || W->SupportReady() || C->SupportReady()) return false;
    HurtPlayer(C,10,W);
    if(C->Barrier!=25 || C->Health!=98) return false;
    C->Scorecard()->Team=1;
    HurtPlayer(C,10,W);
    W->ServerSupport();
    if(C->Barrier!=15 || C->Health!=98 || W->Barrier!=25) return false;
    HurtPlayer(C,20,W);
    if(C->Barrier || C->Health!=93 || C->BarrierUntil!=0) return false;
    W->Grace=C->Grace=0;
    const float Original=C->ReadyAt;
    AlternateContact(W,C);
    AlternateContact(C,W);
    if(C->HasteUntil!=0 || C->ReadyAt!=Original-2.f || PlayerContact(W,true)!=67 ||
       PlayerContact(C,true)!=52 || PlayerContact(W,false)!=43 || PlayerContact(C,false)!=23) return false;
    // Recast with an enemy inside the radius. The first barrier has expired.
    W->BarrierUntil=Match->Elapsed;
    W->ReadyAt=0;
    if(FilterDamage(W,30)!=30) return false;
    W->ServerSupport();
    if(C->Barrier || W->Barrier!=25) return false;
    HurtPlayer(W,125,C);
    if(W->Health || W->Barrier || W->HasteUntil || W->SupportReady()) return false;
    ResetRunner(W);
    ResetRunner(C);
    W->SelectRole(false);
    C->SelectRole(true);
    if(W->RelayRole || !C->RelayRole || W->SupportReady() || C->SupportReady() ||
       W->Barrier || C->Barrier || W->HasteUntil || C->HasteUntil) return false;
    W->ServerSupport();
    if(W->HasteUntil || C->HasteUntil) return false;
    Match->Flags[1].Carrier=W->Scorecard()->GetPlayerId();
    W->SelectRole(true);
    if(W->RelayRole) return false;
    ReleaseFlags(W->Scorecard()->GetPlayerId(),true);
    W->SelectRole(true);
    C->SelectRole(false);
    if(!W->RelayRole || C->RelayRole) return false;
    UE_LOG(LogTemp,Display,TEXT("RELAY support verified both sides, cooldown, expiry, counters, friendly, carrier, death"));
    ResetRunner(W);
    ResetRunner(C);
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("RelayCrew")) && !CheckCrew(W,C)) return false;
#endif
    UE_LOG(LogTemp,Display,TEXT("RELAY roles verified"));
    return Super::CheckTeamRules(A,B);
}

void ARelayHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* P=Cast<ARelayRunner>(GetOwningPawn());
    auto* State=GetWorld()->GetGameState<AArenaState>();
    if(!Canvas || Canvas->SizeX<=0 || Canvas->SizeY<=0 || !P || P->SettingsTimer>0 || P->bMenu ||
       P->bCleanView || P->Health<=0 || !State || State->Winner>=0 || State->bLobbyOpen || P->bFrontTravel ||
       (PlayerOwner && PlayerOwner->IsInputKeyDown(EKeys::Tab))) return;
    const float S=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    const float X=Canvas->SizeX*.5f-318*S;
    const auto Crew=ArenaCatalog::Rows(TEXT("relay"));
    const uint8 I=P->RelayRole;
    if(I>=Relay::Count || !Crew.IsValidIndex(I)) return;
    const FLinearColor Accent=P->bContrast?FLinearColor::Yellow:Crew[I].Tint;
    const FLinearColor Ink(.005f,.013f,.025f,P->bContrast?1.f:.93f);
    const float Now=State->Elapsed;
    const int32 Wait=FMath::Max(0,FMath::CeilToInt(P->ReadyAt-Now));
    static const TCHAR* Titles[]={TEXT("COURIER  /  SWIFT"),TEXT("WARDEN  /  BASTION"),TEXT("MENDER"),TEXT("ANCHOR"),TEXT("KITE"),TEXT("WEAVER")};
    static const TCHAR* Actions[]={TEXT("E   HASTE"),TEXT("E   BARRIER"),TEXT("E   RESTORE"),TEXT("E   BRACE"),TEXT("E   SPRINT"),TEXT("E   RECHARGE")};
    const FString RoleTitle=Titles[I], Ability=Actions[I];
    const FString Charge=State->Warmup>0?TEXT("WAIT"):Wait?FString::Printf(TEXT("%ds"),Wait):FString(TEXT("READY"));
    static const TCHAR* Tips[]={
        TEXT("RMB   Recover 2s on hit     /     +10% pace"),TEXT("RMB   Stop haste     /     Heal allies at home"),
        TEXT("RMB   Recover 8 HP     /     E   Heal squad"),TEXT("RMB   Strip shield     /     E   40 shield"),
        TEXT("RMB   Shorten barrier     /     +17% pace"),TEXT("RMB   Delay support     /     E   Aid allies")};
    FString Detail=Tips[I];
    if(P->BarrierUntil>Now || P->HasteUntil>Now){
        Detail.Reset();
        if(P->HasteUntil>Now) Detail+=FString::Printf(TEXT("Haste   %ds     "),FMath::CeilToInt(P->HasteUntil-Now));
        if(P->BarrierUntil>Now) Detail+=FString::Printf(TEXT("Shield   %d   /   %ds"),int(P->Barrier),FMath::CeilToInt(P->BarrierUntil-Now));
    }
    const bool Denied=P->DeniedUntil>GetWorld()->GetTimeSeconds();
    if(Denied) Detail=TEXT("Return to spawn at full health without the flag");
    auto Label=[&](const FString& T,float Left,float Top,float Max,float Height,FLinearColor Color){
        float W,H;
        GetTextSize(T,W,H,GEngine->GetMediumFont(),1);
        const float FontScale=S*FMath::Min(Height/FMath::Max(1.f,H),Max/FMath::Max(1.f,W));
        DrawText(T,Color,X+Left*S,Top*S-H*FontScale*.5f,GEngine->GetMediumFont(),FontScale);
    };
    DrawRect(Ink,X,82*S,636*S,77*S);
    DrawRect(Accent,X,82*S,4*S,77*S);
    Label(RoleTitle,15,98,206,17,Accent);
    Label(Ability,248,98,164,17,FLinearColor::White);
    Label(Charge,424,98,73,17,Accent);
    Label(TEXT("1 Courier    2 Warden    3 Mender    4 Anchor    5 Kite    6 Weaver"),15,145,608,15,FLinearColor::White);
    Label(TEXT("Switch at spawn"),15,121,208,15,FLinearColor::White);
    Label(Detail,248,121,374,15,Denied?FLinearColor::Yellow:FLinearColor::White);
    DrawRect(FLinearColor(.06f,.12f,.17f),X+507*S,96*S,113*S,4*S);
    DrawRect(Accent,X+507*S,96*S,113*S*P->SupportFraction(Now),4*S);
}
