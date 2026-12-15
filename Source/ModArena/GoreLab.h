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
        float Length=0;
        bool Resting=false;
        bool WaveHit=false;
    };
    TArray<FMotion> Flying;
    // Lab-only state. Retain rigid pieces at rest so subsequent hits still find them.
    struct FShard {
        TWeakObjectPtr<class UProceduralMeshComponent> Mesh;
        FVector Kick=FVector::ZeroVector, Spin=FVector::ZeroVector;
        float Delay=-1, Speed=0, Width=0;
        bool Free=false, Lodged=false, Touched=false, WaveHit=false, Framed=false;
        TArray<int32> Neighbors;
    };
    TArray<FShard> Shards;
    UPROPERTY() TObjectPtr<UMaterialInterface> PaneMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> EdgeMaterial;
    FVector PaneCenter, PaneNormal;
    int32 GroundHits=0, FrameHits=0, Released=0, BodyHits=0, Pattern=0;
    bool bOffsetPane=false;
    UFUNCTION() void GlassContact(UPrimitiveComponent* Part,AActor* OtherActor,UPrimitiveComponent* Other,
        FVector Impulse,const FHitResult& Hit);
    void BreakPane(FVector Point,bool Entire,bool Pressure=false);
    void TickGlass(float Dt);
    void Wave(float Dt);
    bool IsPane(UPrimitiveComponent* Hit) const;
    struct FSpark {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        FVector Velocity;
        float Lifetime;
    };
    TArray<FSpark> Sparks;
    TWeakObjectPtr<class UPointLightComponent> Flare;
    TWeakObjectPtr<UStaticMeshComponent> Glass;

    int32 Health=100, Embedded=0, LooseHits=0;
    bool LabMode=false, Blasted=false;
    FVector Contact=FVector::ZeroVector;
    FVector BlastCenter=FVector::ZeroVector;
    float RingTime=0, MarkerTime=0;
    FName ReactionBone=NAME_None;
    float ReactionTime=0;
    void BuildGlass();
    void Shatter();
    void Blast();
    void BlastAt(FVector Center);
    float WaveRadius=0;
    bool WaveBody=false, WavePane=false;
    void EndReaction();
    void AnimateLab(float Dt);
    void ImpactAt(const FHitResult& Hit,bool Cut);
    bool HitLoose(FVector Start,FVector End,bool Break);
    void Spray(FVector Point,FVector Normal,int32 Count);
    void Gibs(FVector At,int32 Count);
    void Hurt(int32 Amount);
    int32 LooseCount() const;
    static constexpr int MaxEffects=750;
    // Reserve enough components for the panel, five larger parts and burst.
    static constexpr int CosmeticLimit=MaxEffects-130;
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
    bool Survey = false;
    int32 Step = 0;
    float Clock = 0;
};
