#include "SaltRun.h"
#include "UI/ArenaUIStyle.h"
#include "SaltBallistics.h"
#include "../ArenaLagComp.h"
#include "Components/StaticMeshComponent.h"
#include "SaltShopLayout.h"
#include "../ArenaGear.h"
#include "../ArenaCatalog.h"
#include "../Saltworks.h"
#include "../GoreLab.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "../ArenaPointer.h"
#include "GameFramework/GameSession.h"
#include "Net/UnrealNetwork.h"
#if WITH_EDITOR
#include "UnrealClient.h"
#include "Components/CapsuleComponent.h"
#endif

ASaltRunMode::ASaltRunMode()
{
    GameStateClass=ASaltRunState::StaticClass();
    PlayerControllerClass=ASaltSeatController::StaticClass();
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
    DOREPLIFETIME_CONDITION(ASaltRunner,Credits,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASaltRunner,Armor,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASaltRunner,bCarriedKit,COND_OwnerOnly);
    DOREPLIFETIME(ASaltRunner,Kit);
    DOREPLIFETIME(ASaltRunner,Ammo);
    DOREPLIFETIME_CONDITION(ASaltRunner,GrenadeMask,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASaltRunner,GrenadeReadyAt,COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASaltRunner,bUtilitySpent,COND_OwnerOnly);
}

void ASaltRunState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ASaltRunState,Round);
    DOREPLIFETIME(ASaltRunState,ReconnectUntil);
    DOREPLIFETIME(ASaltRunState,Attacking);
    DOREPLIFETIME(ASaltRunState,Progress);
    DOREPLIFETIME(ASaltRunState,Site);
    DOREPLIFETIME(ASaltRunState,Drops);
}

namespace SaltShop
{
// A carried item can be kept for free. It has no refundable purchase
// price until the player actually spends credits in this Buy phase.
static const TCHAR* KitQuote(const ASaltRunner& P,int32 Index,int32& Balance)
{
    const auto Kits=ArenaCatalog::Rows(TEXT("salt"));
    if(!Kits.IsValidIndex(Index) || !Kits.IsValidIndex(P.Kit)) return TEXT("Kit unavailable");
    if(Index==P.Kit) return TEXT("Already equipped");
    const auto* State=P.GetWorld()->GetGameState<ASaltRunState>();
    if(!P.Scorecard() || !State) return TEXT("Waiting for team");
    if(const auto* Locked=Restriction(Index,P.Scorecard()->Team==State->Attacking)) return Locked;
    if(P.bCarriedKit && Index==0) return TEXT("No resale on carried kits");
    const int32 Refund=P.bCarriedKit?0:P.Kit;
    if(ArenaCatalog::Trade(TEXT("salt"),Refund,Index,P.Credits,Balance)) return nullptr;
    return P.Credits<Kits[Index].Cost-Kits[Refund].Cost?TEXT("Not enough credits"):TEXT("Credit limit reached");
}

static const TCHAR* ArmorQuote(const ASaltRunner& P,int32& Balance)
{
    if(P.Armor>0) return TEXT("Armor already equipped");
    if(P.Credits<ArmorCost) return TEXT("Not enough credits");
    Balance=P.Credits-ArmorCost;
    return nullptr;
}

static void Reply(ASaltRunner& P,const TCHAR* Message)
{
    if(P.Scorecard() && !P.Scorecard()->IsABot()) P.ShopReply(Message);
}

static ASaltRunMode* OpenShop(ASaltRunner& P,int32 Index,int32 Phase)
{
    auto* Mode=P.GetWorld()->GetAuthGameMode<ASaltRunMode>();
    auto* State=P.GetWorld()->GetGameState<ASaltRunState>();
    if(!Mode || !State || !P.HasAuthority() || !Mode->Players.Contains(&P) || !P.Scorecard()) return nullptr;
    if(State->ReconnectUntil>0 || Phase!=State->Flow.Serial || State->bLobbyOpen || State->Flow.Phase!="Buy" || State->Flow.Expired(State->GetServerWorldTimeSeconds()) || State->Winner>=0){
#if WITH_EDITOR
        if(State->Flow.Phase=="Live" && FParse::Param(FCommandLine::Get(),TEXT("ShopProof"))){
            UE_LOG(LogTemp,Display,TEXT("SHOP denied index=%d phase=Live kit=%d credits=%d armor=%d"),Index,P.Kit,P.Credits,P.Armor);
        }
#endif
        Reply(P,TEXT("Shop closed. Buy at the start of each round."));
        return nullptr;
    }
    if(P.Health<=0 || P.Scorecard()->IsOnlyASpectator() || !FMath::IsWithinInclusive(P.Scorecard()->Team,0,1)){
        Reply(P,TEXT("Only active players can buy."));
        return nullptr;
    }
    return Mode;
}
}

void ASaltRunner::ShopReply_Implementation(const FString& Message)
{
    ShopNotice=Message;
    ShopNoticeUntil=GetWorld()->GetTimeSeconds()+2.5;
}

void ASaltRunner::ChooseKit(int32 Index)
{
    if(const auto* State=GetWorld()->GetGameState<ASaltRunState>()) ServerOrder(Index,false,State->Flow.Serial);
}

void ASaltRunner::BuyArmor()
{
    if(const auto* State=GetWorld()->GetGameState<ASaltRunState>()) ServerOrder(INDEX_NONE,true,State->Flow.Serial);
}

void ASaltRunner::ServerOrder_Implementation(int32 Index,bool bArmor,int32 Phase)
{
    auto* Mode=SaltShop::OpenShop(*this,Index,Phase);
    if(!Mode) return;
    int32 Balance=0;
    if(bArmor){
        if(Index!=INDEX_NONE) return;
        if(const TCHAR* Denied=SaltShop::ArmorQuote(*this,Balance)) return SaltShop::Reply(*this,Denied);
        Armor=SaltShop::ArmorCapacity;
        Credits=Balance;
        Mode->Record(TEXT("salt.armor"),this,Armor);
        Mode->Record(TEXT("salt.credits"),this,Credits);
        if(GetNetMode()==NM_DedicatedServer)
            UE_LOG(LogTemp,Display,TEXT("SALT armor id=%d armor=%d credits=%d"),Scorecard()->GetPlayerId(),Armor,Credits);
        SaltShop::Reply(*this,TEXT(""));
        ForceNetUpdate();
        return;
    }
    if(const TCHAR* Denied=SaltShop::KitQuote(*this,Index,Balance)) return SaltShop::Reply(*this,Denied);
    Kit=Index;
    Ammo.Equip(Kit);
    Credits=Balance;
    bCarriedKit=false;
    Mode->Record(TEXT("salt.kit"),this,Kit);
    Mode->Record(TEXT("salt.credits"),this,Credits);
    if(Mode->Match->bHumansOnly && GetNetMode()==NM_DedicatedServer)
        UE_LOG(LogTemp,Display,TEXT("SALT trade id=%d kit=%d credits=%d"),Scorecard()->GetPlayerId(),Kit,Credits);
    SaltShop::Reply(*this,TEXT(""));
    ForceNetUpdate();
}

int32 ASaltRunner::AbsorbArmor(int32 Damage)
{
    if(!HasAuthority() || Damage<=0 || Armor<=0 || Health<=0) return Damage;
    auto* Mode=GetWorld()->GetAuthGameMode<ASaltRunMode>();
    if(!Mode || !Mode->AllowContact(this) || Mode->Match->Winner>=0) return Damage;
    const int32 Used=FMath::Min(Damage,Armor);
    Armor-=Used;
    Mode->Record(TEXT("impact.armor"),this,Used);
    ForceNetUpdate();
    return Damage-Used;
}

