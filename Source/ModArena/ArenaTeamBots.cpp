#include "ArenaTeamBots.h"
#include "AI/ArenaNavSystem.h"
#include "ArenaGear.h"
#include "ArenaInstance.h"
#include "ArenaMode.h"
#include "FacingWorlds.h"
#include "Fortress.h"
#include "Conversion/RelayMode.h"
#include "Conversion/SaltRun.h"
#include "Conversion/SaltShop.h"
#include "Conversion/SaltGrenades.h"
#include "Saltworks.h"
#include "SaltClassicMaps.h"
#include "TimerManager.h"
#include "LabRigProfile.h"
#include "ArenaAnimInstance.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void ArenaBotMotion::Update(USkeletalMeshComponent* Mesh,FVector Velocity,FVector Facing,float AimPitchDeg,bool bAirborne,
    ArenaCatalog::EForm Form,bool bCrouching,float FireFlash)
{
    if(!Mesh || !Mesh->GetSkeletalMeshAsset() || Mesh->IsSimulatingPhysics()) return;
    auto* Anim=Cast<UArenaLocomotionAnimInstance>(Mesh->GetAnimInstance());
    if(!Anim){
        Mesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
        Mesh->SetAnimInstanceClass(UArenaLocomotionAnimInstance::StaticClass());
        Mesh->InitAnim(true);
        Anim=Cast<UArenaLocomotionAnimInstance>(Mesh->GetAnimInstance());
    }
    if(Anim){
        Anim->SetMotionState(Velocity,Facing,AimPitchDeg,bAirborne);
        Anim->SetWeaponGrip(Form,bCrouching,FireFlash);
        return;
    }
    // Fallback to single-node playback only if AnimInstance creation is unavailable.
    const double Speed=Velocity.Size2D();
    const FVector Forward=Facing.GetSafeNormal2D();
    const double Along=Forward|Velocity;
    const double Across=(FVector::UpVector^Forward)|Velocity;
    const int32 Index=Speed<38?0:FMath::Abs(Across)>FMath::Abs(Along)?(Across>0?2:3):1;
    static TWeakObjectPtr<UAnimSequence> Clips[4];
    auto* Clip=Clips[Index].Get();
    if(!Clip){
        Clip=LoadObject<UAnimSequence>(nullptr,RelayRig::Clips[Index].Path);
        if(!Clip) return;
        Clips[Index]=Clip;
    }
    auto* Node=Mesh->GetSingleNodeInstance();
    if(!Node || Node->GetCurrentAsset()!=Clip) Mesh->PlayAnimation(Clip,true);
    const float Pace=Index?FArenaLocomotionAnimProxy::JogRate(Speed):1.f;
    Mesh->SetPlayRate(Index==1 && Along<0?-Pace:Pace);
}

void ArenaBotMotion::UpdateFace(USkeletalMeshComponent* Mesh,EArenaFaceLifeState LifeState,float GazeYawDeg,float GazePitchDeg,
    float HurtAlpha,uint32 AppearanceStyle,bool bResetForSpawn,int32 Seed)
{
    if(!Mesh || !Mesh->GetSkeletalMeshAsset() || Mesh->IsSimulatingPhysics()) return;
    if(auto* Anim=Cast<UArenaLocomotionAnimInstance>(Mesh->GetAnimInstance())){
        if(bResetForSpawn) Anim->ResetFacialForSpawn(Seed);
        Anim->SetFacialState(LifeState,GazeYawDeg,GazePitchDeg,HurtAlpha,AppearanceStyle);
    }
}

bool AArenaTeamController::Prepare(int32 Id,int32 Side,const FString& Name)
{
    if(!GetPlayerState<AArenaPlayer>()) InitPlayerState();
    auto* Card=GetPlayerState<AArenaPlayer>();
    if(!Card) return false;
    Card->SetPlayerId(Id);
    Card->SetIsABot(true);
    Card->SetPlayerName(Name);
    Card->Team=Side;
    return true;
}

namespace ArenaTeams
{
int32 SoloStart(int32 Slot,int32 Count,int32 Seed,int32 Round,bool Observer)
{
    const int32 First=Observer?0:1;
    if(Count<2 || Count>MaxBots || Slot<First || Slot>=First+Count) return Slot;
    // Map a multiplicative hash into the roster without advancing any bot's
    // timing stream. Keep the original 7919 benchmark as the zero rotation.
    const uint32 Mix=(uint32(Seed)-7919u)*2654435769u;
    const int32 Offset=int32((uint64(Mix)*uint64(Count))>>32);
    return First+(Slot-First+Offset+FMath::Max(Round,0)%Count)%Count;
}

int32 PhysicalSlot(const AArenaRunner& Pawn)
{
    const auto* Bot=Cast<AArenaTeamController>(Pawn.GetController());
    return Bot && Bot->SoloStartSlot!=INDEX_NONE?Bot->SoloStartSlot:Pawn.Slot;
}

bool SoloDeathmatch(const AArenaMode& Mode)
{
    const auto* S=Mode.Match.Get();
    const bool bBaseOrCircuit=(Mode.GetClass()==AArenaMode::StaticClass() || ArenaCatalog::IsCircuit(S));
    if(!S || Mode.GetNetMode()!=NM_Standalone || !bBaseOrCircuit ||
       !S->bFromLobby || S->bLobbyOpen || S->FreeRun || S->bHumansOnly ||
       (S->Playlist!="DM" && !S->DuelGame()) || S->Rules.Title=="SURGE") return false;
#if WITH_EDITOR
    // These specific fixtures inspect guide collision or inject old scorecards.
    static const bool LegacyFixture=FParse::Param(FCommandLine::Get(),TEXT("BotMatch")) ||
        FCString::Strifind(FCommandLine::Get(),TEXT("-DeadlineProof=")) ||
        FParse::Param(FCommandLine::Get(),TEXT("CueReview")) ||
        FParse::Param(FCommandLine::Get(),TEXT("BotSupplyProof")) ||
        FParse::Param(FCommandLine::Get(),TEXT("MatchClockProof"));
    if(LegacyFixture) return false;
#endif
    return true;
}

#if WITH_EDITOR
bool ActiveBenchmark(const AArenaMode& Mode)
{
    static const bool Requested=FParse::Param(FCommandLine::Get(),TEXT("ActiveBotMatch"));
    const auto* S=Mode.Match.Get();
    return Requested && S && Mode.GetNetMode()==NM_Standalone && Mode.GetClass()==AArenaMode::StaticClass() &&
        S->bFromLobby && !S->bLobbyOpen && !S->FreeRun && S->BotSlots==MaxBots &&
        (S->Playlist=="TDM" || SoloDeathmatch(Mode));
}
#endif

bool Hosted(const AArenaMode& Mode)
{
    const auto* State=Mode.Match.Get();
    const bool bBaseOrCircuit=(Mode.GetClass()==AArenaMode::StaticClass() || ArenaCatalog::IsCircuit(State));
    return State && (Mode.GetNetMode()==NM_ListenServer || Mode.GetNetMode()==NM_DedicatedServer) &&
        bBaseOrCircuit && State->bFromLobby && !State->FreeRun && !State->bHumansOnly &&
        (State->Playlist=="TDM" || State->CaptureGame() || State->ClanArenaGame() || State->DominationGame());
}

bool HostedDeathmatch(const AArenaMode& Mode)
{
    // Also true before ready-up. The host reserves seats and the client
    // chooses its presentation before a single rival has spawned.
    const auto* S=Mode.Match.Get();
    const bool bBaseOrCircuit=(Mode.GetClass()==AArenaMode::StaticClass() || ArenaCatalog::IsCircuit(S));
    return S && Mode.HasAuthority() &&
        (Mode.GetNetMode()==NM_ListenServer || Mode.GetNetMode()==NM_DedicatedServer) &&
        bBaseOrCircuit && S->bFromLobby && !S->FreeRun &&
        !S->bHumansOnly && (S->Playlist=="DM" || S->DuelGame()) && S->Rules.Title!="SURGE";
}

// In a tie, give the host an opponent before adding a teammate.
static int32 NextSide(FIntPoint Population,int32 HostSide)
{
    if(Population.X==Population.Y) return HostSide==1?0:1;
    return Population.X<Population.Y?0:1;
}

static FIntPoint CountSides(const AArenaMode& Mode)
{
    FIntPoint Population(0,0);
    for(const AArenaRunner* P:Mode.Players){
        const auto* Card=P->Scorecard();
        if(Card && (Card->Team==0 || Card->Team==1)) ++Population[Card->Team];
    }
    return Population;
}

struct FNode
{
    FVector Point=FVector::ZeroVector;
    TArray<int32> Neighbors;
};

// All points are floor positions. Authored exits, ramps and return paths join
// at their shared waypoints, including distinct floors at the same XY.
struct FNetwork
{
    TArray<FNode> Nodes;
    int32 Insert(const FVector& Point)
    {
        const int32 Index=Nodes.IndexOfByPredicate([&](const FNode& N){return N.Point.Equals(Point,1.);});
        if(Index!=INDEX_NONE) return Index;
        Nodes.AddDefaulted_GetRef().Point=Point;
        return Nodes.Num()-1;
    }

