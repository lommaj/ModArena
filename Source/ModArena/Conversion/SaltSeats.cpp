#include "SaltRun.h"
#include "SaltContinuity.h"
#include "../ArenaInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameSession.h"

class FSaltClientIdentity
{
public:
    SaltContinuity::FKeyPair Key;
};

// Only a two-seat room without bots can hold the whole series. Larger
// rooms continue playing with their existing spectator/replacement rules.
struct FSaltReservation
{
    TArray<uint8> Key;
    double Start=0;
    int32 OriginalId=INDEX_NONE,Team=0,Frags=0,Deaths=0,Health=0,Credits=0,Armor=0,Kit=0;
    int32 PrimaryKit=INDEX_NONE,SidearmKit=0,PrimaryPaidThisRound=0,SidearmPaidThisRound=0;
    uint8 ActiveSlot=1,PreviousSlot=1;
    bool bHasHelmet=false,bHasDefuseKit=false;
    FString RoundLedger;
    TArray<FString> LedgerEntries;
    uint8 GrenadeMask=0;
    bool Carried=false,Spent=false,Played=false;
    FSaltAmmo Ammo,StowedStarter,PrimaryAmmo,SidearmAmmo;
    float Grace=0,Cooldown=-1;
    FVector Location,Velocity,OtherVelocity;
    FRotator Facing;
    EMovementMode Movement=MOVE_Walking,OtherMovement=MOVE_Walking;
    TWeakObjectPtr<ASaltRunner> Waiting;
};

void ASaltSeatController::ClientChallenge_Implementation(FGuid Room,FGuid Nonce)
{
    auto* Instance=GetGameInstance<UArenaInstance>();
    if(!Instance || !Room.IsValid() || !Nonce.IsValid()) return;
    if(!Instance->SaltSeat) Instance->SaltSeat=MakeShared<FSaltClientIdentity>();
    auto& Key=Instance->SaltSeat->Key;
    TArray<uint8> Public,Proof;
    if(!Key.IsValidFor(Room)) Key.Generate(Room);
    if(Key.GetPublicKey(Public) && Key.Sign(Room,Nonce,Proof)) ServerProof(Public,Proof);
}

void ASaltSeatController::ServerProof_Implementation(const TArray<uint8>& Key,const TArray<uint8>& Signature)
{
    if(auto* Mode=GetWorld()->GetAuthGameMode<ASaltRunMode>(); Mode && Challenge.IsValid())
        Mode->Admit(this,Key,Signature);
}

void ASaltSeatController::ClientWasKicked_Implementation(const FText& Reason)
{
    Super::ClientWasKicked_Implementation(Reason);
    const FString Why=Reason.ToString();
    const bool Held=Why==TEXT("Seat reserved for the returning player.");
    if(Held || Why==TEXT("Seat check failed. Rejoin the room.")){
        UE_LOG(LogTemp,Display,TEXT("SALT seat notice reason=%s"),Held?TEXT("reserved"):TEXT("proof"));
        if(auto* Instance=GetGameInstance<UArenaInstance>()) Instance->SaltSeatRefused(Held);
    }
}

void ASaltSeatController::PawnLeavingGame()
{
    // The engine may unpossess and destroy the pawn before Logout.
    if(auto* Mode=GetWorld()->GetAuthGameMode<ASaltRunMode>()) Mode->Reserve(this);
    Super::PawnLeavingGame();
}

bool ASaltRunMode::UsesReservedSeats() const
{
    int32 Limit=0;
    return Match && Match->bFromLobby && Match->bHumansOnly && GetNetMode()==NM_DedicatedServer &&
        FParse::Value(FCommandLine::Get(),TEXT("ArenaMaxPlayers="),Limit) && Limit==2 && !bNetProof;
}

void ASaltRunMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& ID,FString& ErrorMessage)
{
    Super::PreLogin(Options,Address,ID,ErrorMessage);
    // The engine can select a different controller class for spectators.
    // This queue admits two playing clients. No spectator owns a seat.
    if(!UsesReservedSeats()) return;
    if(ErrorMessage==TEXT("Server full.")) ErrorMessage=TEXT("Arena full. Choose another host or wait for a free slot.");
    if(ErrorMessage.IsEmpty() && Options.Contains(TEXT("SpectatorOnly=1")))
        ErrorMessage=TEXT("Modern Strike requires a player seat.");
}

