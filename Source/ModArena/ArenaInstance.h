#pragma once
#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "ArenaInstance.generated.h"

UCLASS()
class MODARENA_API UArenaInstance : public UGameInstance
{
    GENERATED_BODY()
public:
    virtual void Init() override;
    virtual void Shutdown() override;
    virtual void ReturnToMainMenu() override;
    // Transient, client-only continuity across travel in the same process.
    TSharedPtr<class FSaltClientIdentity> SaltSeat;
    void SaltSeatRefused(bool Reserved){
        bDesktopLobby=true;
        QueueRecovery(Reserved?TEXT("Seat reserved for the returning player. Try again after the countdown."):
            TEXT("Seat check failed. Rejoin the room."));
    }
    FString Error;
    bool ReturnMenu=false;
    bool HardPractice=false;
    bool bDesktopLobby=false;
    FString LobbyProfile;
    // A checked room change must never replace a guest's solo selection.
    FString CheckedCommunity;
    inline static constexpr const TCHAR* CommunityMismatch=TEXT("Community rules differ. Select the host's version in Mods and rejoin.");
    inline static constexpr const TCHAR* CommunityUnavailable=TEXT("Community rules unavailable on this host.");
    bool bRelayCrew=false;
    bool bSaltSeries=false;
    bool bSaltDefusal=false;
    // Standalone only. Hosted rooms have an independent slot reservation.
    int32 SoloRivals=4;
    int32 SoloStartRound=0;
    int32 LobbyMode=0, LobbyMap=0, LobbyRules=0, LobbyBits=0, LobbyGoal=0, LobbyTime=2;
    static constexpr int32 ScaleRow=14;
    FString ScaleLabel() const;
    void ChangeScale(int32 Step);
    void RefreshScale();
    int32 JoinedListedPort=0;
    // Per-instance lobby/join UI state (avoids static process-global bleed across PIE instances).
    FString PendingLAN;
    bool bPendingExternal=false;
    int32 PlayModeScroll=0;
    int32 LastTrackedActiveMode=INDEX_NONE;
private:
    int32 ScaleMode=0;
    float PriorScale=0;
    void ReleaseScale();
    FDelegateHandle FailureHandle, TravelFailureHandle;
    FTSTicker::FDelegateHandle RecoveryHandle;
    FString RecoveryMessage;
    double RecoveryDeadline=0;
    void NetworkFailure(UWorld* World,UNetDriver* Driver,ENetworkFailure::Type Type,const FString& Reason);
    void TravelFailure(UWorld* World,ETravelFailure::Type Type,const FString& Reason);
    void QueueRecovery(const FString& Message);
    bool Recover(float Dt);
};