    void Connect(const TArray<FVector>& Line)
    {
        int32 Last=INDEX_NONE;
        for(const FVector& Point:Line){
            const int32 Next=Insert(Point);
            if(Last!=INDEX_NONE && Last!=Next){
                Nodes[Last].Neighbors.AddUnique(Next);
                Nodes[Next].Neighbors.AddUnique(Last);
            }
            Last=Next;
        }
    }

    void Build(const FFortressMap& Map)
    {
        for(const auto& Line:Map.Routes) Connect(Line);
        for(const auto& Line:Map.Links) Connect(Line);
        for(int Side=0;Side<2;++Side){
            for(const auto& Line:Map.Exits[Side]) Connect(Line);
            for(const auto& Line:Map.Returns[Side]) Connect(Line);
        }
    }

    int32 Nearest(const FVector& Point) const
    {
        double Best=DBL_MAX;
        int32 Id=INDEX_NONE;
        for(int32 I=0;I<Nodes.Num();++I){
            const double D=FVector::DistSquared(Nodes[I].Point,Point);
            if(D<Best){Best=D; Id=I;}
        }
        return Id;
    }

    void Plan(const FVector& From,const FVector& To,TArray<FVector>& Path) const
    {
        Path.Reset();
        if(Nodes.IsEmpty() || FVector::DistSquared(From,To)<330.*330.) return;
        const int32 Start=Nearest(From), End=Nearest(To);
        TArray<int32> Previous;
        TArray<double> Cost;
        TArray<int32> Open;
        Previous.Init(INDEX_NONE,Nodes.Num());
        Cost.Init(DBL_MAX,Nodes.Num());
        Cost[Start]=0;
        Open.Add(Start);
        while(!Open.IsEmpty()){
            int32 Best=0;
            for(int32 I=1;I<Open.Num();++I) if(Cost[Open[I]]<Cost[Open[Best]]) Best=I;
            const int32 At=Open[Best];
            Open.RemoveAtSwap(Best);
            if(At==End) break;
            for(const int32 Next:Nodes[At].Neighbors){
                const double Step=FVector::Distance(Nodes[At].Point,Nodes[Next].Point);
                if(Cost[At]+Step>=Cost[Next]) continue;
                Cost[Next]=Cost[At]+Step;
                Previous[Next]=At;
                Open.AddUnique(Next);
            }
        }
        if(Cost[End]==DBL_MAX) return;
        // Consume the shortest route as a stack from start to destination.
        for(int32 I=End;I!=INDEX_NONE;I=Previous[I]){
            const FVector& Point=Nodes[I].Point;
            // A spawn exit can overlap part of a route. When the next turn
            // already lies on this leg, avoid passing it and doubling back.
            while(Path.Num()>=2 && FMath::PointDistToSegmentSquared(Path.Last(1),Point,Path.Last())<1.f)
                Path.Pop(EAllowShrinking::No);
            Path.Add(Point);
        }
        // A moving flag can trigger another plan every 0.45 s. If the runner
        // is already on this first leg, keep going instead of repeatedly
        // walking back to the nearest node. Compare in 3D to preserve decks.
        if(Path.Num()>1 && FMath::PointDistToSegmentSquared(From,Path.Last(),Path.Last(1))<50.f*50.f)
            Path.Pop(EAllowShrinking::No);
    }
};

// Per-player streams keep one bot's visibility changes from advancing
// another bot's decisions. Both forms of deathmatch use these timings.
struct FTeamTiming
{
    FRandomStream Stream;
    void Start(int32 Seed,int32 Slot){ Stream.Initialize(Seed^(Slot*0x1f123bb5)); }
    float Scan(bool Hard){ return Hard?Stream.FRandRange(.068f,.089f):Stream.FRandRange(.10f,.13f); }
    float React(bool Hard){ return Hard?Stream.FRandRange(.17f,.23f):Stream.FRandRange(.26f,.34f); }
    float Followup(bool Hard){ return Hard?Stream.FRandRange(.35f,.40f):Stream.FRandRange(.41f,.48f); }
};

struct FMember
{
    TWeakObjectPtr<AArenaRunner> Pawn;
    int32 PatrolSide=0;
    int32 OpeningLane=INDEX_NONE;
    TArray<FVector> Path;
    FVector Destination=FVector::ZeroVector, Last=FVector::ZeroVector;
    bool Planned=false, Guard=false, Down=false;
    bool LeavingSpire=false;
    FArenaBotAim Aim;
    int32 Sortie=0;
    uint8 Duty=Relay::Courier;
    FArenaBotSupply Supply;
    FTeamTiming Timing;
    float Watch=0, Escape=0, NextShot=0, Scan=0, PlanDelay=0;
    float SupportRetryAt=0;
    int32 Recoveries=0;
#if WITH_EDITOR
    int32 LastRouteMask=-1, LastRecoveries=0;
    bool FirstSight=false;
#endif
    TWeakObjectPtr<AArenaRunner> Focus;
};

// Ask the same spawn gate as a human. A retained role needs no RPC on revival.
static void AssignRelayRole(ARelayRunner& P,uint8 Duty)
{
    P.SelectRole(Duty);
    UE_LOG(LogTemp,Display,TEXT("TEAMAI relay role id=%d team=%d warden=%d"),
        P.Scorecard()->GetPlayerId(),P.Scorecard()->Team,int32(P.RelayRole));
}

// Relay decides who can benefit. Only the normal perception cadence and
// the bot's current flag assignment come from the shared team AI.
static void RelaySupport(AArenaMode& Mode,FMember& Member,ARelayRunner& P,bool Contact,bool Recover)
{
    const float Now=Mode.Match->Elapsed;
    if(Now<Member.SupportRetryAt || !P.SupportReady()) return;
    const int32 Team=P.Scorecard()->Team;
    const auto& Away=Mode.Match->Flags[1-Team];
    const bool FlagRun=Away.Carrier==P.Scorecard()->GetPlayerId() || Recover || (!Member.Guard && Away.ReturnAt>0);
    const auto* Reason=CastChecked<ARelayMode>(&Mode)->BotSupportTarget(P,Contact,FlagRun);
    if(!Reason) return;
    const int32 Partner=Reason==&P?INDEX_NONE:Reason->Scorecard()->GetPlayerId();
    // Never retry a denied request every frame. On success SupportReady
    // tracks the real cooldown, including reductions earned by a Courier.
    Member.SupportRetryAt=Now+1.f;
    P.ServerSupport();
    if(P.ReadyAt>Now){
        UE_LOG(LogTemp,Display,TEXT("TEAMAI relay support id=%d team=%d warden=%d partner=%d t=%.3f contact=%d flagrun=%d"),
            P.Scorecard()->GetPlayerId(),Team,int32(P.RelayRole),Partner,Now,int32(Contact),int32(FlagRun));
    }
}

static void Move(FMember& Bot,AArenaRunner* P,const FNetwork& Graph,const FVector& Goal,float Dt,const UArenaGearPool* Supplies)
{
    const FVector Foot=P->GetActorLocation()-FVector(0,0,88);
    Bot.PlanDelay-=Dt;
    // A knockoff can put the runner directly below the target on another deck.
    // Even with an unchanged flag goal, reacquire the route from the new floor.
    if(Bot.Planned && Bot.PlanDelay<=0 && !Bot.Path.IsEmpty() &&
       FVector::Dist2D(Bot.Path.Last(),Foot)<94 && FMath::Abs(Bot.Path.Last().Z-Foot.Z)>145 &&
       P->GetCharacterMovement()->IsMovingOnGround()) Bot.Planned=false;
    if(!Bot.Planned || (Bot.PlanDelay<=0 && FVector::DistSquared(Goal,Bot.Destination)>260.*260.)){
        if(Graph.Nodes.IsEmpty())
            FArenaNavSystem::FindNavPath(P->GetWorld(),Foot,Goal,Bot.Path);
        else
            Graph.Plan(Foot,Goal,Bot.Path);
        Bot.Destination=Goal;
        Bot.Planned=true;
        Bot.PlanDelay=.45f;
    }
    while(!Bot.Path.IsEmpty() && FVector::Dist2D(Bot.Path.Last(),Foot)<65 &&
        FMath::Abs(Bot.Path.Last().Z-Foot.Z)<85) Bot.Path.Pop();

    FVector Waypoint=Bot.Path.IsEmpty()?Goal:Bot.Path.Last();
    // Opportunistic pickups must never replace the objective in the route planner.
    const bool Shopping=Supplies && Supplies->BotDetour(P,Waypoint,Dt,Bot.Supply);
    if(!Supplies) Bot.Supply.Stop();
    const FVector To=Waypoint-Foot;
    const FVector Velocity=P->GetVelocity();
    if((Bot.Watch+=Dt)>.55f){
        if(!Shopping && To.Size2D()>94 && FVector::Dist2D(Bot.Last,Foot)<34 && P->GetCharacterMovement()->IsMovingOnGround()){
            ++Bot.Recoveries;
            Bot.Escape=.32f;
            Bot.Planned=false;
            P->Jump();
        }
        Bot.Watch=0;
        Bot.Last=Foot;
    }
    FVector Direction=(To-Velocity*.066).GetSafeNormal2D();
    if(Bot.Escape>0){
        Bot.Escape-=Dt;
        Direction=Direction.RotateAngleAxis(Bot.Recoveries%2?66.:-66.,FVector::UpVector);
        if(Bot.Escape<=0) P->StopJumping();
    }
    if(To.Size2D()>28 || Bot.Escape>0) P->AddMovementInput(Direction,1,true);
}

// Frozen players remain real obstacles. Approach a teammate to maintain the
// usual thaw contact, or flank an opponent when direct sight is obstructed.
static FVector IceGoal(AArenaMode& Mode,AArenaRunner* P,AArenaRunner* Target,bool& Hold)
{
    const FVector At=P->GetActorLocation();
    const int Side=P->Scorecard()->Team;
    AArenaRunner* Rescue=nullptr;
    AArenaRunner* Hunt=nullptr;
    for(AArenaRunner* Other:Mode.Players){
        if(Other==P || !Other->Scorecard()) continue;
        if(Other->Scorecard()->Team==Side){
            if(Other->Frozen && (!Rescue || FVector::DistSquared(At,Other->GetActorLocation())<
                FVector::DistSquared(At,Rescue->GetActorLocation()))) Rescue=Other;
        }else if(!Other->Frozen && Other->Health>0 && (!Hunt || FVector::DistSquared(At,Other->GetActorLocation())<
            FVector::DistSquared(At,Hunt->GetActorLocation()))) Hunt=Other;
    }
    if(Rescue){
        const FVector Position=Rescue->GetActorLocation();
        // Only hold still once the authoritative thaw check has line of sight.
        Hold=Rescue->ThawSeconds>0 && FVector::DistSquared(Position,At)<138.*138.;
        return Position-FVector(0,0,88);
    }
    if(Target) Hunt=Target;
    if(!Hunt) return At-FVector(0,0,88);
    const FVector To=Hunt->GetActorLocation()-At;
    const FVector Across=FVector(-To.Y,To.X,0).GetSafeNormal2D();
    if(Target && To.Size2D()<800)
        return At-FVector(0,0,88)+Across*(FMath::Sin(Mode.Match->Elapsed*2.2+P->Slot)*185.);
    return Hunt->GetActorLocation()-FVector(0,0,88)+Across*(P->Slot==1?165.:-165.);
}

bool Contestant(const AArenaMode& Mode,const AArenaRunner* Player)
{
    if(!IsValid(Player)) return false;
    const auto* Card=Player->Scorecard();
    const auto* Owner=Player->GetController();
    return IsValid(Card) && !Card->IsOnlyASpectator() && !Card->IsInactive() &&
        IsValid(Owner) && !Owner->IsActorBeingDestroyed() && Owner->GetPawn()==Player &&
        Mode.Players.ContainsByPredicate([Player](const auto& Entry){return Entry.Get()==Player;});
}

static bool Rival(const AArenaMode& Mode,const AArenaRunner* P,const AArenaRunner* Other)
{
    if(!IsValid(Other) || Other==P || !Other->GetController() || Other->Health<=0 ||
       Other->Frozen || Other->ProtectedNow()) return false;
    const auto* Card=Other->Scorecard();
    if(Mode.Match->bRunnerDeathmatch && !Contestant(Mode,Other)) return false;
    return Card && !Card->IsOnlyASpectator() && (!Mode.Match->TeamGame() || Card->Team!=P->Scorecard()->Team);
}

static AArenaRunner* VisibleEnemy(AArenaMode& Mode,AArenaRunner* P,int32 Thief)
{
    if(auto* Salt=Cast<ASaltRunner>(P); Salt && Salt->FlashBlinded()) return nullptr;
    AArenaRunner* Best=nullptr;
    double Distance=DBL_MAX;
    const FVector Eye=P->Eyes->GetComponentLocation();
    const auto* RelayMatch=Cast<ARelayMode>(&Mode);
    const bool Full=RelayMatch && RelayMatch->bFullCrew;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(TeamSight),false,P);
    for(AArenaRunner* Other:Mode.Players){
        if(!Rival(Mode,P,Other)) continue;
        const auto* Card=Other->Scorecard();
        const FVector At=Other->GetActorLocation();
        const double Range=FVector::DistSquared(Eye,At);
        if(Range>2650.*2650.) continue;
        if(Full){
            const FVector Direction=(At-Eye).GetSafeNormal();
            if(Range>1350.*1350. || (Range>390.*390. && (Direction|P->GetControlRotation().Vector())<-.12)) continue;
        }
        const double Priority=Card->GetPlayerId()==Thief?0.:Range;
        if(Priority>=Distance) continue;
        FHitResult Hit;
        if(Mode.Match->Playlist=="SALTRUN" && ASaltGrenade::Obscures(Mode.GetWorld(),Eye,At)) continue;
        Mode.GetWorld()->LineTraceSingleByChannel(Hit,Eye,At,ECC_Visibility,Query);
        if(Hit.GetActor()!=Other) continue;
        Best=Other;
        Distance=Priority;
    }
    return Best;
}
}

