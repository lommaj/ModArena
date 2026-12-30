#include "ArenaMode.h"
#include "Maps/BlockPlan.h"
#include "Maps/ClassicHelpers.h"

// Morpheus in simple blocks: three tower tops of different height in a triangle, low gravity between them,
// one rescue pad on a broken street far below. The shape is written by plan_morpheus.py into MorpheusPlan.inl.
void AArenaState::BuildMorpheus()
{
    using namespace ArenaClassicHelpers;
    CustomMapGravityScale = .35f;
    AddSpaceSky(*this);
    BatchStatic({0, 0, -9000}, {26000, 26000, 5000}, FLinearColor(.05f, .16f, .40f), .8f, FRotator::ZeroRotator, Sphere);     // the planet below
    if (const auto* Plan = BlockPlan::Find(TEXT("Morpheus"))) BlockPlan::Build(*this, *Plan);
    AddPad(*this, {-100, 0, -480}, {500, -950, 120}, 2.2f, FLinearColor(1.f, .14f, .08f));

    Spawn = FVector(1100, -1200, -68);
    for (const FVector& P : {FVector(520, 1000, 120), FVector(-1400, -300, 420), FVector(1200, -950, 120), FVector(330, 1200, 400),
                             FVector(-1400, -320, 700), FVector(850, -700, -160), FVector(-1700, -750, 420)}) AddOpponent(P);
    HealthItemPos = FVector(250, 1050, 180);
    HazardZones.Add({FBox(FVector(-9500, -9500, -2500), FVector(9500, 9500, -560)), TEXT("Void"), 999, .2f, true, true});
    BuildHealthItem();
}
