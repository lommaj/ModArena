#include "ArenaTeamBots.h"
#include "ArenaMode.h"
#include "Fortress.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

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
        for(int32 I=End;I!=INDEX_NONE;I=Previous[I]) Path.Add(Nodes[I].Point);
    }
};

struct FMember
{
    TWeakObjectPtr<AArenaRunner> Pawn;
    TArray<FVector> Path;
    FVector Destination=FVector::ZeroVector, Last=FVector::ZeroVector;
    bool Planned=false, Guard=false, Down=false;
    float Watch=0, Escape=0, NextShot=0, Scan=0, PlanDelay=0;
    int32 Recoveries=0;
    TWeakObjectPtr<AArenaRunner> Focus;
};

static void Move(FMember& Bot,AArenaRunner* P,const FNetwork& Graph,const FVector& Goal,float Dt)
{
    const FVector Foot=P->GetActorLocation()-FVector(0,0,88);
    Bot.PlanDelay-=Dt;
    if(!Bot.Planned || (Bot.PlanDelay<=0 && FVector::DistSquared(Goal,Bot.Destination)>260.*260.)){
        Graph.Plan(Foot,Goal,Bot.Path);
        Bot.Destination=Goal;
        Bot.Planned=true;
        Bot.PlanDelay=.45f;
    }
    while(!Bot.Path.IsEmpty() && FVector::Dist2D(Bot.Path.Last(),Foot)<65 &&
        FMath::Abs(Bot.Path.Last().Z-Foot.Z)<85) Bot.Path.Pop();

    const FVector Waypoint=Bot.Path.IsEmpty()?Goal:Bot.Path.Last();
    const FVector To=Waypoint-Foot;
    const FVector Velocity=P->GetVelocity();
    if((Bot.Watch+=Dt)>.55f){
        if(To.Size2D()>94 && FVector::Dist2D(Bot.Last,Foot)<34 && P->GetCharacterMovement()->IsMovingOnGround()){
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

static AArenaRunner* VisibleEnemy(AArenaMode& Mode,AArenaRunner* P,int32 Team,int32 Thief)
{
    AArenaRunner* Best=nullptr;
    double Distance=DBL_MAX;
    const FVector Eye=P->Eyes->GetComponentLocation();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(TeamSight),false,P);
    for(AArenaRunner* Other:Mode.Players){
        const auto* Card=Other->Scorecard();
        if(!Card || Card->Team==Team || Other->Health<=0 || Other->Grace>0) continue;
        const FVector At=Other->GetActorLocation();
        const double Range=FVector::DistSquared(Eye,At);
        if(Range>2650.*2650.) continue;
        const double Priority=Card->GetPlayerId()==Thief?0.:Range;
        if(Priority>=Distance) continue;
        FHitResult Hit;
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
    bool Routes=false;
    bool Test=false, Defense=false, Took=false, Dropped=false, Returned=false;
};

void AArenaMode::UpdateTeamBots(float Dt)
{
    using namespace ArenaTeams;
    if(GetNetMode()!=NM_Standalone || Match->FreeRun || Match->Winner>=0 || Match->Warmup>0) return;
    const bool Capture=Match->Playlist=="CTF";
    if((!Capture && Match->Playlist!="TDM") || (Capture && Match->Flags.Num()!=2)) return;
    if(!TeamBots){
        TeamBots=MakeShared<FArenaTeamBotSession>();
        auto& S=*TeamBots;
        S.Defense=Capture && FParse::Param(FCommandLine::Get(),TEXT("TeamBotDefense"));
        S.Test=S.Defense || FParse::Param(FCommandLine::Get(),TEXT("TeamBotTest"));
        if(!S.Test && FParse::Param(FCommandLine::Get(),TEXT("NoTeamBots"))) return;
        S.Routes=Fortress && Capture && S.Test && !S.Defense && FParse::Param(FCommandLine::Get(),TEXT("FortressRoutes"));
        if(S.Routes){
            if(Players.IsEmpty()) {FPlatformMisc::RequestExit(false);return;}
            Match->Rules.Goal=5;
            // Leave the local observer out of spawn and objective collisions.
            Players[0]->SetActorEnableCollision(false);
            Players[0]->GetCharacterMovement()->DisableMovement();
            Players[0]->SetActorLocation(FVector(0,0,1600));
        }else if(Fortress) S.Graph.Build(*Fortress);

        // Capture practice isolates one courier. Defense adds one counterplayer
        // who engages only once the courier picks up the flag.
        const int Count=S.Test && Capture?(S.Defense?2:1):3;
        for(int Slot=1;Slot<=Count;++Slot){
            const int Side=Slot%2;
            const bool Guard=Capture && (Slot==3 || (S.Defense && Slot==2));
            auto* Bot=GetWorld()->SpawnActor<AArenaTeamController>();
            if(!Bot || !Bot->Prepare(10000+Slot,Side,Slot==1?TEXT("Kite"):Slot==2?TEXT("Rook"):TEXT("Flint"))){
                if(Bot) Bot->Destroy();
                UE_LOG(LogTemp,Error,TEXT("TEAMAI could not create controller state slot=%d"),Slot);
                break;
            }
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            const FVector Start=Fortress?Fortress->Spawns[Side][Slot/2]:Spawn;
            auto* P=GetWorld()->SpawnActor<AArenaRunner>(RunnerClass,Start,FRotator::ZeroRotator,Params);
            if(P) Bot->Possess(P);
            if(!P || Bot->GetPawn()!=P || !P->Scorecard() || P->Scorecard()->Team!=Side){
                if(P) P->Destroy();
                Bot->Destroy();
                UE_LOG(LogTemp,Error,TEXT("TEAMAI possession failed slot=%d"),Slot);
                break;
            }
            P->Slot=Slot;
            P->Volume=0;
            Players.Add(P);
            Record(TEXT("participant.join"),P,Side);
            ResetRunner(P);
            if(Strafe) P->GetMesh()->PlayAnimation(Strafe,true);
            auto& Member=S.Members.AddDefaulted_GetRef();
            Member.Pawn=P;
            Member.Guard=Guard;
            Member.Last=P->GetActorLocation();
            Member.NextShot=.9f+.11f*Slot;
        }
        UE_LOG(LogTemp,Display,TEXT("TEAMAI start map=%s mode=%s bots=%d nodes=%d defense=%d"),
            *Match->Layout,*Match->Playlist,S.Members.Num(),S.Graph.Nodes.Num(),S.Defense);
        if(S.Members.Num()!=Count && S.Test){FPlatformMisc::RequestExit(false);return;}
    }
    auto& S=*TeamBots;
    if(S.Members.IsEmpty()) return;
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
            Member.Focus.Reset();
            Member.Planned=false;
            continue;
        }
        if(Member.Down){
            ++S.Revivals;
            Member.Down=false;
            Member.NextShot=.8f;
            Member.Watch=Member.Escape=0;
            Member.Last=P->GetActorLocation();
            P->StopJumping();
        }
        const int Side=P->Scorecard()->Team, Enemy=1-Side;
        const FVector At=P->GetActorLocation();
        const int32 Thief=Capture?Match->Flags[Side].Carrier:-1;
        const bool Carrying=Capture && Match->Flags[Enemy].Carrier==P->Scorecard()->GetPlayerId();
        const bool Recover=Capture && !Match->Flags[Side].Home() && (Member.Guard || !Carrying);
        const bool Engage=!S.Test || !Capture || (S.Defense && Member.Guard && Thief>=0);
        if((Member.Scan-=Dt)<=0){
            Member.Scan=.095f;
            auto* Target=Engage?VisibleEnemy(*this,P,Side,Thief):nullptr;
            if(Target!=Member.Focus.Get()){
                Member.Focus=Target;
                Member.NextShot=FMath::Max(Member.NextShot,S.Defense?.085f:.22f+P->Slot*.038f);
            }
        }
        auto* Target=Member.Focus.Get();
        if(!Engage || (Target && Target->Health<=0)) Target=nullptr;
        FVector Goal;
        if(Capture){
            if(Carrying) Goal=CaptureZones[Side];
            else if(Recover){
                Goal=Match->Flags[Side].Position;
                if(Thief>=0) Goal.Z-=88;
            }
            else if(Member.Guard) Goal=HomeFlags[Side]+FVector(0,-220,0);
            else Goal=HomeFlags[Enemy];
            if(!Member.Guard && !Carrying && !Recover && Match->Flags[Enemy].ReturnAt>0)
                Goal=Match->Flags[Enemy].Position;
        }else{
            // Use the same cross-map lanes as the capture mode. With a visible
            // opponent, break formation and alternate direction to evade.
            const double Base=Match->Layout=="PumpHouse"?1800.:Match->Layout=="Spillway"?1750.:960.;
            Goal=Fortress?Fortress->Flags[Enemy]:FVector(Enemy?Base:-Base,0,0);
            if(Target){
                const FVector Forward=(Target->GetActorLocation()-At).GetSafeNormal2D();
                if(FVector::Dist2D(At,Target->GetActorLocation())<900){
                    Goal=At-FVector(0,0,88)+FVector(-Forward.Y,Forward.X,0)*FMath::Sin(S.Time*2.3+P->Slot)*165.;
                }
            }
        }
        Move(Member,P,S.Graph,Goal,Dt);
        if(P->Slot==1) S.Distance+=float(P->GetVelocity().Size2D())*Dt;
        Member.NextShot-=Dt;
        const FVector Aim=Target?Target->GetActorLocation()-P->Eyes->GetComponentLocation():Goal-At;
        const FRotator Look=Aim.Rotation();
        P->GetController()->SetControlRotation(Look);
        P->FaceRotation(Look,Dt);
        if(Target && Member.NextShot<=0 && P->Grace<=0){
            // Only the standard player action resolves the trace, obstruction,
            // cooldown, team checks, damage and score.
            P->ServerPulse(S.Defense || (Member.Guard && Thief>=0));
            Member.NextShot=Member.Guard?.68f:.38f+P->Slot*.032f;
        }
        if(S.Test && S.Time>=S.NextLog){
            UE_LOG(LogTemp,Display,TEXT("TEAMAI slot=%d at=%s goal=%s remaining=%d recoveries=%d hp=%d"),
                P->Slot,*At.ToCompactString(),*Goal.ToCompactString(),Member.Path.Num(),Member.Recoveries,P->Health);
        }
    }
    if(!S.Test) return;
    if(S.Time>=S.NextLog) S.NextLog+=5.f;
    bool Passed=false;
    if(S.Routes) return;
    if(S.Defense){
        const auto* Guard=S.Members[1].Pawn.Get();
        Passed=S.Took && S.Dropped && S.Returned && S.Revivals>0 && Guard && Guard->Scorecard() && Guard->Scorecard()->Frags>0;
    }else if(Capture){
        Passed=S.Took && Match->TeamScores.Y>0 && Match->Flags[0].Home() && S.Distance>1200;
    }else{
        Passed=Match->TeamScores.X+Match->TeamScores.Y>0 && S.Revivals>0;
    }
    if(Passed || S.Time>70.f){
        UE_LOG(LogTemp,Display,TEXT("TEAMAI result map=%s mode=%s defense=%d take=%d drop=%d return=%d score=%d-%d respawns=%d travel=%.0f seconds=%.2f"),
            *Match->Layout,*Match->Playlist,S.Defense,S.Took,S.Dropped,S.Returned,
            Match->TeamScores.X,Match->TeamScores.Y,S.Revivals,S.Distance,S.Time);
        if(Passed){UE_LOG(LogTemp,Display,TEXT("TEAMAI test complete"));}
        else{UE_LOG(LogTemp,Error,TEXT("TEAMAI objective timeout"));}
        FPlatformMisc::RequestExit(false);
    }
}
