#include "SaltRun.h"
#include "../ArenaCatalog.h"
#include "../Saltworks.h"
#include "../GoreLab.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#if WITH_EDITOR
#include "UnrealClient.h"
#endif

ASaltRunMode::ASaltRunMode()
{
    GameStateClass=ASaltRunState::StaticClass();
    HUDClass=ASaltHUD::StaticClass();
    RunnerClass=ASaltRunner::StaticClass();
    Lifecycle={
        { "Lobby",0,{{"StartGame","Buy"}} },
        { "Buy",20,{{"Timeout","Live"},{"RosterLost","Lobby"}} },
        { "Live",80,{{"RoundWon","RoundEnd"},{"Timeout","RoundEnd"},{"RosterLost","Lobby"}} },
        { "RoundEnd",4,{{"Timeout","Buy"},{"MatchWon","Results"},{"RosterLost","Lobby"}} },
        { "Results",0,{} }
    };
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
    DOREPLIFETIME(ASaltRunState,Progress);
    DOREPLIFETIME(ASaltRunState,Site);
}

void ASaltRunner::ChooseKit_Implementation(int32 Index)
{
    auto* State=GetWorld()->GetGameState<ASaltRunState>();
    if(!State || State->bLobbyOpen || State->Flow.Phase!="Buy" || State->Flow.Expired(State->GetServerWorldTimeSeconds()) || State->Winner>=0 || Health<=0 || !Scorecard() || Scorecard()->IsOnlyASpectator()){
#if WITH_EDITOR
        if(State && State->Flow.Phase=="Live" && FParse::Param(FCommandLine::Get(),TEXT("ShopProof"))){
            UE_LOG(LogTemp,Display,TEXT("SHOP denied index=%d phase=Live kit=%d credits=%d"),Index,Kit,Credits);
        }
#endif
        return;
    }
    int32 Balance=0;
    if(!ArenaCatalog::Trade(ArenaCatalog::Profile(State),Kit,Index,Credits,Balance)) return;
    Kit=Index;
    Credits=Balance;
    if(State->bHumansOnly && GetNetMode()==NM_DedicatedServer)
        UE_LOG(LogTemp,Display,TEXT("SALT trade id=%d kit=%d credits=%d"),Scorecard()->GetPlayerId(),Kit,Credits);
    ForceNetUpdate();
}

void ASaltRunner::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* PC=Cast<APlayerController>(GetController());
    auto* State=GetWorld()->GetGameState<ASaltRunState>();
    if(!State || State->bLobbyOpen || !PC || !PC->IsLocalController() || bMenu) return;
    if(State->Flow.Phase=="Buy"){
        if(PC->WasInputKeyJustPressed(EKeys::One)) ChooseKit(0);
        if(PC->WasInputKeyJustPressed(EKeys::Two)) ChooseKit(1);
        if(PC->WasInputKeyJustPressed(EKeys::Three)) ChooseKit(2);
    }
    AArenaRunner* Focus=this;
    if(Health<=0 && Scorecard()){
        for(auto& Base:State->PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Base.Get());
            auto* Mate=Card?Cast<AArenaRunner>(Card->GetPawn()):nullptr;
            if(Mate && Mate!=this && Mate->Health>0 && Card->Team==Scorecard()->Team){
                Focus=Mate;
                break;
            }
        }
    }
    if(PC->GetViewTarget()!=Focus) PC->SetViewTarget(Focus);
    if(GetNetMode()==NM_Client && FParse::Param(FCommandLine::Get(),TEXT("TeamHandoff")) && Scorecard()){
#if WITH_EDITOR
        // NetProof bypasses the normal local input and first-person presentation path.
        const bool CheckGear=FParse::Param(FCommandLine::Get(),TEXT("SpectatorGear"));
        if(CheckGear) UpdateViewModel(State,Dt);
        const bool Inspect=(Health<=0 && !bProofAck && (State->Notice=="salt-watch" || State->Notice=="salt-return")) ||
            (Health>0 && bProofAck && State->Notice=="salt-resume");
        if(CheckGear && Inspect && !VerifySpectatorGear(Focus,State)) return;
#endif
        const bool Replacement=FParse::Param(FCommandLine::Get(),TEXT("ReturnProof"));
        if(State->Notice=="salt-watch" && Health<=0 && PC->GetViewTarget()!=this && !bProofAck){
            UE_LOG(LogTemp,Display,TEXT("SESSION salt spectating teammate"));
            ServerProofAck(); bProofAck=true;
        }
        if(State->Notice=="salt-leave" && Health<=0 && !Replacement){
            UE_LOG(LogTemp,Display,TEXT("SESSION handoff leaving"));
            PC->ConsoleCommand(TEXT("quit"));
        }
        if(State->Notice=="salt-return" && Replacement && !bProofAck && Health<=0 &&
            PC->GetViewTarget()!=this && Credits==4 && Kit==0 && !Scorecard()->Frags){
            UE_LOG(LogTemp,Display,TEXT("SESSION salt replacement spectating"));
            ServerProofAck(); bProofAck=true;
        }
        if(State->Notice=="salt-resume" && Replacement && bProofAck && Health==100 &&
           State->Round==2 && Kit==0 && PC->GetViewTarget()==this){
            UE_LOG(LogTemp,Display,TEXT("SESSION salt player camera restored"));
            ServerProofAck(); bProofAck=false;
        }
    }
}

