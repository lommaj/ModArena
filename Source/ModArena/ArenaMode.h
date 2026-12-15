#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/GameStateBase.h"
#include "ArenaMode.generated.h"

USTRUCT(BlueprintType)
struct MODARENA_API FArenaRules
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString Title=TEXT("FOUNDRY");
    UPROPERTY(BlueprintReadOnly) float Speed=820;
    UPROPERTY(BlueprintReadOnly) float Gravity=2.05f;
    UPROPERTY(BlueprintReadOnly) float JumpSpeed=690;
    UPROPERTY(BlueprintReadOnly) float AirAccel=1.4f;
    UPROPERTY(BlueprintReadOnly) float GroundAccel=11;
    UPROPERTY(BlueprintReadOnly) float Friction=6;
    UPROPERTY(BlueprintReadOnly) float Fov=106;
    UPROPERTY(BlueprintReadOnly) float Spray=2;
    UPROPERTY(BlueprintReadOnly) int32 Goal=12;
    UPROPERTY(BlueprintReadOnly) float BotDelay=2.2f;
    void Load(const FString& Profile);
};

UCLASS()
class MODARENA_API AArenaState : public AGameStateBase
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated,BlueprintReadOnly) FArenaRules Rules;
    UPROPERTY(Replicated,BlueprintReadOnly) FString Layout=TEXT("Foundry");
    UPROPERTY(Replicated,BlueprintReadOnly) bool FreeRun=false;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Frags=0;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Deaths=0;
    UPROPERTY(Replicated,BlueprintReadOnly) float Elapsed=0;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS()
class MODARENA_API UArenaMovement : public UCharacterMovementComponent
{
    GENERATED_BODY()
public:
    virtual void CalcVelocity(float Dt,float Friction,bool bFluid,float Brake) override;
    static FVector Accelerate(FVector V,FVector Wish,bool Ground,float Dt,const FArenaRules& Rules,FVector* Mean=nullptr);
private:
    virtual void MaintainHorizontalGroundVelocity() override;
    FVector PlannedMean=FVector::ZeroVector, PlannedEnd=FVector::ZeroVector;
    bool bGroundStep=false;
};

UCLASS()
class MODARENA_API AArenaRunner : public ACharacter
{
    GENERATED_BODY()
public:
    AArenaRunner(const FObjectInitializer& Init);
    virtual void Tick(float Delta) override;
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<class UCameraComponent> Eyes;
    UPROPERTY(Replicated,BlueprintReadOnly) int32 Health=100;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    UFUNCTION(Server,Unreliable) void ServerPulse(bool Heavy);
    float Flash=0, Confirm=0, Hurt=0, NextPulse=0, LastAccepted=-1;
    bool bPractice=false;
    bool bFieldCamera=false, bCleanView=false, bInvertPitch=false;
    float LookScale=1.7f, PlayerFov=0, SettingsTimer=0;
    void SetFieldCamera(bool Enabled);
    void LoadViewSettings(bool Test);
};

UCLASS()
class MODARENA_API AArenaHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
};

UCLASS(Blueprintable)
class MODARENA_API AArenaMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AArenaMode();
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    void Pulse(AArenaRunner* Who,bool Heavy);
    UFUNCTION(BlueprintNativeEvent, Category="Arena") void BuildRoom();
    UFUNCTION(BlueprintNativeEvent, Category="Arena") int32 ImpactDamage(FName Joint,bool Heavy);
    UFUNCTION(BlueprintImplementableEvent, Category="Arena") void OnFrag(int32 NewScore);
    UPROPERTY(EditDefaultsOnly, Category="Arena") TSubclassOf<class AImpactRig> RigClass;
    UPROPERTY(EditDefaultsOnly, Category="Arena") TSubclassOf<AArenaRunner> RunnerClass;
    UFUNCTION(BlueprintImplementableEvent, Category="Arena") void OnRoundComplete();
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AArenaState> Match;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AArenaRunner> Runner;
    UPROPERTY(BlueprintReadOnly) TArray<TObjectPtr<AImpactRig>> Bots;
    UFUNCTION(BlueprintCallable,Category="Arena") void AddOpponent(FVector Start);
    UFUNCTION(BlueprintCallable,Category="Arena") UStaticMeshComponent* Panel(FVector At,FVector Size,FLinearColor Color,float Glow=0,bool Solid=true);
    UPROPERTY(BlueprintReadWrite,Category="Arena") TArray<FVector> Pads;
    UPROPERTY(BlueprintReadWrite,Category="Arena") FVector Spawn=FVector(-1060,0,92);
    bool Automated=false;
private:
    struct FBot {int HP=100; float Respawn=0, Next=0;};
    struct FOrb {TWeakObjectPtr<UStaticMeshComponent> Visual; FVector Velocity; float TTL;};
    TArray<FBot> Stats;
    TArray<FOrb> Orbs;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Trail;
    float TrailTime=0;
    UPROPERTY() TObjectPtr<UStaticMesh> Block;
    UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
    UPROPERTY() TObjectPtr<UMaterialInterface> Alloy;
    UPROPERTY() TObjectPtr<class UAnimSequence> Strafe;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> HealthItem;
    void DressArena();
    void BuildHealthItem();
    void BuildPumpHouse();
    void BuildSpillway();
    void LoadEnvironment();
    UStaticMeshComponent* Surface(FVector At,FVector Size,FLinearColor Tint,int32 Kind,bool Solid=true);
    UStaticMeshComponent* Boulder(FVector At,FVector Size,FRotator Rotation,FLinearColor Tint);
    UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Surfaces;
    UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Crags;
    int32 RockID=0;
    void RespawnBot(int32 Index);
    void SimulateBots(float Delta);
    void RunChecks(float Delta);
    void RunCourse(float Delta);
    void Survey(float Delta);
    bool CourseTest=false;
    bool PhotoTest=false;
    int32 Leg=0;
    float Lap=0, MaxZ=0;
    int32 CourseFrames=0;
    float PickupTime=0,PadDelay=0,CheckTime=0;
    int32 Stage=0;
};
