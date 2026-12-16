#include "RelayMode.h"
#if WITH_EDITOR
#include "../ArenaCatalog.h"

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
    if(!Equip(Relay::Mender)) return Fail(TEXT("mender"));
    Join();
    A->ServerSupport();
    if(!A->SupportReady()) return Fail(TEXT("full squad"));
    A->Health=45; B->Health=86;
    A->ServerSupport();
    A->ServerSupport();
    if(A->Health!=80 || B->Health!=100 || A->SupportReady()) return Fail(TEXT("restore"));
    B->Scorecard()->Team=1-Side;
    AlternateContact(A,B);
    if(A->Health!=88) return Fail(TEXT("feedback"));
    if(!Equip(Relay::Anchor)) return Fail(TEXT("anchor"));
    Join();
    A->ServerSupport();
    if(A->Barrier!=40 || B->Barrier || FilterDamage(A,31)!=0 || A->Barrier!=9) return Fail(TEXT("brace"));
    B->Scorecard()->Team=1-Side;
    B->Barrier=25; B->BarrierUntil=Now+5;
    AlternateContact(A,B);
    if(B->Barrier!=15) return Fail(TEXT("strip"));
    if(!Equip(Relay::Kite)) return Fail(TEXT("kite"));
    Join();
    A->ServerSupport();
    if(A->HasteUntil!=Now+5 || B->HasteUntil || A->MovementScale()<1.4f) return Fail(TEXT("sprint"));
    B->Scorecard()->Team=1-Side;
    B->Barrier=25; B->BarrierUntil=Now+5;
    AlternateContact(A,B);
    if(!FMath::IsNearlyEqual(B->BarrierUntil,Now+3,.001f)) return Fail(TEXT("erode"));
    if(!Equip(Relay::Weaver)) return Fail(TEXT("weaver"));
    Join();
    B->ReadyAt=Now+7;
    B->BarrierUntil=Now+5; B->Barrier=25;
    A->ServerSupport();
    if(A->Barrier!=12 || B->Barrier!=25 || !FMath::IsNearlyEqual(B->ReadyAt,Now+3,.001f)) return Fail(TEXT("recharge"));
    B->Scorecard()->Team=1-Side;
    AlternateContact(A,B);
    if(!FMath::IsNearlyEqual(B->ReadyAt,Now+5,.001f)) return Fail(TEXT("delay"));
    const float Shared=A->ReadyAt;
    A->SelectRole(Relay::Warden);
    if(A->RelayRole!=Relay::Warden || A->ReadyAt!=Shared || A->Barrier || A->SupportReady()) return Fail(TEXT("reset"));
    ResetRunner(A); ResetRunner(B);
    UE_LOG(LogTemp,Display,TEXT("RELAY crew verified heal=35 brace=40 sprint=5 recharge=4 counters=4"));
    return true;
}
#endif