void ASaltRunMode::AddRunner(APlayerController* PC)
{
    if(!PC || PC->GetPawn()) return;
    if(!UsesReservedSeats()) return JoinNormally(PC);
    auto* Seat=Cast<ASaltSeatController>(PC);
    const auto* Card=PC->GetPlayerState<AArenaPlayer>();
    if(!Seat || !Card || Card->IsOnlyASpectator()){
        if(!GameSession || !GameSession->KickPlayer(PC,FText::FromString(TEXT("Modern Strike requires a player seat.")))) PC->Destroy();
        return;
    }
    if(Seat->Challenge.IsValid()) return;
    if((!RoomId.IsValid() && !SaltContinuity::NewChallenge(RoomId)) ||
       !SaltContinuity::NewChallenge(Seat->Challenge)) return Decline(Seat,false);
    Seat->ChallengeUntil=Match->GetServerWorldTimeSeconds()+12.;
    Seat->ClientChallenge(RoomId,Seat->Challenge);
}

void ASaltRunMode::Decline(ASaltSeatController* PC,bool Reserved)
{
    PC->Challenge.Invalidate();
    UE_LOG(LogTemp,Display,TEXT("SALT seat rejected reason=%s"),Reserved?TEXT("reserved"):TEXT("proof"));
    const FText Why=FText::FromString(Reserved?TEXT("Seat reserved for the returning player."):TEXT("Seat check failed. Rejoin the room."));
    if(!GameSession || !GameSession->KickPlayer(PC,Why)) PC->Destroy();
}

void ASaltRunMode::Admit(ASaltSeatController* PC,const TArray<uint8>& Key,const TArray<uint8>& Signature)
{
    const FGuid Nonce=PC->Challenge;
    PC->Challenge.Invalidate();
    const double Now=Match->GetServerWorldTimeSeconds();
    const auto* Card=PC->GetPlayerState<AArenaPlayer>();
    if(!Card || Card->IsOnlyASpectator() || Players.Num()>=2 || PC->GetPawn() ||
       !Nonce.IsValid() || Now>=PC->ChallengeUntil || bRoomReloading ||
       Key.Num()!=SaltContinuity::PublicKeyBytes || Signature.Num()!=SaltContinuity::SignatureBytes)
        return Decline(PC,false);
    if(ReservedSeat && (Key!=ReservedSeat->Key || Now>=Board()->ReconnectUntil || !ReservedSeat->Waiting.IsValid()))
        return Decline(PC,true);
    for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
        auto* Other=Cast<ASaltSeatController>(It->Get());
        if(IsValid(Other) && Other!=PC && Other->Enrolled==Key) return Decline(PC,false);
    }
    const auto& Expected=ReservedSeat?ReservedSeat->Key:Key;
    if(!SaltContinuity::Verify(RoomId,Nonce,Expected,Signature)) return Decline(PC,false);
    PC->Enrolled=Key;
    // RestoreSeat runs before ordinary spawn logic and before the join event.
    if(ReservedSeat) Super::AddRunner(PC);
    else JoinNormally(PC);
    if(!PC->GetPawn() || ReservedSeat){
        PC->Enrolled.Reset();
        Decline(PC,false);
    }
}

