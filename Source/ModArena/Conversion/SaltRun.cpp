#include "SaltRun.h"
#include "../Saltworks.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"

ASaltRunMode::ASaltRunMode()
{
    GameStateClass=ASaltRunState::StaticClass();
    HUDClass=ASaltHUD::StaticClass();
    RunnerClass=ASaltRunner::StaticClass();
}

void ASaltRunner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ASaltRunner,Credits);
    DOREPLIFETIME(ASaltRunner,Kit);
}

void ASaltRunState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ASaltRunState,Round);
    DOREPLIFETIME(ASaltRunState,Attacking);
    DOREPLIFETIME(ASaltRunState,Phase);
    DOREPLIFETIME(ASaltRunState,Remaining);
    DOREPLIFETIME(ASaltRunState,Progress);
    DOREPLIFETIME(ASaltRunState,Site);
}

void ASaltRunner::ChooseKit_Implementation(int32 Index)
{
    auto* State=GetWorld()->GetGameState<ASaltRunState>();
    if(!State || State->Phase!=0 || State->Winner>=0 || Index<0 || Index>2) return;
    static constexpr int Cost[]={0,2,4};
    const int32 Available=Credits+Cost[Kit];
    if(Available<Cost[Index]) return;
    Kit=Index;
    Credits=Available-Cost[Index];
}

void ASaltRunner::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* PC=Cast<APlayerController>(GetController());
    auto* State=GetWorld()->GetGameState<ASaltRunState>();
    if(!State || !PC || !PC->IsLocalController() || bMenu) return;
    if(State->Phase==0){
        if(PC->WasInputKeyJustPressed(EKeys::One)) ChooseKit(0);
        if(PC->WasInputKeyJustPressed(EKeys::Two)) ChooseKit(1);
        if(PC->WasInputKeyJustPressed(EKeys::Three)) ChooseKit(2);
    }
    if(Health<=0 && Scorecard()){
        for(auto& Base:State->PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Base.Get());
            auto* Mate=Card?Cast<AArenaRunner>(Card->GetPawn()):nullptr;
            if(Mate && Mate!=this && Mate->Health>0 && Card->Team==Scorecard()->Team){
                if(PC->GetViewTarget()!=Mate) PC->SetViewTarget(Mate);
                break;
            }
        }
    }else if(PC->GetViewTarget()!=this) PC->SetViewTarget(this);
}

void ASaltRunMode::ConfigureMatch()
{
    Match->Layout=TEXT("Saltworks");
    Match->Playlist=TEXT("SALTRUN");
    Match->FreeRun=false;
    Match->Rules.Speed*=.73f;
    Match->Rules.Goal=2;
    Board()->Remaining=10;
}

bool ASaltRunMode::UseAlternateStart(AArenaRunner* Player,FVector& Location) const
{
    if(!Player->Scorecard()) return false;
    const int32 Side=Player->Scorecard()->Team==Board()->Attacking?0:1;
    Location=Saltworks::Start(Side,Player->Slot/2);
    return true;
}

bool ASaltRunMode::AllowContact(AArenaRunner* Player) const
{
    return Board()->Phase==1;
}

int32 ASaltRunMode::PlayerContact(AArenaRunner* Player,bool Heavy) const
{
    const int32 Kit=CastChecked<ASaltRunner>(Player)->Kit;
    if(Kit==1) return Heavy?65:44;
    if(Kit==2) return Heavy?100:30;
    return Heavy?60:28;
}

bool ASaltRunMode::CanCross(AArenaRunner* Player) const
{
    return Super::CanCross(Player) && CastChecked<ASaltRunner>(Player)->Kit==2;
}

void ASaltRunMode::FinishSide(int32 Winner)
{
    auto* State=Board();
    if(State->Phase!=1 || State->Winner>=0) return;
    State->Phase=2;
    Clock=4;
    bool Awarded=false;
    for(auto& P:Players){
        if(!P->Scorecard()) continue;
        auto* Salt=CastChecked<ASaltRunner>(P.Get());
        const bool Won=Salt->Scorecard()->Team==Winner;
        Salt->Credits=FMath::Min(10,Salt->Credits+(Won?4:2));
        if(Won && !Awarded){ScoreTeam(Salt);Awarded=true;}
    }
}

