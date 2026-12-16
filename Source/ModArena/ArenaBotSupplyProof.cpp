#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaCatalog.h"
#include "Engine/World.h"

// Standalone fixture. Position contenders together and observe the real pool,
// including its grant order, and the normal guide respawn path.
void AArenaMode::CheckBotSupply()
{
    static int32 Step=0,Life=0;
    static FArenaGearState Collected;
    if(Step<0 || Match->Warmup>0 || Match->bLobbyOpen) return;
    auto Stop=[&](bool Pass,const TCHAR* Why){
        if(Pass){
            UE_LOG(LogTemp,Display,TEXT("BOTSUPPLY passed mode=%s map=%s %s"),*Match->Playlist,*Match->Layout,Why);
        }else{
            UE_LOG(LogTemp,Error,TEXT("BOTSUPPLY failed step=%d %s"),Step,Why);
        }
        Step=-1; FPlatformMisc::RequestExit(false);
    };
    if(GetNetMode()!=NM_Standalone || Players.Num()!=1 || Guides.Num()<2 || !Guides[0] || !Guides[1] ||
       Match->Elapsed>6 || Match->Winner>=0) return Stop(false,TEXT("invalid setup or timeout"));
    auto* Player=Players[0].Get();
    auto* Gear=Player->FindComponentByClass<UArenaGear>();
    if(!Gear) return Stop(false,TEXT("missing gear"));
    auto Place=[](ACharacter* Pawn,FVector At){
        Pawn->GetCharacterMovement()->StopMovementImmediately();
        Pawn->GetCharacterMovement()->DisableMovement();
        Pawn->SetActorLocation(At+FVector(0,0,14),false,nullptr,ETeleportType::TeleportPhysics);
    };
    const FVector Tide=ArenaGear::Point(Match->Layout,0);
    const FVector Eclipse=ArenaGear::Point(Match->Layout,7);
    auto& A=Stats[0];
    auto& B=Stats[1];
    switch(Step){
    case 0:
        Player->Grace=30;
        Place(Player,Tide); Place(Guides[0],Tide); Place(Guides[1],Tide);
        ++Step; break;
    case 1:
        if(Match->Elapsed<.3f) return;
        if(A.Bag.Owned!=1 || B.Bag.Owned!=1) return Stop(false,TEXT("contested duplicate"));
        if(Match->BeamGame()) return Stop(Gear->Charges(1)==0,TEXT("fixed kit"));
        if(Gear->Charges(1)!=ArenaCatalog::Base[1].MaxCharge) return Stop(false,TEXT("first claimant"));
        Place(Guides[0],Eclipse); Place(Guides[1],Eclipse);
        ++Step; break;
    case 2:
        if(Match->Elapsed<.6f) return;
        if(A.Bag.Charge[8]!=2 || B.Bag.Owned!=1 || ArenaGear::PickForBot(A.Bag,600)!=8)
            return Stop(false,TEXT("shared grant or selection"));
        A.Bag.Selected=8;
        Collected=A.Bag;
        if(!ArenaGear::Spend(A.Bag) || !ArenaGear::Spend(A.Bag) || ArenaGear::Spend(A.Bag) ||
           A.Bag.Selected || ArenaGear::PickForBot(A.Bag,600)) return Stop(false,TEXT("charge exhaustion"));
        Life=A.Life; A.HP=0; A.Respawn=.15f;
        ++Step; break;
    case 3:
        if(A.Life==Life) return;
        if(A.Life!=Life+1 || A.HP!=100 || A.Bag.Owned!=1 || A.Bag.Selected ||
           A.Bag.Armor || A.Bag.Charge[8] || B.Bag.Owned!=1) return Stop(false,TEXT("normal respawn"));
        Life=A.Life;
        A.Bag=Collected;
        A.Bag.Armor=25;
        Place(Guides[0],FVector(0,0,-900));
        ++Step; break;
    case 4:
        if(A.Life==Life) return;
        if(A.Life!=Life+1 || A.HP!=100 || A.Bag.Owned!=1 || A.Bag.Selected ||
           A.Bag.Armor || A.Bag.Charge[8] || Guides[0]->GetActorLocation().Z<-500)
            return Stop(false,TEXT("fall recovery"));
        ++Step; break;
    case 5:
        if(Match->Elapsed<1.1f) return;
        return Stop(A.Life==Life+1,TEXT("contested exhaustion respawn fall"));
    }
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaBotDetourTest,"ModArena.AI.SupplyRoutes",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaBotDetourTest::RunTest(const FString& Parameters)
{
    FArenaBotSupply Trip;
    TestTrue(TEXT("open lane"),Trip.CanSeek(.05f,2) && Trip.Advance(1,460,.05f));
    TestTrue(TEXT("stolen supply immediately abandoned"),!Trip.CanSeek(.05f,0) && Trip.Slot==0);
    TestFalse(TEXT("no instant turn back"),Trip.CanSeek(.2f,2));
    TestTrue(TEXT("retry on new grant"),Trip.CanSeek(.6f,2) && Trip.Advance(1,300,.1f));
    TestTrue(TEXT("progress renews watch"),Trip.Advance(1,240,.2f) && Trip.Advance(1,190,.2f));
    TestTrue(TEXT("blocked detour releases route"),!Trip.Advance(1,190,.3f) && Trip.Retry>0 && !Trip.Slot);
    for(int32 Flags=0;Flags<16;++Flags){
        TestEqual(TEXT("flag and role constraints"),FArenaBotSupply::MayLeaveRoute(
            (Flags&1)!=0,(Flags&2)!=0,(Flags&4)!=0,(Flags&8)!=0),Flags==0);
    }
    return true;
}
#endif