int32 ASaltRunMode::RestoreSeat(AArenaRunner* Base)
{
    if(!ReservedSeat) return INDEX_NONE;
    auto* P=Cast<ASaltRunner>(Base);
    auto* PC=P?Cast<ASaltSeatController>(P->GetController()):nullptr;
    auto* Card=P?P->Scorecard():nullptr;
    if(!PC || !Card || PC->Enrolled!=ReservedSeat->Key) return INDEX_NONE;
    const auto& R=*ReservedSeat;
    const double Pause=Match->GetServerWorldTimeSeconds()-R.Start;
    ResumePhaseClock(Pause);
    Board()->ReconnectUntil=0;
    Card->Team=R.Team;
    Card->Frags=R.Frags;
    Card->Deaths=R.Deaths;
    Card->SetScore(R.Frags);
    Card->bLobbyReady=true;
    Card->FeedAfter=Match->LastAnnouncement;
    P->Health=R.Health;
    P->Armor=R.Armor;
    P->bHasHelmet=R.bHasHelmet;
    P->bHasDefuseKit=R.bHasDefuseKit;
    P->Credits=R.Credits;
    P->Kit=R.Kit;
    P->PrimaryKit=R.PrimaryKit;
    P->SidearmKit=R.SidearmKit;
    P->ActiveSlot=R.ActiveSlot;
    P->PreviousSlot=R.PreviousSlot;
    P->PrimaryPaidThisRound=R.PrimaryPaidThisRound;
    P->SidearmPaidThisRound=R.SidearmPaidThisRound;
    P->RoundLedger=R.RoundLedger;
    P->LedgerEntries=R.LedgerEntries;
    P->Ammo=R.Ammo;
    P->PrimaryAmmo=R.PrimaryAmmo;
    P->SidearmAmmo=R.SidearmAmmo;
    P->StowedStarter=R.StowedStarter;
    P->GrenadeMask=R.GrenadeMask;
    P->bUtilitySpent=R.Spent;
    P->bCarriedKit=R.Carried;
    P->bPlayedRound=R.Played;
    P->Grace=R.Grace;
    if(R.Cooldown>=0) P->LastAccepted=R.Cooldown+float(Pause);
    P->SetOutCollision(P->Health<=0);
    P->UpdateProtectionCue();
    P->SetActorLocation(R.Location,false,nullptr,ETeleportType::TeleportPhysics);
    PC->SetControlRotation(R.Facing);
    PC->ClientSetRotation(R.Facing,true);
    P->GetCharacterMovement()->SetMovementMode(R.Movement);
    P->GetCharacterMovement()->Velocity=R.Velocity;
    if(auto* Other=R.Waiting.Get()){
        Other->GetCharacterMovement()->SetMovementMode(R.OtherMovement);
        Other->GetCharacterMovement()->Velocity=R.OtherVelocity;
        if(Other->LastAccepted>=0) Other->LastAccepted+=float(Pause);
        Other->ForceNetUpdate();
    }
    const int32 OriginalId=R.OriginalId;
    ReservedSeat.Reset();
    Card->ForceNetUpdate();
    Match->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("SALT seat restored"));
    return OriginalId;
}