void ASaltRunMode::ConfigureMatch()
{
    Match->Layout=TEXT("Saltworks");
    Match->Playlist=TEXT("SALTRUN");
    Match->FreeRun=false;
    Match->Rules.Speed*=.73f;
    Match->Rules.Goal=2;
    Match->Warmup=0; // The lobby and buy phases replace the stock countdown.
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
    return !Match->bLobbyOpen && Board()->Flow.Phase=="Live" && !Board()->Flow.Expired(Board()->GetServerWorldTimeSeconds());
}

int32 ASaltRunMode::PlayerContact(AArenaRunner* Player,bool Heavy) const
{
    const auto& Item=ArenaCatalog::View(Match,0,ArenaCatalog::Kit(Player));
    return Heavy?Item.Secondary:Item.Primary;
}

bool ASaltRunMode::CanCross(AArenaRunner* Player) const
{
    return Super::CanCross(Player) && ArenaCatalog::View(Match,0,ArenaCatalog::Kit(Player)).Cross;
}

void ASaltRunMode::RosterChanged()
{
    if(!Match || Match->bLobbyOpen || Match->Winner>=0) return;
    bool Seen[2]={};
    for(const auto& P:Players){
        if(auto* Card=P->Scorecard(); Card && (Card->Team==0 || Card->Team==1)) Seen[Card->Team]=true;
    }
    SignalPhase(Seen[0] && Seen[1]?"StartGame":"RosterLost");
}

void ASaltRunMode::PhaseEntered(const FArenaFlowState& Flow)
{
    auto* State=Board();
    State->Site=-1;
    State->Progress=0;
    Hold=0;
    if(Flow.Phase=="RoundEnd"){
        if(Flow.Cause=="Timeout") AwardSide(1-State->Attacking);
        return;
    }
    if(Flow.Phase=="Lobby"){
        State->Round=1;
        State->Attacking=0;
        State->TeamScores=FIntPoint::ZeroValue;
        for(auto& P:Players){
            auto* Salt=CastChecked<ASaltRunner>(P.Get());
            Salt->Credits=4;
            Salt->Kit=0;
            if(auto* Card=P->Scorecard()){
                Card->Frags=Card->Deaths=0;
                Card->SetScore(0);
            }
            ResetRunner(P);
        }
    }else if(Flow.Phase=="Buy"){
        if(Flow.Previous=="RoundEnd"){
            ++State->Round;
            State->Attacking=1-State->Attacking;
        }
        if(Match->PaneBroken){Match->PaneBroken=false; Match->OnPane(); PaneReset=0;}
        for(auto& P:Players){
            CastChecked<ASaltRunner>(P.Get())->Kit=0;
            ResetRunner(P);
        }
    }else if(Flow.Phase=="Live"){
        for(auto& P:Players) ResetRunner(P);
    }
}

void ASaltRunMode::FinishSide(int32 Winner)
{
    if(Board()->Flow.Phase=="Live" && Match->Winner<0 && SignalPhase("RoundWon")) AwardSide(Winner);
}