namespace SaltShop
{
static const FKey& CardKey(int32 Card)
{
    static const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,
        EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero};
    static_assert(UE_ARRAY_COUNT(Keys)==FLayout::Count);
    return Keys[Card];
}

static bool Active(const ASaltRunner& Player)
{
    const auto* Card=Player.Scorecard();
    return Card && Player.Health>0 && !Card->IsOnlyASpectator() && FMath::IsWithinInclusive(Card->Team,0,1);
}
}

void ASaltRunner::CloseShopCursor(APlayerController& PC)
{
    if(!bShopCursor) return;
    bShopCursor=false;
    HoveredCard=INDEX_NONE;
    // A newly opened pause menu, lobby or results screen owns its own focus.
    if(bMenu || bFrontFocus || bResultsFocus || bFrontTravel) return;
    PC.bShowMouseCursor=false;
    PC.SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
}

bool ASaltRunner::ConsumePlayInput(APlayerController* PC,AArenaState* Base)
{
    auto* State=Cast<ASaltRunState>(Base);
    if(!State) return false;
    auto Held=[&]{
        return PC->IsInputKeyDown(EKeys::LeftMouseButton) ||
            PC->IsInputKeyDown(Bindings.Key(EKeys::LeftMouseButton)) ||
            PC->IsInputKeyDown(Bindings.Key(EKeys::RightMouseButton));
    };
    if(State->Flow.Phase!="Buy" || State->ReconnectUntil>0 || !SaltShop::Active(*this)){
        const bool Closing=bShopCursor;
        if(Closing || bWaitForShopRelease) bWaitForShopRelease=Held();
        CloseShopCursor(*PC);
        // Do not convert the recapture delta or a held click into an action.
        return Closing || bWaitForShopRelease || State->ReconnectUntil>0;
    }
    const bool Opening=!bShopCursor;
    if(Opening){
        PC->bShowMouseCursor=true;
        PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
        bShopCursor=true;
    }
    bWaitForShopRelease=Held();
    HoveredCard=INDEX_NONE;
    if(ArenaPointer::Standings(PC,Bindings.Key(EKeys::Tab))) return true;

    int32 W=0,H=0;
    float X=0,Y=0;
    PC->GetViewportSize(W,H);
    bool Pointer=PC->GetMousePosition(X,Y);
#if WITH_EDITOR
    if(TestShopPointer.IsSet()){
        if(W<=0 || H<=0){W=1440;H=810;}
        X=TestShopPointer->X; Y=TestShopPointer->Y;
        Pointer=true;
    }
#endif
    if(Pointer){
        const SaltShop::FLayout Layout(W,H,SettingsTimer>0,bListingMissing || !State->Notice.IsEmpty());
        HoveredCard=Layout.Hit(FVector2D(X,Y));
    }
    int32 Order=INDEX_NONE;
    if(PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)){
        // A menu click (including a click in a gap) always takes precedence
        // over a simultaneous bound shortcut or a remapped gameplay action.
        if(!Opening) Order=HoveredCard;
    }else{
        for(int32 I=0;I<SaltShop::FLayout::Count;++I){
            if(PC->WasInputKeyJustPressed(Bindings.Key(SaltShop::CardKey(I)))){Order=I; break;}
        }
    }
    if(Order==SaltShop::ArmorCard) BuyArmor();
    else if(Order!=INDEX_NONE) ChooseKit(SaltShop::ItemForCard(Order));
    return true;
}

bool ASaltRunner::CanFollowSalt(const AArenaRunner* Target,const AArenaState* State) const
{
    if(!IsValid(State) || !IsValid(Target) || Target==this || !Target->IsA<ASaltRunner>() ||
       Target->IsActorBeingDestroyed() || Target->GetWorld()!=GetWorld() || State!=GetWorld()->GetGameState<AArenaState>() ||
       State->Playlist!="SALTRUN" || State->bLobbyOpen || State->Winner>=0 || !State->Ready ||
       (State->Flow.Phase!="Live" && State->Flow.Phase!="RoundEnd") || Health>0 || Target->Health<=0) return false;
    // PlayerState, pawn and team can arrive or disappear in different frames.
    // Never infer team permission from two default (-1) values or a stale card.
    auto* Viewer=Scorecard();
    auto* Mate=Target->Scorecard();
    return IsValid(Viewer) && IsValid(Mate) && Viewer!=Mate && Viewer->GetPawn()==this && Mate->GetPawn()==Target &&
        FMath::IsWithinInclusive(Viewer->Team,0,1) && Viewer->Team==Mate->Team &&
        !Viewer->IsInactive() && !Mate->IsInactive() && !Viewer->IsOnlyASpectator() && !Mate->IsOnlyASpectator() &&
        State->PlayerArray.Contains(Viewer) && State->PlayerArray.Contains(Mate);
}

uint8 ASaltRunner::AvailableGrenade(bool Cycle) const
{
    // After a throw the HUD already selects the next available type.
    // Cycle from that visible type even before the old selection is refreshed.
    const uint8 Start=Cycle?AvailableGrenade(false):SelectedGrenade;
    for(int32 I=0;I<3;++I){
        const uint8 Kind=(Start+int32(Cycle)+I)%3;
        if(GrenadeMask & (1<<Kind)) return Kind;
    }
    return 3;
}

void ASaltRunner::StartBladeThrust()
{
    Flash=0.f;
    BladeStartedAt=GetWorld()->GetTimeSeconds();
}

