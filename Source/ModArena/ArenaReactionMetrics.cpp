#include "Core/ArenaGameState.h"

#if !UE_BUILD_SHIPPING
#include "ArenaMode.h"
#include "ArenaReactionNet.h"
#include "ArenaTeamBots.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Components/SkeletalMeshComponent.h"

// Explicit profiling launches only. The frame interval includes pacing and render
// waits. Tick time covers the game world's simulation and networking.
struct FArenaReactionMetrics
{
    struct FTraffic
    {
        uint32 InBytes=0, OutBytes=0, InPackets=0, OutPackets=0;
        void Read(UWorld& World)
        {
            if(auto* Driver=World.GetNetDriver()){
                InBytes=Driver->InTotalBytes;
                OutBytes=Driver->OutTotalBytes;
                InPackets=Driver->InTotalPackets;
                OutPackets=Driver->OutTotalPackets;
            }
        }
    };
    FTraffic First, Last;
    TWeakObjectPtr<AArenaState> State;
    FDelegateHandle StartHandle, EndHandle;
    TArray<double> Frame, Tick;
    double Start=0., Previous=0., Started=0.;
    bool Proof=false, Done=false;

    void Begin(UWorld* World,ELevelTick,float)
    {
        if(Done || !State.IsValid() || World!=State->GetWorld()) return;
        const bool Live=Proof?State->Notice==TEXT("reaction-live"):
            State->Ready && !State->bLobbyOpen && State->Warmup<=0 && State->Winner<0;
        if(!Live){
            if(Started && ((Proof && State->Notice==TEXT("reaction-complete")) || (!Proof && State->Winner>=0))) Finish();
            return;
        }
        Start=FPlatformTime::Seconds();
        if(!Started){
            First.Read(*World);
            Started=Start;
        }else if(Previous && Frame.Num()<120000) Frame.Add(1000.*(Start-Previous));
        Previous=Start;
    }

#if WITH_EDITOR
    int32 Stage=0;
    float Clock=0.f;

    // Deterministic contacts, real replicated pawns, no synthetic client-side events.
    void Exercise(AArenaMode& Mode,float Dt)
    {
        auto* Match=Mode.Match.Get();
        if(!Match || !Match->Ready || Match->Warmup>0) return;
        if(!Stage){
            if(Mode.Players.Num()!=2 || Match->PlayerArray.Num()<3) return;
            if(!Match->PlayerArray.ContainsByPredicate([](const auto& P){return P && P->IsOnlyASpectator();})) return;
            auto* Controller=Mode.GetWorld()->SpawnActor<AArenaTeamController>();
            if(!Controller || !Controller->Prepare(10001,1,TEXT("Reaction bot"))) return;
            FActorSpawnParameters Spawn;
            Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto* Bot=Mode.GetWorld()->SpawnActor<AArenaRunner>(Mode.RunnerClass,FVector(0,360,92),FRotator::ZeroRotator,Spawn);
            if(!Bot) return;
            Controller->Possess(Bot);
            Bot->Slot=2;
            Mode.Players.Add(Bot);
            Mode.ResetRunner(Bot);
            Bot->SetActorLocation(FVector(0,360,92),false,nullptr,ETeleportType::TeleportPhysics);
            ++Stage;
            Clock=-3.f;
            UE_LOG(LogTemp,Display,TEXT("REACTION ready roster=3 observer=1"));
        }
        if(Mode.Players.Num()!=3) return;
        if(Mode.GetNetMode()==NM_ListenServer){
            auto* Bot=Mode.Players[2].Get();
            ArenaBotMotion::Update(Bot->GetMesh(),Bot->GetVelocity(),Bot->GetActorForwardVector());
        }
        Clock+=Dt;
        if(Clock<0.f) return;
        if(Stage==1){
            Match->Notice=TEXT("reaction-live");
            Match->ForceNetUpdate();
            ++Stage;
            Clock=-1.f;
            return;
        }
        if(Stage==6){
            for(auto& Pawn:Mode.Players) Mode.ResetRunner(Pawn.Get());
            Mode.Players[2]->SetActorLocation(FVector(0,360,92),false,nullptr,ETeleportType::TeleportPhysics);
            ++Stage;
            Clock=-1.4f;
            return;
        }
        if(Stage==11){
            auto* Shooter=Mode.Players[0].Get();
            auto* Victim=Mode.Players[1].Get();
            Mode.HurtPlayer(Victim,100,Shooter);
            if(Match->Winner!=Shooter->Scorecard()->GetPlayerId() || Shooter->Scorecard()->Frags!=1 ||
               Victim->Scorecard()->Deaths!=1 || Victim->Health!=0){
                UE_LOG(LogTemp,Error,TEXT("REACTION invalid final frag"));
            }
            ++Stage;
            Clock=-1.f;
            return;
        }
        if(Stage==12){
            Match->Notice=TEXT("reaction-complete");
            Match->ForceNetUpdate();
            ++Stage;
            return;
        }
        if(Stage>12) return;
        static const FName Bones[]={"lowerarm_l","calf_r","lowerarm_r","calf_l"};
        for(int32 I=0;I<3;++I){
            AArenaRunner* Pawn=Mode.Players[I];
            const FName Bone=Bones[(Stage-2+I)%4];
            FHitResult Contact;
            Contact.BoneName=Bone;
            Contact.ImpactPoint=Pawn->GetActorLocation();
            Contact.TraceStart=Pawn->GetActorLocation()-FVector(800,0,0);
            Contact.ImpactNormal=-FVector::ForwardVector;
            const int32 Before=Pawn->Health;
            const auto Position=Pawn->GetActorLocation();
            const auto Aim=Pawn->GetBaseAimRotation();
            Mode.HurtPlayer(Pawn,10,nullptr,&Contact);
            if(Pawn->Health!=Before-10 || Pawn->Wounds.Missing || Pawn->Frozen ||
               !Position.Equals(Pawn->GetActorLocation()) || !Aim.Equals(Pawn->GetBaseAimRotation())){
                UE_LOG(LogTemp,Error,TEXT("REACTION gameplay mismatch stage=%d"),Stage);
            }
            UE_LOG(LogTemp,Display,TEXT("REACTION expected player=%d life=%u serial=%u region=%u"),
                Pawn->Scorecard()->GetPlayerId(),uint32(Pawn->Wounds.Life),uint32(Pawn->Wounds.Serial),uint32(Pawn->Wounds.Region));
        }
        ++Stage;
        Clock=Stage==6 || Stage==11?-1.4f:-.8f;
    }
#endif

