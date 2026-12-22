#include "ArenaMode.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ArenaGear.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaVariantCombatTest,"ModArena.Freeze.VariantCombat",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaVariantCombatTest::RunTest(const FString&)
{
    for(const TCHAR* ModeId:{TEXT("INSTAGIB"),TEXT("FREEZE"),TEXT("INSTAFREEZE"),TEXT("INSTAFREEZECTF"),TEXT("SURGE")}){
        auto* World=UWorld::CreateWorld(EWorldType::Game,false);
        if(!TestNotNull(TEXT("Variant world"),World)) return false;
        ON_SCOPE_EXIT { World->DestroyWorld(false); };
        World->InitializeActorsForPlay(FURL());
        auto* Mode=World->SpawnActor<AArenaMode>();
        auto* State=World->SpawnActor<AArenaState>();
        if(!Mode || !State) return false;
        Mode->Match=State;
        World->SetGameState(State);
        const FString Name=ModeId;
        const bool Surge=Name==TEXT("SURGE");
        const bool Rail=Name!=TEXT("FREEZE") && !Surge;
        State->bFromLobby=true;
        State->bLobbyOpen=false;
        State->Playlist=Surge?TEXT("DM"):ModeId;
        if(Surge) State->Rules.Title=TEXT("SURGE");
        State->Warmup=0;
        State->Rules.Goal=12;
        State->Winner=-1;
        auto Runner=[&](int32 Id,int32 Side,FVector At){
            auto* P=World->SpawnActor<AArenaRunner>(At,FRotator::ZeroRotator);
            auto* Card=World->SpawnActor<AArenaPlayer>();
            if(!P || !Card) return static_cast<AArenaRunner*>(nullptr);
            Card->SetPlayerId(Id);
            Card->Team=Side;
            P->SetPlayerState(Card);
            P->Grace=P->Shield=0;
            Mode->Players.Add(P);
            return P;
        };
        auto* Shooter=Runner(1,0,FVector(0,0,92));
        if(!Shooter) return false;
        const FVector Eye=Shooter->Eyes->GetComponentLocation();
        auto* Victim=Runner(2,1,Eye+FVector(350,0,0));
        auto* Far=Runner(3,1,Eye+FVector(8100,0,0));
        if(!Victim || !Far) return false;
        TestEqual(Name+TEXT(" server interval (ms)"),FMath::RoundToInt(1000.f*UArenaGear::Delay(Shooter,Rail)),Rail?670:150);
        if(Name==TEXT("INSTAFREEZECTF")){
            State->Flags.SetNum(2);
            State->Flags[0].Carrier=2;
            State->Flags[0].Position=Victim->GetActorLocation();
        }
        if(Rail){
            // Fill the line with seven opponents. Cover and the 8,000 cm
            // limit still apply after piercing the whole active roster.
            for(int32 I=0;I<6;++I)
                if(!Runner(10+I,1,Eye+FVector(1000+I*1300,0,0))) return false;
        }
        Mode->Pulse(Shooter,false);
        if(!Rail){
            TestEqual(Name+TEXT(" first contact"),Victim->Health,64);
            Mode->Pulse(Shooter,false);
            TestEqual(Name+TEXT(" second contact"),Victim->Health,28);
            Mode->Pulse(Shooter,false);
        }else{
            TestEqual(Name+TEXT(" seventh aligned opponent reached"),Mode->Players.Last()->Health,0);
        }
        TestEqual(Name+TEXT(" target down"),Victim->Health,0);
        TestEqual(Name+TEXT(" beyond range stays safe"),Far->Health,100);
        const bool Freeze=Name!=TEXT("INSTAGIB") && !Surge;
        TestEqual(Name+TEXT(" freeze or elimination"),bool(Victim->Frozen),Freeze);
        TestEqual(Name+TEXT(" frag count"),Shooter->Scorecard()->Frags,Freeze?0:Rail?7:1);
        if(Name==TEXT("INSTAFREEZECTF")){
            TestTrue(TEXT("Carrier drops the flag on freeze"),
                State->Flags[0].Carrier==-1 && State->Flags[0].ReturnAt==State->Elapsed+15);
            TestEqual(TEXT("Freezing cannot score a capture"),State->TeamScores,FIntPoint::ZeroValue);
        }
        if(Freeze){
            TestTrue(Name+TEXT(" weapon contact confirms"),Shooter->Cue==1 && Shooter->Confirm>0);
            // All in-range opponents are frozen. Shooting again should not
            // refresh a hit, award a frag or break an ice block.
            Mode->Pulse(Shooter,false);
            TestTrue(Name+TEXT(" no confirmation on ice"),Shooter->Cue==8 && Shooter->Confirm==0 &&
                Shooter->HitMarkerTime==0 && Victim->Frozen && !Victim->IceBroken);
            // Exercise only the state transition to catch duplicate cues.
            // A new confirmation belongs to the weapon contact above.
            Mode->HurtPlayer(Far,100,Shooter);
            TestTrue(Name+TEXT(" freeze transition adds no second hit"),Far->Frozen &&
                Shooter->Cue==8 && Shooter->Confirm==0 && Shooter->Scorecard()->Frags==0);
        }
    }
    return true;
}
#endif