struct FArenaTeamBotSession
{
    ArenaTeams::FNetwork Graph;
    TArray<ArenaTeams::FMember> Members;
    float Time=0, NextLog=5, Distance=0, DropTime=0;
    int32 Revivals=0;
    int32 Crossing=0, Fall=0;
    float Depart=0;
    bool Routes=false, Relay=false;
    bool Test=false, Defense=false, Took=false, Dropped=false, Returned=false;
#if WITH_EDITOR
    bool ObserveRoutes=false;
    bool ObserveOpening=false;
#endif
    int32 IceRound=1, SaltPhase=0, PistolStarts=0, Purchases=0, Retained=0, ArmorBuys=0, LiveRounds=0, Contacts=0;
    bool ReachedSite=false;
    FTimerHandle Proof;
};

// A new connection already joins the smaller side. If departures unbalance
// a live match, move a bot first and leave human teams and scores intact.
static void BalanceHostedBots(AArenaMode& Mode,FArenaTeamBotSession& Session,bool Capture)
{
    FIntPoint Population=ArenaTeams::CountSides(Mode);
    for(auto& Member:Session.Members){
        if(FMath::Abs(Population.X-Population.Y)<=1) break;
        auto* P=Member.Pawn.Get();
        auto* Card=P?P->Scorecard():nullptr;
        const int32 Side=Population.X<Population.Y?0:1;
        if(!Card || Card->Team!=1-Side) continue;
        --Population[Card->Team];
        ++Population[Side];
        Mode.ReleaseFlags(Card->GetPlayerId(),true);
        Card->Team=Side;
        Card->ForceNetUpdate();
        Mode.Record(TEXT("participant.team"),P,Side);
        Member.Supply.Stop();
        Member.Planned=false;
        Member.Focus.Reset();
        Member.Aim.Lose();
        Member.NextShot=1.f;
        Member.Watch=Member.Escape=Member.Scan=0;
        if(P->Health>0) Mode.ResetRunner(P);
        Member.Last=P->GetActorLocation();
        UE_LOG(LogTemp,Display,TEXT("TEAMAI balanced id=%d team=%d"),Card->GetPlayerId(),Side);
    }
    if(Capture){
        // Send the first available bot on each side after the opposing flag.
        // A second teammate can afford to guard.
        FIntPoint Assigned(0,0);
        for(auto& Member:Session.Members){
            const auto* P=Member.Pawn.Get();
            if(P && P->Scorecard()){
                Member.Guard=Assigned[P->Scorecard()->Team]++>0;
                Member.Duty=uint8(Member.Guard);
            }
        }
    }
}

// Poll after scoring. AArenaMode stops the bot decision loop at Winner and
// delivers the lifecycle's MatchWon signal on the following frame.
static void WatchSoloResult(AArenaMode& Mode)
{
    auto* World=Mode.GetWorld();
    const double Start=World->GetTimeSeconds();
    auto Check=FTimerDelegate::CreateWeakLambda(&Mode,[&Mode,Start](){
        const auto* State=Mode.Match.Get();
        if(!State || !Mode.TeamBots) return;
        const auto& S=*Mode.TeamBots;
        const auto* Salt=Cast<ASaltRunState>(State);
        const double Seconds=Mode.GetWorld()->GetTimeSeconds()-Start;
        const bool Finished=State->Winner>=0 && (!Salt || State->Flow.Phase=="Results");
        if(!Finished && Seconds<(Salt?320.:180.)) return;
        Mode.GetWorld()->GetTimerManager().ClearTimer(Mode.TeamBots->Proof);
        bool Passed=Finished && State->Winner<=1 && State->TeamScores[State->Winner]==State->Rules.Goal &&
            Mode.Players.Num()==4 && S.Members.Num()==3 && S.Contacts>0;
        if(Salt){
            Passed=Passed && S.ReachedSite && S.LiveRounds==Salt->Round && S.LiveRounds>=2 &&
                S.PistolStarts==3 && S.Purchases+S.Retained==(S.LiveRounds-1)*3 && S.Purchases>=3 && S.ArmorBuys>0 &&
                Salt->Attacking==(Salt->Round-1)%2;
        }else{
            for(AArenaRunner* Player:Mode.Players){
                auto* Card=Player->Scorecard();
                if(!Card || Card->Frags || (Card->Team!=State->Winner && !Player->Frozen)) Passed=false;
            }
        }
        if(Salt) UE_LOG(LogTemp,Display,TEXT("TEAMAI economy purchases=%d retained=%d armor=%d pistols=%d"),S.Purchases,S.Retained,S.ArmorBuys,S.PistolStarts);
        UE_LOG(LogTemp,Display,TEXT("TEAMAI result map=%s mode=%s score=%d-%d winner=%d rounds=%d buys=%d site=%d contacts=%d seconds=%.2f"),
            *State->Layout,*State->Playlist,State->TeamScores.X,State->TeamScores.Y,State->Winner,
            S.LiveRounds,S.Purchases,S.ReachedSite,S.Contacts,Seconds);
        if(Passed){ UE_LOG(LogTemp,Display,TEXT("TEAMAI test complete")); }
        else{ UE_LOG(LogTemp,Error,TEXT("TEAMAI solo result failed")); }
        FPlatformMisc::RequestExit(false);
    });
    World->GetTimerManager().SetTimer(Mode.TeamBots->Proof,Check,.2f,true);
}

