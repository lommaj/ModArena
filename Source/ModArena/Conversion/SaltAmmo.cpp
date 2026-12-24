#include "SaltAmmo.h"
#include "SaltRun.h"
#include "Engine/World.h"

void FSaltAmmo::Equip(int32 NewKit)
{
    Kit=NewKit;
    Loaded=Capacity();
    Reserve=SaltAmmo::Rule(Kit).Reserve;
    Cancel();
}

bool FSaltAmmo::StartReload(double Now)
{
    if(!CanReload()) return false;
    ReloadStart=Now;
    ReloadEnd=Now+SaltAmmo::Rule(Kit).ReloadMS*.001;
    return true;
}

bool FSaltAmmo::Advance(double Now)
{
    // An empty pickup or restored seat may have cancelled its old timer.
    // Start fresh when active again, without transferring anything early.
    if(!Reloading()) return Loaded==0 && StartReload(Now);
    if(Now<ReloadEnd) return false;
    // A delayed server tick may span more than one insert. Charge each shell
    // once and start the next insert at the old deadline, never at tick time.
    do{
        const int32 Count=FMath::Min(Reserve,Kit==SaltShop::Fold?1:Capacity()-Loaded);
        Loaded+=Count;
        Reserve-=Count;
        const double Deadline=ReloadEnd;
        Cancel();
        if(Kit!=SaltShop::Fold || !StartReload(Deadline)) break;
    }while(Now>=ReloadEnd);
    return true;
}

bool FSaltAmmo::Spend(double Now)
{
    Advance(Now);
    if(Kit==SaltShop::Knot) return true;
    if(!CanFire()){
        StartReload(Now);
        return false;
    }
    Cancel();
    if(--Loaded==0) StartReload(Now);
    return true;
}

bool ASaltRunner::CanHandleAmmo(const ASaltRunState& State)
{
    auto* Mode=GetWorld()->GetAuthGameMode<ASaltRunMode>();
    return HasAuthority() && Mode && State.Winner<0 && Mode->Players.Contains(this) &&
        Mode->AllowContact(this) && Health>0 && bPlayedRound && Ammo.Kit==Kit &&
        Scorecard() && !Scorecard()->IsOnlyASpectator() && !ThrowingGrenade();
}

void ASaltRunner::ServerReload_Implementation(int32 Phase,int32 ExpectedKit)
{
    const auto* State=GetWorld()->GetGameState<ASaltRunState>();
    if(!State || Phase!=State->Flow.Serial || ExpectedKit!=Kit || !CanHandleAmmo(*State)) return;
    if(Ammo.StartReload(State->GetServerWorldTimeSeconds())) ForceNetUpdate();
}

bool ASaltRunner::TrySpendAmmo()
{
    const auto* State=GetWorld()->GetGameState<ASaltRunState>();
    if(!State || !CanHandleAmmo(*State)) return false;
    const double Now=State->GetServerWorldTimeSeconds();
    const bool WasReloading=Ammo.Reloading();
    const bool Accepted=Ammo.Spend(Now);
    if((Accepted && Kit!=SaltShop::Knot) || WasReloading!=Ammo.Reloading()) ForceNetUpdate();
    return Accepted;
}


