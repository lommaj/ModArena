#include "ArenaMode.h"
#include "ArenaMechanismProof.h"
#if WITH_EDITOR
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "ArenaTeamBots.h"
#include "GoreLab.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "UObject/Package.h"

namespace ArenaHostToolsProof
{
enum class EStage { Lobby, Edit, Vote, Warmup, Live, Pause, Confirm, Travel, Finish, Done };

struct FJourney
{
    EStage Step=EStage::Lobby;
    TWeakObjectPtr<AArenaState> World;
    TWeakObjectPtr<AArenaRunner> Rival;
    FString SyncDir;
    FString Playlist=TEXT("DM");
    float Age=0;
    int32 Room=0;
    bool Release=false,Requested=false;

    void Go(EStage Next){Step=Next; Age=0; Requested=false;}
    bool GuestSaw(const TCHAR* Phase) const
    {
        return FPaths::FileExists(SyncDir/FString::Printf(TEXT("%s-%d.ok"),Phase,Room));
    }

#if WITH_DEV_AUTOMATION_TESTS
    // Start a runner-owned Vortex in the clear upper aisle. The test host
    // uses a short travel pause so the same moving component must exist at
    // departure and teardown. Use the real simulation and network snapshots.
    static FVector FlightStart(){return FVector(-1040,-137,471);}
    static constexpr uint8 FlightKind=5;
    uint32 FlightLife=0;
    TWeakObjectPtr<UStaticMeshComponent> FlightVisual;
    FDelegateHandle BeforeTravel,BeforeUnload;
    bool Flight=false,Launched=false,Moving=false,SeenAtTravel=false,SeenAtUnload=false;
    bool SawProtection=false;
    double FirstX=0,LastX=0;
    int32 Positions=0;

    bool ObserveFlight(AArenaState& S,bool Host)
    {
        const FVector Start=FlightStart();
        for(int32 I=0;I<S.OrbPositions.Num();++I){
            const auto& View=S.OrbPositions[I];
            const FVector At=View.Location;
            if(View.Kind!=FlightKind || View.Field || FMath::Abs(At.Y-Start.Y)>.2 || FMath::Abs(At.Z-Start.Z)>.2) continue;
            UStaticMeshComponent* Item=nullptr;
            if(Host){
                const auto* Mode=S.GetWorld()->GetAuthGameMode<AArenaMode>();
                const auto* Gear=Rival.IsValid()?Rival->FindComponentByClass<UArenaGear>():nullptr;
                if(!Mode || !Mode->CoreSim || !Gear || Gear->InventoryLife()!=FlightLife) return false;
                Item=FlightVisual.Get();
            }else if(S.RemoteOrbs.IsValidIndex(I)) Item=S.RemoteOrbs[I].Get();
            if(!Item || !Item->IsRegistered() || !Item->IsVisible() || Item->GetStaticMesh()!=S.Sphere.Get() ||
               Item->GetOwner()!=&S || !Item->GetComponentLocation().Equals(At,Host?150.:.25)) return false;
            if(!Host) FlightVisual=Item;
            if(Positions==0) FirstX=At.X;
            if(Positions==0 || At.X>LastX+1.){
                LastX=At.X;
                ++Positions;
            }
            if(!Moving && Positions>=2 && LastX-FirstX>10.){
                Moving=true;
                UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS flight room=2 host=%d positions=%d distance=%.1f"),Host,Positions,LastX-FirstX);
            }
            return Moving;
        }
        return false;
    }

    void WatchFlight(AArenaRunner& Me,bool Host)
    {
        // Catch client travel before the old net driver is disconnected.
        BeforeTravel=Me.GetGameInstance()->OnNotifyPreClientTravel().AddLambda(
            [this,Host](const FString&,ETravelType,bool){
                if(Room!=2 || !World.IsValid()) return;
                SeenAtTravel=ObserveFlight(*World.Get(),Host);
                UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS departing host=%d active=%d positions=%d"),Host,SeenAtTravel,Positions);
            });
        if(Host) BeforeUnload=FWorldDelegates::OnWorldBeginTearDown.AddLambda([this](UWorld* Old){
            if(Room!=2 || !World.IsValid() || World->GetWorld()!=Old) return;
            SeenAtUnload=ObserveFlight(*World.Get(),true);
            UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS unloading active=%d positions=%d distance=%.1f"),SeenAtUnload,Positions,LastX-FirstX);
        });
    }