void ASaltRunner::Tick(float Dt)
{
    if(!HasAuthority() && Ammo.Reloading()){
        if(const auto* Board=GetWorld()->GetGameState<ASaltRunState>())
            Ammo.ObserveReload(GetWorld()->GetTimeSeconds(),Board->GetServerWorldTimeSeconds());
    }
    if(HasAuthority() && (Ammo.Reloading() || (Ammo.Loaded==0 && Ammo.CanReload()))){
        const auto* Board=GetWorld()->GetGameState<ASaltRunState>();
        if(!Board || !CanHandleAmmo(*Board)){
            if(Ammo.Reloading()){
                Ammo.Cancel();
                ForceNetUpdate();
            }
        }else if(Ammo.Advance(Board->GetServerWorldTimeSeconds())) ForceNetUpdate();
    }
    Super::Tick(Dt);
    auto* PC=Cast<APlayerController>(GetController());
    auto* State=GetWorld()->GetGameState<ASaltRunState>();
#if !UE_BUILD_SHIPPING
    if(State && State->Ready && PC && PC->IsLocalController() && GetNetMode()==NM_Client && FParse::Param(FCommandLine::Get(),TEXT("NetProof")) &&
       FParse::Param(FCommandLine::Get(),TEXT("SaltReloadProof"))) ObserveReloadProof(State,Dt);
#endif
    if(!PC || !PC->IsLocalController()) return;
    UpdateReloadSound(State);
    if(!State || State->bLobbyOpen || bMenu || bFrontTravel || State->Winner>=0 || !SaltShop::Active(*this))
        CloseShopCursor(*PC);
#if WITH_EDITOR
    if(State && FParse::Param(FCommandLine::Get(),TEXT("SaltShopPointer"))) CheckShopPointer(*State,*PC,Dt);
#endif
    if(!State || State->bLobbyOpen || bMenu){
        // Honor a disconnect or a lost permission even while the menu is up.
        auto* Prior=Cast<AArenaRunner>(PC->GetViewTarget());
        if(Prior && Prior!=this && !CanFollowSalt(Prior,State)) PC->SetViewTarget(this);
        return;
    }
    if(State->Flow.Phase!="Buy" && State->ReconnectUntil<=0 && State->Winner<0 && !bFrontTravel &&
       !bWaitForShopRelease && !PC->IsInputKeyDown(Bindings.Key(EKeys::Tab))){
        if(State->Flow.Phase=="Live" && Health>0){
            if(PC->WasInputKeyJustPressed(Bindings.Key(EKeys::G))) ServerTransfer(0,State->Flow.Serial);
            else if(PC->WasInputKeyJustPressed(Bindings.Key(EKeys::E))){
                if(const auto* D=State->Nearest(*this)) ServerTransfer(D->Id,State->Flow.Serial);
                else ShopReply(TEXT("No item within reach"));
            }
        }
        for(int32 I=0;I<SaltShop::FLayout::Count;++I){
            if(PC->WasInputKeyJustPressed(Bindings.Key(SaltShop::CardKey(I)))){
                ShopReply(TEXT("Shop closed. Buy at the start of each round.")); break;
            }
        }
    }
    AArenaRunner* Focus=this;
    if(Health<=0 && Scorecard()){
        for(auto& Base:State->PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Base.Get());
            auto* Mate=Card?Cast<AArenaRunner>(Card->GetPawn()):nullptr;
            if(CanFollowSalt(Mate,State)){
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
        if(CheckGear && Inspect){
            if(Health<=0 && (!bHiddenForFall || GetCapsuleComponent()->IsCollisionEnabled())) return;
            if(Health>0 && (bHiddenForFall || FallRig || !GetCapsuleComponent()->IsCollisionEnabled())) return;
            if(State->Notice=="salt-watch" && (!FallRig || !FallRig->Fallen)) return;
            if(State->Notice=="salt-return" && (FallRig || FallExpires!=0)) return;
            if(!VerifySpectatorGear(Focus,State)) return;
            UE_LOG(LogTemp,Display,TEXT("SESSION salt body %s hidden=%d collision=%d rig=%d"),
                *State->Notice,int32(bHiddenForFall),int32(GetCapsuleComponent()->IsCollisionEnabled()),int32(FallRig!=nullptr));
        }
        if(CheckGear && State->Notice=="salt-leave" && Health<=0 && bProofAck){
            if(FallRig || State->GetServerWorldTimeSeconds()<FallExpires || !bHiddenForFall || !FallExpires) return;
            UE_LOG(LogTemp,Display,TEXT("SESSION salt body expired before departure"));
        }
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
        if(State->Notice=="salt-resume" && Replacement && bProofAck && Health==100 && Credits==4 &&
           State->Round==2 && Kit==0 && PC->GetViewTarget()==this){
            UE_LOG(LogTemp,Display,TEXT("SESSION salt player camera restored"));
            ServerProofAck(); bProofAck=false;
        }
    }
}

void ASaltRunMode::ConfigureMatch()
{
    if(GameSession && UsesReservedSeats()){
        // Login checks this again after simultaneous PreLogin requests.
        if(GameSession->MaxPlayers<=0 || GameSession->MaxPlayers>2) GameSession->MaxPlayers=2;
    }
    Match->Layout=TEXT("Saltworks");
    Match->Playlist=TEXT("SALTRUN");
    Match->FreeRun=false;
    bDefusalRules=UGameplayStatics::GetIntOption(OptionsString,TEXT("Defusal"),0)!=0;
    Match->Rules.Speed*=.73f;
    // Long series starts with four regulation rounds. Leave the short
    // default unchanged for old hosts, missing values and invalid targets.
    Match->Rules.Goal=UGameplayStatics::ParseOption(OptionsString,TEXT("Target"))==TEXT("3")?3:2;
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
    return !Match->bLobbyOpen && !ReservedSeat && Board()->Flow.Phase=="Live" && !Board()->Flow.Expired(Board()->GetServerWorldTimeSeconds());
}

int32 ASaltRunMode::FilterDamage(AArenaRunner* Player,int32 Damage)
{
    auto* Salt=Cast<ASaltRunner>(Player);
    return Salt?Salt->AbsorbArmor(Damage):Damage;
}

void ASaltRunMode::ResetModeEffects(AArenaRunner* Player,bool Spawning)
{
    // Buy and Live both reposition living pawns. Only elimination discards
    // their equipment. The lobby starts a completely new economy below.
    if(Spawning) return;
    if(auto* Salt=Cast<ASaltRunner>(Player)){
        if(bDefusalRules && Salt->Health<=0 && Salt->Scorecard()){
            Defusal.DropCore(Salt->Scorecard()->GetPlayerId(),Salt->GetActorLocation());
        }
        if(Salt->Kit && Salt->Health<=0 && Salt->bPlayedRound && AllowContact(Salt)) Board()->Publish(*Salt);
        Salt->Kit=0;
        Salt->Ammo.Equip(0);
        Salt->StowedStarter.Equip(0);
        Salt->bUtilitySpent=false;
        Salt->Armor=0;
        Salt->bCarriedKit=false;
        Salt->ForceNetUpdate();
    }
}

// Only designated single-box scenery can be crossed. Reverse trace the same
// component for the exit, then repeat the original ray ignoring just that box.
// This keeps the range limit and all other blocking components of the map.
float SaltBallistics::PassCover(UWorld* World,ACharacter* Shooter,FVector Start,FVector End,
                           int32 Depth,FHitResult& Hit)
{
    auto* Cover=Hit.GetComponent();
    if(!Depth || !Cover || Hit.bStartPenetrating || !Cover->ComponentHasTag(SaltBallistics::CoverTag)) return 1.f;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SaltCover),false,Shooter);
    FHitResult Exit;
    if(!Cover->LineTraceComponent(Exit,End,Start,Query) || Exit.bStartPenetrating) return 1.f;
    const FVector Ray=(End-Start).GetSafeNormal();
    const double Distance=FVector::DotProduct(Exit.ImpactPoint-Hit.ImpactPoint,Ray);
    if(Distance<=.1 || Distance>Depth || FVector::DotProduct(Ray,Exit.ImpactNormal)<=0) return 1.f;
    Query.AddIgnoredComponent(Cover);
    FHitResult Next;
    World->LineTraceSingleByChannel(Next,Start,End,ECC_Visibility,Query);
    FArenaLagComp::RefineRunnerHit(Start,End,Shooter,Next);
    Hit=Next;
    return .85f-.5f*float(Distance/Depth);
}

