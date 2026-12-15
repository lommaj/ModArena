#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "Components/PoseableMeshComponent.h"
#include "GoreLab.generated.h"

UCLASS()
class ULabFragment : public UPoseableMeshComponent
{
    GENERATED_BODY()
public:
    void Capture(USkeletalMeshComponent* Source, FName Joint);
};

UCLASS()
class ALabHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};

UCLASS(Blueprintable)
class MODARENA_API AImpactRig : public AActor
{
    GENERATED_BODY()
public:
    AImpactRig();
    FString Status;
    FVector Origin=FVector::ZeroVector;
    float Intensity=1;
    void Collapse(FVector Impulse);
    virtual void Tick(float Delta) override;
    UFUNCTION(BlueprintImplementableEvent, Category="Impact")
    void OnImpact(FName Bone, FVector Point, bool Detached);
    UPROPERTY() TObjectPtr<USkeletalMeshComponent> Body;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Effects;
    UPROPERTY() TObjectPtr<UStaticMesh> Ball;
    UPROPERTY() TObjectPtr<UStaticMesh> Box;
    UPROPERTY() TObjectPtr<UMaterialInterface> Paint;
    UPROPERTY() TArray<TObjectPtr<USkeletalMesh>> Models;
    UPROPERTY() TObjectPtr<class UAnimSequence> Idle;
    struct FMotion {
        TWeakObjectPtr<USceneComponent> Part;
        FVector Velocity;
        FVector Pivot;
        float Radius;
        float Age = 0;
        bool Droplet = false;
        FVector LongAxis = FVector::ZeroVector;
    };
    TArray<FMotion> Flying;
    struct FLeak {
        TWeakObjectPtr<USceneComponent> Source;
        TWeakObjectPtr<USceneComponent> Pool;
        float Age = 0;
        float NextDrop = .1f;
    };
    TArray<FLeak> Leaks;
    TSet<FName> Removed;
    FName SelectJoint(FName Bone) const;
    UStaticMeshComponent* Shape(FVector At, FVector Size, FLinearColor Color, bool Permanent=false);
    void Rebuild();
    void Strike(FName Bone, FVector At, bool Cut);
    void Advance(float Delta);
    int32 Model = 0;
    int32 Hits = 0;
    bool Fallen = false;
};

UCLASS()
class AGoreLab : public AGameModeBase
{
    GENERATED_BODY()
public:
    AGoreLab();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    UPROPERTY() TObjectPtr<AImpactRig> Rig;
private:
    UPROPERTY() TObjectPtr<APlayerController> PC;
    bool Testing = false;
    int32 Step = 0;
    float Clock = 0;
};
