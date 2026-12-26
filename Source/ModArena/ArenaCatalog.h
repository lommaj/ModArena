#pragma once
#include "CoreMinimal.h"
#include "Engine/LocalPlayer.h"
#include "ArenaCatalog.generated.h"

class AArenaState;
class AArenaRunner;

namespace ArenaCatalog
{
constexpr int32 Size=9;
constexpr int32 BaseSize=10;
constexpr int32 SaltSize=11;
constexpr int32 CircuitSize=12;
constexpr int32 MaxSlots=12;
enum class EForm : uint8 { Pulse, Beam, Spark, Wave, SaltPrism, Surge, Tide, Nova, Flux, Comet, Vortex, Arc, Prism, Eclipse, Frost, Courier, Warden, Duet, Loop, Vault, Chorus, Needle, Nexus, Bloom, Wisp, Crown, Skip, Reach, Fold, Chime, Knot, Veil, Mender, Anchor, Kite, Weaver, ImpactHammer, Minigun, Translocator, Flamethrower, Incendiary, Tranquilizer, Wrench, RailPistol, BFG10K, M4A1S, Deagle, Sleeve, Count };
struct FRow
{
    const TCHAR* Label;
    const TCHAR* Action;
    uint8 MaxCharge;
    uint16 DelayMS;
    FLinearColor Tint;
    EForm Form;
    const TCHAR* Category;
    uint16 BotRange=8000;
    uint8 Priority=0;
    uint8 Cost=0;
    uint8 Primary=36;
    uint8 Secondary=105;
    bool Cross=false;
    const TCHAR* Collector=nullptr;
    FText Name() const;
};
extern const FRow Base[BaseSize];
extern const FRow Circuit[CircuitSize];
TConstArrayView<FRow> RelaySidearms();
bool IsCircuit(const AArenaState* State);
TConstArrayView<FRow> Rows(const FString& Pack);
int32 Kit(const AArenaRunner* Player);
const FRow& View(const AArenaState* State,int32 Slot,int32 KitIndex);
bool Trade(const FString& Pack,int32 Owned,int32 Wanted,int32 Credits,int32& Balance);
FString Digest(const FString& Pack=TEXT("arena"));
FString Login();
FString Mismatch(const FString& Pack);
bool IsMismatch(const FString& Message);
FString Profile(const AArenaState* S);
void CheckPeer(const FString& Options,FString& Error,const FString& Pack=TEXT("arena"));
}

UCLASS()
class UArenaLocalPlayer : public ULocalPlayer
{
    GENERATED_BODY()
public:
    virtual FString GetGameLoginOptions() const override;
};
