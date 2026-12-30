#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SaltGrenades.generated.h"

class ASaltRunner;
class AArenaState;
class UStaticMeshComponent;
struct FArenaHandRelease;

// Only authority advances collision and applies a payload. Movement and the
// detonation timestamp let every viewer draw the same active grenade.
UCLASS()
class ASaltGrenade : public AActor
{
    GENERATED_BODY()
public:
    ASaltGrenade();
    virtual void PostNetInit() override;
    virtual void Tick(float Dt) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    static bool Obscures(UWorld* World,FVector Start,FVector End);
    static void ExtinguishFiresNear(UWorld* World,const FVector& Center,double RadiusCm=260.);
#if WITH_EDITOR
    static ASaltGrenade* Preview(UWorld* World,FVector Start,FVector Direction,uint8 Kind);
#endif
private:
    friend class ASaltRunner;
    friend class FSaltGrenadeTest;
    friend class FInfernoThrowTest;
    friend class FNukeThrowTest;
    friend class FBlockThrowTest;
    UPROPERTY(Replicated) uint8 Payload=0;
    UPROPERTY(Replicated) double BurstAt=-1;
    UPROPERTY(Replicated) int32 ReleasePlayer=INDEX_NONE;
    UPROPERTY(Replicated) uint32 ReleaseLife=0;
    UPROPERTY(ReplicatedUsing=OnRep_ReleasedAt) double ReleasedAt=-1.;
    UFUNCTION() void OnRep_ReleasedAt();
    TSharedPtr<FArenaHandRelease> Release;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Shell;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Plumes;
    TWeakObjectPtr<ASaltRunner> Thrower;
    FVector Flight=FVector::ZeroVector;
    int32 PhaseId=0,TeamId=INDEX_NONE,Bounces=0;
    float Fuse=0,Leftover=0,FireTickAccum=0;
    bool bPreview=false,bShown=false;
#if !UE_BUILD_SHIPPING
    bool bReportedBurst=false;
    bool bReportedSmoke=false;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
#endif
    static ASaltGrenade* Launch(UWorld* World,FVector Start,FVector Direction,uint8 Kind,ASaltRunner* Source);
    void AdvanceFlight(float Dt);
    void ApplyPayload();
    void Present(AArenaState* State,float Dt);
};