void ASaltRunMode::AwardSide(int32 Winner)
{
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
    if(bNetProof && FParse::Param(FCommandLine::Get(),TEXT("TeamHandoff")) && Dt<1.f) return;
    if(State->bLobbyOpen || State->Flow.Phase!="Live") return;
    bool Alive[2]={},Inside[2][2]={};
    for(const auto& P:Players){
        if(!P->Scorecard()) continue;
        const int32 Team=P->Scorecard()->Team;
        if(Team<0 || Team>1) continue;
        if(P->Health<=0) continue;
        Alive[Team]=true;
        const FVector Feet=P->GetActorLocation()-FVector(0,0,88);
        for(int32 I=0;I<2;++I)
            if(FVector::Dist2D(Feet,Saltworks::Site(I))<=Saltworks::SiteRadius && FMath::Abs(Feet.Z)<80)
                Inside[Team][I]=true;
    }
    const int32 Attack=State->Attacking, Guard=1-Attack;
    const int32 Site=Inside[Attack][0] && !Inside[Guard][0]?0:Inside[Attack][1] && !Inside[Guard][1]?1:-1;
    if(Site!=State->Site || Site<0) Hold=0;
    State->Site=Site;
    if(Site>=0) Hold+=Dt;
    State->Progress=FMath::Clamp(FMath::FloorToInt(Hold*20),0,100);
    if(!Alive[Attack]) FinishSide(Guard);
    else if(!Alive[Guard] || Hold>=5.f) FinishSide(Attack);
}

void ASaltHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* Player=Cast<ASaltRunner>(GetOwningPawn());
    auto* State=GetWorld()->GetGameState<ASaltRunState>();
    if(!Canvas || !Player || !Player->Scorecard() || Player->bMenu || !State || (Player->bCleanView && State->Flow.Phase!="Buy") || State->bLobbyOpen || State->Winner>=0) return;
    if(State->bFromLobby && (Player->bFrontTravel || (PlayerOwner && PlayerOwner->IsInputKeyDown(EKeys::Tab)))) return;
    const float Scale=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    const bool Attack=Player->Scorecard()->Team==State->Attacking;
    const auto Pack=ArenaCatalog::Profile(State);
    const auto Kits=ArenaCatalog::Rows(Pack);
    if(!Kits.IsValidIndex(Player->Kit)) return;
    const bool Buying=State->Flow.Phase=="Buy";
    const bool Lobby=State->Flow.Phase=="Lobby";
    const FString Task=Buying?TEXT("BUY   /   1 - 3  Select kit"):
        State->Flow.Phase=="RoundEnd"?TEXT("Switching sides"):Player->Health<=0?TEXT("Spectating"):Attack?TEXT("Hold A or B for 5s"):TEXT("Deny access to A and B");
    const FString Banner=Lobby?TEXT("LOBBY     Waiting for a player on each team"):
        FString::Printf(TEXT("R%d   %02ds    %s   %d CR     %s     %d%%"),State->Round,State->PhaseSecondsLeft(),*Kits[Player->Kit].Name().ToString(),Player->Credits,*Task,State->Progress);
    const float Top=Player->SettingsTimer>0?181.f:90.f;
    const float Half=State->Flow.Phase=="Buy"?350.f:292.f;
    float TW,TH;
    GetTextSize(Banner,TW,TH,GEngine->GetMediumFont(),1.f);
    const float Size=FMath::Min(1.15f,(2*Half-26)/FMath::Max(1.f,TW))*Scale;
    DrawRect({.01f,.012f,.02f,.95f},Canvas->SizeX*.5f-Half*Scale,Top*Scale,2*Half*Scale,42*Scale);
    DrawText(Banner,FLinearColor::White,Canvas->SizeX*.5f-TW*Size*.5f,(Top+21)*Scale-TH*Size*.5f,GEngine->GetMediumFont(),Size);
    if(Buying){
        const float Origin=Canvas->SizeX*.5f-350*Scale;
        const float Line=(Top+50)*Scale;
        const FLinearColor Ink(.008f,.018f,.03f,.96f),Mint(.16f,1,.73f),Muted(.61f,.7f,.79f);
        for(int32 I=0;I<Kits.Num();++I){
            const auto& Item=Kits[I];
            const bool Current=Player->Kit==I;
            int32 After=0;
            const bool Allowed=ArenaCatalog::Trade(Pack,Player->Kit,I,Player->Credits,After);
            const float Left=Origin+I*236*Scale;
            DrawRect(Ink,Left,Line,228*Scale,74*Scale);
            DrawRect(Current?Mint:Allowed?Item.Tint:Muted,Left,Line,228*Scale,4*Scale);
            const FString Name=FString::Printf(TEXT("%d    %s     %d CR"),I+1,*Item.Name().ToString(),int32(Item.Cost));
            DrawText(Name,Current || Allowed?FLinearColor::White:Muted,Left+12*Scale,Line+12*Scale,GEngine->GetMediumFont(),1.1f*Scale);
            const FString Detail=Current?TEXT("EQUIPPED"):Allowed?FString::Printf(TEXT("%d CR after trade"),After):TEXT("More credits needed");
            DrawText(Detail,Current?Mint:Muted,Left+12*Scale,Line+42*Scale,GEngine->GetMediumFont(),.98f*Scale);
        }
    }