// Use the player's kit transaction and the normal Buy-to-Live reset.
static bool ReadyForSalt(FArenaTeamBotSession& S,ASaltRunState& State,int32 Seed)
{
    if(S.SaltPhase!=State.Flow.Serial){
        S.SaltPhase=State.Flow.Serial;
        const bool Buy=State.Flow.Phase=="Buy";
        const bool Live=State.Flow.Phase=="Live";
        if(Live) ++S.LiveRounds;
        for(auto& Member:S.Members){
            auto* Player=Cast<ASaltRunner>(Member.Pawn.Get());
            if(!Player || !Player->Scorecard()) continue;
            if(Buy){
                // Save a surviving primary. Spend cash using the CS dollar economy
                // through the same shop RPCs as human players, including armor, helmet, kit, and utility.
                if(Player->bCarriedKit && Player->PrimaryKit!=INDEX_NONE) ++S.Retained;
                else{
                    const bool Defending=Player->Scorecard()->Team!=State.Attacking;
                    const int32 Role=(Player->Slot+State.Round)%4;
                    int32 Kit=INDEX_NONE;
                    if(Player->Credits>=SaltShop::DollarCost(SaltShop::Skip)){
                        Kit=SaltShop::Skip;
                        if(Player->Credits>=SaltShop::DollarCost(SaltShop::Fold) && Role==2 && !Defending) Kit=SaltShop::Fold;
                        if(Player->Credits>=SaltShop::DollarCost(1)) Kit=1; // Wave
                        if(Player->Credits>=SaltShop::DollarCost(SaltShop::Chime) && Role==2 && Defending) Kit=SaltShop::Chime;
                        if(Player->Credits>=SaltShop::DollarCost(SaltShop::Reach) && Role==3) Kit=SaltShop::Reach;
                        if(Player->Credits>=SaltShop::DollarCost(2) && Role==1) Kit=2; // SaltPrism
                    }
                    if(Kit!=INDEX_NONE){
                        Player->ChooseKit(Kit);
                        if(Player->PrimaryKit==Kit) ++S.Purchases;
                    }
                }
                if(!Player->bHasHelmet && Player->Credits>=SaltShop::HelmetCost){
                    Player->BuyVestHelmet();
                    if(Player->Armor==SaltShop::ArmorCapacity) ++S.ArmorBuys;
                }else if(Player->Armor<SaltShop::ArmorCapacity && Player->Credits>=SaltShop::ArmorCost){
                    Player->BuyArmor();
                    if(Player->Armor==SaltShop::ArmorCapacity) ++S.ArmorBuys;
                }
                const bool Defending=Player->Scorecard()->Team!=State.Attacking;
                if(Defending && State.DefusalNet.bEnabled && !Player->bHasDefuseKit && Player->Credits>=SaltShop::DefuseKitCost){
                    Player->BuyDefuseKit();
                }
                if(!(Player->GrenadeMask&1) && Player->Credits>=SaltShop::HECost) Player->BuyGrenade(0);
                if(!(Player->GrenadeMask&4) && Player->Credits>=SaltShop::FlashCost) Player->BuyGrenade(2);
                if(!(Player->GrenadeMask&2) && Player->Credits>=SaltShop::SmokeCost) Player->BuyGrenade(1);
            }
            if(!Live) continue;
            // The $800 opening round cannot fund any primary. Verify the
            // actual loadout at unfreeze, separately from later purchases.
            if(State.Round==1 && Player->PrimaryKit==INDEX_NONE && Player->SidearmKit==0 && Player->Kit==0)
                ++S.PistolStarts;
            Member=ArenaTeams::FMember();
            Member.Pawn=Player;
            Member.Aim.Start(Seed,Player->Slot,State.Round);
            Member.Last=Player->GetActorLocation();
            Member.NextShot=.85f;
            Player->StopJumping();
        }
        if(S.Test) UE_LOG(LogTemp,Display,TEXT("TEAMAI salt phase=%s round=%d attack=%d purchases=%d"),
            *State.Flow.Phase.ToString(),State.Round,State.Attacking,S.Purchases);
    }
    return State.Flow.Phase=="Live" && !State.Flow.Expired(State.GetServerWorldTimeSeconds());
}