    void End(UWorld* World,ELevelTick,float Dt)
    {
        if(!State.IsValid() || World!=State->GetWorld()) return;
        if(Start && !Done){
            if(Tick.Num()<120000) Tick.Add(1000.*(FPlatformTime::Seconds()-Start));
            Last.Read(*World);
            Start=0.;
        }
#if WITH_EDITOR
        if(Proof){
            if(auto* Mode=World->GetAuthGameMode<AArenaMode>()){
                if(!Done) Exercise(*Mode,Dt);
            }
            if(Done && (World->GetNetMode()==NM_Client || (Clock+=Dt)>2.f))
                FPlatformMisc::RequestExit(false);
        }
#endif
    }

    void Finish()
    {
        if(Done || Frame.IsEmpty() || Tick.IsEmpty()) return;
        Done=true;
#if WITH_EDITOR
        if(Proof) ArenaReactionNet::FlushProof();
#endif
        if(Proof && State.IsValid())
            UE_LOG(LogTemp,Display,TEXT("REACTION result winner=%d goal=%d"),State->Winner,State->Rules.Goal);
        Frame.Sort();
        Tick.Sort();
        auto Percentile=[](const TArray<double>& Values,int32 P){
            return Values[(Values.Num()*P-1)/100];
        };
        UE_LOG(LogTemp,Display,TEXT("ARENA_REACTION enabled=%d frames=%d p95=%.4f p99=%.4f tick95=%.4f tick99=%.4f inBytes=%u outBytes=%u inPackets=%u outPackets=%u seconds=%.4f"),
            int32(ArenaReactionNet::Enabled()),Frame.Num(),Percentile(Frame,95),Percentile(Frame,99),
            Percentile(Tick,95),Percentile(Tick,99),Last.InBytes-First.InBytes,Last.OutBytes-First.OutBytes,
            Last.InPackets-First.InPackets,Last.OutPackets-First.OutPackets,Previous-Started);
    }
};

void AArenaState::BeginPlay()
{
    Super::BeginPlay();
    if(!FParse::Param(FCommandLine::Get(),TEXT("ReactionStats"))) return;
    ReactionMetrics=MakeShared<FArenaReactionMetrics>();
    ReactionMetrics->State=this;
#if WITH_EDITOR
    ReactionMetrics->Proof=FParse::Param(FCommandLine::Get(),TEXT("ReactionProof"));
#endif
    ReactionMetrics->StartHandle=FWorldDelegates::OnWorldTickStart.AddSP(
        ReactionMetrics.ToSharedRef(),&FArenaReactionMetrics::Begin);
    ReactionMetrics->EndHandle=FWorldDelegates::OnWorldTickEnd.AddSP(
        ReactionMetrics.ToSharedRef(),&FArenaReactionMetrics::End);
}

void AArenaState::EndPlay(const EEndPlayReason::Type Reason)
{
    if(ReactionMetrics){
        FWorldDelegates::OnWorldTickStart.Remove(ReactionMetrics->StartHandle);
        FWorldDelegates::OnWorldTickEnd.Remove(ReactionMetrics->EndHandle);
        ReactionMetrics->Finish();
        ReactionMetrics.Reset();
    }
    Super::EndPlay(Reason);
}
#endif
