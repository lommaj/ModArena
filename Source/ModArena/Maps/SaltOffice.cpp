#include "Maps/BlockPlan.h"

// Office: snow yard and garage below, one office floor above, on the basic shape of the CS:GO map. Rooms and cover come from the plan.
// The thin inner walls are drywall, so rifles shoot through them; the outer walls stop everything.
void AArenaState::BuildOffice()
{
    using namespace SaltMapCommon;
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem = false;
    Spawn = SaltMap::Start(TEXT("Office"), 0, 0);
    BlockPlan::Build(*this, *BlockPlan::Find(TEXT("Office")));

    Panel(SaltMap::RescueZone(TEXT("Office")) + FVector(0, 0, 2), {460, 460, 3}, FLinearColor(.18f, .86f, .42f), .5f, false);
    for (int32 I = 0; I < 2; ++I)
        Panel(SaltMap::HostageStart(TEXT("Office"), I) - FVector(0, 0, 90), {220, 220, 3}, FLinearColor(1.f, .78f, .20f), .5f, false);
    if (GetNetMode() != NM_DedicatedServer)
    {
        auto* Overcast = NewObject<USkyLightComponent>(this);
        Overcast->SetMobility(EComponentMobility::Movable);
        Overcast->SetLightColor(FLinearColor(.76f, .82f, .90f));
        Overcast->SetIntensity(1.6f);
        Overcast->SetRealTimeCapture(false);
        Overcast->RegisterComponent();
    }
    SaltSky(this, FRotator(-34, -36, 0), FLinearColor(.86f, .90f, .96f), 3.2f, FLinearColor(.76f, .81f, .88f), 0.014f);
    DressArena();
}