void ASaltRunMode::Reserve(ASaltSeatController* PC)
{
    if(!Match || PC->Enrolled.IsEmpty() || Match->bLobbyOpen || Match->Winner>=0 || bRoomReloading) return;
    auto* P=Cast<ASaltRunner>(PC->GetPawn());
    if(!P || !P->Scorecard()) return;
    if(ReservedSeat){
        if(ReservedSeat->Waiting.Get()==P) Board()->ReconnectUntil=Match->GetServerWorldTimeSeconds();
        return;
    }
    if(Players.Num()!=2 || !Players.Contains(P) || !Board()->Flow.Serial) return;
    auto* Other=Cast<ASaltRunner>(Players[0]==P?Players[1].Get():Players[0].Get());
    if(!IsValid(Other) || !Other->GetController()) return;
    const double Now=Match->GetServerWorldTimeSeconds();
    AdvanceLifecycle(Now);
    if(Match->Winner>=0 || Board()->Flow.Phase=="Lobby" || Board()->Flow.Phase=="Results") return;
    ReservedSeat=MakeShared<FSaltReservation>();
    auto& R=*ReservedSeat;
    R.Key=PC->Enrolled;
    R.OriginalId=P->Scorecard()->GetPlayerId();
    R.Start=Now;
    R.Team=P->Scorecard()->Team;
    R.Frags=P->Scorecard()->Frags;
    R.Deaths=P->Scorecard()->Deaths;
    R.Health=P->Health;
    R.Armor=P->Armor;
    R.bHasHelmet=P->bHasHelmet;
    R.bHasDefuseKit=P->bHasDefuseKit;
    R.Credits=P->Credits;
    R.Kit=P->Kit;
    R.PrimaryKit=P->PrimaryKit;
    R.SidearmKit=P->SidearmKit;
    R.ActiveSlot=P->ActiveSlot;
    R.PreviousSlot=P->PreviousSlot;
    R.PrimaryPaidThisRound=P->PrimaryPaidThisRound;
    R.SidearmPaidThisRound=P->SidearmPaidThisRound;
    R.RoundLedger=P->RoundLedger;
    R.LedgerEntries=P->LedgerEntries;
    R.Ammo=P->Ammo;
    R.Ammo.Cancel();
    R.PrimaryAmmo=P->PrimaryAmmo;
    R.PrimaryAmmo.Cancel();
    R.SidearmAmmo=P->SidearmAmmo;
    R.SidearmAmmo.Cancel();
    R.StowedStarter=P->StowedStarter;
    R.GrenadeMask=P->GrenadeMask;
    R.Spent=P->bUtilitySpent;
    R.Carried=P->bCarriedKit;
    R.Played=P->bPlayedRound;
    R.Grace=P->Grace;
    R.Cooldown=P->LastAccepted;
    R.Location=P->GetActorLocation();
    R.Facing=PC->GetControlRotation();
    R.Movement=P->GetCharacterMovement()->MovementMode;
    R.Velocity=P->GetVelocity();
    R.Waiting=Other;
    R.OtherVelocity=Other->GetVelocity();
    R.OtherMovement=Other->GetCharacterMovement()->MovementMode;
    Other->GetCharacterMovement()->DisableMovement();
    Other->ForceNetUpdate();
    Board()->ReconnectUntil=Now+25.;
    Match->ForceNetUpdate();
    UE_LOG(LogTemp,Display,TEXT("SALT seat reserved"));
}

void ASaltRunMode::Logout(AController* Exiting)
{
    if(bDefusalRules && Exiting && Exiting->GetPawn()){
        if(auto* P=Cast<ASaltRunner>(Exiting->GetPawn()); P && P->Scorecard()){
            if(Defusal.DropCore(P->Scorecard()->GetPlayerId(),P->GetActorLocation())){
                SyncDefusalNet();
            }
        }
    }
    if(auto* PC=Cast<ASaltSeatController>(Exiting)){
        // A rejected connection never joined the match. It has no scored
        // participant to remove and must not leave an unmatched stats row.
        if(RoomId.IsValid() && PC->Enrolled.IsEmpty() && !PC->GetPawn())
            return AGameModeBase::Logout(Exiting);
        Reserve(PC);
    }
    Super::Logout(Exiting);
}

bool ASaltRunMode::SuspendRound()
{
    return ReservedSeat.IsValid();
}

void ASaltRunMode::Tick(float Dt)
{
    if(Match && bDefusalRules && Board()->Flow.Phase=="Live" &&
       (Defusal.Phase==ESaltCorePhase::Planted || Defusal.Phase==ESaltCorePhase::Defusing)){
        const double MinDeadline=Match->GetServerWorldTimeSeconds()+double(Defusal.FuseRemaining)+2.0;
        if(Board()->Flow.Deadline<MinDeadline){
            ResumePhaseClock(MinDeadline-Board()->Flow.Deadline);
        }
    }
    if(Match && RoomId.IsValid() && !bRoomReloading){
        const double Now=Match->GetServerWorldTimeSeconds();
        TArray<ASaltSeatController*> Expired;
        for(auto It=GetWorld()->GetPlayerControllerIterator();It;++It){
            auto* PC=Cast<ASaltSeatController>(It->Get());
            if(IsValid(PC) && PC->Challenge.IsValid() && Now>=PC->ChallengeUntil) Expired.Add(PC);
        }
        for(auto* PC:Expired) Decline(PC,false);
        if(ReservedSeat && (Now>=Board()->ReconnectUntil || !ReservedSeat->Waiting.IsValid())){
            bRoomReloading=ReloadDedicatedRoom();
            if(bRoomReloading) UE_LOG(LogTemp,Display,TEXT("SALT seat expired"));
        }
    }
    Super::Tick(Dt);
}