    bool FlightRetired(AArenaRunner& Me,AArenaState& S)
    {
        auto* Mode=S.GetWorld()->GetAuthGameMode<AArenaMode>();
        return (!FlightVisual.IsValid() || !FlightVisual->IsRegistered()) &&
            S.OrbPositions.IsEmpty() && S.RemoteOrbs.IsEmpty() &&
            (!Mode || (Mode->Orbs.IsEmpty() && !Mode->CoreSim)) &&
            Me.DamageCue<=0 && Me.FragCue<=0 && Me.Health==100;
    }
#endif

    // The slots stay empty while the humans vote. Only the live host creates
    // runners. Verify the replicated hand against the public equipped slot.
    TArray<TWeakObjectPtr<UProceduralMeshComponent>> HeldItems;
    bool CheckRunners(AArenaState& S,int32 Slots,bool Live,int32 HostSide)
    {
        auto Blocked=[this](const TCHAR* Reason){Missing=Reason;return false;};
        const bool Teams=S.TeamGame();
        const int32 Count=Live?Slots:0;
        auto* Mode=S.GetWorld()->GetAuthGameMode<AArenaMode>();
        if(S.PlayerArray.Num()!=2+Count || (Mode && Mode->Players.Num()!=2+Count))
            return Blocked(TEXT("runner count"));
        if(!Count){
            if(Rival.IsValid()) return Blocked(TEXT("stale rival"));
            for(const auto& Item:HeldItems)
                if(Item.IsValid() && Item->IsRegistered()) return Blocked(TEXT("stale equipment"));
        }
        if(S.Flags.Num()!=(S.Playlist=="CTF"?2:0)) return Blocked(TEXT("flag count"));
        if(!Live){
            if(S.TeamScores!=FIntPoint::ZeroValue || S.Overtime) return Blocked(TEXT("stale team score"));
            for(const auto& Flag:S.Flags) if(!Flag.Home()) return Blocked(TEXT("stale flag"));
        }
        int32 Seen=0,Humans=0,Side[2]={0,0};
        for(TActorIterator<AArenaRunner> It(S.GetWorld());It;++It){
            auto* P=*It;
            auto* C=P->Scorecard();
            if(!C || !S.PlayerArray.Contains(C) || C->GetPawn()!=P || (Mode && !Mode->Players.Contains(P)))
                return Blocked(TEXT("untracked pawn"));
            if(Teams){
                if(C->Team<0 || C->Team>1) return Blocked(TEXT("unassigned team"));
                ++Side[C->Team];
            }else if(C->Team!=-1) return Blocked(TEXT("team in deathmatch"));
            if(!C->IsABot()){++Humans;continue;}
            const int32 Index=C->GetPlayerId()-10001;
            if(Index<0 || Index>=Count || (Seen&(1<<Index))) return Blocked(TEXT("bot identity"));
            Seen|=1<<Index;
            if(C->bRoomHost || C->bLobbyReady || C->IsOnlyASpectator()) return Blocked(TEXT("bot authority"));
            if(Teams){
                if(C->Team!=((HostSide+Index+1)%2)) return Blocked(TEXT("bot team"));
            }else{
                if((Mode && P->Slot!=ArenaTeams::HumanSlots(Slots)+Index) || !C->GetPlayerName().EndsWith(TEXT(" [AI]")))
                    return Blocked(TEXT("rival reservation"));
                Rival=P;
            }
            auto* Mesh=P->GetMesh();
            if(!Mesh || !Mesh->GetSkeletalMeshAsset() || Mesh->GetSkeletalMeshAsset()->GetName()!="SK_Rook" ||
               P->DressedTeam!=C->Team || P->DressedStyle!=Index || C->RookStyle!=Index) return Blocked(TEXT("Rook style"));
            const auto* Gear=P->FindComponentByClass<UArenaGear>();
            if(!Gear || !S.Rules.AllowsSlot(Gear->ConfirmedSlot())) return Blocked(TEXT("equipped slot"));
            const auto& Item=ArenaCatalog::Base[Gear->ConfirmedSlot()];
            TInlineComponentArray<UProceduralMeshComponent*> Parts(P);
            int32 Hands=0;
            for(auto* Part:Parts){
                if(Part->GetAttachParent()!=Mesh || Part->GetAttachSocketName()!="hand_r") continue;
                if(!Part->IsRegistered() || !Part->IsVisible() || !ArenaMechanismProof::Complete(Part) ||
                   !Part->ComponentHasTag(FName(*(FString(TEXT("ArenaForm."))+Item.Action))))
                    return Blocked(TEXT("held item"));
                int32 Shells=0;
                for(USceneComponent* Child:Part->GetAttachChildren()){
                    auto* Shell=Cast<UStaticMeshComponent>(Child);
                    if(!Shell || !Shell->ComponentHasTag(TEXT("ArenaCollector"))) continue;
                    if(!Shell->IsRegistered() || !Shell->IsVisible() || !Shell->GetStaticMesh() ||
                       Shell->GetStaticMesh()->GetOutermost()->GetName()!=Item.Collector) return Blocked(TEXT("equipped shell"));
                    ++Shells;
                }
                if(Shells!=1) return Blocked(TEXT("shell count"));
                ++Hands;
                HeldItems.AddUnique(TWeakObjectPtr<UProceduralMeshComponent>(Part));
            }
            if(Hands!=1) return Blocked(TEXT("hand count"));
        }
        if(Humans!=2 || Seen!=(1<<Count)-1) return Blocked(TEXT("missing runner"));
        if(Teams && (Side[0]!=1+Count/2 || Side[1]!=Side[0])) return Blocked(TEXT("team balance"));
        return true;
    }