bool ASaltRunMode::PlayConversionAction(AArenaRunner* Player,bool Alternate,FVector Start,FVector Aim)
{
    auto* P=Cast<ASaltRunner>(Player);
    if(!P || !P->Scorecard()) return false;
    const int32 Kit=P->Kit;
    // Modern Strike uses RMB exclusively for toggle ADS and V for Chime/Veil utilities.
    // Reject any direct or forged Heavy/Alternate attack RPC on non-utility kits.
    if(Alternate && Kit!=SaltShop::Chime && Kit!=SaltShop::Veil){
        return true;
    }
    if(Kit<0 || Kit>=ArenaCatalog::Size) return true;
    const auto& Item=ArenaCatalog::View(Match,0,Kit);
    auto* Art=Match->FindComponentByClass<UArenaGearPool>();
    if(Alternate && (Kit==SaltShop::Chime || Kit==SaltShop::Veil)){
        if(P->bUtilitySpent){
            SaltShop::Reply(*P,TEXT("Utility spent until next round"));
            return true;
        }
        if(Kit==SaltShop::Chime){
            int32 Total=0;
            for(auto& Other:Players){
                if(!Other || !Other->Scorecard() || Other->Health<=0 || Other->Health>=100 ||
                   Other->Scorecard()->Team!=P->Scorecard()->Team ||
                   FVector::DistSquared(Other->GetActorLocation(),P->GetActorLocation())>FMath::Square(SaltShop::Radius)) continue;
                const int32 Restored=FMath::Min(SaltShop::Restore,100-Other->Health);
                Other->Health+=Restored;
                Other->ForceNetUpdate();
                Total+=Restored;
                Record(TEXT("salt.restore"),Other,Restored);
                if(Art) Art->PresentPulse(P,Start,Other->GetActorLocation(),FVector::UpVector,true);
            }
            if(!Total){
                SaltShop::Reply(*P,TEXT("No injured teammates nearby"));
                return true;
            }
            SaltShop::Reply(*P,TEXT("Squad healed"));
        }else{
            FVector Home;
            if(!UseAlternateStart(P,Home) || !P->TeleportTo(Home,P->GetActorRotation())){
                SaltShop::Reply(*P,TEXT("Return blocked. Try again."));
                return true;
            }
            P->GetCharacterMovement()->StopMovementImmediately();
            Record(TEXT("salt.return"),P,1);
            if(Art) Art->PresentPulse(P,Start,Start+FVector(0,0,120),FVector::UpVector,true);
            SaltShop::Reply(*P,TEXT("Returned to spawn"));
        }
        if(Art) Art->PresentAction(Start,P->Scorecard()->GetPlayerId(),Kit,true);
        P->bUtilitySpent=true;
        P->ForceNetUpdate();
        P->Feedback(5);
        return true;
    }
    if(Art) Art->PresentAction(Start,P->Scorecard()->GetPlayerId(),Kit,Alternate);
    const bool Blade=Kit==SaltShop::Knot;
    if(!Blade) Aim=P->Spray.Fire(Aim,GetWorld()->GetTimeSeconds(),Kit,Match->Flow.Serial);
    const int32 Count=Kit==SaltShop::Fold?SaltShop::FanCount:1;
    P->Feedback(4);
    bool Contact=false;
    // Trace the entire shot before handling a break or elimination. The first
    // pellet must not open a new lane for the rest of the same trigger pull.
    struct FShot { FVector Path,End; FHitResult Hit; float Scale=1.f; };
    FShot Shots[SaltShop::FanCount];
    for(int32 Index=0;Index<Count;++Index){
        auto& Shot=Shots[Index];
        Shot.Path=SaltBallistics::Pellet(Aim.GetSafeNormal(),Index);
        Shot.End=Start+Shot.Path*Item.BotRange;
        if(TraceArenaPulse(Start,Shot.End,P,Shot.Hit)){
            BreakWindow();
            Contact=true;
        }else if(!Blade && Shot.Hit.bBlockingHit && CanCross(P)){
            const FHitResult Entry=Shot.Hit;
            Shot.Scale=SaltBallistics::PassCover(GetWorld(),P,Start,Shot.End,SaltBallistics::Profile(Kit).Depth,Shot.Hit);
            // Emit an entry chip even if the shot continues into open space.
            // Zero travel is contact-only. The final hit owns the one tracer.
            if(Art && Shot.Scale<1.f)
                Art->PresentPulse(P,Entry.ImpactPoint,Entry.ImpactPoint,Entry.ImpactNormal,false,255,false,&Entry);
        }
    }
    bool PaneHit=false;
    for(int32 Index=0;Index<Count && Match->Winner<0;++Index){
        const auto& Shot=Shots[Index];
        const auto& Hit=Shot.Hit;
        // A melee trace only resolves contact. The action cue drives the hand.
        if(Art && !Blade) Art->PresentPulse(P,Start,Hit.bBlockingHit?FVector(Hit.ImpactPoint):Shot.End,
            Hit.bBlockingHit?FVector(Hit.ImpactNormal):FVector::ZeroVector,false,255,false,&Hit);
        if(!Hit.bBlockingHit) continue;
        if(Match->Window && Hit.GetActor()==Match->Window){
            if(PaneHit) continue;
            Contact=PaneHit=true;
        }
        auto* Target=Cast<AArenaRunner>(Hit.GetActor());
        if(Target && Target->Scorecard() && Target->Scorecard()->Team==P->Scorecard()->Team) continue;
        if(Target && !Target->ProtectedNow() && Target->Health>0) Contact=true;
        // A dedicated server can return a capsule contact without a bone.
        // Classify it the same way as Arena, then use the kit's own damage.
        const bool Head=Kit!=SaltShop::Knot && SaltBallistics::Profile(Kit).Critical>0 &&
            FArenaLagComp::IsHeadHit(Hit);
        const bool Critical=Head || (Kit==SaltShop::Knot && Target &&
            SaltBallistics::RearStrike(Shot.Path,Target->GetActorForwardVector()));
        const int32 Value=SaltBallistics::Damage(Kit,Item.Primary,Critical,Shot.Scale);
        ResolveCore(P,false,Start,Shot.Path,Hit,Value,false,255,false,false,Head);
    }
    if(!Contact) P->Feedback(8);
    return true;
}

int32 ASaltRunMode::PlayerContact(AArenaRunner* Player,bool Heavy) const
{
    if(Heavy) return 0;
    const auto& Item=ArenaCatalog::View(Match,0,ArenaCatalog::Kit(Player));
    return Item.Primary;
}

bool ASaltRunMode::CanCross(AArenaRunner* Player) const
{
    return Super::CanCross(Player) && ArenaCatalog::View(Match,0,ArenaCatalog::Kit(Player)).Cross;
}

void ASaltRunMode::RosterChanged()
{
    if(!Match || ReservedSeat || Match->bLobbyOpen || Match->Winner>=0) return;
    bool Seen[2]={};
    for(const auto& P:Players){
        if(auto* Card=P->Scorecard(); Card && (Card->Team==0 || Card->Team==1)) Seen[Card->Team]=true;
    }
    SignalPhase(Seen[0] && Seen[1]?"StartGame":"RosterLost");
}

