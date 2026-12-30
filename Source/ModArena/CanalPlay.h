#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CanalPlay.generated.h"

class AArenaState;
class AArenaRunner;
class UPointLightComponent;
struct FFortressWater;
struct FPostProcessSettings;

namespace Canal
{
    // Water surface in cm. Shared by character prediction, camera and wake effects.
    double Surface(FVector P);
    // 2Fort: deep enough to float. In the shallows of the pool steps a runner wades.
    bool Swims(FVector P);
    inline bool Underwater(FVector P) {return P.Z>=0 && P.Z<Surface(P);}
    void Grade(FPostProcessSettings& Settings);

    // Multi-volume water helpers for Fortress Schema v2 maps (e.g. Well twin moats).
    void SetActiveVolumes(const TArray<FFortressWater>& Volumes);
    void ClearActiveVolumes();
    bool HasActiveVolumes();
    double SurfaceIn(FVector P,const TArray<FFortressWater>& Volumes);
    bool UnderwaterIn(FVector P,const TArray<FFortressWater>& Volumes);
    double ActiveSurface(FVector P,bool bLegacy2Fort);
    bool ActiveUnderwater(FVector P,bool bLegacy2Fort);
}

// Local presentation only. Read replicated runner positions and flag state.
UCLASS()
class UCanalEffects : public UActorComponent
{
    GENERATED_BODY()
public:
    UCanalEffects();
    void Present(AArenaState& State,float Dt);
private:
    virtual void TickComponent(float Dt,ELevelTick TickType,FActorComponentTickFunction* Fn) override;
    struct FWake {bool Wet=false; float Distance=0;};
    TMap<TWeakObjectPtr<AArenaRunner>,FWake> Swimmers;
    struct FDrop {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        FVector Start,Velocity;
        float Age=1;
    };
    TArray<FDrop> Spray;
    int32 Cursor=0;
    TWeakObjectPtr<UPointLightComponent> Alerts[2][3];
    void Splash(AArenaState& State,FVector At,bool Entering);
};
