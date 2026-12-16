#include "ArenaTeamBots.h"
#if WITH_EDITOR
#include "ArenaMode.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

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
