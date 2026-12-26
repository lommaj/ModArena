#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "Components/PoseableMeshComponent.h"
#include "ImpactEvent.h"
#include "GoreLab.generated.h"

class UProceduralMeshComponent;

UCLASS()
class ULabFragment : public UPoseableMeshComponent
{
    GENERATED_BODY()
public:
    void Capture(USkeletalMeshComponent* Source, FName Joint);
    void Follow(USkeletalMeshComponent* Source,uint8 Mask);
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
    // The visual fall owns no player state or gameplay collision.
    void FallIntact(FVector Push,uint8 Region,uint8 MissingMask,int32 GoreLevel,double DeathAge=0.,
        const struct FArenaFatalContact* Fatal=nullptr,uint32 DeathSeed=0);
    void AdvanceFallControl();
    void BeginFallControl(FVector Push,FVector Carry,uint8 Region,const FArenaFatalContact* Fatal);
    void ReleaseFallControl();
    void ReleaseFallControlForBranch(FName Joint);
    TSharedPtr<struct FArenaFallControl> FallControl;
#if WITH_EDITOR
    int32 BraceDrives=0;
    bool bReachSurface=false;
    double InitialAngularSpeed=0.,InitialLimbSpeed=0.,ContactLever=0.;
#endif
    // Render-local only. The time is measured from the lethal contact,
    // independent of when this viewer was able to create the ragdoll.
    static constexpr double RemainsDelay=.025;
    static constexpr double RemainsDuration=4.;
    static bool AcceptsContact(double Age){return Age>=RemainsDelay && Age<RemainsDuration;}
    void HitRemains(FName Bone,FVector Point,FVector Direction,float Force=1.f,int32 LooseIndex=INDEX_NONE);
    TWeakObjectPtr<USkeletalMeshComponent> FallSource;
    bool bIntactFall=false;
    double FallStartedAt=0.;
    int32 RemainsHits=0;
    int32 RemainsGore=0;
    double FirstRemainsHit=-1.;
    float PeakRemainsImpulse=0.f;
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
    UPROPERTY() TArray<TObjectPtr<UAnimSequence>> Clips;
    bool bRelay=true;
    UPROPERTY(Transient) TObjectPtr<ULabFragment> WoundedPose;
    uint8 VisibleCuts=0;
    int32 MotionIndex=0;
    FVector LabVelocity=FVector::ZeroVector;
    void SetMotion(int32 Index);
    void TestRigProfile();
    struct FMotion {
        TWeakObjectPtr<USceneComponent> Part;
        FVector Velocity;
        FVector Pivot;
        float Radius;
        float Age = 0;
        bool Authored = false;
        FVector LongAxis = FVector::ZeroVector;
        float Length=0;
        bool TouchedCase=false;
        bool WaveHit=false;
        TWeakObjectPtr<UPrimitiveComponent> Rigid;
        bool bBloodMarked=false;
        FVector JointPosition() const;
        void Launch(FVector Speed, FVector Spin);
    };
    TArray<FMotion> Flying;
    TSharedPtr<class FArenaFragmentView,ESPMode::ThreadSafe> FragmentView;
    void SimulatePart(FMotion& Motion);
    // Combined rigid contact count, with the small gib subset tracked separately.
    int32 LimbBloodHits=0, GibBloodHits=0;
    AImpactRig* LandingMarks();
    UFUNCTION() void LimbContact(UPrimitiveComponent* Part,AActor* OtherActor,UPrimitiveComponent* Other,
        FVector Impulse,const FHitResult& Hit);
    UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> ArmPaint;
    TMap<FName,TWeakObjectPtr<UProceduralMeshComponent>> Sleeves;
    TWeakObjectPtr<UProceduralMeshComponent> LastSocket;
    UProceduralMeshComponent* BuildCoupling(FName Joint,bool Socket);
    void BuildGauntlets();
    struct FSettleCheck {
        TWeakObjectPtr<AImpactRig> Sample;
        TWeakObjectPtr<UStaticMeshComponent> Floor;
    };
    TArray<FSettleCheck> SettleChecks;
    void StartSettleChecks();
    void FinishSettleChecks();
    struct FPlank {
        TWeakObjectPtr<UStaticMeshComponent> Parts[2];
        float Stress=0;
        bool Chipped=false, Broken=false, WaveHit=false;
    };
    bool bTimber=false;
    int32 BrokenPlanks=0;
    TArray<FPlank> Timber;
    TArray<FTransform> Cover;
    void BuildTimber();
    void DamagePlank(FPlank& Plank,FVector Point,float Amount,FVector Direction);
    bool HitTimber(const FHitResult& Hit,bool Break,FVector Direction);
    void CaptureCover();
    int32 TimberBounds=0;
    float Transmission(FVector End,bool SkipCases=false) const;
    void WaveTimber();
    void TestTimber();
    bool bCases=false;
    struct FCase {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        bool WaveHit=false;
    };
    TArray<FCase> Cases;
    int32 CaseContacts=0, LimbContacts=0;
    void BuildCases();
    bool PushCase(const FHitResult& Hit, FVector Direction);
    FName NearCaseArm() const;
    UFUNCTION() void CaseContact(UPrimitiveComponent* Part,AActor* OtherActor,UPrimitiveComponent* Other,
        FVector Impulse,const FHitResult& Hit);
    // Lab-only state. Retain rigid pieces at rest so subsequent hits still find them.
    struct FShard {
        TWeakObjectPtr<class UProceduralMeshComponent> Mesh;
        FVector Kick=FVector::ZeroVector, Spin=FVector::ZeroVector;
        FVector Linear=FVector::ZeroVector, Angular=FVector::ZeroVector, Center=FVector::ZeroVector;
        float Delay=-1;
        bool Free=false, Lodged=false, Touched=false, WaveHit=false, Framed=false;
        TArray<int32> Neighbors;
    };
    TArray<FShard> Shards;
    UPROPERTY() TObjectPtr<UMaterialInterface> PaneMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> EdgeMaterial;
    FVector PaneCenter, PaneNormal;
    int32 GroundHits=0, FrameHits=0, Released=0, BodyHits=0, Pattern=0;
    struct FGlassAnchor {
        FIntVector Triangle;
        FVector Weights;
        TWeakObjectPtr<USceneComponent> Mark, Tip;
        FVector LocalOffset=FVector::ZeroVector;
        FQuat LocalAngle=FQuat::Identity;
    };
    TArray<FGlassAnchor> Anchors;
    uint64 SkinFrame=MAX_uint64;
    TArray<FVector3f> SkinPositions;
    int32 FollowUpdates=0;
    void BindContact(FName Bone, FVector& Point, USceneComponent* Mark, USceneComponent* Tip);
    void FollowContacts();
    int32 GlassCuts=0;
    TMap<FName,int32> CutsByRegion;
    float PaneStress=0;
    bool bOffsetPane=false;
    UFUNCTION() void GlassContact(UPrimitiveComponent* Part,AActor* OtherActor,UPrimitiveComponent* Other,
        FVector Impulse,const FHitResult& Hit);
    void BreakPane(FVector Point,bool Entire,bool Pressure=false,bool CrackOnly=false);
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
    void BuildArenaPane(FVector Center,FRotator Rotation);
    void InstallPane(FVector Center,FRotator Rotation);
    FQuat PaneRotation=FQuat::Identity;
    void Shatter();
    void Blast();
    void BlastAt(FVector Center);
    int32 WaveSize=3, ActiveSize=3;
    float WaveRadius=0, WaveRange=580, WaveStrength=1.58f;
    int32 CutLimit=5;
    void SetWaveSize(int32 Size);
    bool WaveBody=false, WavePane=false;
    void EndReaction();
    void AnimateLab(float Dt);
    // Travel is the incoming shot, independent of the surface normal used by decals.
    bool bLocomotionLab=false, bLegacyImpulse=false;
    void ImpactAt(const FHitResult& Hit,bool Cut,FVector Travel=FVector::ZeroVector,
        float Strength=.65f,bool Planted=true,bool Finish=false);
    bool HitLoose(FVector Start,FVector End,bool Break);
    void Spray(FVector Point,FVector Normal,int32 Count,float Amount=1.f);
    void Gibs(FVector At,int32 Count,float Scale=1.f);
    static constexpr int32 SoftLimit=24;
    static constexpr int32 Links=10;
    struct FSoftPiece {
        FVector Position[Links+1],Previous[Links+1];
        TWeakObjectPtr<USceneComponent> Anchor;
        float Age=0, Radius=0, Length=0;
        int32 Kind=0;
        bool Active=false;
        bool bBloodMarked=false;
    };
    TArray<FSoftPiece> SoftPieces;
    int32 SoftBloodHits=0;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> SoftMeshes;
    UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> SoftCoats;
    int32 SoftCursor=0;
    double SoftRemainder=0;
    void ExtraFragments(FVector At,USceneComponent* Root,uint32 Seed,int32 Count);
    // Emit once per life even when the server repeats the down-state snapshot.
    bool PresentElimination(uint32 Seed,int32 Count=14);
    bool bEliminationPresented=false;
    void ResolveArenaContacts(FSoftPiece& Piece,const FVector* Start);
    void ResetSoftPieces();
    void AdvanceSoftPieces(float Delta);
    void DrawSoftPiece(int32 Index,bool Initialize);
    void TestSoftPieces();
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
        float Width = 40.f;
    };
    TArray<FLeak> Leaks;
    TSet<FName> Removed;
    FName SelectJoint(FName Bone) const;
    UStaticMeshComponent* Shape(FVector At, FVector Size, FLinearColor Color, bool Permanent=false);
    UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> GoreCoats;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> GibMeshes;
    void EnsureGoreCoats();
    void EnsureGibMeshes();
    UProceduralMeshComponent* CreateStumpCap(FVector At, FVector Axis, float Diameter, bool DoubleBone, uint32 Seed, bool DetachedEnd);
    UProceduralMeshComponent* CreateWoundMark(FVector At, FVector Normal, uint32 Seed);
    USceneComponent* CreateGibChunk(FVector At, double Diameter, int32 Variant, uint32 Seed);
    void Rebuild();
    void Strike(FName Bone, FVector At, bool Cut, FVector Direction=FVector::ZeroVector);
    bool PresentImpact(const FArenaImpact& Event);
    uint32 LastSequence=0;
    FRandomStream ImpactRandom{7241};
    static constexpr int32 DropLimit=128;
    static constexpr int32 StainLimit=96;
    struct FDrop {
        FVector Velocity;
        float Age, Diameter;
    };
    // Active drops occupy a dense prefix, with the remainder hidden for reuse.
    TArray<FDrop> Drops;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> DropMeshes;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Stains;
    UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> StainPalette;
    int32 NextStain=0;
    void SpawnDrop(FVector Point,FVector Velocity,float Diameter,float Width);
    void AdvanceDrops(float Delta);
    void ResetSurfaces();
    bool TraceSurface(FVector Start,FVector End,FHitResult& Hit) const;
    UProceduralMeshComponent* SurfaceMark(const FHitResult& Hit,FVector Velocity,float Width,bool Pool);
    void TestImpacts();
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
    bool Slow=false, Zoom=false;
    bool IsCapturingPreview() const { return Preview; }
    void SetLabView(bool SlowMotion,bool CloseUp,FVector Direction);
private:
    UPROPERTY() TObjectPtr<APlayerController> PC;
    bool Testing = false;
    bool Survey = false;
    bool Preview = false;
    void CapturePreview();
    void CheckDistance();
    double LastDistanceTick=0;
    TArray<double> DistanceTimes;
    int32 DistanceFailures=0;
    TSharedPtr<struct FLabStress> Stress;
    TSharedPtr<struct FLabReactionReplay> ReactionReplay;
    void StartReactionReplay();
    void TickReactionReplay(float Delta);
    void StartLabStress();
    void TickLabStress();
    int32 Step = 0;
    float Clock = 0;
};
