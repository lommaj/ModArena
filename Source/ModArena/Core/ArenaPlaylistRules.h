#pragma once

#include "CoreMinimal.h"

enum class EArenaPlaylistKind : uint8
{
    Deathmatch = 0,
    TeamDeathmatch,
    CaptureTheFlag,
    Instagib,
    FreezeTag,
    InstaFreeze,
    SaltRun,
    InstaFreezeCTF,
    Duel,
    ClanArena,
    Domination,
    AttackDefend
};

/**
 * Immutable, typed descriptor for each ModArena match playlist.
 * Replaces repeated stringly-typed `Playlist == "CTF"` / `"SALTRUN"` / `"DM"` branching
 * across GameMode, GameState, HUD, AI, and Weapon Catalog logic.
 */
struct MODARENA_API FArenaPlaylistDescriptor
{
    EArenaPlaylistKind Kind = EArenaPlaylistKind::Deathmatch;
    const TCHAR* Code = TEXT("DM");
    const TCHAR* CatalogKey = TEXT("arena");
    const TCHAR* ScoreUnitSingular = TEXT("FRAG");
    const TCHAR* ScoreUnitPlural = TEXT("FRAGS");
    const TCHAR* OvertimeBanner = TEXT("TAKE THE LEAD");
    bool bTeamBased = false;
    bool bHasFlags = false;
    bool bFreeze = false;
    bool bInstagib = false;
    bool bTacticalEconomy = false;
    bool bStandardArena = true;
    bool bAllowsFragCam = true;
    bool bDuel = false;
    bool bClanArena = false;
    bool bHasControlPoints = false;
    bool bAttackDefend = false;

    bool IsBeamPlaylist() const { return bInstagib; }
    bool IsFreezePlaylist() const { return bFreeze; }
    bool IsTeamPlaylist() const { return bTeamBased; }
    bool IsCapturePlaylist() const { return bHasFlags; }
    bool IsTacticalPlaylist() const { return bTacticalEconomy; }
    bool IsFreeForAll() const { return !bTeamBased; }
    bool IsDuelPlaylist() const { return bDuel; }
    bool IsClanArenaPlaylist() const { return bClanArena; }
    bool IsDominationPlaylist() const { return bHasControlPoints && !bAttackDefend; }
    bool IsAttackDefendPlaylist() const { return bAttackDefend; }
    bool HasWorldPickups() const { return bStandardArena && !bClanArena; }
    const TCHAR* ScoreUnit(int32 Count) const { return Count == 1 ? ScoreUnitSingular : ScoreUnitPlural; }

    static const FArenaPlaylistDescriptor& FromKind(EArenaPlaylistKind Kind);
    static const FArenaPlaylistDescriptor& FromName(const FString& PlaylistName);
};