void ASaltRunMode::PhaseEntered(const FArenaFlowState& Flow)
{
    auto* State=Board();
    State->ClearDrops();
    if(Flow.Phase!="Live"){
        for(auto& P:Players) if(auto* Salt=Cast<ASaltRunner>(P.Get())) Salt->Ammo.Cancel();
    }
    State->Site=-1;
    State->Progress=0;
    Hold=0;
    if(Flow.Phase=="RoundEnd"){
        if(Flow.Cause=="Timeout") AwardSide(1-State->Attacking);
        return;
    }
    if(Flow.Phase=="Lobby"){
        if(State->Rules.Goal==4) State->Rules.Goal=3;
        State->Round=1;
        State->Attacking=0;
        State->TeamScores=FIntPoint::ZeroValue;
        for(auto& P:Players){
            auto* Salt=CastChecked<ASaltRunner>(P.Get());
            Salt->Credits=4;
            Salt->bPlayedRound=false;
            ResetModeEffects(Salt,false);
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
            auto* Salt=CastChecked<ASaltRunner>(P.Get());
            Salt->bPlayedRound=false;
            if(Flow.Previous!="RoundEnd" || Salt->Health<=0) ResetModeEffects(Salt,false);
            Salt->GrenadeMask=7;
            Salt->GrenadeReadyAt=Salt->BlindedUntil=0;
            Salt->bUtilitySpent=false;
            Salt->bCarriedKit=Salt->Kit!=0;
            // Survivor guns carry over, while each new buy phase issues ammunition.
            Salt->Ammo.Equip(Salt->Kit);
            Salt->StowedStarter.Equip(0);
            if(Salt->bCarriedKit) Record(TEXT("salt.retained"),Salt,Salt->Kit);
            Record(TEXT("salt.credits"),Salt,Salt->Credits);
            ResetRunner(P);
            Salt->ForceNetUpdate();
        }
    }else if(Flow.Phase=="Live"){
        if(bDefusalRules) Defusal.ResetForRound(State->Attacking);
        for(auto& P:Players){
            ResetRunner(P);
            auto* Salt=CastChecked<ASaltRunner>(P.Get());
            const auto* Card=Salt->Scorecard();
            Salt->bPlayedRound=Card && !Card->IsOnlyASpectator() && FMath::IsWithinInclusive(Card->Team,0,1);
            if(bDefusalRules && Salt->bPlayedRound && Card->Team==State->Attacking && Defusal.CarrierId==INDEX_NONE){
                Defusal.AssignCarrier(Card->GetPlayerId(),Salt->GetActorLocation());
            }
        }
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
        // Eliminated players still earn their result. A new spectator never
        // inherits the departing participant's eligibility or payout.
        if(Salt->bPlayedRound){
            Salt->bPlayedRound=false;
            Salt->Credits=FMath::Min(10,Salt->Credits+(Won?4:2));
            Record(TEXT("salt.credits"),Salt,Salt->Credits);
        }
        if(Won && !Awarded){
            ScoreTeam(Salt);
            Awarded=true;
            // Extend only at the regulation tie. Each side attacks once
            // in overtime. Splitting those rounds makes the seventh final.
            if(Match->Rules.Goal==3 && Match->TeamScores==FIntPoint(2,2)){
                Match->Rules.Goal=4;
                Record(TEXT("salt.overtime"),Salt,4);
                Match->ForceNetUpdate();
            }else if(Match->Rules.Goal==4 && Match->TeamScores==FIntPoint(3,3)){
                Record(TEXT("salt.decider"),Salt,7);
            }
        }
    }
}

