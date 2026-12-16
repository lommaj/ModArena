#include "ArenaCatalog.h"
#include "ArenaMode.h"
#include "ArenaIdentity.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/SecureHash.h"

namespace ArenaCatalog
{
// Stable slot order is part of the network schema. Zero charge means unlimited.
const FRow Base[Size]={
    {TEXT("PULSE"),   TEXT("pulse"),    0,150,{.08f,.95f,.69f}},
    {TEXT("TIDE"),    TEXT("fan"),     12,680,{.14f,.63f,1}},
    {TEXT("NOVA"),    TEXT("burst"),   52, 95,{1,.52f,.088f}},
    {TEXT("FLUX"),    TEXT("orbit"),    0,330,{.54f,1,.05f}},
    {TEXT("COMET"),   TEXT("bounce"),   8,710,{1,.06f,.29f}},
    {TEXT("VORTEX"),  TEXT("splash"),  10,790,{.52f,.11f,1}},
    {TEXT("ARC"),     TEXT("channel"), 80, 80,{.02f,.90f,1}},
    {TEXT("PRISM"),   TEXT("focus"),    7,995,{.82f,.69f,1}},
    {TEXT("ECLIPSE"), TEXT("field"),    2,1250,{1,.76f,.08f}}
};
static bool Validate(TConstArrayView<FRow> Rows)
{
    if(Rows.Num()!=Size || Rows[0].MaxCharge) return false;
    TSet<FString> Names,Actions;
    for(int I=0;I<Size;++I){
        const auto& R=Rows[I];
        if(!R.Label || !*R.Label || !R.Action || !*R.Action || Names.Contains(R.Label) || Actions.Contains(R.Action) ||
           FCString::Strcmp(R.Action,Base[I].Action) || R.DelayMS<50 || R.DelayMS>3000) return false;
        Names.Add(R.Label); Actions.Add(R.Action);
    }
    return true;
}
FString Digest()
{
    static const FString ID=[](){
        FString Canonical=TEXT("arena-core-v1|fixed:beam,freeze,salt,surge,relay");
        for(int I=0;I<Size;++I){
            const auto& R=Base[I];
            Canonical+=FString::Printf(TEXT("|%d,%s,%s,%d,%d"),I,R.Label,R.Action,int(R.MaxCharge),int(R.DelayMS));
        }
        return FMD5::HashAnsiString(*Canonical);
    }();
    return ID;
}
FString Profile(const AArenaState* S)
{
    if(!S) return TEXT("none");
    if(S->BeamGame()) return TEXT("beam");
    if(S->FreezeGame()) return TEXT("freeze");
    if(S->Playlist=="SALTRUN") return TEXT("salt");
    if(S->Rules.Title=="SURGE") return TEXT("surge");
    if(S->GameModeClass && S->GameModeClass->GetName()=="RelayMode") return TEXT("relay");
    return TEXT("arena");
}
void CheckPeer(const FString& Options,FString& Error)
{
    if(!Error.IsEmpty()) return;
    if(!Validate(Base)){ Error=TEXT("The server equipment catalog is invalid."); return; }
    if(UGameplayStatics::ParseOption(Options,TEXT("ArenaEquipment"))!=Digest())
        Error=TEXT("Equipment versions do not match. Install the same ModArena build as the host.");
}
}

FString UArenaLocalPlayer::GetGameLoginOptions() const
{
    // All connection paths, including server listings and reconnects, share this URL suffix.
    return TEXT("ArenaEquipment=")+ArenaCatalog::Digest()+ArenaIdentity::LoginOptions();
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCoreCatalogTest,"ModArena.Gear.Catalog",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FCoreCatalogTest::RunTest(const FString&)
{
    using namespace ArenaCatalog;
    TestTrue(TEXT("Valid base roster"),Validate(Base));
    TArray<FRow> Copy(Base,Size);
    Copy[2].Label=Copy[1].Label;
    TestFalse(TEXT("Duplicate"),Validate(Copy));
    Copy[2]=Base[2]; Copy[3].Action=TEXT("unknown");
    TestFalse(TEXT("Unregistered action"),Validate(Copy));
    FString Error;
    CheckPeer(TEXT("?ArenaEquipment=")+Digest(),Error);
    TestTrue(TEXT("Same identity"),Error.IsEmpty());
    CheckPeer(TEXT("?ArenaEquipment=other"),Error);
    TestTrue(TEXT("Mismatch"),!Error.IsEmpty());
    return true;
}
#endif
