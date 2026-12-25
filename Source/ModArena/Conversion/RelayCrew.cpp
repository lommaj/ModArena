#include "RelayMode.h"
#if WITH_EDITOR
#include "../ArenaCatalog.h"
#include "../ArenaGear.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

// Run on the same authority as the ordinary two-client objective check.
// Place allies beside the user only for the radius portions of this fixture.
bool ARelayMode::CheckCrew(ARelayRunner* A,ARelayRunner* B)
{
    const int Side=A->Scorecard()->Team;
    const auto Items=ArenaCatalog::Rows(TEXT("relay"));
    if(Items.Num()!=Relay::Count) return false;
    auto Fail=[](const TCHAR* CheckName){
        UE_LOG(LogTemp,Error,TEXT("RELAY crew failed %s"),CheckName);
        return false;
    };
    const float Now=Match->Elapsed;
    auto Equip=[&](uint8 RoleId){
        B->Scorecard()->Team=1-Side;
        ResetRunner(A); ResetRunner(B);
        B->SelectRole(Relay::Courier);
        A->SelectRole(RoleId);
        A->ReadyAt=0;
        A->Grace=B->Grace=0;
        return A->RelayRole==RoleId && FMath::IsNearlyEqual(A->MovementScale(),Relay::Pace[RoleId]) &&
            PlayerContact(A,false)==Items[RoleId].Primary && PlayerContact(A,true)==Items[RoleId].Secondary;
    };
    auto Join=[&](){
        B->Scorecard()->Team=Side;
        B->SetActorLocation(A->GetActorLocation()+FVector(0,95,0));
    };
    // Drive the actual server launch, flight, contact and damage path. Set a
    // known short lane because the two clients are still at the role selector.
    auto Fire=[&](bool Alternate){
        const FVector Start=A->GetActorLocation();
        B->SetActorLocation(Start+FVector(0,125,0));
        if(!PlayConversionAction(A,Alternate,Start,FVector::RightVector)) return false;
        TickCores(.125f);
        return true;
    };
    // Ask the regular bot planner on the two real runners. Only the fixture
    // sets their situation. The cast still goes through ServerSupport.
    auto Plan=[&](bool Contact=false,bool FlagRun=false){
        return BotSupportTarget(*A,Contact,FlagRun);
    };
    if(!Equip(Relay::Mender)) return Fail(TEXT("mender"));
    Join();
    A->ServerSupport();
    if(!A->SupportReady() || Plan(true)) return Fail(TEXT("full squad"));
    B->Health=86;
    B->SetActorLocation(A->GetActorLocation()+FVector(0,601,0));
    if(Plan(true)) return Fail(TEXT("outside radius"));
    Join();
    B->Frozen=true;
    if(Plan(true)) return Fail(TEXT("frozen patient"));
    B->Frozen=false;
    B->Scorecard()->Team=1-Side;
    if(Plan(true)) return Fail(TEXT("enemy patient"));
    Join();
    if(B->GetVelocity().SizeSquared2D()>0 || Plan()!=B) return Fail(TEXT("stationary patient"));
    A->Health=45;
    A->ServerSupport();
    A->ServerSupport();
    if(A->Health!=80 || B->Health!=100 || A->SupportReady() || Plan(true)) return Fail(TEXT("restore"));
    if(!Fire(true) || A->Health!=80 || B->Health!=100) return Fail(TEXT("friendly syringe"));
    B->Scorecard()->Team=1-Side;
    if(!Fire(false) || A->Health!=80 || B->Health!=78) return Fail(TEXT("primary syringe"));
    if(!Fire(true) || A->Health!=88 || B->Health!=42) return Fail(TEXT("direct siphon"));
    if(!Equip(Relay::Anchor)) return Fail(TEXT("anchor"));
    {
        // Use real floor collisions with the other runner still at their base.
        auto& Launch=A->GetCharacterMovement()->PendingLaunchVelocity;
        TGuardValue<FVector> RestoreLaunch(Launch,FVector::ZeroVector);
        TGuardValue<int32> RestoreRules(Match->Rules.Switches,Match->Rules.Switches&~FArenaRules::RocketJump);
        auto FloorRocket=[&](){
            if(!PlayConversionAction(A,false,A->GetActorLocation(),FVector::DownVector)) return false;
            TickCores(.01f);
            if(!Launch.IsNearlyZero()) return false;
            TickCores(.125f);
            return true;
        };
        if(!FloorRocket() || !Launch.IsNearlyZero()) return Fail(TEXT("rocket jump disabled"));
        Match->Rules.Switches|=FArenaRules::RocketJump;
        if(!FloorRocket() || !FMath::IsNearlyEqual(Launch.Z,990.)) return Fail(TEXT("rocket jump enabled"));
    }
    Join();
    B->GetCharacterMovement()->Velocity=FVector(250,0,0);
    if(Plan() || Plan(true)!=A) return Fail(TEXT("hold brace"));
    A->ServerSupport();
    if(A->Barrier!=40 || B->Barrier || FilterDamage(A,31)!=0 || A->Barrier!=9) return Fail(TEXT("brace"));
    B->Scorecard()->Team=1-Side;
    B->Barrier=25; B->BarrierUntil=Now+5;
    // Strip 10 before absorption. A single 105 hit then spends 15 barrier
    // and 90 health. Missing or duplicate counters change the surviving HP.
    if(!Fire(true) || B->Barrier || B->Health!=10) return Fail(TEXT("direct strip"));
    if(!Equip(Relay::Kite)) return Fail(TEXT("kite"));
    const float StartTime=GetWorld()->GetTimeSeconds();
    A->ServerSetKiteCharge(true);
    if(A->CanFireKite(StartTime+.2f) || !A->CanFireKite(StartTime+.48f)) return Fail(TEXT("kite windup"));
    A->ServerPulse(false);
    if(!A->bKitePending || A->LastAccepted>=0) return Fail(TEXT("early charge"));
    A->ServerSetKiteCharge(false);
    if(A->bKitePending || A->CanFireKite(StartTime+1.f)) return Fail(TEXT("kite release"));
    Join();
    B->GetCharacterMovement()->Velocity=FVector(250,0,0);
    if(Plan() || Plan(false,true)!=A) return Fail(TEXT("hold sprint"));
    A->ServerSupport();
    if(A->HasteUntil!=Now+5 || B->HasteUntil || !FMath::IsNearlyEqual(A->MovementScale(),Relay::Pace[Relay::Kite]*1.2f)) return Fail(TEXT("sprint"));
    B->Scorecard()->Team=1-Side;
    B->Barrier=25; B->BarrierUntil=Now+5;
    B->Grace=1.f;
    if(!Fire(true) || B->Health!=100 || B->Barrier!=25 || B->BarrierUntil!=Now+5)
        return Fail(TEXT("protected armor"));
    B->Grace=0;
    if(!Fire(true) || B->Health!=25 || B->Barrier!=25 || !FMath::IsNearlyEqual(B->BarrierUntil,Now+3,.001f))
        return Fail(TEXT("pierce and erode"));
    if(FilterDamage(B,10)!=0 || B->Barrier!=15) return Fail(TEXT("piercing leaked into next contact"));
    if(!Equip(Relay::Weaver)) return Fail(TEXT("weaver"));
    Join();
    B->ReadyAt=Now;
    B->BarrierUntil=Now+5; B->Barrier=25;
    if(Plan()) return Fail(TEXT("no recharge due"));
    B->ReadyAt=Now+7;
    if(Plan()!=B) return Fail(TEXT("shielded recharge"));
    A->ServerSupport();
    if(A->Barrier!=12 || B->Barrier!=25 || !FMath::IsNearlyEqual(B->ReadyAt,Now+3,.001f)) return Fail(TEXT("recharge"));
    B->Scorecard()->Team=1-Side;
    AlternateContact(A,B);
    if(!FMath::IsNearlyEqual(B->ReadyAt,Now+5,.001f)) return Fail(TEXT("delay"));
    const float Shared=A->ReadyAt;
    A->SelectRole(Relay::Warden);
    if(A->RelayRole!=Relay::Warden || A->ReadyAt!=Shared || A->Barrier || A->SupportReady()) return Fail(TEXT("reset"));
    // The first attempt changes nobody. The second changes only A. The
    // third replenishes B's reduced shield and earns the only new assist.
    Join();
    A->ReadyAt=0;
    A->Barrier=B->Barrier=40;
    A->BarrierUntil=B->BarrierUntil=Now+6;
    if(Plan(true)) return Fail(TEXT("strong shield"));
    A->ServerSupport();
    if(!A->SupportReady() || A->Barrier!=40 || B->Barrier!=40) return Fail(TEXT("ineffective charge"));
    A->Barrier=0;
    if(Plan(true)!=A) return Fail(TEXT("self shield"));
    A->ServerSupport();
    if(A->Barrier!=25 || B->Barrier!=40 || A->SupportReady()) return Fail(TEXT("stronger ally"));
    A->ReadyAt=0;
    B->Barrier=9;
    B->BarrierUntil=Now+2;
    if(Plan(true)!=B) return Fail(TEXT("partial shield"));
    A->ServerSupport();
    if(B->Barrier!=25 || B->BarrierUntil!=Now+5 || A->SupportReady()) return Fail(TEXT("top up"));
    constexpr int32 Damage[]={18,85,22,95,62,16,14,26,32};
    constexpr int32 Milliseconds[]={95,680,115,780,480,75,85,340,290};
    for(uint8 RoleId=0;RoleId<Relay::Count;++RoleId){
        if(!Equip(RoleId) || !FMath::IsNearlyEqual(UArenaGear::Delay(A,false),Milliseconds[RoleId]*.001f) ||
           !Fire(false) || B->Health!=100-Damage[RoleId]) return Fail(TEXT("class primary impact or cadence"));
    }
    // Multiple flame lanes can touch the same capsule. Burn is a single
    // refreshable schedule, including when a frame straddles a deadline.
    if(!Equip(Relay::Pyro) || !Fire(false) || B->Health!=86 || B->Igniter!=A || !B->BurningUntil)
        return Fail(TEXT("flame direct and ignition"));
    if(!Fire(false) || B->Health!=72) return Fail(TEXT("flame refresh"));
    const double FirstTick=B->NextScorch;
    TickBurn(*B,FirstTick-.05);
    if(B->Health!=72) return Fail(TEXT("flame early tick"));
    TickBurn(*B,FirstTick);
    if(B->Health!=69) return Fail(TEXT("flame first tick"));
    TickBurn(*B,FirstTick+2.);
    if(B->Health!=60 || B->Igniter.IsValid() || B->BurningUntil) return Fail(TEXT("flame expiry"));
    if(!Fire(false) || !B->BurningUntil) return Fail(TEXT("reignite"));
    ResetRunner(B);
    if(B->BurningUntil || B->NextScorch || B->Igniter.IsValid()) return Fail(TEXT("burn on respawn"));
    B->Grace=1;
    if(!Fire(false) || B->Health!=100 || B->BurningUntil) return Fail(TEXT("flame grace"));
    B->Grace=0;
    Join();
    if(!Fire(false) || B->Health!=100 || B->BurningUntil) return Fail(TEXT("flame friendly"));
    if(!Equip(Relay::Pyro) || !Fire(true) || B->BurningUntil) return Fail(TEXT("airblast ignited"));
    UE_LOG(LogTemp,Display,TEXT("RELAY flame verified direct=14 refresh=1 afterburn=4x3 friendly=0 grace=0 reset=1 airblast=0"));
    // Verify secondary weapon slot switching on Pyro, Spy, Engineer.
    if(!Equip(Relay::Pyro)) return Fail(TEXT("pyro equip"));
    A->ServerSelectWeaponSlot(1);
    if(A->RelayWeaponSlot!=1 || ArenaCatalog::Kit(A)!=Relay::Count+0) return Fail(TEXT("pyro incendiary slot"));
    if(!Equip(Relay::Spy)) return Fail(TEXT("spy equip"));
    A->ServerSelectWeaponSlot(1);
    if(A->RelayWeaponSlot!=1 || ArenaCatalog::Kit(A)!=Relay::Count+2) return Fail(TEXT("spy knife slot"));
    if(!Equip(Relay::Engineer)) return Fail(TEXT("engineer equip"));
    A->ServerSelectWeaponSlot(1);
    if(A->RelayWeaponSlot!=1 || ArenaCatalog::Kit(A)!=Relay::Count+1) return Fail(TEXT("engineer wrench slot"));
    A->ServerSelectWeaponSlot(0);
    if(A->RelayWeaponSlot!=0) return Fail(TEXT("engineer primary restore"));
    B->Scorecard()->Team=1-Side;
    ResetRunner(A); ResetRunner(B);
    UE_LOG(LogTemp,Display,TEXT("RELAY weapons verified primary=18,85,22,95,62,16 siphon=8 strip=10 friendly=0 charge=480"));
    UE_LOG(LogTemp,Display,TEXT("RELAY special verified pending-cancel=1 protected=1 pierce=75 shield=25 floor-jump=0,990"));
    UE_LOG(LogTemp,Display,TEXT("RELAY benefit verified restore=35,14,8 shield=9->25 stronger=40 noops=0"));
    UE_LOG(LogTemp,Display,TEXT("RELAY intent verified stationary=1 shielded=1 outside=0 enemy=0 frozen=0 brace=contact sprint=flag"));
    UE_LOG(LogTemp,Display,TEXT("RELAY crew verified heal=35 brace=40 sprint=5 recharge=4 counters=4"));
    return true;
}
#endif