void ASaltRunMode::AdvanceMode(float Dt)
{
    auto* State=Board();
#if !UE_BUILD_SHIPPING
    // The follow fixture temporarily puts both humans on the same team.
    if(bInspectReloadFollow) return;
#endif
    if(bNetProof && FParse::Param(FCommandLine::Get(),TEXT("TeamHandoff")) && Dt<1.f) return;
    if(State->bLobbyOpen || State->Flow.Phase!="Live") return;
    if(bDefusalRules){
        int32 AliveAttackers=0, AliveDefenders=0;
        int32 DefuserCandidate=INDEX_NONE;
        FVector DefuserPos=FVector::ZeroVector;
        bool bHasDefuser=false;
        for(const auto& P:Players){
            if(!P || !P->Scorecard() || P->Health<=0) continue;
            const int32 Team=P->Scorecard()->Team;
            if(Team!=0 && Team!=1) continue;
            const int32 Id=P->Scorecard()->GetPlayerId();
            const FVector Loc=P->GetActorLocation();
            if(Team==State->Attacking){
                ++AliveAttackers;
                if(Defusal.Phase==ESaltCorePhase::Dropped)
                    Defusal.TryRecoverCore(Id,true,true,Loc);
                if(Defusal.CarrierId==Id){
                    int32 InSite=INDEX_NONE;
                    for(int32 S=0;S<2;++S){
                        if(FVector::Dist2D(Loc,Saltworks::Site(S))<=Saltworks::SiteRadius){ InSite=S; break; }
                    }
                    Defusal.StepPlant(Id,InSite,InSite!=INDEX_NONE,InSite!=INDEX_NONE,Loc,Dt);
                }
            }else{
                ++AliveDefenders;
                if(!bHasDefuser && (Defusal.Phase==ESaltCorePhase::Planted || Defusal.Phase==ESaltCorePhase::Defusing) &&
                   FVector::Dist2D(Loc,Defusal.CoreLocation)<=FSaltDefusalState::DefuseRadiusCm){
                    DefuserCandidate=Id;
                    DefuserPos=Loc;
                    bHasDefuser=true;
                }
            }
        }
        const ESaltDefusalOutcome Result=Defusal.StepRound(Dt,false,AliveAttackers,AliveDefenders,DefuserCandidate,bHasDefuser,DefuserPos,false);
        State->Site=Defusal.PlantedSite;
        State->Progress=Defusal.ProgressPercent();
        if(Result!=ESaltDefusalOutcome::None && Defusal.WinningTeam()!=INDEX_NONE){
            FinishSide(Defusal.WinningTeam());
        }
        return;
    }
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
    if(!Canvas || Canvas->SizeX<=0 || Canvas->SizeY<=0 || !Player || !Player->Scorecard() || Player->bMenu ||
       !State || (Player->bCleanView && State->Flow.Phase!="Buy") || State->bLobbyOpen || State->Winner>=0) return;
    if(State->bFromLobby && (Player->bFrontTravel || (ArenaPointer::Standings(PlayerOwner,Player->Bindings.Key(EKeys::Tab))))) return;
    const bool Attack=Player->Scorecard()->Team==State->Attacking;
    const auto Pack=ArenaCatalog::Profile(State);
    const auto Kits=ArenaCatalog::Rows(Pack);
    if(!Kits.IsValidIndex(Player->Kit)) return;
    const auto Hint=[](int32 Kit){
        const FString Prefix=Kit==SaltShop::Chime || Kit==SaltShop::Veil?
            FString(TEXT("V   /   ")):FString();
        return Prefix+SaltShop::Hint(Kit);
    };
    const bool Buying=State->Flow.Phase=="Buy";
    const bool Lobby=State->Flow.Phase=="Lobby";
    const SaltShop::FLayout Layout(Canvas->SizeX,Canvas->SizeY,Player->SettingsTimer>0,
        Player->bListingMissing || !State->Notice.IsEmpty(),Buying);
    const float Width=Layout.Width,Scale=Layout.Scale,Origin=Layout.Origin,Top=Layout.Top;
    const FLinearColor Ink(.008f,.018f,.03f,Player->bContrast?1.f:.96f);
    const FLinearColor Accent=Player->bContrast?FLinearColor::Yellow:FLinearColor(.16f,1,.73f);
    const FLinearColor Muted=Player->bContrast?FLinearColor::White:FLinearColor(.67f,.77f,.86f);
    const FLinearColor Alert=Player->bContrast?FLinearColor::Yellow:FLinearColor(1,.73f,.33f);
    auto Label=[&](const FString& Text,float X,float Y,float MaxWidth,float Size,FLinearColor Color){
        float W,H;
        GetTextSize(Text,W,H,FArenaUIStyle::CanvasFont(),1.f);
        const float Fit=FMath::Min3(Size,MaxWidth/FMath::Max(1.f,W),21.f/FMath::Max(1.f,H))*Scale;
        DrawText(Text,Color,Origin+X*Scale,Top+Y*Scale-H*Fit*.5f,FArenaUIStyle::CanvasFont(),Fit);
    };
    if(State->ReconnectUntil>0){
        const int32 Left=FMath::Max(0,FMath::CeilToInt(State->ReconnectUntil-State->GetServerWorldTimeSeconds()));
        DrawRect(Ink,Origin,Top,Width*Scale,62*Scale);
        Label(FString::Printf(TEXT("PAUSED     Waiting for reconnect     %ds"),Left),14,19,Width-28,1.19f,Alert);
        Label(TEXT("If time runs out, both players must ready up again."),14,45,Width-28,1.05f,Muted);
        return;
    }
    if(Buying && !SaltShop::Active(*Player)){
        DrawRect(Ink,Origin,Top,Width*Scale,40*Scale);
        Label(TEXT("SPECTATING     Only active players can buy."),14,20,Width-28,1.1f,Muted);
        return;
    }
    DrawRect(Ink,Origin,Top,Width*Scale,(Buying || Lobby?Layout.Header:62)*Scale);
    DrawRect(Accent,Origin,Top,Width*Scale,3.f*Scale);
    if(Lobby){
        Label(TEXT("LOBBY     Waiting for a player on each team"),14,20,Width-28,1.15f,FLinearColor::White);
    }else{
        const bool Ending=State->Flow.Phase=="RoundEnd";
        const bool Overtime=State->Rules.Goal==4;
        const bool Decider=Overtime && State->TeamScores==FIntPoint(3,3);
        const TCHAR* Phase=Buying?TEXT("BUY"):Ending?TEXT("END"):TEXT("LIVE");
        const FString Round=Overtime && State->Round>4
            ? (State->Round==7?FString(TEXT("FINAL")):FString::Printf(TEXT("OT%d"),State->Round-4))
            : FString::Printf(TEXT("R%d"),State->Round);
        Label(FString::Printf(TEXT("%s   %s   %02ds"),*Round,Phase,State->PhaseSecondsLeft()),
            14,20,158,1.17f,Accent);
        Label(Buying?(Attack?TEXT("ATTACK"):TEXT("DEFEND")):Kits[Player->Kit].Name().ToString(),
            184,20,124,1.1f,FLinearColor::White);
        Label(FString::Printf(TEXT("%d CR"),Player->Credits),Width-264,20,78,1.18f,FLinearColor::White);
        Label(FString::Printf(TEXT("ARMOR   %d / %d"),Player->Armor,SaltShop::ArmorCapacity),
            Width-172,20,158,1.1f,Player->Armor?Accent:Muted);
        if(!Buying){
            const FString Task=Ending?(Decider?TEXT("3-3   /   Next round wins"):
                Overtime?TEXT("Overtime   /   First to 4"):TEXT("Switching sides")):
                Player->Health<=0?TEXT("Spectating"):Attack?TEXT("Hold A or B for 5 seconds"):TEXT("Defend A and B");
            Label(Task,14,46,385,1.08f,Muted);
            if(State->Flow.Phase=="Live"){
                const TCHAR* Site=State->Site==0?TEXT("A"):State->Site==1?TEXT("B"):TEXT("A / B");
                Label(FString::Printf(TEXT("%s     %d%%"),Site,State->Progress),Width-172,46,158,1.08f,Muted);
            }
        }else{
            const bool Narrow=Layout.Columns==3;
            const FString How=Decider?TEXT("Next round wins   /   Click or press a key"):
                Overtime?TEXT("First to 4   /   Click or press a key"):TEXT("Click a card or press its key");
            Label(How,Narrow?14:334,Narrow?48:20,Narrow?Width-28:416,1.08f,Muted);
        }
    }
    if(Buying){
        for(int32 Card=0;Card<=Kits.Num();++Card){
            const int32 I=SaltShop::ItemForCard(Card);
            const bool ArmorCard=I==INDEX_NONE;
            const bool Current=ArmorCard?Player->Armor>0:Player->Kit==I;
            int32 After=0;
            const TCHAR* Denied=ArmorCard?SaltShop::ArmorQuote(*Player,After):SaltShop::KitQuote(*Player,I,After);
            const float Left=Layout.Left(Card),Line=Layout.Line(Card);
            const bool Hover=Card==Player->HoveredCard;
            const FLinearColor Bar=Current?Accent:Denied?Muted:ArmorCard?Alert:Kits[I].Tint;
            const FVector2D Point=Layout.Corner(Card);
            const float W=Layout.CardW*Scale,H=Layout.CardH*Scale;
            if(Hover) DrawRect(Denied?Alert:Accent,Point.X-2*Scale,Point.Y-2*Scale,W+4*Scale,H+4*Scale);
            DrawRect(Ink,Point.X,Point.Y,W,H);
            DrawRect(Bar,Point.X,Point.Y,W,4*Scale);
            const FString Name=ArmorCard?TEXT("ARMOR +25"):Kits[I].Name().ToString();
            const int32 Cost=ArmorCard?SaltShop::ArmorCost:Kits[I].Cost;
            const FString Key=Player->Bindings.Key(SaltShop::CardKey(Card))==EKeys::LeftMouseButton?
                FString(TEXT("Click")):Player->SlotHint(Card);
            Label(FString::Printf(TEXT("%s    %s"),*Key,*Name),Left+10,21+Line,124,1.13f,FLinearColor::White);
            Label(FString::Printf(TEXT("%d CR"),Cost),Left+145,21+Line,48,1.f,Muted);
            Label(ArmorCard?TEXT("Protection"):Hint(I),Left+10,44+Line,180,1.f,Muted);
            const FString Detail=Current?
                (!ArmorCard && Player->bCarriedKit?TEXT("CARRIED   /   No resale"):TEXT("EQUIPPED")):
                Denied?FString(Denied):FString::Printf(TEXT("%d CR left"),After);
            Label(Detail,Left+10,68+Line,180,1.f,Current?Accent:Denied?Alert:Muted);
        }
    }
    const bool Utility=!Buying && !Lobby && State->Flow.Phase=="Live" && Player->Health>0 &&
        (Player->Kit==SaltShop::Chime || Player->Kit==SaltShop::Veil);
    const bool Live=State->Flow.Phase=="Live" && Player->Health>0;
    const FSaltDrop* Nearby=Live?State->Nearest(*Player):nullptr;
    const bool Controls=Live;
    if(Controls){
        DrawRect(Ink,Origin,Top+64*Scale,Width*Scale,29*Scale);
        if(Utility) Label(Player->bUtilitySpent?TEXT("Utility used"):Hint(Player->Kit),14,78,216,1.04f,Accent);
        else Label(Player->Bindings.Hint(EKeys::RightMouseButton)+(Player->WeaponFocus.Toggled?
            TEXT("   Lower weapon"):TEXT("   Aim")),14,78,216,1.04f,Accent);
        if(Player->Kit) Label(Player->Bindings.Hint(EKeys::G)+TEXT("   Drop"),242,78,90,1.04f,Muted);
        if(Nearby && Kits.IsValidIndex(Nearby->Kit)){
            const FString Action=Player->Bindings.Hint(EKeys::E)+(Player->Kit?TEXT("   Swap for "):TEXT("   Collect "));
            Label(Action+Kits[Nearby->Kit].Name().ToString(),Width-244,78,230,1.04f,Accent);
        }
    }
    if(!Lobby && !Player->ShopNotice.IsEmpty() && Player->ShopNoticeUntil>GetWorld()->GetTimeSeconds()){
        const float Below=Buying?Layout.Below():Controls?97.f:68.f;
        DrawRect(Ink,Origin,Top+Below*Scale,Width*Scale,32*Scale);
        Label(Player->ShopNotice,14,Below+16,Width-28,1.06f,Alert);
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
    const bool Armored=Frame>=13 && Frame<=21;
    if(Player.Kit!=(Wave?1:0) || Player.Credits!=(Armored?0:Wave?2:4) ||
       Player.Armor!=(Armored?SaltShop::ArmorCapacity:0)) return;
    const FString File=FPaths::ProjectDir()/TEXT("Saved/Lifecycle")/Run/FString::Printf(TEXT("Shop%02d.png"),Frame);
    FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(File),false,false);
    UE_LOG(LogTemp,Display,TEXT("SHOP frame=%d phase=%s left=%d kit=%d credits=%d armor=%d"),
        Frame,*State.Flow.Phase.ToString(),Left,Player.Kit,Player.Credits,Player.Armor);
    if(Frame==5) Player.ChooseKit(1);
    if(Frame==12) Player.BuyArmor();
    ++ShopFrame;
}
#endif

