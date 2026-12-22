#include "ArenaTeamBots.h"
#if WITH_EDITOR
#include "ArenaMode.h"
#include "ArenaGear.h"
#include "ArenaAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

namespace RivalOpening
{
// Optional comparison to the idle contestant. Hold only W during the first
// two seconds. No steering correction, changed positions or free grants.
static void RunForward(AArenaRunner* Local,int32 Round,bool Held=false,double Best=-1.)
{
    auto* World=Local->GetWorld();
    const auto* State=World->GetGameState<AArenaState>();
    auto* PC=Cast<APlayerController>(Local->GetController());
    if(!State || State->Layout!="Foundry" || !PC || !Local->Scorecard()){
        UE_LOG(LogTemp,Error,TEXT("RIVAL_FORWARD invalid setup"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    auto Input=[PC](bool Down){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::W,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    const FVector At=Local->GetActorLocation();
    const double Gap=FVector::Dist2D(At,ArenaGear::Point(State->Layout,6));
    if(Best<0.){
        Input(true);
        Held=true;
        Best=Gap;
        UE_LOG(LogTemp,Display,TEXT("RIVAL_FORWARD W down round=%d ms=%d"),Round,FMath::RoundToInt(State->Elapsed*1000.f));
    }
    const bool Alive=!Local->Scorecard()->Deaths && Local->Health>0;
    if(Alive) Best=FMath::Min(Best,Gap);
    if(Held && (!Alive || State->Elapsed>=2.04f)){
        Input(false);
        Held=false;
        UE_LOG(LogTemp,Display,TEXT("RIVAL_FORWARD W up round=%d ms=%d x=%.1f"),Round,FMath::RoundToInt(State->Elapsed*1000.f),At.X);
    }
    if(State->Elapsed>=2.4f){
        UE_LOG(LogTemp,Display,TEXT("RIVAL_FORWARD sampled round=%d ms=%d alive=%d closest=%.1f gap=%.1f"),
            Round,FMath::RoundToInt(State->Elapsed*1000.f),int(Alive),Best,Gap);
        return;
    }
    World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Local,[Local,Round,Held,Best]{
        RunForward(Local,Round,Held,Best);
    }));
}

// Observe a real result. Score, pickups and health stay untouched.
static void AwaitResult(AArenaRunner* Local,int32 Round)
{
    auto* World=Local->GetWorld();
    const auto* State=World->GetGameState<AArenaState>();
    if(!State || State->Elapsed>300.f){
        UE_LOG(LogTemp,Error,TEXT("RIVAL_CONTEST timeout round=%d"),Round);
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(State->Winner<0){
        FTimerHandle Poll;
        World->GetTimerManager().SetTimer(Poll,FTimerDelegate::CreateWeakLambda(Local,[Local,Round]{
            AwaitResult(Local,Round);
        }),.25f,false);
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("RIVAL_CONTEST result round=%d winner=%d"),Round,State->Winner);
    if(Round<State->BotSlots) Local->Rematch();
    else{
        UE_LOG(LogTemp,Display,TEXT("RIVAL_ROTATION passed"));
        FPlatformMisc::RequestExit(false);
    }
}
}

void ArenaTeams::CheckRivalRotation(AArenaMode& Mode,int32 Seed,int32 Round,bool Observer)
{
    // Called immediately after ResetRunner and before the first steering tick.
    const auto* State=Mode.Match.Get();
    const int32 Count=State->BotSlots;
    AArenaRunner* Local=nullptr;
    TSet<int32> Starts,Ids;
    int32 Seen=0;
    for(AArenaRunner* P:Mode.Players){
        if(!P || !P->Scorecard()) break;
        const int32 Home=PhysicalSlot(*P);
        if(Starts.Contains(Home) || (Home!=0 && !State->Opponents.IsValidIndex(Home-1))) break;
        const FVector Expected=Home==0?State->Spawn:State->Opponents[Home-1]+FVector(0,0,92);
        if(FVector::Dist2D(P->GetActorLocation(),Expected)>1.) break;
        if(!P->Scorecard()->IsABot()){
            if(Observer || Local || P->Slot!=0 || Home!=0 || !P->IsLocallyControlled()) break;
            Local=P;
        }else{
            const int32 Id=P->Scorecard()->GetPlayerId();
            const int32 Slot=Id-10001+(Observer?0:1);
            if(Id<10001 || Id>10000+Count || Ids.Contains(Id) || Slot!=P->Slot ||
               Home!=SoloStart(Slot,Count,Seed,Round,Observer)) break;
            Ids.Add(Id);
            UE_LOG(LogTemp,Display,TEXT("RIVAL_ROTATION round=%d id=%d slot=%d home=%d"),Round,Id,Slot,Home);
        }
        Starts.Add(Home);
        ++Seen;
    }
    const bool Cycle=FParse::Param(FCommandLine::Get(),TEXT("RotationCycle"));
    if(Seen!=Mode.Players.Num() || Ids.Num()!=Count || Seen!=Count+int32(!Observer) ||
       (!Observer && !Local) || (Cycle && (!Local || Count<2 || Round>Count))){
        UE_LOG(LogTemp,Error,TEXT("RIVAL_ROTATION invalid roster or location round=%d seen=%d"),Round,Seen);
        FPlatformMisc::RequestExit(false);
        return;
    }
    UE_LOG(LogTemp,Display,TEXT("RIVAL_ROTATION checked map=%s round=%d seed=%d rivals=%d human=%d"),
        *State->Layout,Round,Seed,Count,int32(Local!=nullptr));
    if(FParse::Param(FCommandLine::Get(),TEXT("RivalGripProof"))){
        // Sample actual competitors after normal steering and inventory ticks.
        FTimerHandle Sample;
        Mode.GetWorldTimerManager().SetTimer(Sample,FTimerDelegate::CreateWeakLambda(&Mode,[&Mode,Count]{
            int32 Verified=0;
            for(AArenaRunner* Pawn : Mode.Players){
                if(!Pawn || !Pawn->Scorecard() || !Pawn->Scorecard()->IsABot()) continue;
                const auto* Gear=Pawn->FindComponentByClass<UArenaGear>();
                const auto* Anim=Cast<UArenaLocomotionAnimInstance>(Pawn->GetMesh()->GetAnimInstance());
                if(!Gear || !Anim || Pawn->Health<=0){
                    UE_LOG(LogTemp,Warning,TEXT("RIVAL_GRIP unavailable id=%d hp=%d gear=%d anim=%d"),
                        Pawn->Scorecard()->GetPlayerId(),Pawn->Health,int(Gear!=nullptr),int(Anim!=nullptr));
                    continue;
                }
                const auto& Row=ArenaCatalog::View(Mode.Match.Get(),Gear->ConfirmedSlot(),ArenaCatalog::Kit(Pawn));
                const auto& Pose=Anim->GetLocomotionProxy();
                if(Pose.GripForm==Row.Form && Pose.GripStyle==ArenaGripPose::Classify(Row.Form)){
                    UE_LOG(LogTemp,Display,TEXT("RIVAL_GRIP id=%d weapon=%s"),Pawn->Scorecard()->GetPlayerId(),Row.Label);
                    ++Verified;
                }else{
                    UE_LOG(LogTemp,Error,TEXT("RIVAL_GRIP mismatch id=%d weapon=%s expected=%d pose=%d"),
                        Pawn->Scorecard()->GetPlayerId(),Row.Label,int(Row.Form),int(Pose.GripForm));
                }
            }
            if(Verified!=Count || !Count){
                UE_LOG(LogTemp,Error,TEXT("RIVAL_GRIP failed %d/%d"),Verified,Count);
            }else{
                UE_LOG(LogTemp,Display,TEXT("RIVAL_GRIP passed %d/%d"),Verified,Count);
            }
            FPlatformMisc::RequestExit(false);
        }),1.5f,false);
        return;
    }
    if(Cycle && FParse::Param(FCommandLine::Get(),TEXT("RotationScoring"))){
        if(Count!=4 || State->Rules.Goal!=10 || !Mode.StatsWriter || Mode.GetNetMode()!=NM_Standalone){
            UE_LOG(LogTemp,Error,TEXT("RIVAL_CONTEST expected four solo rivals, stats and ten points"));
            FPlatformMisc::RequestExit(false);
            return;
        }
        // A direct URL skips the menu. Remember that URL once so the normal
        // Rematch handler has the same map and score target as a menu start.
        if(!Round) Mode.ReadHostedSettings();
        UE_LOG(LogTemp,Display,TEXT("RIVAL_CONTEST start round=%d local=%d pace=%d"),Round,
            Local->Scorecard()->GetPlayerId(),int32(Mode.GuidePace()));
        const FVector Prism=ArenaGear::Point(State->Layout,6);
        for(const AArenaRunner* P:Mode.Players){
            const FVector At=P->GetActorLocation();
            UE_LOG(LogTemp,Display,TEXT("RIVAL_CONTEST entry id=%d home=%d x=%.1f y=%.1f prism=%.1f"),
                P->Scorecard()->GetPlayerId(),PhysicalSlot(*P),At.X,At.Y,FVector::Dist2D(At,Prism));
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("RivalForward"))) RivalOpening::RunForward(Local,Round);
        RivalOpening::AwaitResult(Local,Round);
        return;
    }
    if(!Cycle || Round==Count){
        UE_LOG(LogTemp,Display,TEXT("RIVAL_ROTATION passed"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    // Travel through the ordinary solo rematch handler. Do not set the round
    // counter, move pawns, award scores or bypass lobby settings.
    FTimerHandle Timer;
    Mode.GetWorld()->GetTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(Local,[Local]{
        Local->Rematch();
    }),.5f,false);
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaRivalRotationTest,"ModArena.AI.RivalRotation",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaRivalRotationTest::RunTest(const FString& Parameters)
{
    using namespace ArenaTeams;
    TestEqual(TEXT("Original active order"),SoloStart(0,4,7919,0,true),0);
    TestEqual(TEXT("Independent alternate seed"),SoloStart(0,4,9371,0,true),1);
    TestEqual(TEXT("Human stays put"),SoloStart(0,4,9371,2,false),0);
    TestEqual(TEXT("No bots"),SoloStart(0,0,9371,MAX_int32,false),0);
    TestEqual(TEXT("Single rival"),SoloStart(1,1,9371,MAX_int32,false),1);
    for(int32 Seed:{7919,9371,0,-1,MAX_int32}){
        for(int32 Count=1;Count<=MaxBots;++Count){
            for(bool Observer:{false,true}){
                const int32 First=Observer?0:1;
                for(int32 Slot=First;Slot<First+Count;++Slot){
                    TSet<int32> Visited;
                    for(int32 Round=0;Round<Count;++Round){
                        const int32 Home=SoloStart(Slot,Count,Seed,Round,Observer);
                        if(Home<First || Home>=First+Count || Visited.Contains(Home) ||
                           Home!=SoloStart(Slot,Count,Seed,Round+Count,Observer)){
                            AddError(TEXT("Start cycle repeated early, left range or failed to wrap"));
                            return false;
                        }
                        Visited.Add(Home);
                        for(int32 Other=First;Other<Slot;++Other){
                            if(Home==SoloStart(Other,Count,Seed,Round,Observer)){
                                AddError(TEXT("Two rivals share a start"));
                                return false;
                            }
                        }
                    }
                }
            }
        }
    }
    return true;
}
#endif