void ASaltRunMode::AdvanceMode(float Dt)
{
    auto* State=Board();
    bool Seen[2]={},Alive[2]={},Inside[2][2]={};
    for(const auto& P:Players){
        if(!P->Scorecard()) continue;
        const int32 Team=P->Scorecard()->Team;
        if(Team<0 || Team>1) continue;
        Seen[Team]=true;
        if(P->Health<=0) continue;
        Alive[Team]=true;
        const FVector Feet=P->GetActorLocation()-FVector(0,0,88);
        for(int32 I=0;I<2;++I)
            if(FVector::Dist2D(Feet,Saltworks::Site(I))<=Saltworks::SiteRadius && FMath::Abs(Feet.Z)<80)
                Inside[Team][I]=true;
    }
    if(!Seen[0] || !Seen[1]){
        State->Phase=0; Clock=10; State->Remaining=10; State->Site=-1; State->Progress=0; Hold=0;
        return;
    }
    Clock=FMath::Max(0.f,Clock-Dt);
    if(State->Phase==0 && Clock<=0){
        State->Phase=1;Clock=80;
        for(auto& P:Players) ResetRunner(P);
    }else if(State->Phase==1){
        const int32 Attack=State->Attacking, Guard=1-Attack;
        const int32 Site=Inside[Attack][0] && !Inside[Guard][0]?0:Inside[Attack][1] && !Inside[Guard][1]?1:-1;
        if(Site!=State->Site || Site<0) Hold=0;
        State->Site=Site;
        if(Site>=0) Hold+=Dt;
        State->Progress=FMath::Clamp(FMath::FloorToInt(Hold*20),0,100);
        if(!Alive[Attack]) FinishSide(Guard);
        else if(!Alive[Guard] || Hold>=5.f) FinishSide(Attack);
        else if(Clock<=0) FinishSide(Guard);
    }else if(State->Phase==2 && Clock<=0){
        ++State->Round;
        State->Attacking=1-State->Attacking;
        State->Phase=0;State->Site=-1;State->Progress=0;
        Clock=10;Hold=0;
        for(auto& P:Players){
            CastChecked<ASaltRunner>(P.Get())->Kit=0;
            ResetRunner(P);
        }
    }
    State->Remaining=FMath::CeilToInt(Clock);
}

void ASaltHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* Player=Cast<ASaltRunner>(GetOwningPawn());
    auto* State=GetWorld()->GetGameState<ASaltRunState>();
    if(!Canvas || !Player || !Player->Scorecard() || Player->bMenu || Player->bCleanView || !State || State->Winner>=0) return;
    const float Scale=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    const bool Attack=Player->Scorecard()->Team==State->Attacking;
    const TCHAR* Kits[]={TEXT("SPARK"),TEXT("WAVE"),TEXT("PRISM")};
    const FString Task=State->Phase==0?TEXT("1 Spark  0     2 Wave  2     3 Prism  4"):
        State->Phase==2?TEXT("Switching sides"):Player->Health<=0?TEXT("Spectating"):Attack?TEXT("Hold A or B for 5s"):TEXT("Deny access to A and B");
    DrawRect({.01f,.012f,.02f,.87f},Canvas->SizeX*.5f-400*Scale,90*Scale,800*Scale,42*Scale);
    DrawText(FString::Printf(TEXT("R%d   %02ds    %s   %d CR     %s     %d%%"),State->Round,State->Remaining,Kits[Player->Kit],Player->Credits,*Task,State->Progress),
        FLinearColor::White,Canvas->SizeX*.5f-384*Scale,100*Scale,GEngine->GetMediumFont(),1.15f*Scale);
}

bool ASaltRunMode::CheckTeamRules(AArenaRunner* A,AArenaRunner* B)
{
    auto* Buyer=CastChecked<ASaltRunner>(A);
    Buyer->ChooseKit(2);
    Buyer->ChooseKit(2);
    if(Buyer->Credits || Buyer->Kit!=2 || AllowContact(A) || !CanCross(A) || CanCross(B)) return false;
    AdvanceMode(11);
    Buyer->ChooseKit(0);
    if(Buyer->Kit!=2 || !AllowContact(A)) return false;
    A->SetActorLocation(Saltworks::Site(0)+FVector(0,0,88));
    AdvanceMode(3);
    if(Board()->Progress!=60) return false;
    B->SetActorLocation(Saltworks::Site(0)+FVector(0,110,88));
    AdvanceMode(2);
    if(Board()->Progress!=0) return false;
    ResetRunner(B);
    AdvanceMode(5.5f);
    if(Match->TeamScores.X!=1 || Board()->Phase!=2) return false;
    AdvanceMode(5);
    if(Board()->Attacking!=1 || Buyer->Kit!=0 || Buyer->Credits!=4) return false;
    AdvanceMode(11);
    HurtPlayer(B,120,A);
    AdvanceMode(.1f);
    return Match->Winner==0 && Match->TeamScores.X==2 && !AllowRespawn();
}
