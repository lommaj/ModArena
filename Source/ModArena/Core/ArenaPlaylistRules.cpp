#include "Core/ArenaPlaylistRules.h"

const FArenaPlaylistDescriptor& FArenaPlaylistDescriptor::FromKind(EArenaPlaylistKind Kind)
{
    static const FArenaPlaylistDescriptor Table[] = {
        // Deathmatch
        {
            EArenaPlaylistKind::Deathmatch, TEXT("DM"), TEXT("arena"),
            TEXT("FRAG"), TEXT("FRAGS"), TEXT("TAKE THE LEAD"),
            false, false, false, false, false, true, true
        },
        // TeamDeathmatch
        {
            EArenaPlaylistKind::TeamDeathmatch, TEXT("TDM"), TEXT("arena"),
            TEXT("FRAG"), TEXT("FRAGS"), TEXT("NEXT TEAM FRAG WINS"),
            true, false, false, false, false, true, false
        },
        // CaptureTheFlag
        {
            EArenaPlaylistKind::CaptureTheFlag, TEXT("CTF"), TEXT("arena"),
            TEXT("CAPTURE"), TEXT("CAPTURES"), TEXT("NEXT CAPTURE WINS"),
            true, true, false, false, false, true, false
        },
        // Instagib
        {
            EArenaPlaylistKind::Instagib, TEXT("INSTAGIB"), TEXT("beam"),
            TEXT("FRAG"), TEXT("FRAGS"), TEXT("TAKE THE LEAD"),
            false, false, false, true, false, false, false
        },
        // FreezeTag
        {
            EArenaPlaylistKind::FreezeTag, TEXT("FREEZE"), TEXT("freeze"),
            TEXT("ROUND"), TEXT("ROUNDS"), TEXT("NEXT ROUND WINS"),
            true, false, true, false, false, false, false
        },
        // InstaFreeze
        {
            EArenaPlaylistKind::InstaFreeze, TEXT("INSTAFREEZE"), TEXT("instafreeze"),
            TEXT("ROUND"), TEXT("ROUNDS"), TEXT("NEXT ROUND WINS"),
            true, false, true, true, false, false, false
        },
        // SaltRun
        {
            EArenaPlaylistKind::SaltRun, TEXT("SALTRUN"), TEXT("salt"),
            TEXT("ROUND"), TEXT("ROUNDS"), TEXT("OVERTIME"),
            true, false, false, false, true, false, false
        },
        // InstaFreezeCTF
        {
            EArenaPlaylistKind::InstaFreezeCTF, TEXT("INSTAFREEZECTF"), TEXT("instafreeze"),
            TEXT("CAPTURE"), TEXT("CAPTURES"), TEXT("NEXT CAPTURE WINS"),
            true, true, true, true, false, false, false,
            false, false, false, false
        },
        // Duel (1v1 Tournament Duel)
        {
            EArenaPlaylistKind::Duel, TEXT("DUEL"), TEXT("arena"),
            TEXT("FRAG"), TEXT("FRAGS"), TEXT("SUDDEN DEATH"),
            false, false, false, false, false, true, true,
            true, false, false, false
        },
        // ClanArena (Round-based all weapons, no self-damage, no pickups)
        {
            EArenaPlaylistKind::ClanArena, TEXT("CLANARENA"), TEXT("arena"),
            TEXT("ROUND"), TEXT("ROUNDS"), TEXT("NEXT ROUND WINS"),
            true, false, false, false, false, true, false,
            false, true, false, false
        },
        // Domination (UT99 3-point control)
        {
            EArenaPlaylistKind::Domination, TEXT("DOM"), TEXT("arena"),
            TEXT("POINT"), TEXT("POINTS"), TEXT("NEXT POINT WINS"),
            true, false, false, false, false, true, false,
            false, false, true, false
        },
        // AttackDefend (TFC/Q3F multi-stage control points)
        {
            EArenaPlaylistKind::AttackDefend, TEXT("AD"), TEXT("relay"),
            TEXT("STAGE"), TEXT("STAGES"), TEXT("OVERTIME"),
            true, false, false, false, false, false, false,
            false, false, true, true
        }
    };
    const int32 Index = FMath::Clamp(static_cast<int32>(Kind), 0, static_cast<int32>(UE_ARRAY_COUNT(Table)) - 1);
    return Table[Index];
}

const FArenaPlaylistDescriptor& FArenaPlaylistDescriptor::FromName(const FString& PlaylistName)
{
    if (PlaylistName.Equals(TEXT("TDM"), ESearchCase::IgnoreCase)) return FromKind(EArenaPlaylistKind::TeamDeathmatch);
    if (PlaylistName.Equals(TEXT("CTF"), ESearchCase::IgnoreCase)) return FromKind(EArenaPlaylistKind::CaptureTheFlag);
    if (PlaylistName.Equals(TEXT("INSTAGIB"), ESearchCase::IgnoreCase)) return FromKind(EArenaPlaylistKind::Instagib);
    if (PlaylistName.Equals(TEXT("FREEZE"), ESearchCase::IgnoreCase)) return FromKind(EArenaPlaylistKind::FreezeTag);
    if (PlaylistName.Equals(TEXT("INSTAFREEZE"), ESearchCase::IgnoreCase)) return FromKind(EArenaPlaylistKind::InstaFreeze);
    if (PlaylistName.Equals(TEXT("INSTAFREEZECTF"), ESearchCase::IgnoreCase)) return FromKind(EArenaPlaylistKind::InstaFreezeCTF);
    if (PlaylistName.Equals(TEXT("SALTRUN"), ESearchCase::IgnoreCase)) return FromKind(EArenaPlaylistKind::SaltRun);
    if (PlaylistName.Equals(TEXT("DUEL"), ESearchCase::IgnoreCase)) return FromKind(EArenaPlaylistKind::Duel);
    if (PlaylistName.Equals(TEXT("CLANARENA"), ESearchCase::IgnoreCase) || PlaylistName.Equals(TEXT("CA"), ESearchCase::IgnoreCase)) return FromKind(EArenaPlaylistKind::ClanArena);
    if (PlaylistName.Equals(TEXT("DOM"), ESearchCase::IgnoreCase) || PlaylistName.Equals(TEXT("DOMINATION"), ESearchCase::IgnoreCase)) return FromKind(EArenaPlaylistKind::Domination);
    if (PlaylistName.Equals(TEXT("AD"), ESearchCase::IgnoreCase) || PlaylistName.Equals(TEXT("ATTACKDEFEND"), ESearchCase::IgnoreCase)) return FromKind(EArenaPlaylistKind::AttackDefend);
    return FromKind(EArenaPlaylistKind::Deathmatch);
}
