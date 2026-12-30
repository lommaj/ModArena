#include "ArenaTeamBots.h"
#include "AI/ArenaNavSystem.h"
#include "ArenaGear.h"
#include "ArenaInstance.h"
#include "ArenaMode.h"
#include "FacingWorlds.h"
#include "Conversion/CircuitPlay.h"
#include "Fortress.h"
#include "Maps/BlockPlan.h"
#include "Conversion/RelayMode.h"
#include "Conversion/RelayGrenades.h"
#include "Conversion/RelayBuildables.h"
#include "EngineUtils.h"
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
    struct FLeap { FVector From, To; };
    TArray<FLeap> Leaps;        // one-way jumps over open air (Morpheus)
    void Leap(const FVector& From,const FVector& To)
    {
        const int32 A=Insert(From), B=Insert(To);
        Nodes[A].Neighbors.AddUnique(B);
        Leaps.Add({From,To});
    }
    bool bStacked=false;        // two levels: a drop is one way, a ladder is slow
    static bool Steep(const FVector& A,const FVector& B){ return FMath::Abs(A.Z-B.Z)>200. && FVector::Dist2D(A,B)<200.; }
    static bool Climbs(const FVector& A,const FVector& B)
    {
        const FVector& Low=A.Z<B.Z?A:B;
        return SaltMap::LadderAt(TEXT("Nuke"),Low,Low.Z)!=nullptr;
    }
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
                if(!bStacked || !Steep(Nodes[Last].Point,Point) || Climbs(Nodes[Last].Point,Point)) Nodes[Next].Neighbors.AddUnique(Last);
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

    void Plan(const FVector& From,const FVector& To,TArray<FVector>& Path,const TArray<FVector>* Avoid=nullptr) const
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
                double Step=FVector::Distance(Nodes[At].Point,Nodes[Next].Point);
                if(bStacked && Steep(Nodes[At].Point,Nodes[Next].Point) && Climbs(Nodes[At].Point,Nodes[Next].Point)) Step+=1100.;
                if(Avoid && Avoid->ContainsByPredicate([&](const FVector& P){return P.Equals(Nodes[Next].Point,60.);})) Step+=6000.;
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

enum class ESpire : uint8 { Ground, Seek, Portal, Hold, Recover, Descend };

struct FMember
{
    TWeakObjectPtr<AArenaRunner> Pawn;
    int32 PatrolSide=0;
    int32 OpeningLane=INDEX_NONE;
    TArray<FVector> Path;
    const TArray<FVector>* Avoid=nullptr;
    FVector Destination=FVector::ZeroVector, Last=FVector::ZeroVector;
    bool Planned=false, Guard=false, Down=false;
    ESpire Spire=ESpire::Ground;
    bool Scoped=false;
    float GuardUntil=0,NextGuard=0;
    FArenaBotAim Aim;
    int32 Sortie=0;
    uint8 Duty=Relay::Courier;
    FName CanalOrder=NAME_None;
    float NextDisguise=0,NextBuild=0,BackOffUntil=0;
    float NextTrap=0,NextToss=0;
    FVector ThrowGoal=FVector::ZeroVector;
    int32 FailedSites=0;
    FArenaBotSupply Supply;
    FTeamTiming Timing;
    float Watch=0, Escape=0, NextShot=0, Scan=0, PlanDelay=0;
    bool bLeaping=false;
    FVector LeapTo=FVector::ZeroVector;
    float BackUp=0;        // time left stepping back for a straight run at a gap
    float SupportRetryAt=0;
    int32 Recoveries=0;
#if WITH_EDITOR
    int32 LastRouteMask=-1, LastRecoveries=0;
    bool bSlipped=false;
    bool FirstSight=false;
#endif
    TWeakObjectPtr<AArenaRunner> Focus;
};

// Preserve a dedicated engineer, lookout and infiltrator across lives. The
// assault pair rotates through support and heavy kits at the spawn gate.
static uint8 CanalRole(int32 Seat,int32 Sortie,int32 Team)
{
    switch(Seat){
    case 1: return Relay::Engineer;
    case 2: return Relay::Kite;
    case 3: return Sortie%3==1?Relay::Anchor:Relay::Pyro;
    case 4: return Relay::Spy;
    case 5: return Sortie%2==0?Relay::Mender:((Sortie/2+Team)%2?Relay::Warden:Relay::Weaver);
    default: return Relay::Courier;
    }
}

static void CanalEvent(const ARelayRunner& P,const TCHAR* Event)
{
    UE_LOG(LogTemp,Display,TEXT("CANALBOT id=%d team=%d role=%d event=%s at=%s"),
        P.Scorecard()->GetPlayerId(),P.Scorecard()->Team,int32(P.RelayRole),Event,*P.GetActorLocation().ToCompactString());
}

static void CanalOrder(FMember& Member,const ARelayRunner& P,const TCHAR* Event)
{
    const FName Name(Event);
    if(Member.CanalOrder==Name) return;
    Member.CanalOrder=Name;
    Member.Planned=false;
    CanalEvent(P,Event);
}