#if WITH_EDITOR
#include "SaltStockProof.inl"
#endif

bool ASaltRunMode::CheckTeamRules(AArenaRunner* A,AArenaRunner* B)
{
    auto* Buyer=CastChecked<ASaltRunner>(A);
    auto* Rival=CastChecked<ASaltRunner>(B);
    auto Fresh=[](const ASaltRunner* P){
        return P->Credits==4 && !P->Kit && !P->Armor && !P->bCarriedKit && P->Health==100;
    };
    if(Board()->Flow.Phase!="Buy" || Board()->Flow.Seconds!=20 || SignalPhase("Timeout")) return false;
    if(!Fresh(Buyer) || !Fresh(Rival)) return false;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("SaltStock")) && !VerifyStock(Buyer,Rival)) return false;
#endif
    Buyer->BuyArmor();
    Buyer->BuyArmor();
    if(Buyer->Armor!=25 || Buyer->Credits!=2 || Buyer->AbsorbArmor(8)!=8 || Buyer->Armor!=25) return false;
    Buyer->ChooseKit(1);
    Buyer->ChooseKit(2);
    Buyer->ChooseKit(-1);
    Buyer->ChooseKit(9);
    if(Buyer->Kit!=1 || Buyer->Credits || Buyer->Armor!=25) return false;
    if(!SignalPhase("RosterLost") || !Fresh(Buyer) || !Fresh(Rival)) return false;
    Buyer->BuyArmor();
    if(!Fresh(Buyer) || !SignalPhase("StartGame")) return false;
    Buyer->ChooseKit(1);
    Buyer->ChooseKit(2);
    Buyer->ChooseKit(2);
    Buyer->BuyArmor();
    const bool Enabled=(Match->Rules.Switches&FArenaRules::Penetration)!=0;
    if(Buyer->Credits || Buyer->Armor || Buyer->Kit!=2 || AllowContact(A) || CanCross(A)!=Enabled || CanCross(B)) return false;
    AdvanceLifecycle(Board()->Flow.Deadline);
    Buyer->ChooseKit(0);
    Rival->BuyArmor();
    if(Buyer->Kit!=2 || !AllowContact(A) || !Fresh(Rival)) return false;
    if(!Match->Window || PlayerContact(A,false)!=115 || PlayerContact(A,true)!=0 || PlayerContact(B,false)!=28) return false;
    const auto Saved=Match->Rules.Switches;
    auto PaneCheck=[&](AArenaRunner* From,AArenaRunner* Target,int32 Mask,int32 Expected){
        const auto Center=Match->Window->PaneCenter;
        Match->Rules.Switches=Mask;
        Match->PaneBroken=false;
        Match->OnPane();
        // Keep the pane fixture separate from the later elimination payout.
        // A 125 HP target also exposes the entire 115 damage through glass.
        Target->Health=125;
#if !UE_BUILD_SHIPPING
        // The scripted pane shot runs on the same tick as the Live spawn.
        // Model expired spawn protection on this synthetic target only.
        if(bNetProof && Match->bFromLobby) Target->Grace=0.f;
#endif
        From->SetActorLocation(Center+FVector(0,-145,-14));
        Target->SetActorLocation(Center+FVector(0,145,-14));
        From->GetController()->SetControlRotation(FRotator(-14,90,0));
        Pulse(From,false);
        return Match->PaneBroken && Target->Health==Expected;
    };
    if(!PaneCheck(B,A,8,125) || !PaneCheck(A,B,0,125) || !PaneCheck(A,B,8,10)) return false;
    Match->Rules.Switches=Saved;
    UE_LOG(LogTemp,Display,TEXT("SESSION salt pane verified"));
    // Start a clean match after the pane check. Bring a partially consumed
    // pool through the objective win, with both players still alive.
    if(!SignalPhase("RosterLost") || !Fresh(Buyer) || !Fresh(Rival) || !SignalPhase("StartGame")) return false;
    Buyer->ChooseKit(1);
    Buyer->BuyArmor();
    Rival->ChooseKit(2);
    AdvanceLifecycle(Board()->Flow.Deadline);
    HurtPlayer(A,10,B);
    if(Buyer->Armor!=15 || Buyer->Health!=100 || Buyer->Credits || Buyer->Kit!=1) return false;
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
    if(Board()->Attacking!=1 || Board()->Round!=2 || Buyer->Kit!=1 || !Buyer->bCarriedKit ||
       Buyer->Credits!=4 || Buyer->Armor!=15 || Rival->Kit!=2 || !Rival->bCarriedKit || Rival->Credits!=2) return false;
    Buyer->BuyArmor();
    Buyer->ChooseKit(0);
    Buyer->ChooseKit(1);
    if(Buyer->Kit!=1 || Buyer->Credits!=4 || Buyer->Armor!=15 || !Buyer->bCarriedKit) return false;
    Buyer->ChooseKit(2);
    if(Buyer->Credits || Buyer->Kit!=2 || Buyer->bCarriedKit) return false;
    Buyer->ChooseKit(1);
    if(Buyer->Credits!=2 || Buyer->Kit!=1) return false;
    Buyer->ChooseKit(0);
    if(Buyer->Credits!=4 || Buyer->Kit || Buyer->Armor!=15) return false;
    Rival->BuyArmor();
    Rival->ChooseKit(0);
    if(Rival->Credits || Rival->Kit!=2 || Rival->Armor!=25) return false;
    AdvanceLifecycle(Board()->Flow.Deadline);
    HurtPlayer(B,40,A);
    if(Rival->Health!=85 || Rival->Armor || Rival->Kit!=2 || Buyer->Armor!=15) return false;
    HurtPlayer(B,120,A);
    if(Rival->Health || Rival->Armor || Rival->Kit || Rival->bCarriedKit) return false;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("SaltStock")) &&
       (Board()->Drops.Num()!=1 || Board()->Drops[0].Kit!=2)) return false;
#endif
    const int32 BeforeLoss=Rival->Credits;
    AdvanceMode(.1f);
    if(BeforeLoss!=0 || Rival->Credits!=2 || !Board()->Drops.IsEmpty()) return false;
    UE_LOG(LogTemp,Display,TEXT("SESSION salt eliminated participant credits=0->2"));
    UE_LOG(LogTemp,Display,TEXT("SESSION salt economy verified carry=15 duplicate=0 lobby=reset elimination=cleared"));
    return Match->Winner==0 && Match->TeamScores.X==2 && !AllowRespawn() && !SignalPhase("StartGame");
}

