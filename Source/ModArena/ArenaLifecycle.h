#pragma once

#include "CoreMinimal.h"
#include "ArenaLifecycle.generated.h"

// Authoritative match phase unified across legacy flags (bLobbyOpen, Warmup, Winner, Overtime).
UENUM(BlueprintType)
enum class EArenaMatchPhase : uint8
{
    Lobby = 0,
    Warmup,
    Live,
    Overtime,
    Results
};

// The first entry is the initial phase. A positive duration requires a Timeout route.
USTRUCT(BlueprintType)
struct MODARENA_API FArenaPhase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Lifecycle") FName Name;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Lifecycle",meta=(ClampMin="0")) int32 Seconds=0;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Lifecycle") TMap<FName,FName> Routes;
};

USTRUCT(BlueprintType)
struct MODARENA_API FArenaFlowState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly,Category="Lifecycle") FName Phase;
    UPROPERTY(BlueprintReadOnly,Category="Lifecycle") FName Previous;
    UPROPERTY(BlueprintReadOnly,Category="Lifecycle") FName Cause;
    UPROPERTY(BlueprintReadOnly,Category="Lifecycle") int32 Serial=0;
    UPROPERTY(BlueprintReadOnly,Category="Lifecycle") int32 Seconds=0;
    UPROPERTY(BlueprintReadOnly,Category="Lifecycle") double Deadline=0;

    bool Expired(double Now) const {return Seconds>0 && Now>=Deadline;}
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FArenaPhaseChanged,const FArenaFlowState&,State);

// Only the server owns the transition table. The replicated state is a snapshot for presentation.
class MODARENA_API FArenaLifecycle
{
public:
    bool Start(const TArray<FArenaPhase>& Phases,double Now,FString& Error);
    bool Signal(FName Event,double Now);
    bool Advance(double Now);
    void ResumeAfter(double Pause){if(Pause>0 && State.Seconds>0) State.Deadline+=Pause;}
    const FArenaFlowState& Current() const {return State;}
private:
    TMap<FName,FArenaPhase> Table;
    FArenaFlowState State;
    void Enter(FName Name,FName Cause,double Now);
};
