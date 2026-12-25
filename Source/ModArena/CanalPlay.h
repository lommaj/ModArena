#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CanalPlay.generated.h"

class AArenaState;
class AArenaRunner;
class UPointLightComponent;
struct FPostProcessSettings;

namespace Canal
{
    // Water surface in cm. Shared by character prediction, camera and wake effects.
    double Surface(FVector P);
    inline bool Underwater(FVector P) {return P.Z>=0 && P.Z<Surface(P);}
    void Grade(FPostProcessSettings& Settings);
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
