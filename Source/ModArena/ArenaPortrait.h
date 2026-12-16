#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/Texture.h"
#include "ArenaPortrait.generated.h"

class AHUD;
class USceneCaptureComponent2D;
class USkeletalMeshComponent;

namespace ArenaPortrait
{
    // Call during DrawHUD while the appearance page is open. Style 0..3,
    // Team -1/0/1 = personal/red/blue. Yaw 0 faces the lens. Full body by
    // default, or set CloseUp for head and shoulders. Draw opaque, 2:3 aspect.
    // The returned texture is borrowed until Release. Null means use a fallback.
    UTexture* Get(AHUD* HUD,int32 Style,int32 Team,float YawDegrees,bool CloseUp=false);
    // Safe to call on every frame outside the page. Travel also releases it.
    void Release(AHUD* HUD);
}

// One local cache per HUD. No world singleton, viewport callback or tick.
UCLASS(Transient)
class UArenaPortraitCache final : public UActorComponent
{
    GENERATED_BODY()
public:
    UTexture* Render(int32 Style,int32 Team,float Yaw,bool CloseUp);
#if WITH_EDITOR
    // Profile-film proof only. Recapture a single pose without the mounts,
    // with backing only, with sleeve symbols and finally the complete outfit.
    bool ReadCrestPasses(int32 Team,TArray<FColor>& Hidden,TArray<FColor>& Backing,
                         TArray<FColor>& Sleeves,TArray<FColor>& Normal);
#endif
protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void OnUnregister() override;
private:
    bool Open();
    void Close();
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> Subject;
    UPROPERTY(Transient) TObjectPtr<USceneCaptureComponent2D> Capture;
    UPROPERTY(Transient) TArray<TObjectPtr<UActorComponent>> Parts;
    int32 LastStyle=INDEX_NONE,LastTeam=INDEX_NONE;
    float LastYaw=0;
    bool LastClose=false,Unavailable=false;
};