void ASaltRunMode::JoinNormally(APlayerController* PC)
{
    Super::AddRunner(PC);
    if(Match && PC && (Board()->Flow.Phase=="Live" || Board()->Flow.Phase=="RoundEnd" || Match->Winner>=0)){
        // Joining mid-round grants no extra life. Watch the team until the next buy phase.
        if(auto* P=Cast<ASaltRunner>(PC->GetPawn())){
            // AddRunner may have advanced a pending Buy deadline during this join.
            P->bPlayedRound=false;
            P->Health=0;
            P->SetOutCollision(true);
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
        if(Out->Credits!=2 || PlayerContact(Out,false)!=36) UE_LOG(LogTemp,Error,TEXT("SESSION salt wave kit"));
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
        if(Board()->Flow.Phase!="RoundEnd" || Late->Credits!=4)
            UE_LOG(LogTemp,Error,TEXT("SESSION salt spectator received a payout"));
        AdvanceLifecycle(Board()->Flow.Deadline);
        if(Board()->Flow.Phase!="Buy" || Late->Credits!=4)
            UE_LOG(LogTemp,Error,TEXT("SESSION salt replacement opening balance"));
        Match->Notice=TEXT("salt-resume");
        ProofPhase=4;
    }else if(ProofPhase==4 && Players.Num()==3 && Players[2]->bProofAck){
        AdvanceLifecycle(Board()->Flow.Deadline);
        AdvanceLifecycle(Board()->Flow.Deadline);
        const auto* Late=CastChecked<ASaltRunner>(Players[2].Get());
        if(Board()->Flow.Phase!="RoundEnd" || Late->Credits!=8){
            UE_LOG(LogTemp,Error,TEXT("SESSION salt replacement first earned round"));
        }else{
            UE_LOG(LogTemp,Display,TEXT("SESSION salt spectator credits=4 first earned balance=8"));
        }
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

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaltPrecisionIdentityTest,
    "ModArena.Salt.PrecisionIdentity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FSaltPrecisionIdentityTest::RunTest(const FString&)
{
    // Verify SaltPrism precision rifle stats in the SaltRun catalog.
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* SaltState=World->SpawnActor<ASaltRunState>();
    SaltState->Playlist = TEXT("SALTRUN");

    const auto& Spark = ArenaCatalog::View(SaltState, 0, 0);
    const auto& Wave  = ArenaCatalog::View(SaltState, 0, 1);
    const auto& Prism = ArenaCatalog::View(SaltState, 0, 2);
    const auto& Chime = ArenaCatalog::View(SaltState, 0, SaltShop::Chime);
    const auto& Veil  = ArenaCatalog::View(SaltState, 0, SaltShop::Veil);

    TestEqual(TEXT("SaltPrism costs 4 credits"), int32(Prism.Cost), 4);
    TestEqual(TEXT("SaltPrism primary damage is 115"), int32(Prism.Primary), 115);
    TestEqual(TEXT("SaltPrism secondary damage is 0 (no hidden damage path)"), int32(Prism.Secondary), 0);
    TestEqual(TEXT("SaltPrism bolt-action cooldown is 1150 ms"), int32(Prism.DelayMS), 1150);
    TestTrue(TEXT("SaltPrism penetrates designated glass"), Prism.Cross);
    TestTrue(TEXT("SaltPrism primary outdamages Wave assault (36) and Spark (28)"),
        Prism.Primary > Wave.Primary && Wave.Primary > Spark.Primary);

    // Verify bare vs 25-armor lethality math.
    const int32 PrismDmg = int32(Prism.Primary);
    const int32 BareRemaining = FMath::Max(0, 100 - PrismDmg);
    const int32 ArmoredAbsorb = FMath::Min(PrismDmg, 25);
    const int32 ArmoredRemaining = FMath::Max(0, 100 - (PrismDmg - ArmoredAbsorb));
    TestEqual(TEXT("Bare target eliminated in 1 precision shot"), BareRemaining, 0);
    TestEqual(TEXT("25-armor target survives with 10 HP and 0 armor"), ArmoredRemaining, 10);

    // Verify ADS mode is Sights (RMB toggles sights, spends nothing) and only Chime/Veil have V utility.
    TestEqual(TEXT("SaltRun aim mode is Sights"), ArenaAim::Mode(SaltState), ArenaAim::EMode::Sights);
    TestEqual(TEXT("Chime secondary is utility-only (0 weapon damage)"), int32(Chime.Secondary), 0);
    TestEqual(TEXT("Veil secondary is utility-only (0 weapon damage)"), int32(Veil.Secondary), 0);

    // Verify PlayerContact rejects Heavy=true on SaltRun mode (zero hidden damage path).
    ASaltRunMode* Mode = World->SpawnActor<ASaltRunMode>();
    Mode->Match = SaltState;
    ASaltRunner* Runner = World->SpawnActor<ASaltRunner>();
    Runner->Kit = 2; // SaltPrism
    using namespace SaltBallistics;
    TestEqual(TEXT("Spark head hit"),Damage(0,28,true,1),60);
    TestEqual(TEXT("Wave head hit"),Damage(1,36,true,1),108);
    TestEqual(TEXT("Veil head hit"),Damage(8,34,true,1),85);
    TestTrue(TEXT("Rear strike"),RearStrike(FVector::ForwardVector,FVector::ForwardVector));
    TestFalse(TEXT("Side strike"),RearStrike(FVector::ForwardVector,FVector::RightVector));
    TestEqual(TEXT("Knife bonus"),Damage(7,55,true,1),110);
    ArenaAim::FFocus Focus;
    TestEqual(TEXT("Sniper scope"),Focus.Step(ArenaAim::EMode::Sights,2,true,true,.2f,90,true),24.f);
    TestEqual(TEXT("Marksman scope"),Focus.Step(ArenaAim::EMode::Sights,4,true,true,.2f,90,true),42.f);
    FBox Cone(ForceInit);
    for(int32 I=0;I<SaltShop::FanCount;++I) Cone+=Pellet(FVector::ForwardVector,I);
    TestTrue(TEXT("Buckshot spans both axes"),Cone.GetSize().Y>.1 && Cone.GetSize().Z>.1);
    TestEqual(TEXT("Eight pellets"),SaltShop::FanCount,8);
    const FVector Start(0,0,400), End(900,0,400);
    auto* Screen=SaltState->Panel(FVector(200,0,400),FVector(160,400,400),FLinearColor::White,0,true);
    auto* Solid=SaltState->Panel(FVector(450,0,400),FVector(20,400,400),FLinearColor::White,0,true);
    auto CheckPath=[&](FVector To,int32 Depth,bool Through){
        FHitResult Hit;
        World->LineTraceSingleByChannel(Hit,Start,To,ECC_Visibility);
        if(!TestTrue(TEXT("First contact"),Hit.GetComponent()==Screen)) return;
        const float Scale=SaltBallistics::PassCover(World,Runner,Start,To,Depth,Hit);
        TestTrue(TEXT("Only cross one tagged screen"),Hit.GetComponent()==(Through?Solid:Screen));
        TestTrue(TEXT("Scale only after exit"),Through ? Scale>0 && Scale<1 : Scale==1);
    };
    CheckPath(End,225,false);
    Screen->ComponentTags.Add(CoverTag);
    CheckPath(End,0,false);
    CheckPath(End,150,false);
    CheckPath(End,165,true);
    CheckPath(FVector(900,400,400),165,false);
    CheckPath(FVector(200,0,400),225,false);
    TestEqual(TEXT("SaltRun PlayerContact primary == 115"), Mode->PlayerContact(Runner, false), 115);
    TestEqual(TEXT("SaltRun PlayerContact heavy == 0 (hidden path rejected)"), Mode->PlayerContact(Runner, true), 0);
    return true;
}
#endif
