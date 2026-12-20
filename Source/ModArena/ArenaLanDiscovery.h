#pragma once

#include "CoreMinimal.h"

struct MODARENA_API FArenaLanRoom
{
    FString Address; // e.g. "192.168.1.42:17866"
    FString HostName;
    FString Map;
    FString Mode;
    int32 Port = 17866;
    int32 Players = 1;
    int32 MaxPlayers = 8;
    double LastSeenSeconds = 0.0;
};

struct MODARENA_API FArenaChatLine
{
    FString Sender;
    FString Text;
    int32 Team = -1;
    bool bTeamOnly = false;
    float Age = 0.f;
};

namespace ArenaLanDiscovery
{
constexpr int32 DiscoveryPort = 17869;

// Broadcast an active Listen Server room onto the local LAN subnet (throttled internally to 1.5s).
void BroadcastHost(const FString& HostName, const FString& Map, const FString& Mode, int32 GamePort, int32 Players, int32 MaxPlayers, double NowSeconds);

// Poll non-blocking UDP socket for any LAN rooms broadcasting on DiscoveryPort, pruning stale entries (>6s).
void PollRooms(double NowSeconds, TArray<FArenaLanRoom>& OutRooms);

// Close UDP sockets cleanly (called on shutdown/leaving Join screen).
void Shutdown();

// Best local LAN IPv4 + Port string for one-click Copy Invite Address.
FString LocalInviteAddress(int32 GamePort);

// Pure JSON helpers (also exercised by unit tests).
FString EncodeBeacon(const FString& HostName, const FString& Map, const FString& Mode, int32 GamePort, int32 Players, int32 MaxPlayers);
bool DecodeBeacon(const FString& Payload, const FString& SenderIp, double NowSeconds, FArenaLanRoom& OutRoom);

// Sanitize player chat input (trim, strip control characters/newlines, cap to 120 chars).
FString SanitizeChat(const FString& Raw);
}
