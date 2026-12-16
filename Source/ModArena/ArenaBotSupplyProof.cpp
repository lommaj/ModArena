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
    if(GetNetMode()!=NM_Standalone || Players.IsEmpty() || Match->Elapsed>6 || Match->Winner>=0)
        return Stop(false,TEXT("invalid setup or timeout"));
    auto* Player=Players[0].Get();
    auto Place=[](ACharacter* Pawn,FVector At){
        Pawn->GetCharacterMovement()->StopMovementImmediately();
        Pawn->GetCharacterMovement()->DisableMovement();
        Pawn->SetActorLocation(At+FVector(0,0,14),false,nullptr,ETeleportType::TeleportPhysics);
    };
    // Above the map to isolate contacts from decorative and floor collision.
    const FVector Loft(0,0,4200);
    const FVector Forward=FVector::ForwardVector;
    if(Match->Playlist=="TDM"){
        if(Players.Num()<2) return; // Team controller spawn follows the first live tick.
        auto* Other=Players[1].Get();
        if(!Other->Scorecard() || !Player->Scorecard() || Other->Scorecard()->Team==Player->Scorecard()->Team)
            return Stop(false,TEXT("missing opposing runner"));
        const auto Launch=[&](uint8 Slot){
            PlayCore(Other,Slot,false,Other->GetActorLocation(),Forward);
        };
        switch(Step){
        case 0:
            ResetRunner(Player);
            Place(Player,Loft);
            for(int32 I=1;I<Players.Num();++I){
                Players[I]->Grace=30;
                Place(Players[I],I==1?Loft-Forward*225.:Loft+FVector(0,3500.*I,0));
            }
            Launch(2); // Direct Nova and a later Eclipse contact under the same grace.
            Launch(8);
            if(!CoreSim || Player->Health!=100 || Player->ProtectionTenths!=10)
                return Stop(false,TEXT("protected direct contact"));
            ++Step; break;
        case 1:
            if(Player->Health!=100 || Player->Grace<=0) return Stop(false,TEXT("protected delayed contact"));
            Match->OrbPositions.Reset();
            AppendCoreOrbs();
            if(Match->OrbPositions.Num()!=1) return Stop(false,TEXT("missing Eclipse"));
            if(!Match->OrbPositions[0].Field) break;
            // Reset before the field expires, with the same living pawn and controller.
            ResetRunner(Other);
            Place(Other,Loft-Forward*225.);
            Other->Grace=30;
            ++Step; break;
        case 2:
            if(CoreSim) return Stop(false,TEXT("field survived reset"));
            if(Player->Grace>0) break;
            Launch(2);
            if(Player->Health!=84 || Player->ProtectionTenths!=0) return Stop(false,TEXT("direct after grace"));
            Launch(5);
            if(!CoreSim) return Stop(false,TEXT("missing Vortex"));
            HurtPlayer(Other,100);
            ++Step; break;
        case 3:
            return Stop(!CoreSim && Other->Health==0 && Player->Health==84,
                TEXT("runner grace direct delayed field reset death"));
        }
        return;
    }
    if(Players.Num()!=1 || Guides.Num()<2 || !Guides[0] || !Guides[1]) return Stop(false,TEXT("guide setup"));
    auto* Gear=Player->FindComponentByClass<UArenaGear>();
    if(!Gear) return Stop(false,TEXT("missing gear"));
    auto QueueBoth=[&](FVector Start){
        QueueBotPulse(0,Start,Forward*565.);
        PlayCore(Guides[0],5,false,Start,Forward);
        return Orbs.Num()==1 && CoreSim.IsValid();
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
        if(Match->BeamGame()){
            if(Gear->Charges(1)!=0 || !ProtectedGuide(0)) return Stop(false,TEXT("fixed kit grace"));
            Life=A.Life;
            Place(Guides[0],FVector(0,0,-900));
            Step=9; break;
        }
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
        if(!QueueBoth(Loft)) return Stop(false,TEXT("missing pre-death effects"));
        Life=A.Life; A.HP=0; A.Respawn=.15f;
        ++Step; break;
    case 3:
        if(CoreSim || !Orbs.IsEmpty()) return Stop(false,TEXT("guide effect survived death"));
        if(A.Life==Life) return;
        if(A.Life!=Life+1 || A.HP!=100 || A.Bag.Owned!=1 || A.Bag.Selected ||
           A.Bag.Armor || A.Bag.Charge[8] || B.Bag.Owned!=1) return Stop(false,TEXT("normal respawn"));
        Life=A.Life;
        A.Bag=Collected;
        A.Bag.Armor=25;
        if(!QueueBoth(Loft)) return Stop(false,TEXT("missing pre-fall effects"));
        Place(Guides[0],FVector(0,0,-900));
        ++Step; break;
    case 4:
        if(A.Life==Life) return;
        if(CoreSim || !Orbs.IsEmpty()) return Stop(false,TEXT("guide effect survived fall"));
        if(A.Life!=Life+1 || A.HP!=100 || A.Bag.Owned!=1 || A.Bag.Selected ||
           A.Bag.Armor || A.Bag.Charge[8] || Guides[0]->GetActorLocation().Z<-500)
            return Stop(false,TEXT("fall recovery"));
        ++Step; break;
    case 5:
        if(Match->Elapsed<1.1f) return;
        if(A.Life!=Life+1) return Stop(false,TEXT("duplicate fall reset"));
        for(auto& Bot:Stats) Bot.Next=30;
        if(A.Grace<=0 || Gear->Charges(1)<=0) return Stop(false,TEXT("pre-fall setup"));
        if(!PlayCore(Player,5,false,Loft,Forward) || !CoreSim)
            return Stop(false,TEXT("missing runner effect before fall"));
        Place(Player,FVector(0,0,-900));
        Step=8; break;
    case 8:
        if(CoreSim) return Stop(false,TEXT("runner effect survived fall"));
        if(Player->Grace<=0 || Player->Grace>1 || Player->GetActorLocation().Z<-600 ||
           Player->Health!=100 || Gear->Charges(1)!=0 || Player->Scorecard()->Deaths!=0)
            return Stop(false,TEXT("runner fall reset"));
        Place(Player,Loft);
        if(!QueueBoth(Player->GetActorLocation()-Forward*225.)) return Stop(false,TEXT("missing protected effects"));
        Step=6; break;
    case 6:
        if(Player->Health!=100) return Stop(false,TEXT("guide contact under grace"));
        if(Player->Grace>0) return;
        if(CoreSim || !Orbs.IsEmpty()) return Stop(false,TEXT("protected impacts failed to terminate"));
        QueueBotPulse(0,Player->GetActorLocation()-Forward*225.,Forward*565.);
        ++Step; break;
    case 9:
        if(A.Life==Life) return;
        if(A.Life!=Life+1 || !ProtectedGuide(0) || A.HP!=100 || Guides[0]->GetActorLocation().Z<-500)
            return Stop(false,TEXT("fixed guide fall"));
        Place(Player,FVector(0,0,-900));
        Step=10; break;
    case 10:
        if(Player->GetActorLocation().Z<-600) return;
        if(Player->Grace<=0 || Player->Grace>1 || Player->ProtectionTenths!=10 ||
           Player->Health!=100 || Player->Scorecard()->Deaths!=0 || A.Life!=Life+1)
            return Stop(false,TEXT("fixed runner fall"));
        return Stop(true,TEXT("fixed kit protected guide and runner fall"));
    case 7:
        if(!Orbs.IsEmpty()) return;
        return Stop(Player->Health==86,TEXT("contested exhaustion respawn fall guide grace death runner effect retired"));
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
    Trip.Stop();
    for(int32 I=0;I<11;++I){
        TestTrue(TEXT("a moving detour can advance"),Trip.Advance(2,600.-I*30.,.25f));
    }
    TestFalse(TEXT("even a moving detour must end after three seconds"),Trip.Advance(2,240.,.3f));
    TestTrue(TEXT("timed out detour clears its target and waits before retrying"),
        !Trip.Slot && !Trip.CanSeek(.2f,4));
    Trip.Stop();
    TestTrue(TEXT("new life can seek a different pickup"),Trip.CanSeek(.05f,8) && Trip.Advance(3,200.,.05f));
    TestFalse(TEXT("a vanished path releases the target"),Trip.Advance(0,0.,.05f));
    TestFalse(TEXT("lost path does not trigger immediate reselection"),Trip.CanSeek(.1f,8));
    for(int32 Flags=0;Flags<16;++Flags){
        TestEqual(TEXT("flag and role constraints"),FArenaBotSupply::MayLeaveRoute(
            (Flags&1)!=0,(Flags&2)!=0,(Flags&4)!=0,(Flags&8)!=0),Flags==0);
    }
    return true;
}
#endif
