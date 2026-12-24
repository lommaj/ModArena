#if !UE_BUILD_SHIPPING
#include "SaltRun.h"
#include "SaltGrenades.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"

// Use the normal authority throw and replication paths before the economy proof.
// Each participant is both thrower and observer. Keep this out of shipping ticks.
bool ASaltRunMode::RunThrowProof()
{
    auto Fail=[](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("SESSION grenade proof failed %s"),Why);
        FPlatformMisc::RequestExit(false);
        return false;
    };
    if(ProofPhase==0){
        if(Board()->Flow.Phase!="Buy") return Fail(TEXT("initial phase"));
        AdvanceLifecycle(Board()->Flow.Deadline);
        if(Board()->Flow.Phase!="Live") return Fail(TEXT("live"));
        ProofStart=ProofTime;
        ProofPhase=-1;
    }
    constexpr uint8 Kinds[]={0,0,2,2,1,1};
    const int32 Attempt=-ProofPhase-1;
    const int32 Lane=Attempt/7,Index=Attempt%7;
    if(Index<UE_ARRAY_COUNT(Kinds)){
        if(ProofTime-ProofStart<1.5f+Index*1.65f) return false;
        auto* P=CastChecked<ASaltRunner>(Players[Index%2].Get());
        auto* Other=CastChecked<ASaltRunner>(Players[1-Index%2].Get());
        if(!P->GetController() || !P->Scorecard()) return Fail(TEXT("missing controller"));
        // The open and bouncing lanes run along the unloading sheds. For
        // cover, place the observer just across the solid shed wall.
        const bool West=Index%2==0;
        const double X=Lane==2?(West?-3450.:3360.):(West?-3800.:3800.);
        const double Y=West?430.:-610.;
        const FVector From(X,Y,92.);
        const FVector To=Lane==2?FVector(West?-3090.:3000.,Y,92.):From+FVector(180,0,0);
        P->SetActorLocation(From,false,nullptr,ETeleportType::TeleportPhysics);
        Other->SetActorLocation(To,false,nullptr,ETeleportType::TeleportPhysics);
        const FRotator Previous=P->GetControlRotation();
        P->GetController()->SetControlRotation(FRotator(Lane==1?-55.:-90.,90.,0.));
        const uint8 Before=P->GrenadeMask,Kind=Kinds[Index];
        if(!(Before & (1<<Kind))) return Fail(TEXT("missing inventory"));
        P->ServerThrowGrenade(Kind,Board()->Flow.Serial);
        P->ServerThrowGrenade(Kind,Board()->Flow.Serial);
        P->GetController()->SetControlRotation(Previous);
        if(P->GrenadeMask!=(Before & ~(1<<Kind))) return Fail(TEXT("consumption"));
        UE_LOG(LogTemp,Display,TEXT("SALT inventory lane=%d player=%d before=%d after=%d"),
            Lane,P->Scorecard()->GetPlayerId(),int32(Before),int32(P->GrenadeMask));
        --ProofPhase;
        return false;
    }
    if(ProofTime-ProofStart<17.8f) return false;
    if(TActorIterator<ASaltGrenade> It(GetWorld()); It) return Fail(TEXT("stale grenade"));
    if(!SignalPhase("RosterLost") || !SignalPhase("StartGame")) return Fail(TEXT("round reset"));
    if(Lane<2){
        AdvanceLifecycle(Board()->Flow.Deadline);
        if(Board()->Flow.Phase!="Live") return Fail(TEXT("next live"));
        ProofStart=ProofTime;
        --ProofPhase;
        return false;
    }
    ProofPhase=0;
    return true;
}
#endif

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "../ArenaInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltGrenadeAuthorityTest,"ModArena.Salt.GrenadeAuthority",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FSaltGrenadeAuthorityTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    ON_SCOPE_EXIT {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    Context.OwningGameInstance=NewObject<UArenaInstance>(GEngine);
    World->SetGameInstance(Context.OwningGameInstance);
    FURL URL;
    URL.AddOption(TEXT("game=/Script/ModArena.SaltRunMode"));
    if(!TestTrue(TEXT("Salt authority"),World->SetGameMode(URL))) return false;
    World->InitializeActorsForPlay(URL);
    auto* Mode=World->GetAuthGameMode<ASaltRunMode>();
    auto* Board=World->GetGameState<ASaltRunState>();
    if(!TestTrue(TEXT("Salt match"),Mode && Board)) return false;
    Mode->Match=Board;
    Mode->ConfigureMatch();
    Board->bFromLobby=true;
    Board->bLobbyOpen=false;
    Board->Flow.Phase=TEXT("Buy");
    Board->Flow.Serial=12;
    ASaltRunner* Team[4]={};
    for(int32 I=0;I<4;++I)
    {
        auto* Player=World->SpawnActor<ASaltRunner>(FVector(0,I*400,2000),FRotator::ZeroRotator);
        auto* Card=World->SpawnActor<AArenaPlayer>();
        if(!TestTrue(TEXT("Arena participants"),Player && Card)) return false;
        Player->SetPlayerState(Card);
        Card->Team=I<2 ? 0 : 1;
        Card->SetPlayerId(500+I);
        Player->bPlayedRound=true;
        Player->Health=100;
        Player->Grace=0;
        Mode->Players.Add(Player);
        Team[I]=Player;
    }
    auto* Shooter=Team[0];
    TestEqual(TEXT("Fresh spawn starts with 0 grenades"),int32(Shooter->GrenadeMask),0);
    Shooter->ServerThrowGrenade(0,12);
    TestEqual(TEXT("Empty grenade throw rejected during buy"),int32(Shooter->GrenadeMask),0);
    Board->Flow.Phase=TEXT("Live");
    ++Board->Flow.Serial;
    Shooter->ServerThrowGrenade(0,13);
    TestEqual(TEXT("Empty grenade throw rejected while live"),int32(Shooter->GrenadeMask),0);
    // Grant full utility pack (HE, Smoke, Flash) to exercise buy-lock, stale-serial, reload-lock, and consumption.
    Board->Flow.Phase=TEXT("Buy");
    Shooter->GrenadeMask=7;
    Shooter->ServerThrowGrenade(0,13);
    TestEqual(TEXT("No throw during buy"),int32(Shooter->GrenadeMask),7);
    Board->Flow.Phase=TEXT("Live");
    ++Board->Flow.Serial;
    Shooter->ServerThrowGrenade(0,13);
    Shooter->ServerThrowGrenade(255,14);
    TestEqual(TEXT("Stale and invalid throws rejected"),int32(Shooter->GrenadeMask),7);
    Shooter->Ammo.ReloadEnd=2.;
    Shooter->ServerThrowGrenade(0,14);
    TestEqual(TEXT("Reload blocks throw"),int32(Shooter->GrenadeMask),7);
    Shooter->Ammo.Cancel();
    Shooter->ServerThrowGrenade(0,14);
    Shooter->ServerThrowGrenade(1,14);
    TestEqual(TEXT("One HE and lockout"),int32(Shooter->GrenadeMask),6);
    World->TimeSeconds+=.6;
    Shooter->ServerThrowGrenade(0,14);
    ASaltGrenade* Projectile=nullptr;
    int32 Active=0;
    for(TActorIterator<ASaltGrenade> It(World);It;++It){Projectile=*It;++Active;}
    if(!TestEqual(TEXT("No HE replay"),Active,1)) return false;
    Projectile->Tick(1.44f);
    const FVector Near=Projectile->GetActorLocation();
    Team[1]->SetActorLocation(Near+FVector(-125,0,0));
    Team[2]->SetActorLocation(Near+FVector(0,125,0));
    Team[3]->SetActorLocation(Near-FVector(0,125,0));
    Team[2]->Armor=25;
    Board->Panel(Near-FVector(0,75,0),FVector(220,10,220),FLinearColor::Gray,0,true);
    Projectile->Tick(.03f);
    TestEqual(TEXT("Friendly protected"),Team[1]->Health,100);
    TestTrue(TEXT("Visible opponent loses armor then health"),Team[2]->Health<100 && Team[2]->Armor==0);
    TestEqual(TEXT("Solid wall protects opponent"),Team[3]->Health,100);
    const auto& Hit=Team[2]->Wounds;
    const FVector Away=(Team[2]->GetActorLocation()-Projectile->GetActorLocation()).GetSafeNormal();
    TestTrue(TEXT("One outward HE reaction on the exposed opponent"),
        Hit.Serial==1 && Hit.Energy==3 && FVector::DotProduct(Hit.Direction,Away)>.99);
    TestTrue(TEXT("Protected or occluded players receive no HE reaction"),
        !Team[0]->Wounds.Serial && !Team[1]->Wounds.Serial && !Team[3]->Wounds.Serial);
    const int32 Remaining=Team[2]->Health;
    Projectile->Tick(.2f);
    TestEqual(TEXT("Payload once"),Team[2]->Health,Remaining);

    // Keep the flash well away from the first blast and its test wall.
    Shooter->SetActorLocation(FVector(0,0,5000));
    Shooter->ServerThrowGrenade(2,14);
    ASaltGrenade* Flash=nullptr;
    for(TActorIterator<ASaltGrenade> It(World);It;++It) if(*It!=Projectile) Flash=*It;
    if(!TestNotNull(TEXT("Flash launched"),Flash)) return false;
    Flash->Tick(1.14f);
    const FVector Site=Flash->GetActorLocation();
    Team[2]->SetActorLocation(Site+FVector(0,200,0));
    Team[2]->SetActorRotation(FRotator(0,-90,0));
    Team[3]->SetActorLocation(Site-FVector(0,200,0));
    Board->Panel(Site-FVector(0,100,0),FVector(220,10,240),FLinearColor::Gray,0,true);
    TestFalse(TEXT("No early flash"),Team[2]->FlashBlinded());
    Flash->Tick(.03f);
    TestTrue(TEXT("An exposed opponent sees the flash"),Team[2]->FlashBlinded());
    TestFalse(TEXT("Solid wall blocks flash"),Team[3]->FlashBlinded());
    TestEqual(TEXT("Flash deals no health damage"),Team[2]->Health,Remaining);
    World->TimeSeconds+=2.;
    TestFalse(TEXT("Blindness clears"),Team[2]->FlashBlinded());
    Shooter->ServerThrowGrenade(1,14);
    ASaltGrenade* Cloud=nullptr;
    for(TActorIterator<ASaltGrenade> It(World);It;++It) if(*It!=Projectile && *It!=Flash) Cloud=*It;
    if(!TestNotNull(TEXT("Smoke launched"),Cloud)) return false;
    Cloud->Tick(1.46f);
    World->TimeSeconds+=1.;
    Cloud->SetActorLocation(Site+FVector(0,100,-55));
    Shooter->GrenadeMask=4;
    Shooter->ServerThrowGrenade(2,14);
    ASaltGrenade* SecondFlash=nullptr;
    for(TActorIterator<ASaltGrenade> It(World);It;++It)
        if(*It!=Projectile && *It!=Flash && *It!=Cloud) SecondFlash=*It;
    if(!TestNotNull(TEXT("Flash behind smoke launched"),SecondFlash)) return false;
    SecondFlash->Tick(1.17f);
    TestTrue(TEXT("Flash landed in the same lane"),SecondFlash->GetActorLocation().Equals(Site,40.));
    TestFalse(TEXT("Smoke shields the exposed player"),Team[2]->FlashBlinded());
    TestTrue(TEXT("No repeat HE, flash or smoke damage reactions"),Hit.Serial==1 && !Team[3]->Wounds.Serial);
    return true;
}
#endif