#if WITH_EDITOR
    SampleShop(*Player,*State);
#endif
}

#if WITH_EDITOR
// Sample the real client banner once per countdown second without changing the server clock.
void ASaltHUD::SampleShop(ASaltRunner& Player,const ASaltRunState& State)
{
    if(GetNetMode()!=NM_Client || ShopFrame>=24) return;
    static const FString Run=[](){
        FString Name;
        if(!FParse::Value(FCommandLine::Get(),TEXT("ShopCapture="),Name)) return FString();
        for(const TCHAR C:Name) if(!FChar::IsHexDigit(C) && C!='-') return FString();
        return Name;
    }();
    if(Run.IsEmpty()) return;
    const int32 Serial=State.Flow.Serial;
    const int32 Left=State.PhaseSecondsLeft();
    if(!Serial || FScreenshotRequest::IsScreenshotRequested()) return;
    int32 Frame=INDEX_NONE;
    if(Serial==1 && State.Flow.Phase=="Lobby"){
        const double Now=GetWorld()->GetRealTimeSeconds();
        if(LobbyReadyAt==0) LobbyReadyAt=Now+1;
        if(Now>=LobbyReadyAt) Frame=0;
    }
    if(Serial==2 && State.Flow.Phase=="Buy" && Left>0) Frame=21-Left;
    if(Serial==3 && State.Flow.Phase=="Live"){
        if(!bTriedLateKit){
            Player.ChooseKit(2);
            bTriedLateKit=true;
        }
        // Leave time for the attempted change and a replication update.
        if(Left<=79) Frame=21;
    }
    if(Serial==4 && State.Flow.Phase=="Lobby") Frame=22;
    if(Serial==5 && State.Flow.Phase=="Buy" && Left==20) Frame=23;
    if(Frame!=ShopFrame) return;
    const bool Wave=Frame>=6 && Frame<=21;
    if(Player.Kit!=(Wave?1:0) || Player.Credits!=(Wave?2:4)) return;
    const FString File=FPaths::ProjectDir()/TEXT("Saved/Lifecycle")/Run/FString::Printf(TEXT("Shop%02d.png"),Frame);
    FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(File),false,false);
    UE_LOG(LogTemp,Display,TEXT("SHOP frame=%d phase=%s left=%d kit=%d credits=%d"),
        Frame,*State.Flow.Phase.ToString(),Left,Player.Kit,Player.Credits);
    if(Frame==5) Player.ChooseKit(1);
    ++ShopFrame;
}
#endif

bool ASaltRunMode::CheckTeamRules(AArenaRunner* A,AArenaRunner* B)
{
    auto* Buyer=CastChecked<ASaltRunner>(A);
    if(Board()->Flow.Phase!="Buy" || Board()->Flow.Seconds!=20 || SignalPhase("Timeout")) return false;
    Buyer->ChooseKit(2);
    Buyer->ChooseKit(2);
    if(Buyer->Credits || Buyer->Kit!=2 || AllowContact(A) || !CanCross(A) || CanCross(B)) return false;
    AdvanceLifecycle(Board()->Flow.Deadline);
    Buyer->ChooseKit(0);
    if(Buyer->Kit!=2 || !AllowContact(A)) return false;
    if(!Match->Window || PlayerContact(A,false)!=30 || PlayerContact(B,false)!=28) return false;
    const auto Saved=Match->Rules.Switches;
    auto PaneCheck=[&](AArenaRunner* From,AArenaRunner* Target,int32 Mask,int32 Expected){
        const auto Center=Match->Window->PaneCenter;
        Match->Rules.Switches=Mask;
        Match->PaneBroken=false;
        Match->OnPane();
        From->SetActorLocation(Center+FVector(0,-145,-14));
        Target->SetActorLocation(Center+FVector(0,145,-14));
        From->GetController()->SetControlRotation(FRotator(-14,90,0));
        Pulse(From,false);
        return Match->PaneBroken && Target->Health==Expected;
    };
    if(!PaneCheck(B,A,8,100) || !PaneCheck(A,B,0,100) || !PaneCheck(A,B,8,70)) return false;
    Match->Rules.Switches=Saved;
    UE_LOG(LogTemp,Display,TEXT("SESSION salt pane verified"));
    ResetRunner(B);
    A->SetActorLocation(Saltworks::Site(0)+FVector(0,0,88));
    AdvanceMode(3);
    if(Board()->Progress!=60) return false;
    B->SetActorLocation(Saltworks::Site(0)+FVector(0,110,88));
    AdvanceMode(2);
    if(Board()->Progress!=0) return false;
    ResetRunner(B);
    AdvanceMode(5.5f);
    if(Match->TeamScores.X!=1 || Board()->Flow.Phase!="RoundEnd") return false;
    AdvanceLifecycle(Board()->Flow.Deadline);
    if(Board()->Attacking!=1 || Buyer->Kit!=0 || Buyer->Credits!=4) return false;
    AdvanceLifecycle(Board()->Flow.Deadline);
    HurtPlayer(B,120,A);
    AdvanceMode(.1f);
    return Match->Winner==0 && Match->TeamScores.X==2 && !AllowRespawn() && !SignalPhase("StartGame");
}