// Keep the supply station within walking and wrench range of the gun.
// Both teleport pads sit clear of the objective routes and the entrance
// leads from spawn to the forward hallway. Never bypass the build RPC.
static bool Workshop(FMember& Bot,ARelayRunner& P,AArenaState& State,double Sign,FVector& Goal)
{
    ARelayBuildable* Sites[4]={};
    for(TActorIterator<ARelayBuildable> It(P.GetWorld());It;++It)
        if(It->Builder.Get()==&P && It->Health>0) Sites[int32(It->Kind)]=*It;
    auto* Gun=Sites[0];
    auto* Station=Sites[1];
    const bool Siege=State.AttackDefendGame();
    const FVector Bench=Siege?FVector(Sign*2100,0,0):FVector(Sign*3140,Sign*880,448);
    const FVector Refill=Siege?FVector(Sign*4650,0,0):FVector(Sign*4740,Sign*1386,850);
    const auto At=P.GetActorLocation();
    const auto Close=[&](){ return FVector::Distance(Goal+FVector(0,0,88),At)<50; };
    const auto Cost=[&](int32 Slot){ return ARelayBuildable::MetalCost(ERelayBuildKind(Slot)); };
    const bool Service=Gun && (Gun->Health<Gun->MaxHealth || Gun->Level<3 || Gun->Ammo<=25 ||
        (Gun->Level==3 && Gun->Rockets<5));
    int32 Slot=!Station?1:!Gun?0:Service?0:!Sites[3]?3:!Sites[2]?2:INDEX_NONE;
    if(Slot==INDEX_NONE && Station->Health<Station->MaxHealth) Slot=1;
    if(Slot==INDEX_NONE || State.Elapsed<Bot.BackOffUntil){
        Goal=Siege?Bench:FVector(Sign*4860,Sign*210,0);
        CanalOrder(Bot,P,TEXT("guard"));
        return false;
    }
    Goal=Bench;
    const bool Build=Sites[Slot]==nullptr;
    const int32 Need=Build?Cost(Slot):25;
    if(P.Metal<Need){
        if(!Station) Goal=Siege?FVector(Sign*4650,Sign*1250,0):FVector(Sign*5070,Sign*949,850);
        CanalOrder(Bot,P,TEXT("refill"));
        return Close();
    }
    if(Slot==2) Goal=Refill;
    if(Slot==3) Goal=Siege?FVector(Sign*2800,Sign*700,0):FVector(Sign*2500,Sign*880,448);
    CanalOrder(Bot,P,Build?TEXT("build"):TEXT("service"));
    if(!Close()) return false;
    if(State.Elapsed<Bot.NextBuild) return true;
    if(Build){
        constexpr float AlternateYaw[]={0,60,-60,120,-120,180};
        const float Yaw=(Slot==1?-90.f:90.f)*Sign+AlternateYaw[Bot.FailedSites];
        P.GetController()->SetControlRotation(FRotator(0,Yaw,0));
        const int32 Before=P.Metal;
        P.ServerBuild(uint8(Slot));
        Bot.NextBuild=State.Elapsed+.55f;
        static const TCHAR* Keys[]={TEXT("sentry"),TEXT("dispenser"),TEXT("entrance"),TEXT("exit")};
        if(P.Metal<Before){
            Bot.FailedSites=0;
            CanalEvent(P,Keys[Slot]);
        }else if(++Bot.FailedSites>=UE_ARRAY_COUNT(AlternateYaw)){
            Bot.BackOffUntil=State.Elapsed+7;
            Bot.FailedSites=0;
        }
    }else if(Sites[Slot]->Online(State)){
        auto& Machine=*Sites[Slot];
        const int32 Before=P.Metal;
        const uint8 OldLevel=Machine.Level;
        const auto Look=(Machine.GetActorLocation()-P.Eyes->GetComponentLocation()).Rotation();
        P.GetController()->SetControlRotation(Look);
        P.FaceRotation(Look,0.f);
        P.ServerSelectWeaponSlot(1);
        P.ServerPulse(false);
        if(P.Metal<Before) CanalEvent(P,Machine.Level!=OldLevel?
            (Machine.Level==3?TEXT("level3"):TEXT("level2")):TEXT("wrench"));
        Bot.NextBuild=State.Elapsed+.38f;
    }
    return true;
}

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
    // Casting the Spy's haste unmasks them. Save it for the escape.
    if(Now<Member.SupportRetryAt || !P.SupportReady() || P.DisguiseTeam>=0) return;
    const int32 Team=P.Scorecard()->Team;
    const auto& Flags=Mode.Match->Flags;
    const bool FlagRun=Recover || (Flags.IsValidIndex(1-Team) &&
        (Flags[1-Team].Carrier==P.Scorecard()->GetPlayerId() || (!Member.Guard && Flags[1-Team].ReturnAt>0)));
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
    FVector Foot=P->GetActorLocation()-FVector(0,0,88);
    // A swimmer's capsule floats above the authored bed. Keep route planning
    // on the lower floor while movement owns the vertical swim component.
    const bool Wet=P->GetCharacterMovement()->IsSwimming() && P->GetWorld()->GetGameState<AArenaState>() &&
        P->GetWorld()->GetGameState<AArenaState>()->Layout==TEXT("2Fort");
    if(Wet){
        Foot.Z=0;
        // The pool landing at 226 cm is reached by swimming on; only the decks need a new plan.
        if((Bot.Path.IsEmpty()?Goal:Bot.Path.Last()).Z>300) Bot.Planned=false;
    }
    // Over open air: hold the course of the jump, and never plan a way from a point in the air.
    if(!Graph.Leaps.IsEmpty()){
        if(!P->GetCharacterMovement()->IsMovingOnGround()){
            const FVector Aim=Bot.bLeaping?Bot.LeapTo:Bot.Path.IsEmpty()?Goal:Bot.Path.Last();
            const FVector Way=Aim-Foot-P->GetVelocity()*.3;
            if(Way.Size2D()>40) P->AddMovementInput(Way.GetSafeNormal2D(),1,true);
            Bot.Watch=0;
            Bot.Last=Foot;
#if WITH_EDITOR
            if(!Bot.bLeaping && !Bot.bSlipped){
                Bot.bSlipped=true;
                UE_LOG(LogTemp,Display,TEXT("LEAPLOG off at %s going %s to %s"),*Foot.ToCompactString(),*P->GetVelocity().ToCompactString(),*Aim.ToCompactString());
            }
#endif
            return;
        }
#if WITH_EDITOR
        Bot.bSlipped=false;
        if(Bot.bLeaping) UE_LOG(LogTemp,Display,TEXT("LEAPLOG landed %s wanted %s"),*Foot.ToCompactString(),*Bot.LeapTo.ToCompactString());
#endif
        if(Bot.bLeaping){ Bot.bLeaping=false; Bot.Planned=false; Bot.PlanDelay=0; P->StopJumping(); }
    }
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
            Graph.Plan(Foot,Goal,Bot.Path,Bot.Avoid);
        Bot.Destination=Goal;
        Bot.Planned=true;
        Bot.PlanDelay=.45f;
    }
    while(!Bot.Path.IsEmpty() && FVector::Dist2D(Bot.Path.Last(),Foot)<65 &&
        FMath::Abs(Bot.Path.Last().Z-Foot.Z)<85) Bot.Path.Pop();

    FVector Waypoint=Bot.Path.IsEmpty()?Goal:Bot.Path.Last();
    if(Graph.bStacked){
        // On a ladder the way is up or down. At its foot, walk square into the wall to take hold.
        const auto* Body=Cast<UArenaMovement>(P->GetCharacterMovement());
        const bool On=Body && Body->OnLadder();
        const FVector Middle=Foot+FVector(0,0,88);
        const auto* L=SaltMap::LadderAt(TEXT("Nuke"),On?Middle:FVector(Waypoint.X,Waypoint.Y,Foot.Z),Foot.Z);
        const auto* Near=SaltMap::LadderAt(TEXT("Nuke"),Middle,Foot.Z);
        if(On || (Near && Waypoint.Z-Foot.Z>120.)){
            if(!L) L=Near;
            const bool Up=L && FMath::Abs(Waypoint.Z-L->Top)<FMath::Abs(Waypoint.Z-L->Foot.Z);   // whichever end the way leads to
            if(L) P->AddMovementInput(Up?(FVector(0,0,.7)-L->Out*.72):(On?FVector(0,0,-1):L->Out),1,true);
            Bot.Watch=0;
            Bot.Last=Foot;
            return;
        }
    }
    if(const auto* Gap=Graph.Leaps.FindByPredicate([&](const auto& L){ return L.To.Equals(Waypoint,1.); });
       Gap && FVector::Dist2D(Foot,Gap->To)>300. && FMath::PointDistToSegment(FVector(Foot.X,Foot.Y,0),FVector(Gap->From.X,Gap->From.Y,0),FVector(Gap->To.X,Gap->To.Y,0))<150.){
        // Run at the edge and jump where the floor ends.
        const FVector Way=(Gap->To-Foot).GetSafeNormal2D(), Ahead=Foot+Way*75.;
        FHitResult Floor;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BotLeap),false,P);
        const bool Edge=!P->GetWorld()->LineTraceSingleByChannel(Floor,Ahead+FVector(0,0,50),Ahead-FVector(0,0,90),ECC_Pawn,Query);
        // Sideways speed is kept in the air, so only a straight and full run counts.
        const FVector Speed(P->GetVelocity().X,P->GetVelocity().Y,0);
        const bool Straight=(Speed|Way)>.8*P->GetCharacterMovement()->GetMaxSpeed() && FMath::Abs(Speed|FVector(-Way.Y,Way.X,0))<90.;
        Bot.BackUp-=Dt;
        if(Edge && Straight){
            P->Jump();
            Bot.bLeaping=true;
            Bot.LeapTo=Gap->To;
        }else if(Edge && Bot.BackUp<=0) Bot.BackUp=.45f;
        P->AddMovementInput(Bot.BackUp>0 && !Bot.bLeaping?-Way:Way,1,true);
        Bot.Watch=0;
        Bot.Last=Foot;
        return;
    }
    // Opportunistic pickups must never replace the objective in the route planner.
    const bool Shopping=Supplies && Supplies->BotDetour(P,Waypoint,Dt,Bot.Supply);
    if(!Supplies) Bot.Supply.Stop();
    const FVector To=Waypoint-Foot;
    const FVector Velocity=P->GetVelocity();
    if((Bot.Watch+=Dt)>.55f){
        if(!Shopping && To.Size2D()>94 && FVector::Dist2D(Bot.Last,Foot)<34 && (Wet || P->GetCharacterMovement()->IsMovingOnGround())){
            ++Bot.Recoveries;
            Bot.Escape=.32f;
            Bot.Planned=false;
            if(!Wet && Graph.Leaps.IsEmpty()) P->Jump();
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
    if(!Graph.Leaps.IsEmpty()){
        // Never run off a tower: look for a floor where this step and the present speed lead.
        FCollisionQueryParams Query(SCENE_QUERY_STAT(BotEdge),false,P);
        auto Floor=[&](const FVector& At){
            FHitResult Hit;
            return P->GetWorld()->LineTraceSingleByChannel(Hit,At+FVector(0,0,50),At-FVector(0,0,110),ECC_Pawn,Query);
        };
        const FVector Drift(Velocity.X*.16,Velocity.Y*.16,0);
        if(!Floor(Foot+Drift+Direction*70.)){
            if(!Floor(Foot+Drift)) Direction=-Velocity.GetSafeNormal2D();
            else if(Floor(Foot+Drift-Direction*70.)) Direction*=-1.;
            else return;
            P->AddMovementInput(Direction,1,true);
            return;
        }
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
    if(Other->InvisTime>0 && Mode.Match->Layout==TEXT("FacingWorlds")) return false;
    if(const auto* Spy=Cast<ARelayRunner>(Other)){
        if(Spy->bFeigning || (P->Scorecard() && Spy->DisguiseTeam==P->Scorecard()->Team)) return false;
    }
    if(Mode.Match->bRunnerDeathmatch && !Contestant(Mode,Other)) return false;
    return Card && !Card->IsOnlyASpectator() && (!Mode.Match->TeamGame() || Card->Team!=P->Scorecard()->Team);
}

// Trigger only on visible opponents. The bot remembers its own traps but
// cannot see hidden players through a wall, a disguise or a feigned death.
static void CheckTraps(AArenaMode& Mode,ARelayRunner& P)
{
    for(TActorIterator<ARelayDetpipe> It(P.GetWorld());It;++It){
        if(It->Thrower.Get()!=&P || !It->bStuck) continue;
        for(AArenaRunner* Other:Mode.Players){
            if(!Rival(Mode,&P,Other) || FVector::DistSquared(It->GetActorLocation(),Other->GetActorLocation())>225.*225.) continue;
            if(!RelayBlast::Reaches(*Other,It->GetActorLocation(),&P) ||
               !RelayBlast::Reaches(*Other,P.Eyes->GetComponentLocation(),&P)) continue;
            P.ServerDetonatePipes();
            return;
        }
    }
}

static bool GiveAid(AArenaMode& Mode,FMember& Bot,ARelayRunner& P)
{
    if(Bot.NextShot>0 || P.Grace>0 || P.ReloadEnd || P.PrimeStartedAt>=0) return false;
    const bool Medic=P.RelayRole==Relay::Mender;
    if(!Medic && P.RelayRole!=Relay::Pyro) return false;
    const FVector Eye=P.Eyes->GetComponentLocation();
    for(AArenaRunner* Runner:Mode.Players){
        auto* Mate=Cast<ARelayRunner>(Runner);
        if(!IsValid(Mate) || Mate==&P || !Mate->Scorecard() || Mate->Health<=0 || Mate->Frozen ||
           Mate->Scorecard()->Team!=P.Scorecard()->Team || Mate->bFeigning) continue;
        const double Now=Mode.Match->GetServerWorldTimeSeconds();
        if(Mate->BurningUntil<=Now && !(Medic && (Mate->Health<Mate->MaxHP() || Mate->InfectedUntil>Now ||
            Mate->ConcussedUntil>Now || Mate->SlowUntil>Now))) continue;
        const FVector Delta=Mate->GetActorLocation()+FVector(0,0,30)-Eye;
        if(Delta.SizeSquared()>(Medic?185.*185.:430.*430.) || !RelayBlast::Reaches(*Mate,Eye,&P)) continue;
        P.GetController()->SetControlRotation(Delta.Rotation());
        if(P.RelayWeaponSlot!=uint8(Medic)) P.ServerSelectWeaponSlot(uint8(Medic));
        P.ServerPulse(!Medic);
        Bot.NextShot=.55f;
        return true;
    }
    return false;
}

// Prime the ordinary player grenade, remember the last observed position,
// then release with enough fuse for a short bounce. Never synthesize stock.
static bool Toss(FMember& Bot,ARelayRunner& P,AArenaState& State,AArenaRunner* Enemy,bool Ready)
{
    const FVector Eye=P.GetActorLocation()+FVector(0,0,58);
    const double Range=Enemy?FVector::Dist2D(Eye,Enemy->GetActorLocation()):0.;
    if(P.PrimeStartedAt<0){
        if(!Enemy || !Ready || !P.GrenadeStock || State.Elapsed<Bot.NextToss || P.DisguiseTeam>=0 ||
           P.Grace>0 || Range<620. || Range>1140. || P.bFeigning || P.RelayRole==Relay::Kite) return false;
        Bot.ThrowGoal=Enemy->GetActorLocation();
        P.ServerPrimeGrenade(true);
        Bot.NextToss=State.Elapsed+11.f+.45f*(P.Slot%5);
        return false;
    }
    if(Enemy && Range>490. && Range<1210.) Bot.ThrowGoal=Enemy->GetActorLocation();
    FVector Aim=Bot.ThrowGoal-Eye;
    const double Flight=FMath::Clamp(Aim.Size2D()/1040.,.5,1.15);
    if(State.GetServerWorldTimeSeconds()-P.PrimeStartedAt<3.82-Flight) return false;
    if(Aim.Size2D()<380.) Aim=P.GetControlRotation().Vector().GetSafeNormal2D()*820.;
    Aim.Z+=490.*Flight*Flight-220.*Flight;
    P.GetController()->SetControlRotation(Aim.Rotation());
    P.ServerPrimeGrenade(false);
    Bot.NextShot=.25f;
    return true;
}

// Check the upper torso over low stone cover. Aim sees precisely the same
// sample as the visibility trace and still needs two observations to fire.
static FVector SightPoint(const AArenaRunner& Other,bool Scoped)
{
    return Other.GetActorLocation()+FVector(0,0,Scoped?39.:0.);
}

static AArenaRunner* VisibleEnemy(AArenaMode& Mode,AArenaRunner* P,int32 Thief,bool Scoped)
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
        const FVector At=SightPoint(*Other,Scoped);
        const double Range=FVector::DistSquared(Eye,At);
        if(Range>2650.*2650.){
            if(!Scoped || Range>8000.*8000. ||
               (At-Eye).GetSafeNormal().X*FMath::Sign(Eye.X)>-.55) continue;
        }
        if(Full && !Scoped){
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

// Recoveries take precedence over a firing position. Portal approaches are
// part of the floor graph. Receivers use local steering on their own deck.
static ESpire SpireOrder(FMember& Bot,AArenaRunner& P,const AArenaState& State,int32 Side,
                        bool Carrying,bool Recover,uint8 Slot,FVector& Goal)
{
    const FVector At=P.GetActorLocation();
    const bool Grounded=P.GetCharacterMovement()->IsMovingOnGround();
    const bool Upstairs=FMath::Abs(At.X)>3300 && At.Z>1180;
    if(Bot.Spire==ESpire::Descend && (!Grounded || Upstairs)) return ESpire::Descend;
    const double Home=Side?1.:-1.;
    const auto& Away=State.Flags[1-Side];
    const bool Pickup=!Carrying && !Recover && !Bot.Guard && Away.ReturnAt>0;
    if(!Carrying && (Recover || Pickup)){
        Goal=Recover?State.Flags[Side].Position:Away.Position;
        if(Recover && State.Flags[Side].Carrier>=0) Goal.Z-=88;
        if(FMath::Abs(Goal.X)>3300 && Goal.Z>=FacingWorlds::Mid-90){
            const bool Upper=Goal.Z>=FacingWorlds::Roof-90;
            if(!Upstairs){
                Goal=FacingWorlds::Portal(FMath::Sign(Goal.X),Upper);
                return ESpire::Portal;
            }
            if(At.X*Goal.X>0 && Upper==(At.Z>=FacingWorlds::Roof))
                return ESpire::Recover;
        }
    }else if(Bot.Guard && !Carrying && State.Elapsed>=Bot.NextGuard && State.bFromLobby){
        const auto* Gear=P.FindComponentByClass<UArenaGear>();
        if(Gear && Gear->Charges(Slot)!=0){
            if(!Upstairs){
                Goal=FacingWorlds::Portal(Home,true);
                return ESpire::Portal;
            }
            if(At.X*Home>0 && At.Z>=FacingWorlds::Roof &&
               (Bot.Spire!=ESpire::Hold || State.Elapsed<Bot.GuardUntil)){
                Goal=FacingWorlds::Overwatch(Home);
                return ESpire::Hold;
            }
        }else if(!Upstairs){
            const auto* Pool=State.FindComponentByClass<UArenaGearPool>();
            if(Pool && Pool->FacingSniperReady(Home)){
                Goal=ArenaGear::FacingSniperPoint(Home)-FVector(0,0,76);
                return ESpire::Seek;
            }
        }
    }
    return Upstairs && Grounded?ESpire::Descend:ESpire::Ground;
}

static void ChangeSpireOrder(FMember& Bot,AArenaRunner& P,ESpire Order,float Now)
{
    if(Order==Bot.Spire) return;
    if(Order==ESpire::Hold) Bot.GuardUntil=Now+22.f;
    if(Bot.Spire==ESpire::Hold && Order==ESpire::Descend) Bot.NextGuard=Now+8.f;
    Bot.Spire=Order;
    Bot.Planned=false;
    Bot.Path.Reset();
    Bot.Watch=Bot.Escape=Bot.Scan=0;
    Bot.Focus.Reset();
    Bot.Aim.Lose();
    Bot.Supply.Stop();
    P.StopJumping();
    const TCHAR* Event=Order==ESpire::Seek?TEXT("seek"):Order==ESpire::Portal?TEXT("portal"):
        Order==ESpire::Hold?TEXT("hold"):Order==ESpire::Recover?TEXT("recover"):
        Order==ESpire::Descend?TEXT("descend"):TEXT("ground");
    UE_LOG(LogTemp,Display,TEXT("FACEBOT id=%d event=%s at=%s"),P.Scorecard()->GetPlayerId(),
        Event,*P.GetActorLocation().ToCompactString());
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
    bool FaceMatch=false, FaceRecovery=false, CanalMatch=false;
    bool Knockoff=false, Launched=false, Dived=false, Surfaced=false, Exited=false;
    float WetTime=0;
    int32 LaneMask=0;
    bool ObserveRoutes=false;
    bool ObserveOpening=false;
#endif
    int32 IceRound=1, SaltPhase=0, PistolStarts=0, Purchases=0, Retained=0, ArmorBuys=0, LiveRounds=0, Contacts=0;
    bool ReachedSite=false;
    FTimerHandle Proof;
};

void AArenaMode::ObserveBotObjective(const TCHAR* Event,int32 ActorId,int32 Value)
{
    // Death and the defender touching the dropped flag can resolve before
    // the next AI tick. Count the actual events, including their actors.
    if(!TeamBots || !TeamBots->Test || Value!=0) return;
    auto& S=*TeamBots;
    if(ActorId==10001 && FCString::Strcmp(Event,TEXT("objective.take"))==0) S.Took=true;
    if(!S.Defense || !S.Took) return;
    if(ActorId==10001 && FCString::Strcmp(Event,TEXT("objective.drop"))==0){
        S.Dropped=true;
        S.DropTime=S.Time;
    }
    if(S.Dropped && ActorId==10002 && FCString::Strcmp(Event,TEXT("objective.return"))==0 &&
       S.Time-S.DropTime<12.f) S.Returned=true;
}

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
    const bool Siege=Match->AttackDefendGame() && Fortress && IsA<ARelayMode>() && !Match->ControlPoints.IsEmpty();
    const bool SoloDM=SoloDeathmatch(*this);
    const bool FreeForAll=SoloDM || ListenDM;
    if(FreeForAll && Match->BotSlots<=0) return;
    const bool Deathmatch=FreeForAll || Match->Playlist=="TDM";
    const bool Ice=Match->FreezeGame();
    auto* Salt=Cast<ASaltRunState>(Match.Get());
    if(Match->bLobbyOpen || (!Ice && !Salt && !Capture && !Deathmatch && !Siege) ||
        (Capture && Match->Flags.Num()!=2)) return;
    if(!TeamBots){
        TeamBots=MakeShared<FArenaTeamBotSession>();
        auto& S=*TeamBots;
        S.Defense=!Listen && Capture && FParse::Param(FCommandLine::Get(),TEXT("TeamBotDefense"));
        S.Test=S.Defense || (!Listen && FParse::Param(FCommandLine::Get(),TEXT("TeamBotTest")));
        S.Relay=!S.Test && (Capture || Siege) && Fortress && IsA<ARelayMode>();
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
            S.Graph.bStacked=SaltMap::Stacked(Match->Layout);
            if(const auto* Lanes=SaltMap::Routes(Match->Layout)){
                for(const auto& Lane:*Lanes) S.Graph.Connect(Lane);
            }else Saltworks::VisitRoutes([&](const TArray<FVector>& Lane){S.Graph.Connect(Lane);});
        }else if(Fortress) S.Graph.Build(*Fortress);
        else if(const auto* Block=BlockPlan::Find(Match->Layout)){
            for(const auto& Lane:Block->Lanes) S.Graph.Connect(Lane);
            for(const auto& Gap:Block->Jumps) S.Graph.Leap(Gap[0],Gap[1]);
        }
        else if(Match->Layout=="FacingWorlds")
            FacingWorlds::Paths([&](const TArray<FVector>& Points){ S.Graph.Connect(Points); });

        // Capture practice isolates one courier. Defense adds one counterplayer
        // who engages only once the courier picks up the flag.
        const bool Crew=S.Relay && CastChecked<ARelayMode>(this)->bFullCrew;
        bool Benchmark=false;
#if WITH_EDITOR
        Benchmark=ActiveBenchmark(*this);
        S.FaceMatch=!Listen && !S.Test && Capture && Match->Layout=="FacingWorlds" &&
            FParse::Param(FCommandLine::Get(),TEXT("FaceMatch"));
        S.CanalMatch=!Listen && Crew && Match->Layout=="2Fort" &&
            FParse::Param(FCommandLine::Get(),TEXT("CanalMatch"));
        S.Knockoff=S.Test && Capture && Match->Layout=="2Fort" &&
            FParse::Param(FCommandLine::Get(),TEXT("FortKnockoff"));
        if(S.FaceMatch || S.CanalMatch){
            // Remove the passive local viewer from the roster and all target lists.
            for(AArenaRunner* Viewer:Players){
                Viewer->GetCharacterMovement()->DisableMovement();
                Viewer->SetActorEnableCollision(false);
                Viewer->SetActorLocation(FVector(0,0,5200));
            }
            Players.Reset();
            // Keep the round active for the entire measurement window.
            Match->Rules.Goal=30;
            S.FaceRecovery=S.FaceMatch && FParse::Param(FCommandLine::Get(),TEXT("FaceRecovery"));
            if(S.FaceRecovery){
                for(int32 T=0;T<2;++T){
                    Match->Flags[T].Position=FVector(T?3880:-3880,0,T?FacingWorlds::Roof:FacingWorlds::Mid);
                    Match->Flags[T].ReturnAt=Match->Elapsed+15.f;
                }
            }
        }
#endif
        bool Even=false;
        int32 Swap=0;
#if WITH_EDITOR
        // Balance tests on block maps: another seed, six active bots a side, or the idle player on Blue.
        if(Crew && BlockPlan::Find(Match->Layout)){
            FParse::Value(FCommandLine::Get(),TEXT("BotSeed="),Seed);
            Even=FParse::Param(FCommandLine::Get(),TEXT("EvenCrew"));
            Swap=FParse::Param(FCommandLine::Get(),TEXT("SwapCrew"))?1:0;
            for(AArenaRunner* Viewer:Players){
                if(Even){
                    Viewer->GetCharacterMovement()->DisableMovement();
                    Viewer->SetActorEnableCollision(false);
                    Viewer->SetActorLocation(FVector(0,0,5200));
                }else if(Swap && Viewer->Scorecard()){
                    Viewer->Scorecard()->Team=1;
                    ResetRunner(Viewer);
                }
            }
            if(Even) Players.Reset();
            else Swap=0;
        }
#endif
        const int32 Count=
#if WITH_EDITOR
            S.CanalMatch || Even?12:S.FaceMatch?8:
#endif
            Listen?FMath::Clamp(Match->BotSlots,0,FMath::Clamp(MaxRoster-Players.Num(),0,MaxBots)):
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
            TEXT("Flake"),TEXT("Junco"),TEXT("Crest"),TEXT("Otter"),TEXT("Mint"),TEXT("Finch")};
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
#if WITH_EDITOR
            if(S.FaceMatch || S.CanalMatch || Even) Slot=Index-1;
#endif
            while(ListenTeam && Players.ContainsByPredicate([Slot](const auto& Other){return Other->Slot==Slot;})) ++Slot;
            const int Side=FreeForAll?-1:ListenTeam?NextSide(CountSides(*this),HostSide):(Slot+HostSide+Swap)%2;
            const bool CanalCrew=Crew && Match->Layout==TEXT("2Fort");
            const uint8 Duty=Siege && Slot/2==1?uint8(Relay::Engineer):(CanalCrew || (Siege && Crew))?CanalRole(Slot/2,0,Side):
                Crew?uint8(Slot/2):uint8(Slot==3 || (S.Defense && Slot==2));
            const bool Guard=Capture && (CanalCrew?Duty==Relay::Engineer:Duty==Relay::Warden);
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
#if WITH_EDITOR
    if(S.FaceMatch){
        for(AArenaRunner* Bot:Players){
            const FVector Loc=Bot->GetActorLocation();
            if(Bot->Health>0 && FMath::Abs(Loc.X)<260 && FMath::Abs(Loc.Y)>350){
                const int32 Key=2*Bot->Scorecard()->Team+(Loc.Y>0);
                if(!(S.LaneMask & (1<<Key))){
                    UE_LOG(LogTemp,Display,TEXT("FACE crossing side=%d lane=%d seconds=%.2f"),Key/2,Key%2,S.Time);
                    S.LaneMask|=1<<Key;
                }
            }
        }
        if((S.FaceRecovery && ((Match->Flags[0].Home() && Match->Flags[1].Home()) || S.Time>=14.f)) ||
           (!S.FaceRecovery && S.Time>=90.f)){
            UE_LOG(LogTemp,Display,TEXT("FACE finished seconds=%.2f lanes=%d score=%d-%d home=%d,%d"),
                S.Time,S.LaneMask,Match->TeamScores.X,Match->TeamScores.Y,Match->Flags[0].Home(),Match->Flags[1].Home());
            FPlatformMisc::RequestExit(false);
            return;
        }
    }
#endif
    const bool FacingMap=Match->Layout==TEXT("FacingWorlds");
    bool KegClaimed[2]={};
    const bool SpireCTF=FacingMap && Capture && !S.Test && !Ice;
    const bool CanalCrew=S.Relay && Match->Layout==TEXT("2Fort") && CastChecked<ARelayMode>(this)->bFullCrew;
    // Keep a flag theft from pulling the entire attacking team off the
    // bridge. The nearest available runner helps the guard intercept.
    AArenaRunner* Interceptor[2]={};
    if(SpireCTF || CanalCrew){
        FIntPoint Assigned(0,0);
        for(auto& Bot:S.Members){
            auto* Candidate=Bot.Pawn.Get();
            if(!Candidate || !Candidate->Scorecard() || !Candidate->GetController()) continue;
            const int32 T=Candidate->Scorecard()->Team;
            if(!Match->Flags.IsValidIndex(T)) continue;
            // Count fallen teammates so a respawn cannot change the defender.
            // Set the role before picking an interceptor, even on a rejoin.
            if(SpireCTF) Bot.Guard=Assigned[T]++==1;
            if(CanalCrew && (Bot.Duty==Relay::Kite || Bot.Duty==Relay::Spy)) continue;
            if(Candidate->Health<=0 || Bot.Guard || Match->Flags[T].Home() ||
               Match->Flags[1-T].Carrier==Candidate->Scorecard()->GetPlayerId()) continue;
            const FVector Where=Match->Flags[T].Position;
            if(!Interceptor[T] || FVector::DistSquared(Candidate->GetActorLocation(),Where)<
                                  FVector::DistSquared(Interceptor[T]->GetActorLocation(),Where))
                Interceptor[T]=Candidate;
        }
    }
    const uint8 Precision=SpireCTF && ArenaCatalog::IsCircuit(Match)?uint8(CircuitPlay::Needle):uint8(7);
    for(auto& Member:S.Members){
        auto* P=Member.Pawn.Get();
        if(!P || !P->Scorecard() || !P->GetController()) continue;
        if(P->Health<=0){
            Member.Down=true;
            Member.Spire=ESpire::Ground;
            Member.Scoped=false;
            Member.NextGuard=0;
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
            if(CanalCrew || (Full && Siege)){
                Member.Duty=CanalRole(P->Slot/2,Member.Sortie,P->Scorecard()->Team);
                Member.CanalOrder=NAME_None;
            }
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
#if WITH_EDITOR
        if(S.Knockoff && Carrying){
            if(!S.Launched && FMath::Abs(At.X)<110 && At.Z>380 && P->GetCharacterMovement()->IsMovingOnGround()){
                S.Launched=true;
                P->LaunchCharacter(FVector(0,1090,685),true,true);
                UE_LOG(LogTemp,Display,TEXT("CANALBOT knockoff launch at=%s"),*At.ToCompactString());
            }
            if(S.Launched && P->GetCharacterMovement()->IsSwimming()){
                S.WetTime+=Dt;
                if(S.WetTime<=Dt) UE_LOG(LogTemp,Display,TEXT("CANALBOT splash at=%s"),*At.ToCompactString());
                if(S.WetTime<.45f) P->AddMovementInput(-FVector::UpVector,1,true);
                if(At.Z+66<214 && S.WetTime>.2f) S.Dived=true;
                if(S.Dived && S.WetTime>.7f && At.Z+66>214) S.Surfaced=true;
            }
            if(S.Surfaced && !S.Exited && FMath::Abs(At.X)>2400 && P->GetCharacterMovement()->IsMovingOnGround()){
                S.Exited=true;
                UE_LOG(LogTemp,Display,TEXT("CANALBOT knockoff recovered at=%s wet=%.2fs"),*At.ToCompactString(),S.WetTime);
            }
        }
#endif
        const bool Recover=Capture && !Match->Flags[Side].Home() &&
            (Member.Guard || (!Carrying && ((!SpireCTF && !CanalCrew) || Interceptor[Side]==P)));
        const double Sign=Side?1.:-1.;
        const FVector Perch(Sign*2260.,Sign*270.,850.);
        const bool Kite=CanalCrew && Member.Duty==Relay::Kite && !Carrying;
        const bool OnPerch=Kite && FVector::Dist2D(At,Perch)<105 && FMath::Abs(At.Z-938.)<85;
        if(RelayPawn && Member.Duty==Relay::Spy && !Carrying && RelayPawn->DisguiseTeam<0 &&
           Match->Elapsed>=Member.NextDisguise && !Member.Focus.IsValid()){
            constexpr uint8 Guises[]={Relay::Anchor,Relay::Mender,Relay::Engineer,Relay::Courier};
            RelayPawn->ServerSelectDisguise(Guises[(Member.Sortie+Side)%4]);
            Member.NextDisguise=Match->Elapsed+6.f;
            if(RelayPawn->DisguiseTeam==Enemy) CanalEvent(*RelayPawn,TEXT("disguise"));
        }
        FVector SpireGoal=FVector::ZeroVector;
        if(FacingMap){
            const auto Order=SpireCTF?SpireOrder(Member,*P,*Match,Side,Carrying,Recover,Precision,SpireGoal):
                (Member.Spire==ESpire::Descend || (FMath::Abs(At.X)>3300 && At.Z>1180)) &&
                (At.Z>=1170 || !P->GetCharacterMovement()->IsMovingOnGround())?ESpire::Descend:ESpire::Ground;
            ChangeSpireOrder(Member,*P,Order,Match->Elapsed);
        }
        auto* Rifle=Member.Spire==ESpire::Hold?P->FindComponentByClass<UArenaGear>():nullptr;
        const bool Scoped=OnPerch || (Rifle && FVector::Dist2D(SpireGoal,At)<105 &&
            P->GetCharacterMovement()->IsMovingOnGround() && Rifle->SelectBotSlot(Precision));
        if(Member.Scoped!=Scoped){
            Member.Scoped=Scoped;
            if(OnPerch) CanalEvent(*RelayPawn,TEXT("perch"));
            Member.Scan=0;
            Member.Focus.Reset();
            Member.Aim.Lose();
        }
        const bool Engage=!S.Test || !Capture || (S.Defense && Member.Guard && Thief>=0);
        if((Member.Scan-=Dt)<=0){
            Member.Scan=Deathmatch?Member.Timing.Scan(bHard):Full?.16f:.095f;
            auto* Target=Engage?VisibleEnemy(*this,P,Thief,Scoped):nullptr;
#if WITH_EDITOR
            if(S.ObserveOpening && Target && !Member.FirstSight){
                Member.FirstSight=true;
                UE_LOG(LogTemp,Display,TEXT("RIVAL_SIGHT id=%d target=%d ms=%d x=%.1f y=%.1f range=%.1f"),
                    P->Scorecard()->GetPlayerId(),Target->Scorecard()->GetPlayerId(),FMath::RoundToInt(Match->Elapsed*1000.f),
                    At.X,At.Y,FVector::Dist2D(At,Target->GetActorLocation()));
            }
#endif
            if(RelayPawn){
                RelaySupport(*this,Member,*RelayPawn,Target!=nullptr,Recover);
                if(RelayPawn->RelayRole==Relay::Warden) CheckTraps(*this,*RelayPawn);
                if(RelayPawn->RelayRole==Relay::Kite){
                    const bool Zoom=Target && !Carrying && !RelayPawn->ReloadEnd &&
                        FVector::DistSquared(At,Target->GetActorLocation())>850.*850.;
                    if(Zoom!=(RelayPawn->ScopeStart>=0)) RelayPawn->ServerHandling(false,Zoom);
                }
            }
            if(Target) Member.Aim.Observe(Target->GetUniqueID(),SightPoint(*Target,Scoped),P->GetControlRotation(),bHard,Match->BeamGame());
            if(Target!=Member.Focus.Get()){
                Member.Focus=Target;
                const float Reaction=Scoped?(bHard?.48f:.65f):Deathmatch?Member.Timing.React(bHard):
                    Full?.42f+.035f*Member.Duty:((Salt || Ice)?.52f:.22f)+P->Slot*.038f;
                Member.NextShot=FMath::Max(Member.NextShot,Reaction);
            }
        }
        auto* Target=Member.Focus.Get();
        if(!Engage || !Rival(*this,P,Target)){
            Member.Aim.Lose();
            if((ListenDM || FacingMap) && (Target || Member.Focus.IsStale())){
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
                    const auto& Net=Salt->HostageNet;
                    const bool Open0=!Net.bRescued0 && Net.Carrier0==INDEX_NONE, Open1=!Net.bRescued1 && Net.Carrier1==INDEX_NONE;
                    const int32 Pick=(P->Slot/2+Salt->Round)%2;        // split between the two hostages
                    const int32 HIdx=(Pick?Open1:Open0)?Pick:(Open0?0:1);
                    Goal=HIdx==0?FVector(Salt->HostageNet.Pos0):FVector(Salt->HostageNet.Pos1);
                }
            }else{
                const bool Defend=Side!=Salt->Attacking;
                // Split between the sites. A defender rotates to a contested
                // objective when the other lane is breached.
                int32 Site=(P->Slot/2+Salt->Round-1)%2;
                if(Defend && Salt->Site>=0) Site=Salt->Site;
                Goal=SaltMap::Site(Match->Layout,Site);
                if(S.Graph.bStacked) Member.Avoid=&SaltMap::Detour(Match->Layout,P->Slot+Salt->Round);
                if(FVector::Dist2D(At,Goal)<SaltMap::SiteRadius(Match->Layout) && FMath::Abs(At.Z-88-Goal.Z)<180) S.ReachedSite=true;
            }
        }else if(Ice){
            Goal=IceGoal(*this,P,Target,Hold);
        }else if(Siege && RelayPawn && Member.Duty==Relay::Engineer && !BlockPlan::Find(Match->Layout)){     // the fixed building spots belong to the old map
            Hold=Workshop(Member,*RelayPawn,*Match,Sign,Goal);
        }else if(Siege){
            const auto* ActiveStage=Match->ControlPoints.FindByPredicate([Attack=Fortress->AttackerTeam==1?1:0](const auto& CP){return CP.OwnerTeam!=Attack;});
            Goal=ActiveStage?FVector(ActiveStage->Position):At;
        }else if(Match->DominationGame() && !Match->ControlPoints.IsEmpty()){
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
        }else if(CanalCrew){
            const auto& Away=Match->Flags[Enemy];
            if(Carrying){
                Goal=CaptureZones[Side];
                CanalOrder(Member,*RelayPawn,TEXT("carry"));
            }else if(Recover){
                // The flag supplies the live interception point. The lookout
                // remains at the slit and the infiltrator continues attacking.
                Goal=Match->Flags[Side].Position;
                if(Thief>=0) Goal.Z-=88;
                CanalOrder(Member,*RelayPawn,TEXT("intercept"));
            }else if(Kite){
                Goal=Perch;
                CanalOrder(Member,*RelayPawn,TEXT("battlement"));
                if(OnPerch){
                    Goal=FVector(0,0,500);
                    Hold=true;
                }
            }else if(Member.Guard){
                Hold=Workshop(Member,*RelayPawn,*Match,Sign,Goal);
            }else if(Away.ReturnAt>0){
                Goal=Away.Position;
                CanalOrder(Member,*RelayPawn,TEXT("retrieve"));
            }else if(Away.Carrier>=0){
                // Stage ahead of the carrier on a connected waypoint, leaving
                // the capture disc and narrow ramp turns free for their run.
                const FVector Carrier=Away.Position;
                const double K=Carrier.Y<0?-1.:1.;
                if(Carrier.Z>800 && Carrier.X*Sign>2000)
                    Goal=FVector(Sign*2520,K*440,850);
                else if(Carrier.X*Sign>1450)
                    Goal=FVector(Sign*3140,K*870,850);
                else if(Carrier.Z<300)
                    Goal=FVector(Sign*2200,K*880,0);
                else Goal=FVector(Sign*1690,K*880,360);
                CanalOrder(Member,*RelayPawn,TEXT("escort"));
            }else{
                // Disguised infiltrators take the lower approach. The assault
                // and support pair use the bridge, swapping lanes on respawn.
                const bool Drain=Member.Duty==Relay::Spy || (Member.Duty==Relay::Courier && Member.Sortie%2);
                const double K=(Member.Sortie+Side+P->Slot/2)%2?1.:-1.;
                Goal=At.X*Sign>0?(Drain?FVector(-Sign*1290,K*880,0):FVector(-Sign*1290,0,360)):HomeFlags[Enemy];
                CanalOrder(Member,*RelayPawn,TEXT("raid"));
            }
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
            else if(SpireCTF && Match->Flags[Enemy].Carrier>=0){
                // Cover the return lane ahead of the carrier. Keep off their
                // exact waypoint so a teammate never body-blocks the run home.
                const FVector Carrier=Match->Flags[Enemy].Position;
                const double K=Carrier.Y<0?-1.:1.;
                if(Carrier.X*HomeFlags[Side].X<0)
                    Goal=FVector(0,K*(FacingWorlds::Lane+205),FacingWorlds::Crest);
                else
                    Goal=FVector(Side?3070.:-3070.,K*(FacingWorlds::Lane+205),0);
            }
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
        // The lateral crest link is optional. Send at most one outbound
        // runner per team across it while the Keg is available.
        const bool SeekKeg=SpireCTF && Match->bFromLobby && !Member.Guard && !Recover && !Carrying &&
            Match->Flags[Enemy].Home() && Member.Spire==ESpire::Ground && !KegClaimed[Side] &&
            Match->PickupAvailable && ArenaGear::SupplyGain(Match->Layout,P->Health)>0 &&
            FMath::Abs(At.X)<=FacingWorlds::Foot && At.X*(Side?1.:-1.)>=-100.;
        if(SeekKeg){
            Goal=Match->HealthItemPos;
            KegClaimed[Side]=true;
        }
        if(Member.Spire==ESpire::Portal || Member.Spire==ESpire::Seek){
            Goal=SpireGoal;
        }else if(Member.Spire==ESpire::Hold || Member.Spire==ESpire::Recover){
            // Steer on the deck without pulling the goal back onto the graph
            // below. Brake early at the firing line to keep clear of the rail.
            const FVector To=SpireGoal-At;
            if(To.Size2D()>30) P->AddMovementInput((To-P->GetVelocity()*.085).GetSafeNormal2D(),1,true);
            Goal=Member.Spire==ESpire::Hold?FacingWorlds::Overwatch(Side?-1.:1.)+FVector(0,0,88):SpireGoal;
            Hold=true;
        }else if(Member.Spire==ESpire::Descend && !Hold){
            // A portal can interrupt any plan. Clear the parapet near the
            // middle, then steer diagonally so the landing misses the fissure.
            const double X=FMath::Abs(At.X);
            const double K=(P->Slot%2)?1.:-1.;
            const bool OnLedge=X>3420 && At.Z>1180;
            Goal=FVector(FMath::Sign(At.X)*(OnLedge?3060.:2490.),K*(OnLedge?215.:850.),0);
            P->AddMovementInput((Goal-At).GetSafeNormal2D(),1,true);
            if(OnLedge && X<3810 && P->GetCharacterMovement()->IsMovingOnGround()) P->Jump();
            Hold=true;
        }
#if WITH_EDITOR
        // Simulate late air control. Resume steering at first water contact.
        if(S.Knockoff && S.Launched && S.WetTime==0 && Carrying && At.Z>200) Hold=true;
#endif
        if(!Hold){
            const bool Seek=!CanalCrew && !SeekKeg && Member.Spire==ESpire::Ground && !Ice && !Salt && Match->bFromLobby && FArenaBotSupply::MayLeaveRoute(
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
        const FRotator Look=Target?Member.Aim.Track(Dt,P->Eyes->GetComponentLocation(),bHard,Match->BeamGame(),0.,Scoped):(Goal-At).Rotation();
        P->GetController()->SetControlRotation(Look);
        P->FaceRotation(Look,Dt);
        const double ShotRange=Target?FVector::Distance(At,Target->GetActorLocation()):0.;
        const bool Sneaking=RelayPawn && Member.Duty==Relay::Spy && RelayPawn->DisguiseTeam==Enemy &&
            !Carrying && !Recover && ShotRange>570;
        if((CanalCrew || Siege) && RelayPawn && Member.Duty==Relay::Engineer && RelayPawn->RelayWeaponSlot==1 &&
           (!Hold || Member.CanalOrder!=TEXT("service") || Target))
            RelayPawn->ServerSelectWeaponSlot(0);
        if(RelayPawn && !Carrying && !Target && GiveAid(*this,Member,*RelayPawn)) continue;
        if(RelayPawn && Toss(Member,*RelayPawn,*Match,Target,
            !Sneaking && !Carrying && !Scoped && Member.Aim.Ready() && Member.NextShot<=0)) continue;
        if(Target && !Sneaking && Member.NextShot<=0 && P->Grace<=0 && Member.Aim.Ready()){
            // Only the standard player action resolves the trace, obstruction,
            // cooldown, team checks, damage and score.
            auto* Trader=Salt?CastChecked<ASaltRunner>(P):nullptr;
            const bool Prism=Trader && Trader->Kit==2;
            const int32 Before=Target->Health;
            if(auto* Gear=P->FindComponentByClass<UArenaGear>(); Gear && !Scoped)
                Gear->SelectForBot(FVector::Distance(At,Target->GetActorLocation()));
            // A Warden can stop a sprint. A Courier can earn back time
            // toward the next team haste while support is cooling down.
            const auto* Rival=RelayPawn?Cast<ARelayRunner>(Target):nullptr;
            const bool Counter=Rival && (RelayPawn->RelayRole==Relay::Warden?Rival->HasteUntil>Match->Elapsed:
                RelayPawn->RelayRole==Relay::Mender?RelayPawn->Health<=92:
                RelayPawn->RelayRole==Relay::Weaver?Rival->SupportReady():
                RelayPawn->RelayRole==Relay::Courier?RelayPawn->ReadyAt>Match->Elapsed+2.f:Rival->Barrier>0);
            // The Circuit scope uses the same heavy command as a human's
            // zoomed shot. The base Prism keeps its usual primary trigger.
            bool Alternate=Counter || (Scoped && Precision==CircuitPlay::Needle);
            if(RelayPawn){
                if(Member.Duty==Relay::Pyro || Member.Duty==Relay::Spy || Member.Duty==Relay::Mender){
                    const uint8 Weapon=Member.Duty==Relay::Pyro?uint8(ShotRange>1090):uint8(ShotRange<145);
                    if(RelayPawn->RelayWeaponSlot!=Weapon &&
                       (!Weapon || Member.Duty!=Relay::Pyro || RelayPawn->Backup || RelayPawn->BackupReserve) &&
                       (Weapon || RelayPawn->Magazine || RelayPawn->Reserve)) RelayPawn->ServerSelectWeaponSlot(Weapon);
                    Alternate=Member.Duty==Relay::Pyro && ShotRange<315 && (Recover || Carrying);
                }
                if(Member.Duty==Relay::Kite || Member.Duty==Relay::Weaver) Alternate=false;
                if(Member.Duty==Relay::Warden){
                    Alternate=!RelayPawn->RelayWeaponSlot && !Carrying && ShotRange>420 && ShotRange<1120 &&
                        Match->Elapsed>=Member.NextTrap && ARelayDetpipe::CountFor(RelayPawn)<3;
                    if(Alternate){
                        const double Flight=ShotRange/1120.;
                        FVector TrapAim=Target->GetActorLocation()-P->Eyes->GetComponentLocation();
                        TrapAim.Z+=460.*Flight*Flight-220.*Flight-72.;
                        P->GetController()->SetControlRotation(TrapAim.Rotation());
                        Member.NextTrap=Match->Elapsed+3.5f;
                    }
                }
            }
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
            if(CanalCrew && P->LastAccepted!=Previous &&
               (Scoped || Member.Duty==Relay::Pyro || Member.Duty==Relay::Spy)){
                UE_LOG(LogTemp,Display,TEXT("CANALBOT id=%d team=%d role=%d event=%s range=%.0f hit=%d slot=%d"),
                    P->Scorecard()->GetPlayerId(),Side,int32(Member.Duty),Scoped?TEXT("scope"):
                    Member.Duty==Relay::Pyro?TEXT("pyro"):TEXT("spy"),ShotRange,
                    int32(Target->Health<Before),int32(RelayPawn->RelayWeaponSlot));
            }
            if(FacingMap && Scoped && P->LastAccepted!=Previous)
                UE_LOG(LogTemp,Display,TEXT("FACEBOT id=%d event=shot range=%.0f hit=%d slot=%d"),
                    P->Scorecard()->GetPlayerId(),FVector::Distance(At,Target->GetActorLocation()),int32(Target->Health<Before),int32(Precision));
            // This schedules the bot's next attempt. ServerPulse still owns
            // the equipment cooldown, inventory validation and charge spend.
            Member.NextShot=Deathmatch?Member.Timing.Followup(bHard):Full?(Counter?.88f:.64f+.025f*Member.Duty):
                (Prism || Counter || Match->BeamGame())?.68f:.38f+P->Slot*.032f;
            // Leave a crossing window while the lookout reacquires after each shot.
            if(CanalCrew && Scoped) Member.NextShot=bHard?1.35f:1.85f;
            if(RelayPawn && (Member.Duty==Relay::Pyro || Member.Duty==Relay::Weaver))
                Member.NextShot=Member.Duty==Relay::Pyro?.12f:.16f;
            if(P->LastAccepted!=Previous)
                Member.NextShot=FMath::Max(Member.NextShot,Member.Aim.Fired(bHard,Match->BeamGame()));
            if(Deathmatch && Match->Winner>=0) return;
        }
        if((S.Test || (Salt && UE_LOG_ACTIVE(LogTemp,Verbose))) && S.Time>=S.NextLog){
            UE_LOG(LogTemp,Display,TEXT("TEAMAI slot=%d at=%s goal=%s remaining=%d recoveries=%d hp=%d"),
                P->Slot,*At.ToCompactString(),*Goal.ToCompactString(),Member.Path.Num(),Member.Recoveries,P->Health);
        }
    }
    if(S.Time>=S.NextLog) S.NextLog+=5.f;
    if(!S.Test) return;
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
#if WITH_EDITOR
    if(S.Knockoff) Passed=Passed && S.Exited;
#endif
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
#include "Misc/ScopeExit.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFaceSightTest,"ModArena.AI.FaceSight",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FFaceSightTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Mode=World->SpawnActor<AArenaMode>();
    if(!Mode) return false;
    Mode->Match=World->SpawnActor<AArenaState>();
    if(!Mode->Match) return false;
    Mode->Match->Layout=TEXT("FacingWorlds");
    Mode->Match->Playlist=TEXT("CTF");
    Mode->Match->BuildGeometry();
    for(int32 T=0;T<2;++T){
        auto* Bot=World->SpawnActor<AArenaTeamController>();
        auto* P=World->SpawnActor<AArenaRunner>(FacingWorlds::Overwatch(T?1.:-1.)+FVector(0,0,90),FRotator::ZeroRotator);
        auto* Card=World->SpawnActor<AArenaPlayer>();
        if(!Bot || !P || !Card) return false;
        Bot->Possess(P);
        Card->Team=T;
        Card->SetPlayerId(T+1);
        P->SetPlayerState(Card);
        P->Grace=0;
        P->Health=100;
        Mode->Players.Add(P);
    }
    for(int32 T=0;T<2;++T){
        auto* Guard=Mode->Players[T].Get();
        auto* Target=Mode->Players[1-T].Get();
        TestNull(TEXT("Standard range unchanged"),ArenaTeams::VisibleEnemy(*Mode,Guard,-1,false));
        TestTrue(TEXT("Scoped acquisition"),ArenaTeams::VisibleEnemy(*Mode,Guard,-1,true)==Target);
        Target->InvisTime=1;
        TestFalse(TEXT("Cloak breaks lock"),ArenaTeams::Rival(*Mode,Guard,Target));
        TestNull(TEXT("Cloaked carrier hidden"),ArenaTeams::VisibleEnemy(*Mode,Guard,Target->Scorecard()->GetPlayerId(),true));
        Target->InvisTime=0;
        TestTrue(TEXT("Reacquire after cloak"),ArenaTeams::VisibleEnemy(*Mode,Guard,-1,true)==Target);
    }
    return true;
}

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