#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/Engine.h"
#include "../ArenaInstance.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltAmmoTest,"ModArena.Salt.Ammo",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FSaltAmmoTest::RunTest(const FString&)
{
    FSaltAmmo Gun;
    for(int32 I=0;I<int32(UE_ARRAY_COUNT(SaltAmmo::Rules));++I){
        Gun.Equip(I);
        TestFalse(TEXT("Full kit cannot start a reload"),Gun.StartReload(1.));
        if(I==SaltShop::Knot){
            TestTrue(TEXT("Knife has no ammunition cost"),Gun.Spend(1.) && Gun.Loaded==0 && Gun.Reserve==0);
            continue;
        }
        const int32 Total=Gun.Loaded+Gun.Reserve;
        int32 Spent=0;
        double Now=1.;
        while(Spent<Total){
            if(!Gun.Spend(Now)) return TestTrue(TEXT("Loaded trigger"),false);
            ++Spent;
            if(!Gun.Loaded && Gun.Reserve>0){
                TestTrue(TEXT("Empty trigger starts reload"),Gun.Reloading());
                const double Half=(Gun.ReloadEnd+Gun.ReloadStart)*.5;
                TestTrue(TEXT("Halfway"),FMath::IsNearlyEqual(Gun.Progress(Half),.5f));
                TestFalse(TEXT("No rounds granted early"),Gun.Spend(Gun.ReloadEnd-.01));
                Now+=6.;
                Gun.Advance(Now);
            }
            if(Gun.Loaded+Gun.Reserve!=Total-Spent) return TestTrue(TEXT("Magazine accounting"),false);
        }
        TestFalse(TEXT("No reserve means no free reload"),Gun.Spend(Now+100.) || Gun.Reloading());
    }
    Gun.Equip(1);
    Gun.Spend(1.);
    Gun.StartReload(2.);
    TestFalse(TEXT("Magazine locked during reload"),Gun.Spend(3.));
    TestFalse(TEXT("Duplicate reload ignored"),Gun.StartReload(3.));
    TestTrue(TEXT("Only missing rounds transferred"),Gun.Advance(4.36) && Gun.Loaded==30 && Gun.Reserve==89);
    Gun.Equip(SaltShop::Fold);
    Gun.Loaded=0;
    Gun.StartReload(10.);
    TestFalse(TEXT("Shell not inserted early"),Gun.Spend(10.57));
    TestTrue(TEXT("Missed frames catch up exactly two shells"),Gun.Advance(11.17) && Gun.Loaded==2 &&
        Gun.Reserve==30 && Gun.Reloading());
    TestTrue(TEXT("Fire interrupts shell insert"),Gun.Spend(11.2) && Gun.Loaded==1 && !Gun.Reloading());
    TestFalse(TEXT("Cancelled insert stays cancelled"),Gun.Advance(30.));
    Gun.Spend(31.);
    Gun.Cancel();
    TestTrue(TEXT("Restored empty starts a fresh timer"),Gun.Advance(50.) && Gun.ReloadStart==50. &&
        Gun.Loaded==0 && Gun.Reserve==30);
    TestTrue(TEXT("Restored empty inserts only at deadline"),!Gun.Advance(50.5) && Gun.Advance(50.59) &&
        Gun.Loaded==1 && Gun.Reserve==29);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltReloadClockTest,"ModArena.Salt.ReloadClock",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FSaltReloadClockTest::RunTest(const FString&)
{
    FSaltAmmo Gun;
    Gun.Equip(SaltShop::Fold);
    Gun.Loaded=6;
    if(!TestTrue(TEXT("Start first insert"),Gun.StartReload(50.))) return false;
    const double Deadline=Gun.ReloadEnd;
    Gun.ObserveReload(10.,48.5);
    Gun.ObserveReload(10.29,48.79);
    TestTrue(TEXT("Cold client reaches visible insert"),FMath::IsNearlyEqual(Gun.Progress(48.79),.5f,.001f));
    TestTrue(TEXT("Newer server clock takes precedence"),Gun.Progress(50.45)>.75f);
    Gun.ObserveReload(11.,49.5);
    TestTrue(TEXT("Visual completion grants no rounds"),Gun.Progress(49.5)==1.f && !Gun.Advance(50.57) &&
        Gun.ReloadEnd==Deadline && Gun.Loaded==6 && Gun.Reserve==32);
    TestTrue(TEXT("Next shell starts at original deadline"),Gun.Advance(Deadline) &&
        Gun.Loaded==7 && Gun.Reserve==31 && Gun.Progress(Deadline)==0.f);
    Gun.ObserveReload(11.1,Deadline+.29);
    TestTrue(TEXT("Late observer joins in progress"),FMath::IsNearlyEqual(Gun.Progress(Deadline+.29),.5f,.001f));
    Gun.Cancel();
    TestTrue(TEXT("Interrupt clears visual progress"),Gun.Progress(100.)==0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltReloadMatrixTest,"ModArena.Salt.ReloadMatrix",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FSaltReloadMatrixTest::RunTest(const FString&)
{
    constexpr int32 Capacities[]={12,30,5,30,20,8,24,0,12,25,7};
    constexpr int32 Reserves[]={36,90,20,90,60,32,72,0,36,75,35};
    constexpr int32 Times[]={1600,2350,3000,2000,2400,580,2100,0,1800,2150,2200};
    static_assert(UE_ARRAY_COUNT(Capacities)==UE_ARRAY_COUNT(SaltAmmo::Rules));
    for(int32 Index=0;Index<int32(UE_ARRAY_COUNT(Capacities));++Index){
        FSaltAmmo Gun;
        Gun.Equip(Index);
        TestEqual(TEXT("Capacity"),Gun.Loaded,Capacities[Index]);
        TestEqual(TEXT("Reserve"),Gun.Reserve,Reserves[Index]);
        if(Index==SaltShop::Knot){
            TestTrue(TEXT("Contact kit never reloads"),Gun.Spend(1.) && !Gun.StartReload(1.) && !Gun.Advance(10.));
            continue;
        }
        for(int32 Missing=1;Missing<=Capacities[Index];++Missing){
            Gun.Equip(Index);
            Gun.Loaded-=Missing;
            Gun.Reserve=FMath::Min(Gun.Reserve,3);
            const int32 Before=Gun.Loaded;
            const double Delay=Times[Index]*.001;
            if(!TestTrue(TEXT("Start reload"),Gun.StartReload(10.))) return false;
            TestTrue(TEXT("Deadline"),FMath::IsNearlyEqual(Gun.ReloadEnd,10.+Delay,1.e-6));
            TestFalse(TEXT("No early rounds"),Gun.Advance(10.+Delay-.001));
            Gun.Cancel();
            TestTrue(TEXT("Cancel preserves ammo"),Gun.Loaded==Before && Gun.Reserve==3 && !Gun.Reloading());
            TestTrue(TEXT("Fresh deadline after interrupt"),Gun.StartReload(20.) && !Gun.Advance(20.+Delay-.001));
            TestTrue(TEXT("Delayed completion"),Gun.Advance(20.+Delay*Missing+.001));
            TestTrue(TEXT("Partial reserve is conserved"),!Gun.Reloading() &&
                Gun.Loaded==Before+FMath::Min(3,Missing) && Gun.Loaded+Gun.Reserve==Before+3);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltAmmoAuthorityTest,"ModArena.Salt.AmmoAuthority",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FSaltAmmoAuthorityTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Ammo world"),World)) return false;
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    ON_SCOPE_EXIT {GEngine->DestroyWorldContext(World); World->DestroyWorld(false);};
    Context.OwningGameInstance=NewObject<UArenaInstance>(GEngine);
    World->SetGameInstance(Context.OwningGameInstance);
    FURL URL;
    URL.AddOption(TEXT("game=/Script/ModArena.SaltRunMode"));
    if(!TestTrue(TEXT("Salt mode"),World->SetGameMode(URL))) return false;
    World->InitializeActorsForPlay(URL);
    auto* Mode=World->GetAuthGameMode<ASaltRunMode>();
    auto* State=World->GetGameState<ASaltRunState>();
    if(!TestTrue(TEXT("Salt authority"),Mode && State)) return false;
    Mode->Match=State;
    Mode->ConfigureMatch();
    auto* PC=World->SpawnActor<ASaltSeatController>();
    auto* Player=World->SpawnActor<ASaltRunner>(FVector(0,0,92),FRotator::ZeroRotator);
    if(!TestTrue(TEXT("Player fixture"),PC && Player && PC->GetPlayerState<AArenaPlayer>())) return false;
    PC->Possess(Player);
    Mode->Players.Add(Player);
    if(!TestNotNull(TEXT("Player state"),Player->Scorecard())) return false;
    Player->Scorecard()->Team=0;
    Player->bPlayedRound=true;
    State->Flow.Serial=3;
    State->Flow.Phase="Buy";
    TestFalse(TEXT("No shots during buy"),Player->TrySpendAmmo());
    State->Flow.Phase="Live";
    if(!TestTrue(TEXT("Live starter shot"),Player->TrySpendAmmo())) return false;
    Player->ServerReload(2,0);
    Player->ServerReload(3,1);
    TestFalse(TEXT("Stale phase or wrong kit rejected"),Player->Ammo.Reloading());
    Player->ServerReload(3,0);
    TestTrue(TEXT("Active reload locks firing"),Player->Ammo.Reloading() && !Player->TrySpendAmmo());
    State->Panel(FVector(0,0,-10),FVector(400,400,20),FLinearColor::White,0,true);
    auto& Drop=State->Drops.AddDefaulted_GetRef();
    Drop.Id=15;
    Drop.Kit=1;
    Drop.Location=FVector(25,0,24);
    Drop.Ammo.Equip(1);
    Drop.Ammo.Loaded=9;
    Drop.Ammo.Reserve=4;
    Player->ServerTransfer(15,3);
    if(!TestTrue(TEXT("Pickup preserves counts and cancels reload"),State->Drops.IsEmpty() && Player->Kit==1 &&
        !Player->Ammo.Reloading() && Player->Ammo.Loaded==9 && Player->Ammo.Reserve==4)) return false;
    Player->TrySpendAmmo();
    Player->ServerReload(3,1);
    Player->ServerTransfer(0,3);
    TestTrue(TEXT("Drop restores original starter"),Player->Kit==0 && Player->Ammo.Loaded==11 && !Player->Ammo.Reloading());
    TestTrue(TEXT("Drop preserves remaining rounds"),State->Drops.Num()==1 && State->Drops[0].Ammo.Loaded==8 &&
        State->Drops[0].Ammo.Reserve==4 && !State->Drops[0].Ammo.Reloading());
    if(State->Drops.Num()!=1) return false;
    State->Drops[0].Ammo.Loaded=0;
    Player->ServerTransfer(State->Drops[0].Id,3);
    TestTrue(TEXT("Empty pickup starts reload from existing reserve"),Player->Kit==1 &&
        Player->Ammo.Reloading() && Player->Ammo.Loaded==0 && Player->Ammo.Reserve==4);
    // Secondary swap round-trip while holding primary preserves both slots' exact ammo.
    Player->Ammo.Cancel();
    Player->Ammo.Loaded=6;
    Player->Ammo.Reserve=3;
    auto& SideDrop=State->Drops.AddDefaulted_GetRef();
    SideDrop.Id=29;
    SideDrop.Kit=SaltShop::Veil;
    SideDrop.Location=FVector(25,0,24);
    SideDrop.Ammo.Equip(SaltShop::Veil);
    SideDrop.Ammo.Loaded=10;
    SideDrop.Ammo.Reserve=20;
    Player->ServerTransfer(29,3);
    TestTrue(TEXT("Sidearm pickup preserves primary ammo"),Player->Kit==SaltShop::Veil &&
        Player->Ammo.Loaded==10 && Player->Ammo.Reserve==20 &&
        Player->PrimaryKit==1 && Player->PrimaryAmmo.Loaded==6 && Player->PrimaryAmmo.Reserve==3);
    TestTrue(TEXT("Equip primary retains exact primary rounds"),Player->EquipSlot(0) &&
        Player->Kit==1 && Player->Ammo.Loaded==6 && Player->Ammo.Reserve==3 &&
        Player->SidearmKit==SaltShop::Veil && Player->SidearmAmmo.Loaded==10);
    Player->Health=0;
    TestFalse(TEXT("Eliminated player cannot shoot"),Player->TrySpendAmmo());
    return true;
}
#endif