void AArenaMode::UpdateTeamBots(float Dt)
{
    using namespace ArenaTeams;
    const bool ListenDM=Match->bRunnerDeathmatch && HostedDeathmatch(*this);
    const bool ListenTeam=Hosted(*this);
    const bool Listen=ListenTeam || ListenDM;
    if(GetNetMode()!=NM_Standalone && (!Listen || Match->BotSlots<=0)) return;
    if(!HasAuthority() || Match->FreeRun || Match->Winner>=0 || Match->Warmup>0) return;
    const bool Capture=Match->CaptureGame();
    const bool SoloDM=SoloDeathmatch(*this);
    const bool FreeForAll=SoloDM || ListenDM;
    if(FreeForAll && Match->BotSlots<=0) return;
    const bool Deathmatch=FreeForAll || Match->Playlist=="TDM";
    const bool Ice=Match->FreezeGame();
    auto* Salt=Cast<ASaltRunState>(Match.Get());
    if(Match->bLobbyOpen || (!Ice && !Salt && !Capture && !Deathmatch) ||
        (Capture && Match->Flags.Num()!=2)) return;
    if(!TeamBots){
        TeamBots=MakeShared<FArenaTeamBotSession>();
        auto& S=*TeamBots;
        S.Defense=!Listen && Capture && FParse::Param(FCommandLine::Get(),TEXT("TeamBotDefense"));
        S.Test=S.Defense || (!Listen && FParse::Param(FCommandLine::Get(),TEXT("TeamBotTest")));
        S.Relay=!S.Test && Capture && Fortress && IsA<ARelayMode>();
#if WITH_EDITOR
        S.ObserveRoutes=Capture && !Listen && !S.Test && (FParse::Param(FCommandLine::Get(),TEXT("PlaylistProof")) ||
            (S.Relay && FParse::Param(FCommandLine::Get(),TEXT("RelayObserve"))));
        S.ObserveOpening=SoloDM && FParse::Param(FCommandLine::Get(),TEXT("RivalRotationProof")) &&
            FParse::Param(FCommandLine::Get(),TEXT("RotationScoring"));
#endif
        if(!S.Test && FParse::Param(FCommandLine::Get(),TEXT("NoTeamBots"))) return;
        S.Routes=Fortress && Capture && S.Test && !S.Defense && FParse::Param(FCommandLine::Get(),TEXT("FortressRoutes"));
        if(S.Routes){
            if(Players.IsEmpty()) {FPlatformMisc::RequestExit(false);return;}
            if(Match->Layout==TEXT("2Fort")){
                ArenaTeams::FNetwork Full;
                Full.Build(*Fortress);
                for(int X=-1200;X<=1200;X+=100) for(int Y:{-350,0,350}){
                    const FVector Bed(X,Y,0);
                    TArray<FVector> Steps;
                    Full.Plan(Bed,FVector(0,0,360),Steps);
                    const FVector Deck(X,FMath::Clamp(Y,-210,210),360);
                    if(Steps.IsEmpty() || Steps.Last().Z!=0 || Steps[0].Z!=360 ||
                       Full.Nodes[Full.Nearest(Deck)].Point.Z!=360){
                        UE_LOG(LogTemp,Error,TEXT("TEAMAI stranded beneath bridge at %s"),*Bed.ToString());
                        FPlatformMisc::RequestExit(false);
                        return;
                    }
                }
            }
            Match->Rules.Goal=5;
            // Leave the local observer out of spawn and objective collisions.
            Players[0]->SetActorEnableCollision(false);
            Players[0]->GetCharacterMovement()->DisableMovement();
            Players[0]->SetActorLocation(FVector(0,0,1600));
        }else if(Salt){
            if(Match->Layout==TEXT("DustII")){
                for(const auto& Lane:SaltMap::CisternRoutes()) S.Graph.Connect(Lane);
            }else Saltworks::VisitRoutes([&](const TArray<FVector>& Lane){S.Graph.Connect(Lane);});
        }else if(Fortress) S.Graph.Build(*Fortress);
        else if(Match->Layout=="FacingWorlds")
            FacingWorlds::Paths([&](const TArray<FVector>& Points){ S.Graph.Connect(Points); });

        // Capture practice isolates one courier. Defense adds one counterplayer
        // who engages only once the courier picks up the flag.
        const bool Crew=S.Relay && CastChecked<ARelayMode>(this)->bFullCrew;
        bool Benchmark=false;
#if WITH_EDITOR
        Benchmark=ActiveBenchmark(*this);
#endif
        const int32 Count=Listen?FMath::Clamp(Match->BotSlots,0,FMath::Clamp(MaxRoster-Players.Num(),0,MaxBots)):
            SoloDM?Match->BotSlots:Benchmark?MaxBots:
            S.Test && Capture?(S.Defense?2:1):Crew?11:3;
        const auto* Instance=SoloDM?GetGameInstance<UArenaInstance>():nullptr;
        const int32 StartRound=Instance?Instance->SoloStartRound:0;
        // Foundry has a short straight lane between its two end starts. Split
        // the opening across the four outer corners instead of converging on
        // one center item. A separate draw leaves reaction streams untouched.
        // The lane travels with the identity as physical starts rotate.
        const bool SplitOpening=SoloDM && Count>1 && Match->Layout=="Foundry";
        const int32 Offset=SplitOpening?FRandomStream(Seed^0x416e676c).RandHelper(4):0;
        static const TCHAR* const Names[]={TEXT("Kite"),TEXT("Rook"),TEXT("Flint"),TEXT("Vale"),TEXT("Wren"),TEXT("Cove"),
            TEXT("Flake"),TEXT("Junco"),TEXT("Crest"),TEXT("Otter"),TEXT("Mint")};
        static_assert(UE_ARRAY_COUNT(Names)>=MaxBots);
        int32 HostSide=0;
        for(const AArenaRunner* P:Players){
            if(const auto* Card=P->Scorecard();Card && (!Listen || Card->bRoomHost)){
                HostSide=Card->Team==1?1:0;
                break;
            }
        }
        for(int32 Index=1;Index<=Count;++Index){
            // The low slots stay available to humans, including replacements.
            int32 Slot=ListenDM?HumanSlots(Count)+Index-1:ListenTeam?0:Benchmark?Index-1:Index;
            while(ListenTeam && Players.ContainsByPredicate([Slot](const auto& Other){return Other->Slot==Slot;})) ++Slot;
            const int Side=FreeForAll?-1:ListenTeam?NextSide(CountSides(*this),HostSide):(Slot+HostSide)%2;
            const uint8 Duty=Crew?uint8(Slot/2):uint8(Slot==3 || (S.Defense && Slot==2));
            const bool Guard=Capture && Duty==Relay::Warden;
            auto* Bot=GetWorld()->SpawnActor<AArenaTeamController>();
            FString Name=Names[Index-1];
            if(Listen) Name+=TEXT(" [AI]");
            if(!Bot || !Bot->Prepare(10000+Index,Side,Name)){
                if(Bot) Bot->Destroy();
                UE_LOG(LogTemp,Error,TEXT("TEAMAI could not create controller state slot=%d"),Slot);
                break;
            }
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            const FVector Start=Fortress && !FreeForAll?Fortress->Spawns[Side][(Slot/2)%Fortress->Spawns[Side].Num()]:Spawn;
            auto* P=GetWorld()->SpawnActor<AArenaRunner>(RunnerClass,Start,FRotator::ZeroRotator,Params);
            if(P) Bot->Possess(P);
            if(!P || Bot->GetPawn()!=P || !P->Scorecard() || P->Scorecard()->Team!=Side){
                if(P) P->Destroy();
                Bot->Destroy();
                UE_LOG(LogTemp,Error,TEXT("TEAMAI possession failed slot=%d"),Slot);
                break;
            }
            P->Slot=Slot;
            if(SoloDM) Bot->SoloStartSlot=SoloStart(Slot,Count,Seed,StartRound,Benchmark);
            if(ListenDM) Bot->HostedStartIndex=Index-1;
            P->Volume=0;
            if(SoloDM || Benchmark) P->Scorecard()->RookStyle=Index-1;
            if(Listen){
                P->Scorecard()->RookStyle=Index-1;
                P->Scorecard()->ForceNetUpdate();
                UE_LOG(LogTemp,Display,TEXT("TEAMAI hosted id=%d slot=%d team=%d"),10000+Index,Slot,Side);
            }
            Players.Add(P);
            Record(TEXT("participant.join"),P,Side);
            ResetRunner(P);
#if WITH_EDITOR
            if(Deathmatch && !Listen)
                UE_LOG(LogTemp,Display,TEXT("RIVAL runner id=%d slot=%d team=%d name=%s"),
                    P->Scorecard()->GetPlayerId(),Slot,Side,*P->Scorecard()->GetPlayerName());
#endif
            if(S.Relay) AssignRelayRole(*CastChecked<ARelayRunner>(P),Duty);
            if(Strafe) P->GetMesh()->PlayAnimation(Strafe,true);
            auto& Member=S.Members.AddDefaulted_GetRef();
            Member.Pawn=P;
            if(ListenDM) Member.PatrolSide=P->GetActorLocation().X>0?1:0;
            // Pickup indices 2..5 are the four ground-level corner lanes.
            // A waypoint does not claim a pickup or override normal detours.
            if(SplitOpening) Member.OpeningLane=2+(Offset+Index-1)%4;
            Member.Guard=Guard;
            Member.Duty=Duty;
            Member.Last=P->GetActorLocation();
            Member.NextShot=.9f+.11f*Slot;
            Member.Aim.Start(Seed,Slot);
            if(Deathmatch) Member.Timing.Start(Seed,Slot);
        }
        UE_LOG(LogTemp,Display,TEXT("TEAMAI start map=%s mode=%s bots=%d nodes=%d defense=%d"),
            *Match->Layout,*Match->Playlist,S.Members.Num(),S.Graph.Nodes.Num(),S.Defense);
#if WITH_EDITOR
        if(SoloDM && FParse::Param(FCommandLine::Get(),TEXT("RivalRotationProof")))
            CheckRivalRotation(*this,Seed,StartRound,Benchmark);
#endif
        if(S.Members.Num()!=Count && S.Test){FPlatformMisc::RequestExit(false);return;}
        if(Listen && Match->BotSlots!=S.Members.Num()){
            Match->BotSlots=S.Members.Num();
            Match->Notice=TEXT("Some bots could not join. Check the room before the next match.");
            Match->ForceNetUpdate();
        }
        if((Listen || Salt) && !S.Members.IsEmpty()) NotifyRosterChange(true);
        if(S.Test && (Salt || Ice)) WatchSoloResult(*this);
    }
    auto& S=*TeamBots;
    if(S.Members.IsEmpty()) return;
    if(Ice && S.IceRound!=Match->RoundNumber){
        // A new point resets everyone, including survivors. Never reuse a
        // sighting, thaw route or burst from before the countdown.
        S.IceRound=Match->RoundNumber;
        for(auto& Member:S.Members){
            auto* P=Member.Pawn.Get();
            if(!P) continue;
            Member=FMember();
            Member.Pawn=P;
            Member.Last=P->GetActorLocation();
            Member.NextShot=.9f+.11f*P->Slot;
            Member.Aim.Start(Seed,P->Slot,S.IceRound);
        }
    }
    if(ListenTeam) BalanceHostedBots(*this,S,Capture);
    if(Salt && !ReadyForSalt(S,*Salt,Seed)) return;
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    if(Salt && GetNetMode()==NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("StrikeDrill"))) return;
#endif
    S.Time+=Dt;
    if(S.Routes){
        auto* P=S.Members[0].Pawn.Get();
        const int Total=Match->TeamScores.X+Match->TeamScores.Y;
        if(!P || !P->Scorecard() || (S.Depart>0 && S.Time-S.Depart>65.f) || Fortress->Routes.IsEmpty()){
            UE_LOG(LogTemp,Error,TEXT("TEAMAI crossing failed run=%d"),S.Crossing);
            FPlatformMisc::RequestExit(false);
            return;
        }
        if(Total>S.Crossing){
            const int Team=S.Crossing%2;
            if(Match->TeamScores[Team]!=S.Crossing/2+1 || !Match->Flags[1-Team].Home()){
                UE_LOG(LogTemp,Error,TEXT("TEAMAI invalid capture"));
                FPlatformMisc::RequestExit(false);
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("TEAMAI crossing team=%d start=%d route=%d seconds=%.2f"),
                Team,S.Crossing/2,(S.Crossing/2)%Fortress->Routes.Num(),S.Time-S.Depart);
            if(++S.Crossing==8){
                if(Salt) UE_LOG(LogTemp,Display,TEXT("TEAMAI economy purchases=%d retained=%d armor=%d pistols=%d"),S.Purchases,S.Retained,S.ArmorBuys,S.PistolStarts);
        UE_LOG(LogTemp,Display,TEXT("TEAMAI result map=%s mode=CTF crossings=8 falls=%d score=%d-%d"),
                    *Match->Layout,S.Fall,Match->TeamScores.X,Match->TeamScores.Y);
                if(S.Fall==2 && Match->TeamScores==FIntPoint(4,4)) UE_LOG(LogTemp,Display,TEXT("TEAMAI test complete"));
                FPlatformMisc::RequestExit(false);
                return;
            }
            S.Depart=0;
        }
        const int Team=S.Crossing%2, Start=S.Crossing/2;
        if(S.Depart==0){
            auto& Member=S.Members[0];
            Member=FMember();
            Member.Pawn=P;
            P->Scorecard()->Team=Team;
            P->Slot=2*Start+Team;
            ResetRunner(P);
            S.Graph.Nodes.Reset();
            S.Graph.Connect(Fortress->Exits[Team][Start]);
            S.Graph.Connect(Fortress->Routes[Start%Fortress->Routes.Num()]);
            if(Fortress->Returns[Team].Num()) S.Graph.Connect(Fortress->Returns[Team][Start%Fortress->Returns[Team].Num()]);
            S.Depart=S.Time;
        }
        if(S.Fall==Team && Match->Flags[1-Team].Carrier==P->Scorecard()->GetPlayerId()){
            P->SetActorLocation(FVector(0,0,-720),false,nullptr,ETeleportType::TeleportPhysics);
            ++S.Fall;
            S.Depart=-1;
            return;
        }
        if(S.Depart<0){
            if(!Match->Flags[1-Team].Home() || FVector::Dist(P->GetActorLocation(),Fortress->Spawns[Team][Start])>30){
                UE_LOG(LogTemp,Error,TEXT("TEAMAI fall recovery failed"));
                FPlatformMisc::RequestExit(false);
                return;
            }
            S.Members[0].Planned=false;
            S.Depart=S.Time;
        }
    }
    if(S.Test && Capture){
        const auto& Flag=Match->Flags[0];
        if(Flag.Carrier==10001) S.Took=true;
        if(S.Took && !S.Dropped && Flag.ReturnAt>0){S.Dropped=true; S.DropTime=S.Time;}
        if(S.Dropped && Flag.Home() && S.Time-S.DropTime<12.f) S.Returned=true;
    }
    for(auto& Member:S.Members){
        auto* P=Member.Pawn.Get();
        if(!P || !P->Scorecard() || !P->GetController()) continue;
        if(P->Health<=0){
            Member.Down=true;
            Member.OpeningLane=INDEX_NONE;
            Member.Supply.Stop();
            Member.Focus.Reset();
            Member.Aim.Lose();
            Member.Planned=false;
            continue;
        }
        auto* RelayPawn=S.Relay?CastChecked<ARelayRunner>(P):nullptr;
        const bool Full=RelayPawn && CastChecked<ARelayMode>(this)->bFullCrew;
        if(Member.Down){
            ++S.Revivals;
            ++Member.Sortie;
            Member.Down=false;
            Member.NextShot=.8f;
            Member.Watch=Member.Escape=0;
            Member.Last=P->GetActorLocation();
            P->StopJumping();
            if(RelayPawn && RelayPawn->RelayRole!=Member.Duty) AssignRelayRole(*RelayPawn,Member.Duty);
        }
        // Free-for-all patrol direction never determines hostility.
        const int Side=ListenDM?Member.PatrolSide:SoloDM?PhysicalSlot(*P)%2:P->Scorecard()->Team, Enemy=1-Side;
        const FVector At=P->GetActorLocation();
        const int32 Thief=Capture?Match->Flags[Side].Carrier:-1;
        const bool Carrying=Capture && Match->Flags[Enemy].Carrier==P->Scorecard()->GetPlayerId();
        const bool Recover=Capture && !Match->Flags[Side].Home() && (Member.Guard || !Carrying);
        const bool Engage=!S.Test || !Capture || (S.Defense && Member.Guard && Thief>=0);
        if((Member.Scan-=Dt)<=0){
            Member.Scan=Deathmatch?Member.Timing.Scan(bHard):Full?.16f:.095f;
            auto* Target=Engage?VisibleEnemy(*this,P,Thief):nullptr;
#if WITH_EDITOR
            if(S.ObserveOpening && Target && !Member.FirstSight){
                Member.FirstSight=true;
                UE_LOG(LogTemp,Display,TEXT("RIVAL_SIGHT id=%d target=%d ms=%d x=%.1f y=%.1f range=%.1f"),
                    P->Scorecard()->GetPlayerId(),Target->Scorecard()->GetPlayerId(),FMath::RoundToInt(Match->Elapsed*1000.f),
                    At.X,At.Y,FVector::Dist2D(At,Target->GetActorLocation()));
            }
#endif
            if(RelayPawn) RelaySupport(*this,Member,*RelayPawn,Target!=nullptr,Recover);
            if(Target) Member.Aim.Observe(Target->GetUniqueID(),Target->GetActorLocation(),P->GetControlRotation(),bHard,Match->BeamGame());
            if(Target!=Member.Focus.Get()){
                Member.Focus=Target;
                const float Reaction=Deathmatch?Member.Timing.React(bHard):
                    Full?.42f+.035f*Member.Duty:((Salt || Ice)?.52f:.22f)+P->Slot*.038f;
                Member.NextShot=FMath::Max(Member.NextShot,Reaction);
            }
        }
        auto* Target=Member.Focus.Get();
        if(!Engage || !Rival(*this,P,Target)){
            Member.Aim.Lose();
            if(ListenDM && (Target || Member.Focus.IsStale())){
                Member.Focus.Reset();
                Member.Scan=0;
                Member.Planned=false;
            }
            Target=nullptr;
        }
        FVector Goal;
        bool Hold=false;
        if(Salt){
            if(Salt->HostageNet.bEnabled){
                const bool bAtk=(Side==Salt->Attacking);
                const int32 MyId=P->Scorecard()->GetPlayerId();
                if(bAtk && (Salt->HostageNet.Carrier0==MyId || Salt->HostageNet.Carrier1==MyId)){
                    Goal=FVector(Salt->HostageNet.RescueZone);
                }else{
                    const int32 HIdx=(!Salt->HostageNet.bRescued0 && Salt->HostageNet.Carrier0==INDEX_NONE)?0:1;
                    Goal=HIdx==0?FVector(Salt->HostageNet.Pos0):FVector(Salt->HostageNet.Pos1);
                }
            }else{
                const bool Defend=Side!=Salt->Attacking;
                // Split between the sites. A defender rotates to a contested
                // objective when the other lane is breached.
                int32 Site=(P->Slot/2+Salt->Round-1)%2;
                if(Defend && Salt->Site>=0) Site=Salt->Site;
                Goal=SaltMap::Site(Match->Layout,Site);
                if(FVector::Dist2D(At,Goal)<SaltMap::SiteRadius(Match->Layout) && FMath::Abs(At.Z-88-Goal.Z)<180) S.ReachedSite=true;
            }
        }else if(Ice){
            Goal=IceGoal(*this,P,Target,Hold);
        }else if((Match->DominationGame() || Match->AttackDefendGame()) && !Match->ControlPoints.IsEmpty()){
            // Seek the nearest unowned/enemy control point (or hold an owned point if all are controlled).
            double BestDist=DBL_MAX;
            int32 PickIdx=P->Slot%Match->ControlPoints.Num();
            for(int32 CPIdx=0;CPIdx<Match->ControlPoints.Num();++CPIdx){
                const auto& CP=Match->ControlPoints[CPIdx];
                if(CP.OwnerTeam==Side) continue;
                const double D=FVector::DistSquared(At,CP.Position);
                if(D<BestDist){ BestDist=D; PickIdx=CPIdx; }
            }
            Goal=Match->ControlPoints[PickIdx].Position;
        }else if(Capture){
            if(Carrying) Goal=CaptureZones[Side];
            else if(Recover){
                Goal=Match->Flags[Side].Position;
                if(Thief>=0) Goal.Z-=88;
            }
            // While an ally carries, cover the return instead of running to
            // an empty enemy stand. Leave the flag itself clear for scoring.
            else if(Member.Guard || (RelayPawn && Match->Flags[Enemy].Carrier>=0))
                Goal=HomeFlags[Side]+FVector(0,-220,0);
            else if(Full && (At.X-HomeFlags[Side].X)*FMath::Sign(HomeFlags[Enemy].X)<FMath::Abs(HomeFlags[Side].X)){
                // Send the scout, keeper and two support roles along different
                // authored routes. A failed push tries another lane next life.
                const int32 Lane=(Member.Duty+Side+Member.Sortie)%Fortress->Routes.Num();
                const auto& Route=Fortress->Routes[Lane];
                Goal=Route[Route.Num()/2-Side];
            }else Goal=HomeFlags[Enemy];
            if(!Member.Guard && !Carrying && !Recover && Match->Flags[Enemy].ReturnAt>0)
                Goal=Match->Flags[Enemy].Position;
        }else{
            // Use the same cross-map lanes as the capture mode. With a visible
            // opponent, break formation and alternate direction to evade.
            const double Base=Match->Layout=="PumpHouse"?1800.:Match->Layout=="Spillway"?1750.:960.;
            Goal=Fortress?Fortress->Flags[Enemy]:Match->Layout=="FacingWorlds"?
                FacingWorlds::Flag(Enemy?1.:-1.):FVector(Enemy?Base:-Base,0,0);
            if(Member.OpeningLane!=INDEX_NONE){
                const FVector Corner=ArenaGear::Point(Match->Layout,Member.OpeningLane)-FVector(0,0,76);
                if(Target || FVector::Dist2D(At,Corner)<=106. || S.Time>=3.f) Member.OpeningLane=INDEX_NONE;
                else Goal=Corner;
            }
#if WITH_EDITOR
            if(S.ObserveOpening && S.Time==Dt)
                UE_LOG(LogTemp,Display,TEXT("RIVAL_PATROL id=%d home=%d goalX=%.1f goalY=%.1f lane=%d"),
                    P->Scorecard()->GetPlayerId(),PhysicalSlot(*P),Goal.X,Goal.Y,Member.OpeningLane);
#endif
            if(Target){
                const FVector Forward=(Target->GetActorLocation()-At).GetSafeNormal2D();
                if(FVector::Dist2D(At,Target->GetActorLocation())<900){
                    Goal=At-FVector(0,0,88)+FVector(-Forward.Y,Forward.X,0)*FMath::Sin(S.Time*2.3+P->Slot)*165.;
                }else if(FreeForAll) Goal=Target->GetActorLocation()-FVector(0,0,88);
            }
        }
        if(Match->Layout=="FacingWorlds" && !Hold && (Member.LeavingSpire ||
            (FMath::Abs(At.X)>3300 && At.Z>1180 && P->GetCharacterMovement()->IsMovingOnGround()))){
            // A portal can interrupt any plan. Clear the parapet near the
            // middle, then steer diagonally so the landing misses the fissure.
            if(At.Z<1170 && P->GetCharacterMovement()->IsMovingOnGround()){
                Member.LeavingSpire=false;
                Member.Planned=false;
                P->StopJumping();
            }else{
                Member.LeavingSpire=true;
                const double X=FMath::Abs(At.X);
                const double K=(P->Slot%2)?1.:-1.;
                const bool OnLedge=X>3420 && At.Z>1180;
                const FVector Landing(FMath::Sign(At.X)*(OnLedge?3060.:2490.),K*(OnLedge?215.:850.),0);
                P->AddMovementInput((Landing-At).GetSafeNormal2D(),1,true);
                if(OnLedge && X<3810 && P->GetCharacterMovement()->IsMovingOnGround()) P->Jump();
                Hold=true;
            }
        }
        if(!Hold){
            const bool Seek=!Ice && !Salt && Match->bFromLobby && FArenaBotSupply::MayLeaveRoute(
                Carrying,Recover,Member.Guard,Capture && Match->Flags[Enemy].ReturnAt>0);
            Move(Member,P,S.Graph,Goal,Dt,Seek?Match->FindComponentByClass<UArenaGearPool>():nullptr);
        }
#if WITH_EDITOR
        // Observe the actual steering state after Move. Merely crossing a
        // pickup while carrying a flag is legal and is not a route change.
        if(S.ObserveRoutes){
            const bool Dropped=Match->Flags[Enemy].ReturnAt>0;
            const int32 Slot=Member.Supply.Slot;
            const int32 Mask=(Slot<<4)|(Dropped?8:0)|(Member.Guard?4:0)|(Recover?2:0)|(Carrying?1:0);
            if(Member.LastRecoveries!=Member.Recoveries){
                const FVector Next=Member.Path.IsEmpty()?Goal:Member.Path.Last();
                UE_LOG(LogTemp,Display,TEXT("TEAMROUTE blocked id=%d t=%.3f foot=%s next=%s goal=%s velocity=%s pending=%d"),
                    P->Scorecard()->GetPlayerId(),S.Time,*(At-FVector(0,0,88)).ToCompactString(),
                    *Next.ToCompactString(),*Goal.ToCompactString(),*P->GetVelocity().ToCompactString(),Member.Path.Num());
            }
            if(Member.LastRouteMask!=Mask || Member.LastRecoveries!=Member.Recoveries){
                UE_LOG(LogTemp,Display,TEXT("TEAMROUTE id=%d carrier=%d recover=%d guard=%d dropped=%d detour=%d unsticks=%d"),
                    P->Scorecard()->GetPlayerId(),int32(Carrying),int32(Recover),int32(Member.Guard),
                    int32(Dropped),Slot,Member.Recoveries);
                Member.LastRouteMask=Mask;
                Member.LastRecoveries=Member.Recoveries;
            }
        }
#endif
        if(P->Slot==1) S.Distance+=float(P->GetVelocity().Size2D())*Dt;
        Member.NextShot-=Dt;
        const FRotator Look=Target?Member.Aim.Track(Dt,P->Eyes->GetComponentLocation(),bHard,Match->BeamGame()):(Goal-At).Rotation();
        P->GetController()->SetControlRotation(Look);
        P->FaceRotation(Look,Dt);
        if(Target && Member.NextShot<=0 && P->Grace<=0 && Member.Aim.Ready()){
            // Only the standard player action resolves the trace, obstruction,
            // cooldown, team checks, damage and score.
            auto* Trader=Salt?CastChecked<ASaltRunner>(P):nullptr;
            const bool Prism=Trader && Trader->Kit==2;
            const int32 Before=Target->Health;
            if(auto* Gear=P->FindComponentByClass<UArenaGear>())
                Gear->SelectForBot(FVector::Distance(At,Target->GetActorLocation()));
            // A Warden can stop a sprint. A Courier can earn back time
            // toward the next team haste while support is cooling down.
            const auto* Rival=RelayPawn?Cast<ARelayRunner>(Target):nullptr;
            const bool Counter=Rival && (RelayPawn->RelayRole==Relay::Warden?Rival->HasteUntil>Match->Elapsed:
                RelayPawn->RelayRole==Relay::Mender?RelayPawn->Health<=92:
                RelayPawn->RelayRole==Relay::Weaver?Rival->SupportReady():
                RelayPawn->RelayRole==Relay::Courier?RelayPawn->ReadyAt>Match->Elapsed+2.f:Rival->Barrier>0);
            // A flag carrier or a purchased rifle never grants a stronger
            // attack. Only a class ability can request alternate fire here.
            // ServerPulse itself enforces the rules of the two beam playlists.
            bool Alternate=Counter;
            if(Trader && Trader->Kit==SaltShop::Chime){
                Alternate=!Trader->bUtilitySpent && Players.ContainsByPredicate([&](const auto& Other){
                    return Other && Other->Scorecard() && Other->Scorecard()->Team==Side &&
                        Other->Health>0 && Other->Health<=100-SaltShop::Restore &&
                        FVector::DistSquared(At,Other->GetActorLocation())<=FMath::Square(SaltShop::Radius);
                });
            }
            const float Previous=P->LastAccepted;
            P->ServerPulse(Alternate);
            if(Target->Health<Before) ++S.Contacts;
            // This schedules the bot's next attempt. ServerPulse still owns
            // the equipment cooldown, inventory validation and charge spend.
            Member.NextShot=Deathmatch?Member.Timing.Followup(bHard):Full?(Counter?.88f:.64f+.025f*Member.Duty):
                (Prism || Counter || Match->BeamGame())?.68f:.38f+P->Slot*.032f;
            if(P->LastAccepted!=Previous)
                Member.NextShot=FMath::Max(Member.NextShot,Member.Aim.Fired(bHard,Match->BeamGame()));
            if(Deathmatch && Match->Winner>=0) return;
        }
        if(S.Test && S.Time>=S.NextLog){
            UE_LOG(LogTemp,Display,TEXT("TEAMAI slot=%d at=%s goal=%s remaining=%d recoveries=%d hp=%d"),
                P->Slot,*At.ToCompactString(),*Goal.ToCompactString(),Member.Path.Num(),Member.Recoveries,P->Health);
        }
    }
    if(!S.Test) return;
    if(S.Time>=S.NextLog) S.NextLog+=5.f;
    bool Passed=false;
    if(S.Routes || Salt || Ice) return;
    if(S.Defense){
        const auto* Guard=S.Members[1].Pawn.Get();
        Passed=S.Took && S.Dropped && S.Returned && S.Revivals>0 && Guard && Guard->Scorecard() && Guard->Scorecard()->Frags>0;
    }else if(Capture){
        Passed=S.Took && Match->TeamScores.Y>0 && Match->Flags[0].Home() && S.Distance>1200;
    }else{
        Passed=Match->TeamScores.X+Match->TeamScores.Y>0 && S.Revivals>0;
    }
    if(Passed || S.Time>70.f){
        if(Salt) UE_LOG(LogTemp,Display,TEXT("TEAMAI economy purchases=%d retained=%d armor=%d pistols=%d"),S.Purchases,S.Retained,S.ArmorBuys,S.PistolStarts);
        UE_LOG(LogTemp,Display,TEXT("TEAMAI result map=%s mode=%s defense=%d take=%d drop=%d return=%d score=%d-%d respawns=%d travel=%.0f seconds=%.2f"),
            *Match->Layout,*Match->Playlist,S.Defense,S.Took,S.Dropped,S.Returned,
            Match->TeamScores.X,Match->TeamScores.Y,S.Revivals,S.Distance,S.Time);
        if(Passed){UE_LOG(LogTemp,Display,TEXT("TEAMAI test complete"));}
        else{UE_LOG(LogTemp,Error,TEXT("TEAMAI objective timeout"));}
        FPlatformMisc::RequestExit(false);
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaBotAimTest,"ModArena.AI.BotAim",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaBotAimTest::RunTest(const FString&)
{
    for(int32 Hz:{30,60,144,480}){
        const float Dt=1.f/Hz;
        const FVector Eye=FVector::ZeroVector, At(1200.,0.,0.);
        // Estimate first-shot accuracy through a stationary capsule-width
        // opening. No actual score is awarded by this geometry check.
        auto Trial=[&](int32 Seed,bool Hard,bool Beam,double Yaw,double Speed){
            FArenaBotAim Aim;
            Aim.Start(Seed,1);
            FRotator View(0,Yaw,0);
            float Scan=0;
            for(int I=0;I<Hz*2;++I){
                const FVector Point=At+FVector(0,Speed*I*Dt,0);
                if((Scan-=Dt)<=0){
                    Aim.Observe(42,Point,View,Hard,Beam);
                    Scan=.1f;
                }
                const double Previous=View.Yaw;
                View=Aim.Track(Dt,Eye,Hard,Beam);
                if(FMath::Abs(FRotator::NormalizeAxis(Previous-View.Yaw))>(Hard?400.:270.)*Dt+.001)
                    AddError(TEXT("view snapped beyond turn limit"));
                if(!Aim.Ready()) continue;
                const FVector Direction=View.Vector();
                const bool Hit=Direction.X>0 &&
                    FMath::Abs(At.X*Direction.Y/Direction.X-Point.Y)<=34. &&
                    FMath::Abs(At.X*Direction.Z/Direction.X)<=54.;
                return FVector2D((I+1)*Dt,Hit?1.:0.);
            }
            AddError(TEXT("failed to acquire"));
            return FVector2D::ZeroVector;
        };
        int Normal=0,Hard=0,Beam=0,Moving=0;
        bool Timely=true;
        for(int I=0;I<128;++I){
            const int32 Seed=7919+I*9371;
            const auto A=Trial(Seed,false,false,0.,0.);
            const auto B=Trial(Seed,true,false,0.,0.);
            const auto C=Trial(Seed,false,true,0.,0.);
            const auto D=Trial(Seed,false,false,0.,650.);
            Normal+=int(A.Y); Hard+=int(B.Y); Beam+=int(C.Y); Moving+=int(D.Y);
            Timely&=A.X>=.339 && A.X<.51 && B.X>=.219 && B.X<A.X && C.X>=.479 && C.X>A.X;
        }
        UE_LOG(LogTemp,Display,TEXT("BOT_AIM hz=%d seeds=128 normal=%d hard=%d beam=%d moving=%d"),Hz,Normal,Hard,Beam,Moving);
        TestTrue(TEXT("observation before fire and extra beam warmup"),Timely);
        TestTrue(TEXT("normal and hard both miss and land shots"),Normal>16 && Hard>Normal && Hard<121);
        TestTrue(TEXT("beam users and moving targets are fallible"),Beam>8 && Beam<Normal && Moving>8 && Moving<Normal);
        TestTrue(TEXT("rear approach gives time to move"),Trial(7919,false,false,175.,0.).X>.62);
    }
    FArenaBotAim Aim;
    Aim.Start(9371,2);
    for(int I=0;I<60;++I){
        if(I%6==0) Aim.Observe(17,FVector(800,0,0),FRotator::ZeroRotator,false,false);
        Aim.Track(1.f/60.f,FVector::ZeroVector,false,false);
    }
    TestTrue(TEXT("sustained sight can lead to fire"),Aim.Ready());
    TestTrue(TEXT("normal pair leaves a recovery window"),Aim.Fired(false,false)==0 && Aim.Fired(false,false)>=.75f);
    TestTrue(TEXT("beams never burst"),Aim.Fired(false,true)>=1.f && Aim.Fired(true,true)>=.8f);
    for(int I=0;I<20;++I) Aim.Track(1.f/60.f,FVector::ZeroVector,false,false);
    TestFalse(TEXT("old sight line expires"),Aim.Ready());
    Aim.Observe(17,FVector(800,0,0),FRotator::ZeroRotator,false,false);
    TestFalse(TEXT("reacquire after cover"),Aim.Ready());
    Aim.Observe(23,FVector(800,0,0),FRotator::ZeroRotator,false,false);
    TestTrue(TEXT("new subject cannot inherit lock"),Aim.Tracking(23) && !Aim.Tracking(17) && !Aim.Ready());
    Aim.Lose();
    TestFalse(TEXT("clear at death or reset"),Aim.Tracking(23));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFortressPathTest,"ModArena.AI.FortressPath",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaFortressPathTest::RunTest(const FString& Parameters)
{
    // North outer exit, where one approach crosses an existing waypoint.
    const FVector Start(-4200,-2200,0), Bend(-2600,-2200,0), Exit(-2600,-720,0),
        Junction(-2600,-1700,0), Goal(-760,-1700,0);
    ArenaTeams::FNetwork Graph;
    Graph.Connect({Start,Bend,Exit,Junction,Goal});
    TArray<FVector> Path;
    Graph.Plan(Start,Goal,Path);
    TestTrue(TEXT("skip only the overlapping part of the exit"),
        Path.Num()==3 && Path.Last()==Bend && Path[1]==Junction && Path[0]==Goal);
    Graph.Plan(Start+FVector(380,-39,2),Goal,Path);
    TestTrue(TEXT("keep progress along an active straight leg"),Path.Num()==3 && Path.Last()==Bend);
    Graph.Plan(Start+FVector(380,0,360),Goal,Path);
    TestTrue(TEXT("keep first waypoint on a different floor"),Path.Num()==4 && Path.Last()==Start);
    Graph.Plan(Start+FVector(380,200,0),Goal,Path);
    TestTrue(TEXT("do not cut a corner from outside the route"),Path.Num()==4 && Path.Last()==Start);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaHostedTeamsTest,"ModArena.Lobby.HostedTeams",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaHostedTeamsTest::RunTest(const FString& Parameters)
{
    using namespace ArenaTeams;
    TestEqual(TEXT("human-only room"),HumanSlots(0),8);
    TestEqual(TEXT("four reserved bot slots"),HumanSlots(4),4);
    TestEqual(TEXT("never extend the roster with a negative reservation"),HumanSlots(-1),8);
    TestEqual(TEXT("never reserve more than four"),HumanSlots(5),4);
    for(int32 Host=0;Host<=1;++Host){
        TestEqual(TEXT("first bot opposes the host in a tied room"),NextSide(FIntPoint(1,1),Host),1-Host);
        for(int32 Count=0;Count<=MaxBots;++Count){
            for(int32 Humans=2;Humans<=HumanSlots(Count);++Humans){
                FIntPoint Population(Humans/2,Humans/2);
                Population[Host]+=Humans%2;
                for(int32 I=0;I<Count;++I){
                    const int32 Side=NextSide(Population,Host);
                    ++Population[Side];
                    TestTrue(TEXT("each reservation keeps both teams within one player"),
                        FMath::Abs(Population.X-Population.Y)<=1);
                }
                TestEqual(TEXT("all reserved slots are filled"),Population.X+Population.Y,Humans+Count);
                TestTrue(TEXT("four authored starts per side suffice"),Population.X<=4 && Population.Y<=4);
            }
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaTeamTimingTest,"ModArena.AI.TeamTiming",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaTeamTimingTest::RunTest(const FString& Parameters)
{
    using ArenaTeams::FTeamTiming;
    FTeamTiming Normal,Replay,Hard,OtherSeed,OtherSlot;
    Normal.Start(7919,1);
    Replay.Start(7919,1);
    Hard.Start(7919,1);
    OtherSeed.Start(9371,1);
    OtherSlot.Start(7919,2);
    bool SeedChanged=false,SlotChanged=false;
    for(int32 I=0;I<64;++I){
        const float Scan=Normal.Scan(false),Reaction=Normal.React(false),Followup=Normal.Followup(false);
        TestTrue(TEXT("repeatable decisions"),Scan==Replay.Scan(false) && Reaction==Replay.React(false) &&
            Followup==Replay.Followup(false));
        TestTrue(TEXT("hard scans sooner"),Hard.Scan(true)<Scan);
        TestTrue(TEXT("hard reacts sooner"),Hard.React(true)<Reaction);
        TestTrue(TEXT("hard attempts sooner"),Hard.Followup(true)<Followup);
        if(OtherSeed.Scan(false)!=Scan) SeedChanged=true;
        if(OtherSlot.Scan(false)!=Scan) SlotChanged=true;
        OtherSeed.React(false); OtherSeed.Followup(false);
        OtherSlot.React(false); OtherSlot.Followup(false);
    }
    TestTrue(TEXT("seed changes scan delays"),SeedChanged);
    TestTrue(TEXT("distinct bot schedules"),SlotChanged);
    return true;
}
#endif
