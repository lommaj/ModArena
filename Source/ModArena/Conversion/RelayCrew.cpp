#include "RelayMode.h"
#if WITH_EDITOR
#include "../ArenaCatalog.h"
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
    B->Scorecard()->Team=1-Side;
    AlternateContact(A,B);
    if(A->Health!=88) return Fail(TEXT("feedback"));
    if(!Equip(Relay::Anchor)) return Fail(TEXT("anchor"));
    Join();
    B->GetCharacterMovement()->Velocity=FVector(250,0,0);
    if(Plan() || Plan(true)!=A) return Fail(TEXT("hold brace"));
    A->ServerSupport();
    if(A->Barrier!=40 || B->Barrier || FilterDamage(A,31)!=0 || A->Barrier!=9) return Fail(TEXT("brace"));
    B->Scorecard()->Team=1-Side;
    B->Barrier=25; B->BarrierUntil=Now+5;
    AlternateContact(A,B);
    if(B->Barrier!=15) return Fail(TEXT("strip"));
    if(!Equip(Relay::Kite)) return Fail(TEXT("kite"));
    Join();
    B->GetCharacterMovement()->Velocity=FVector(250,0,0);
    if(Plan() || Plan(false,true)!=A) return Fail(TEXT("hold sprint"));
    A->ServerSupport();
    if(A->HasteUntil!=Now+5 || B->HasteUntil || A->MovementScale()<1.4f) return Fail(TEXT("sprint"));
    B->Scorecard()->Team=1-Side;
    B->Barrier=25; B->BarrierUntil=Now+5;
    AlternateContact(A,B);
    if(!FMath::IsNearlyEqual(B->BarrierUntil,Now+3,.001f)) return Fail(TEXT("erode"));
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
    B->Scorecard()->Team=1-Side;
    ResetRunner(A); ResetRunner(B);
    UE_LOG(LogTemp,Display,TEXT("RELAY benefit verified restore=35,14,8 shield=9->25 stronger=40 noops=0"));
    UE_LOG(LogTemp,Display,TEXT("RELAY intent verified stationary=1 shielded=1 outside=0 enemy=0 frozen=0 brace=contact sprint=flag"));
    UE_LOG(LogTemp,Display,TEXT("RELAY crew verified heal=35 brace=40 sprint=5 recharge=4 counters=4"));
    return true;
}
#endif