    const TCHAR* Missing=TEXT("none");
    bool CheckBots(AArenaState& S,int32 Slots,bool Live,int32 HostSide)
    {
        auto Blocked=[this](const TCHAR* Reason){Missing=Reason;return false;};
        auto* Mode=S.GetWorld()->GetAuthGameMode<AArenaMode>();
        if(S.BotSlots!=Slots || S.bRunnerDeathmatch!=(Playlist=="DM")) return Blocked(TEXT("roster settings"));
        if(!S.Opponents.IsEmpty() || !S.BotCards.IsEmpty() || !S.Snapshot.IsEmpty() ||
           !S.RemoteBots.IsEmpty() || !S.Lives.IsEmpty() || (Mode && !Mode->Bots.IsEmpty()))
            return Blocked(TEXT("legacy bot state"));
        for(TActorIterator<AImpactRig> It(S.GetWorld());It;++It){
            if(*It!=S.Window.Get()) return Blocked(TEXT("unexpected impact rig"));
        }
        if((!Live || !Slots) && (!S.OrbPositions.IsEmpty() || !S.RemoteOrbs.IsEmpty()))
            return Blocked(TEXT("stale effects"));
        if(!CheckRunners(S,Slots,Live,HostSide)) return false;
        Missing=TEXT("none");
        return true;
    }