void ASaltRunMode::HandleStartingNewPlayer_Implementation(APlayerController* PC)
{
    Super::HandleStartingNewPlayer_Implementation(PC);
    if(Match && PC && (Board()->Flow.Phase=="Live" || Board()->Flow.Phase=="RoundEnd" || Match->Winner>=0)){
        // Joining mid-round grants no extra life. Watch the team until the next buy phase.
        if(auto* P=Cast<ASaltRunner>(PC->GetPawn())){
            P->Health=0;
            P->GetCharacterMovement()->DisableMovement();
            P->ForceNetUpdate();
        }
    }
}

void ASaltRunMode::RunHandoff()
{
    if(ProofPhase==5){ Super::RunHandoff(); return; }
    for(auto& P:Players) if(!P->Scorecard()) return;
    if(ProofPhase==0 && Players.Num()==3){
        // A lobby match can still be in its countdown when the third peer arrives.
        if(Board()->Flow.Phase!="Buy") return;
        auto* Out=CastChecked<ASaltRunner>(Players[0].Get());
        Departing=Out->Scorecard()->GetPlayerId();
        Out->ChooseKit(1);
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("SpectatorGear")))
            CastChecked<ASaltRunner>(Players[2].Get())->ChooseKit(2);
#endif
        if(Out->Credits!=2 || PlayerContact(Out,false)!=44) UE_LOG(LogTemp,Error,TEXT("SESSION salt wave kit"));
        AdvanceLifecycle(Board()->Flow.Deadline);
        HurtPlayer(Out,100,Players[1]);
        Match->Notice=TEXT("salt-watch");
        ProofPhase=1;
    }else if(ProofPhase==1 && Players[0]->bProofAck){
        Match->Notice=TEXT("salt-leave");
        ProofPhase=2;
    }else if(ProofPhase==2 && Players.Num()==2){
        Match->Notice=TEXT("salt-return");
        ProofPhase=3;
    }else if(ProofPhase==3 && Players.Num()==3 && Players[2]->bProofAck){
        auto* Late=CastChecked<ASaltRunner>(Players[2].Get());
        if(Late->Health || Late->Kit || Late->Credits!=4 || Late->Scorecard()->GetPlayerId()==Departing ||
            Late->Scorecard()->Team!=0 || Match->PlayerArray.Num()!=3) UE_LOG(LogTemp,Error,TEXT("SESSION salt late join"));
        Late->bProofAck=false;
        AdvanceLifecycle(Board()->Flow.Deadline);
        AdvanceLifecycle(Board()->Flow.Deadline);
        Match->Notice=TEXT("salt-resume");
        ProofPhase=4;
    }else if(ProofPhase==4 && Players.Num()==3 && Players[2]->bProofAck){
        AdvanceLifecycle(Board()->Flow.Deadline);
        AdvanceLifecycle(Board()->Flow.Deadline);
        AdvanceLifecycle(Board()->Flow.Deadline);
        AdvanceLifecycle(Board()->Flow.Deadline);
        HurtPlayer(Players[0],100,Players[2]);
        AdvanceMode(1);
        if(Match->Winner!=0 || Match->TeamScores!=FIntPoint(2,1)) UE_LOG(LogTemp,Error,TEXT("SESSION salt finish"));
        UE_LOG(LogTemp,Display,TEXT("SESSION team verified Saltworks SALTRUN handoff"));
        Match->Notice=TEXT("test-complete");
        ProofPhase=5;
    }
}