    void Tick(AArenaRunner& Me,AArenaState& S,float Dt)
    {
        if(Step==EStage::Done) return;
        const bool Host=Me.GetNetMode()==NM_ListenServer;
        auto* PC=Cast<APlayerController>(Me.GetController());
        if(!PC) return;
        auto Fail=[&](const TCHAR* Cause){
            UE_LOG(LogTemp,Error,TEXT("HOSTTOOLS failed cause=%s room=%d step=%d age=%.2f host=%d page=%d open=%d slots=%d cards=%d origins=%d remote=%d snapshots=%d"),
                Cause,Room,int32(Step),Age,Host,Me.FrontPage,S.bLobbyOpen,S.BotSlots,S.BotCards.Num(),
                S.Opponents.Num(),S.RemoteBots.Num(),S.Snapshot.Num());
            UE_LOG(LogTemp,Error,TEXT("HOSTTOOLS missing=%s players=%d focus=%d menu=%d warmup=%.2f elapsed=%.2f"),
                Missing,S.PlayerArray.Num(),Me.bFrontFocus,Me.bMenu,S.Warmup,S.Elapsed);
            for(const auto& Other:S.PlayerArray) if(auto* C=Cast<AArenaPlayer>(Other.Get()))
                UE_LOG(LogTemp,Error,TEXT("HOSTTOOLS player=%s id=%d host=%d ready=%d style=%d self=%d"),
                    *C->GetPlayerName(),C->GetPlayerId(),C->bRoomHost,C->bLobbyReady,C->RookStyle,C==Me.Scorecard());
            Step=EStage::Done;
            FPlatformMisc::RequestExit(false);
        };
        auto Escape=[PC](bool Down){
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::Escape,
                Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        if(World.Get()!=&S){
            if(Room && Step!=EStage::Travel) return Fail(TEXT("unexpected travel"));
            if(!Room && Host && !FParse::Value(FCommandLine::Get(),TEXT("HostToolsSync="),SyncDir))
                return Fail(TEXT("missing observer"));
            if(!Room) FParse::Value(FCommandLine::Get(),TEXT("HostToolsMode="),Playlist);
            ++Room; World=&S; Release=false;
#if WITH_DEV_AUTOMATION_TESTS
            if(Room==1) Flight=Playlist=="DM" && FParse::Param(FCommandLine::Get(),TEXT("HostToolsFlight"));
            if(Flight && Room==2) WatchFlight(Me,Host);
            if(Flight && Room==3){
                Me.GetGameInstance()->OnNotifyPreClientTravel().Remove(BeforeTravel);
                if(Host) FWorldDelegates::OnWorldBeginTearDown.Remove(BeforeUnload);
                if(!Moving || !SeenAtTravel || (Host && !SeenAtUnload)) return Fail(TEXT("flight missed travel"));
            }
#endif
            Go(EStage::Lobby);
        }
        if(Release){Escape(false); Release=false;}
        if((Age+=Dt)>35) return Fail(TEXT("timeout"));
#if WITH_DEV_AUTOMATION_TESTS
        if(Flight && Room==2 && !Host && Step==EStage::Travel) ObserveFlight(S,false);
        if(Flight && Room>=3 && !FlightRetired(Me,S)) return Fail(TEXT("stale flight after travel"));
#endif
        if(Step==EStage::Travel) return;
        if(Step==EStage::Finish){
            if(Age<(Host?1.5f:.5f)) return;
            UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS passed host=%d rooms=4 games=2"),Host);
            Step=EStage::Done;
            FPlatformMisc::RequestExit(false);
            return;
        }
        const int32 Edits=Playlist=="CTF"?4:Playlist=="TDM"?2:1;
        const int32 Count=Room==2 || Room==3 ? Edits : 0;
        if(S.Layout!=(Playlist=="CTF"?TEXT("Sunlock"):TEXT("PumpHouse")) || S.Playlist!=Playlist ||
           S.Rules.Title!="FOUNDRY" || S.bHumansOnly || !S.bFromLobby ||
           S.Rules.Goal!=10 || S.TimeLimit!=600 || S.FreeRun || S.Winner>=0) return Fail(TEXT("room settings"));
        int32 Humans=0;
        AArenaPlayer* Owner=nullptr;
        AArenaPlayer* Guest=nullptr;
        for(const auto& Other:S.PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Other.Get());
            if(!Card || Card->IsABot() || Card->IsOnlyASpectator()) continue;
            ++Humans;
            if(Card->bRoomHost && Card->GetPlayerName()=="Cobalt" && Card->RookStyle==1) Owner=Card;
            if(!Card->bRoomHost && Card->GetPlayerName()=="Juniper" && Card->RookStyle==2) Guest=Card;
        }
        if(Humans!=2 || !Owner || !Guest ||
           Owner->GetPlayerId()==Guest->GetPlayerId() || (S.TeamGame() &&
           (Owner->Team<0 || Owner->Team>1 || Guest->Team!=1-Owner->Team)) ||
           Me.Scorecard()!=(Host?Owner:Guest)){
            if(Step==EStage::Lobby) return;
            return Fail(TEXT("lost player"));
        }
        if(S.bLobbyOpen && (S.Elapsed!=0 || S.Flow.Serial || Owner->Frags || Owner->Deaths || Guest->Frags || Guest->Deaths))
            return Fail(TEXT("stale match"));
        switch(Step){
        case EStage::Lobby:
            if(!S.bLobbyOpen || Guest->bLobbyReady || Owner->bLobbyReady) return Fail(TEXT("stale votes"));
            if(!Me.bFrontFocus || Me.FrontPage!=4 || !CheckBots(S,Count,false,Owner->Team)) return;
            if(!Host){
                // The guest has no slot/apply rows. Calling those indices and
                // the underlying command must leave both local and server state alone.
                const int32 Before=Me.ChoiceBots;
                Me.FrontAction(6,1);
                Me.FrontAction(3,1);
                Me.ApplyRoomChanges();
                if(Me.ChoiceBots!=Before || Me.PendingRoomChanges() || Me.bFrontTravel || Me.RoomCheck.IsValid() ||
                   !S.bLobbyOpen || S.BotSlots!=Count) return Fail(TEXT("guest could edit room"));
                UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS guest edit refused room=%d"),Room);
            }
#if WITH_DEV_AUTOMATION_TESTS
            if(Flight && Room>=3) UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS retired room=%d host=%d"),Room,Host);
#endif
            UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS room=%d host=%d owner=%d guest=%d bots=%d clean"),
                Room,Host,Owner->GetPlayerId(),Guest->GetPlayerId(),Count);
            Go(Room==1 || Room==3?EStage::Edit:EStage::Vote);
            break;
        case EStage::Edit:
            if(!Host){Go(EStage::Travel);return;}
            if(!GuestSaw(TEXT("room")) || Age<.3f) return;
            for(int32 I=0;I<Edits;++I){
                Me.FrontAction(6,Room==1?1:-1);
                if(Me.ChoiceBots!=(Room==1?I+1:Edits-I-1)) return Fail(TEXT("slot selector"));
            }
            if(!Me.PendingRoomChanges() || !S.bLobbyOpen || !CheckBots(S,Count,false,Owner->Team))
                return Fail(TEXT("slot edit was not pending"));
            Me.FrontAction(3,1);
            if(!Me.bFrontTravel) return Fail(TEXT("apply"));
            UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS applied room=%d from=%d to=%d"),Room,Count,Edits-Count);
            Go(EStage::Travel);
            break;
        case EStage::Vote:
            if(!S.bLobbyOpen){
                if(!Requested || !Guest->bLobbyReady || S.Warmup<2.3f || S.Warmup>3.01f)
                    return Fail(TEXT("readiness bypass"));
                if(!CheckBots(S,Count,false,Owner->Team)) return Fail(TEXT("bots before start"));
                UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS countdown room=%d host=%d seconds=%.2f"),Room,Host,S.Warmup);
                Go(EStage::Warmup);
                return;
            }
            if(!Host && !Requested && Age>.3f){
                Me.FrontAction(0,1);
                Requested=true;
                UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS vote room=%d"),Room);
            }else if(Host && !Requested && Guest->bLobbyReady && GuestSaw(TEXT("room"))){
                Me.FrontAction(0,1);
                if(S.bLobbyOpen) return Fail(TEXT("start blocked"));
                Requested=true;
            }
            break;
        case EStage::Warmup:
            if(S.bLobbyOpen) return Fail(TEXT("countdown aborted"));
#if WITH_DEV_AUTOMATION_TESTS
            if(Flight && S.Warmup<=0 && S.Elapsed>0 && S.Elapsed<1.f){
                auto* Remote=Cast<AArenaRunner>((Host?Guest:Owner)->GetPawn());
                bool ProtectedBot=Count==0;
                for(const auto& Entry:S.PlayerArray){
                    const auto* Card=Cast<AArenaPlayer>(Entry.Get());
                    const auto* Pawn=Card && Card->IsABot()?Cast<AArenaRunner>(Card->GetPawn()):nullptr;
                    if(Pawn && Pawn->ProtectionTenths && Card->GetPlayerId()==10001) ProtectedBot=true;
                }
                if(Me.ProtectionTenths && Remote && Remote->ProtectionTenths && ProtectedBot) SawProtection=true;
            }
#endif
            if(S.Warmup>0 || S.Elapsed<.65f || !CheckBots(S,Count,true,Owner->Team)) return;
#if WITH_DEV_AUTOMATION_TESTS
            if(Flight){
                if(!SawProtection) return Fail(TEXT("missing replicated spawn protection"));
                if(S.Elapsed<1.2f) return;
                auto* Remote=Cast<AArenaRunner>((Host?Guest:Owner)->GetPawn());
                if(!Remote || Me.ProtectionTenths || Remote->ProtectionTenths ||
                   (Room==2 && (!Rival.IsValid() || Rival->ProtectionTenths))) return Fail(TEXT("stale replicated protection"));
            }
            if(Flight && Room==4){
                if(S.Elapsed<5.2f) return;
                UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS no stale flight host=%d seconds=%.2f"),Host,S.Elapsed);
            }
            if(Flight){
                UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS protection cleared room=%d host=%d"),Room,Host);
                SawProtection=false;
            }
#endif
            if(Age<2.35f || Me.bFrontFocus || Me.bMenu) return Fail(TEXT("play input"));
            if(!Host){
                Me.ReopenHostedRoom();
                if(Me.bFrontTravel || S.bLobbyOpen) return Fail(TEXT("guest reopened room"));
                UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS guest reopen refused room=%d"),Room);
            }
            if(S.TeamGame()) UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS team room=%d host=%d mode=%s ownerSide=%d perSide=%d"),
                Room,Host,*Playlist,Owner->Team,1+Count/2);
            UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS live room=%d host=%d bots=%d cards=%d snapshots=%d hands=%d"),
                Room,Host,Count,S.BotCards.Num(),S.Snapshot.Num(),Count);
            Go(Host?EStage::Live:(Room==2?EStage::Travel:EStage::Finish));
            break;
        case EStage::Live:
            if(!GuestSaw(TEXT("live"))) return;
            if(Room==4){Go(EStage::Finish);return;}
            Escape(true); Release=true; Go(EStage::Pause);
            break;
        case EStage::Pause:
            if(!Me.bMenu || Me.FrontPage!=3 || Age<.2f) return;
            Me.FrontAction(2,1);
            if(Me.FrontPage!=8 || Me.bFrontTravel) return Fail(TEXT("missing confirmation"));
            UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS confirmation kept party live"));
            Go(EStage::Confirm);
            break;
        case EStage::Confirm:
            if(Age<.35f) return;
            if(!Me.bMenu || Me.FrontPage!=8 || S.bLobbyOpen) return Fail(TEXT("confirmation lost"));
#if WITH_DEV_AUTOMATION_TESTS
            if(Flight){
                if(!Launched){
                    auto* Mode=S.GetWorld()->GetAuthGameMode<AArenaMode>();
                    auto* Bot=Rival.Get();
                    auto* Gear=Bot?Bot->FindComponentByClass<UArenaGear>():nullptr;
                    if(!Mode || !Gear || Bot->Health<=0 || !Mode->Players.Contains(Bot) ||
                       !S.Rules.AllowsSlot(FlightKind)) return Fail(TEXT("missing rival"));
                    FlightLife=Gear->InventoryLife();
                    if(!Mode->PlayCore(Bot,FlightKind,false,FlightStart(),FVector::ForwardVector))
                        return Fail(TEXT("missing Vortex"));
                    TInlineComponentArray<UStaticMeshComponent*> Models(&S);
                    for(auto* Model:Models){
                        if(Model->GetStaticMesh()!=S.Sphere.Get() ||
                           !Model->GetComponentLocation().Equals(FlightStart(),.1)) continue;
                        if(FlightVisual.IsValid()) return Fail(TEXT("duplicate effect"));
                        FlightVisual=Model;
                    }
                    if(!FlightVisual.IsValid()) return Fail(TEXT("missing flight visual"));
                    Launched=true;
                }
                // The guest observer must see at least two different positions
                // on a registered component before we permit the normal travel.
                if(!ObserveFlight(S,true) || !GuestSaw(TEXT("flight"))) return;
            }
#endif
            Me.FrontAction(1,1);
            if(!Me.bFrontTravel) return Fail(TEXT("return refused"));
            UE_LOG(LogTemp,Display,TEXT("HOSTTOOLS confirmed return"));
            Go(EStage::Travel);
            break;
        default: break;
        }
    }
};
}

void AArenaRunner::CheckHostTools(float Dt,AArenaState* S)
{
    if(!S || !S->Ready || !Scorecard() || !IsLocallyControlled() || GetNetMode()==NM_Standalone) return;
    static ArenaHostToolsProof::FJourney Journey;
    Journey.Tick(*this,*S,Dt);
}
#endif
