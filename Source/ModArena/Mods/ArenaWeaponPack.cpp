#include "Mods/ArenaWeaponPack.h"
#include "Core/ArenaLog.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
bool IsSafeToken(const FString& Value, int32 MaxLen)
{
    if (Value.IsEmpty() || Value.Len() > MaxLen) return false;
    for (const TCHAR C : Value)
    {
        const bool bOk = FChar::IsAlnum(C) || C == '_' || C == '-' || C == '.';
        if (!bOk) return false;
    }
    return true;
}

bool IsValidVfxPreset(const FString& Preset)
{
    static const TCHAR* Allowed[] = { TEXT("spark"), TEXT("beam"), TEXT("blast"), TEXT("plasma"), TEXT("rail") };
    for (const TCHAR* A : Allowed)
    {
        if (Preset.Equals(A, ESearchCase::IgnoreCase)) return true;
    }
    return false;
}

bool IsValidSfxPreset(const FString& Preset)
{
    static const TCHAR* Allowed[] = { TEXT("pulse"), TEXT("scatter"), TEXT("rocket"), TEXT("rail"), TEXT("arc"), TEXT("blade") };
    for (const TCHAR* A : Allowed)
    {
        if (Preset.Equals(A, ESearchCase::IgnoreCase)) return true;
    }
    return false;
}

bool ReadBoundedFloat(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, float MinVal, float MaxVal, float DefaultVal, float& OutVal, FString& OutError)
{
    if (!Obj->HasField(Field))
    {
        OutVal = DefaultVal;
        return true;
    }
    double Raw = 0.0;
    if (!Obj->TryGetNumberField(Field, Raw) || !FMath::IsFinite(Raw))
    {
        OutError = FString::Printf(TEXT("Field '%s' must be a finite number."), Field);
        return false;
    }
    if (Raw < MinVal || Raw > MaxVal)
    {
        OutError = FString::Printf(TEXT("Field '%s' value %.3f is outside bounds [%.2f, %.2f]."), Field, Raw, MinVal, MaxVal);
        return false;
    }
    OutVal = static_cast<float>(Raw);
    return true;
}

bool ReadBoundedInt(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, int32 MinVal, int32 MaxVal, int32 DefaultVal, int32& OutVal, FString& OutError)
{
    if (!Obj->HasField(Field))
    {
        OutVal = DefaultVal;
        return true;
    }
    double Raw = 0.0;
    if (!Obj->TryGetNumberField(Field, Raw) || !FMath::IsFinite(Raw) || FMath::Frac(Raw) != 0.0)
    {
        OutError = FString::Printf(TEXT("Field '%s' must be an integer."), Field);
        return false;
    }
    const int32 IntVal = static_cast<int32>(Raw);
    if (IntVal < MinVal || IntVal > MaxVal)
    {
        OutError = FString::Printf(TEXT("Field '%s' value %d is outside bounds [%d, %d]."), Field, IntVal, MinVal, MaxVal);
        return false;
    }
    OutVal = IntVal;
    return true;
}
}

bool FArenaWeaponDef::ParseFireMode(const FString& Text, EArenaWeaponFireMode& OutMode)
{
    if (Text.Equals(TEXT("hitscan"), ESearchCase::IgnoreCase))    { OutMode = EArenaWeaponFireMode::Hitscan;    return true; }
    if (Text.Equals(TEXT("pellets"), ESearchCase::IgnoreCase))    { OutMode = EArenaWeaponFireMode::Pellets;    return true; }
    if (Text.Equals(TEXT("projectile"), ESearchCase::IgnoreCase)) { OutMode = EArenaWeaponFireMode::Projectile; return true; }
    if (Text.Equals(TEXT("beam"), ESearchCase::IgnoreCase))       { OutMode = EArenaWeaponFireMode::Beam;       return true; }
    if (Text.Equals(TEXT("melee"), ESearchCase::IgnoreCase))      { OutMode = EArenaWeaponFireMode::Melee;      return true; }
    if (Text.Equals(TEXT("area_field"), ESearchCase::IgnoreCase)) { OutMode = EArenaWeaponFireMode::AreaField;  return true; }
    return false;
}

const TCHAR* FArenaWeaponDef::FireModeName(EArenaWeaponFireMode Mode)
{
    switch (Mode)
    {
    case EArenaWeaponFireMode::Hitscan:    return TEXT("hitscan");
    case EArenaWeaponFireMode::Pellets:    return TEXT("pellets");
    case EArenaWeaponFireMode::Projectile: return TEXT("projectile");
    case EArenaWeaponFireMode::Beam:       return TEXT("beam");
    case EArenaWeaponFireMode::Melee:      return TEXT("melee");
    case EArenaWeaponFireMode::AreaField:  return TEXT("area_field");
    default:                               return TEXT("hitscan");
    }
}

const FArenaWeaponDef* FArenaWeaponPack::FindSlot(int32 Slot) const
{
    return Weapons.FindByPredicate([Slot](const FArenaWeaponDef& Def) { return Def.Slot == Slot; });
}

FString FArenaWeaponPack::ComputeCanonicalDigest() const
{
    TArray<FArenaWeaponDef> Sorted = Weapons;
    Sorted.Sort([](const FArenaWeaponDef& A, const FArenaWeaponDef& B) { return A.Slot < B.Slot; });

    FString Canonical = FString::Printf(
        TEXT("v=%d|id=%s|ver=%s|vamp=%.4f|hs=%d|grav=%.4f|dmg=%.4f|kb=%.4f|rj=%d"),
        SchemaVersion, *Id, *Version,
        Mutators.VampireRatio, Mutators.bHeadshotOnly ? 1 : 0,
        Mutators.GravityScale, Mutators.DamageScale,
        Mutators.SelfKnockbackScale, Mutators.bAllowRocketJump ? 1 : 0);

    for (const FArenaWeaponDef& W : Sorted)
    {
        Canonical += FString::Printf(
            TEXT("|slot=%d,n=%s,m=%s,d=%d,hm=%.3f,pc=%d,sp=%.3f,r=%.1f,ps=%.1f,pg=%.1f,b=%d,sr=%.1f,sk=%.1f,cd=%d,cc=%d,alt=%s,vfx=%s,sfx=%s"),
            W.Slot, *W.Name, FArenaWeaponDef::FireModeName(W.FireMode), W.Damage, W.HeadshotMultiplier,
            W.PelletCount, W.SpreadDeg, W.RangeCm, W.ProjectileSpeed, W.ProjectileGravity,
            W.MaxBounces, W.SplashRadius, W.SelfKnockback, W.CooldownMs, W.ChargeCost,
            *W.AltFireMode, *W.VfxPreset, *W.SfxPreset);
    }

    FTCHARToUTF8 Utf8(*Canonical);
    FSHAHash Hash;
    FSHA1::HashBuffer(Utf8.Get(), Utf8.Length(), Hash.Hash);
    // Double-mix with MD5 of canonical payload to form a 64-hex peer pin matching ModArena digest conventions.
    const FString PartA = Hash.ToString().ToLower();
    const FString PartB = FMD5::HashBytes(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length()).ToLower();
    return (PartA + PartB).Left(64);
}

FString FArenaWeaponPack::BuildReviewSummary() const
{
    FString Out = FString::Printf(TEXT("%s v%s by %s (%d weapon override(s))\n"),
        *Name, *Version, *Author, Weapons.Num());
    if (Mutators.VampireRatio > 0.f) Out += FString::Printf(TEXT("  Mutator: Vampire lifesteal %.0f%%\n"), Mutators.VampireRatio * 100.f);
    if (Mutators.bHeadshotOnly)      Out += TEXT("  Mutator: Headshot-Only lethality\n");
    if (!FMath::IsNearlyEqual(Mutators.GravityScale, 1.f)) Out += FString::Printf(TEXT("  Mutator: Gravity x%.2f\n"), Mutators.GravityScale);
    if (!FMath::IsNearlyEqual(Mutators.DamageScale, 1.f))  Out += FString::Printf(TEXT("  Mutator: Damage x%.2f\n"), Mutators.DamageScale);
    if (Mutators.bAllowRocketJump)   Out += FString::Printf(TEXT("  Mutator: Rocket Jump enabled (knockback x%.2f)\n"), Mutators.SelfKnockbackScale);

    for (const FArenaWeaponDef& W : Weapons)
    {
        Out += FString::Printf(TEXT("  Slot %d [%s]: %s | dmg=%d | cd=%dms | bounces=%d | splash=%.0fcm\n"),
            W.Slot, *W.Name, FArenaWeaponDef::FireModeName(W.FireMode), W.Damage, W.CooldownMs, W.MaxBounces, W.SplashRadius);
    }
    Out += FString::Printf(TEXT("  Peer Digest: %s"), *PeerDigest.Left(16));
    return Out;
}

bool FArenaWeaponPack::ParseAndValidate(const FString& JsonText, FArenaWeaponPack& OutPack, FString& OutError)
{
    OutPack.Reset();
    OutError.Reset();

    if (JsonText.IsEmpty() || JsonText.Len() > 131072)
    {
        OutError = TEXT("Weapon pack JSON is empty or exceeds 128 KiB limit.");
        return false;
    }

    TSharedPtr<FJsonObject> Root;
    TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
    if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
    {
        OutError = TEXT("Malformed weapon pack JSON.");
        return false;
    }

    int32 SchemaVer = 0;
    if (!ReadBoundedInt(Root, TEXT("schemaVersion"), CurrentSchemaVersion, CurrentSchemaVersion, 0, SchemaVer, OutError))
    {
        return false;
    }
    if (!Root->HasField(TEXT("schemaVersion")))
    {
        OutError = TEXT("Missing required field 'schemaVersion'.");
        return false;
    }
    OutPack.SchemaVersion = SchemaVer;

    if (!Root->TryGetStringField(TEXT("id"), OutPack.Id) || !IsSafeToken(OutPack.Id, 48))
    {
        OutError = TEXT("Invalid or missing 'id' (must be 1..48 safe characters).");
        return false;
    }
    if (!Root->TryGetStringField(TEXT("name"), OutPack.Name) || OutPack.Name.IsEmpty() || OutPack.Name.Len() > 64)
    {
        OutError = TEXT("Invalid or missing 'name' (1..64 characters).");
        return false;
    }
    if (!Root->TryGetStringField(TEXT("version"), OutPack.Version) || !IsSafeToken(OutPack.Version, 24))
    {
        OutError = TEXT("Invalid or missing 'version'.");
        return false;
    }
    Root->TryGetStringField(TEXT("author"), OutPack.Author);
    if (OutPack.Author.IsEmpty()) OutPack.Author = TEXT("Community");
    OutPack.Author = OutPack.Author.Left(48);
    Root->TryGetStringField(TEXT("summary"), OutPack.Summary);
    OutPack.Summary = OutPack.Summary.Left(240);

    // Optional mutators block
    const TSharedPtr<FJsonObject>* MutObj = nullptr;
    if (Root->TryGetObjectField(TEXT("mutators"), MutObj) && MutObj && MutObj->IsValid())
    {
        if (!ReadBoundedFloat(*MutObj, TEXT("vampireRatio"), 0.f, 1.f, 0.f, OutPack.Mutators.VampireRatio, OutError)) return false;
        if (!ReadBoundedFloat(*MutObj, TEXT("gravityScale"), 0.25f, 2.5f, 1.f, OutPack.Mutators.GravityScale, OutError)) return false;
        if (!ReadBoundedFloat(*MutObj, TEXT("damageScale"), 0.25f, 4.f, 1.f, OutPack.Mutators.DamageScale, OutError)) return false;
        if (!ReadBoundedFloat(*MutObj, TEXT("selfKnockbackScale"), 0.f, 3.f, 1.f, OutPack.Mutators.SelfKnockbackScale, OutError)) return false;
        (*MutObj)->TryGetBoolField(TEXT("headshotOnly"), OutPack.Mutators.bHeadshotOnly);
        (*MutObj)->TryGetBoolField(TEXT("allowRocketJump"), OutPack.Mutators.bAllowRocketJump);
    }

    const TArray<TSharedPtr<FJsonValue>>* WeaponsArr = nullptr;
    if (!Root->TryGetArrayField(TEXT("weapons"), WeaponsArr) || !WeaponsArr || WeaponsArr->IsEmpty() || WeaponsArr->Num() > 9)
    {
        OutError = TEXT("Field 'weapons' must be an array with 1..9 weapon definitions.");
        return false;
    }

    TSet<int32> SeenSlots;
    for (int32 Index = 0; Index < WeaponsArr->Num(); ++Index)
    {
        const TSharedPtr<FJsonObject> WObj = (*WeaponsArr)[Index].IsValid() ? (*WeaponsArr)[Index]->AsObject() : nullptr;
        if (!WObj.IsValid())
        {
            OutError = FString::Printf(TEXT("Weapon entry #%d must be a JSON object."), Index);
            return false;
        }
        FArenaWeaponDef Def;
        if (!WObj->HasField(TEXT("slot")) || !ReadBoundedInt(WObj, TEXT("slot"), 0, 8, -1, Def.Slot, OutError)) return false;
        if (SeenSlots.Contains(Def.Slot))
        {
            OutError = FString::Printf(TEXT("Duplicate weapon slot override: %d."), Def.Slot);
            return false;
        }
        SeenSlots.Add(Def.Slot);

        if (!WObj->TryGetStringField(TEXT("name"), Def.Name) || Def.Name.IsEmpty() || Def.Name.Len() > 32)
        {
            OutError = FString::Printf(TEXT("Weapon slot %d missing valid 'name' (1..32 chars)."), Def.Slot);
            return false;
        }
        FString ModeStr;
        if (!WObj->TryGetStringField(TEXT("fireMode"), ModeStr) || !FArenaWeaponDef::ParseFireMode(ModeStr, Def.FireMode))
        {
            OutError = FString::Printf(TEXT("Weapon slot %d has unsupported 'fireMode' '%s'."), Def.Slot, *ModeStr);
            return false;
        }

        if (!ReadBoundedInt(WObj,   TEXT("damage"),             1,     300,    36,     Def.Damage,             OutError)) return false;
        if (!ReadBoundedFloat(WObj, TEXT("headshotMultiplier"), 1.0f,  4.0f,   2.0f,   Def.HeadshotMultiplier, OutError)) return false;
        if (!ReadBoundedInt(WObj,   TEXT("pelletCount"),        1,     12,     1,      Def.PelletCount,        OutError)) return false;
        if (!ReadBoundedFloat(WObj, TEXT("spreadDeg"),          0.f,   18.f,   0.f,    Def.SpreadDeg,          OutError)) return false;
        if (!ReadBoundedFloat(WObj, TEXT("rangeCm"),            150.f, 16000.f,4000.f, Def.RangeCm,            OutError)) return false;
        if (!ReadBoundedFloat(WObj, TEXT("projectileSpeed"),    300.f, 6000.f, 1800.f, Def.ProjectileSpeed,    OutError)) return false;
        if (!ReadBoundedFloat(WObj, TEXT("projectileGravity"),  0.f,   2000.f, 0.f,    Def.ProjectileGravity,  OutError)) return false;
        if (!ReadBoundedInt(WObj,   TEXT("maxBounces"),         0,     8,      0,      Def.MaxBounces,         OutError)) return false;
        if (!ReadBoundedFloat(WObj, TEXT("splashRadius"),       0.f,   650.f,  0.f,    Def.SplashRadius,       OutError)) return false;
        if (!ReadBoundedFloat(WObj, TEXT("selfKnockback"),      0.f,   2000.f, 0.f,    Def.SelfKnockback,      OutError)) return false;
        if (!ReadBoundedInt(WObj,   TEXT("cooldownMs"),         60,    3000,   500,    Def.CooldownMs,         OutError)) return false;
        if (!ReadBoundedInt(WObj,   TEXT("chargeCost"),         0,     10,     1,      Def.ChargeCost,         OutError)) return false;

        WObj->TryGetStringField(TEXT("altFireMode"), Def.AltFireMode);
        if (!Def.AltFireMode.IsEmpty())
        {
            EArenaWeaponFireMode AltParsed;
            if (!FArenaWeaponDef::ParseFireMode(Def.AltFireMode, AltParsed))
            {
                OutError = FString::Printf(TEXT("Weapon slot %d has invalid 'altFireMode' '%s'."), Def.Slot, *Def.AltFireMode);
                return false;
            }
        }

        if (WObj->TryGetStringField(TEXT("vfxPreset"), Def.VfxPreset) && !IsValidVfxPreset(Def.VfxPreset))
        {
            OutError = FString::Printf(TEXT("Weapon slot %d has invalid 'vfxPreset' '%s'."), Def.Slot, *Def.VfxPreset);
            return false;
        }
        if (WObj->TryGetStringField(TEXT("sfxPreset"), Def.SfxPreset) && !IsValidSfxPreset(Def.SfxPreset))
        {
            OutError = FString::Printf(TEXT("Weapon slot %d has invalid 'sfxPreset' '%s'."), Def.Slot, *Def.SfxPreset);
            return false;
        }

        OutPack.Weapons.Add(MoveTemp(Def));
    }

    OutPack.PeerDigest = OutPack.ComputeCanonicalDigest();
    UE_LOG(LogModArenaMods, Verbose, TEXT("Validated weapon pack %s v%s (%d weapons, digest=%s)"),
        *OutPack.Id, *OutPack.Version, OutPack.Weapons.Num(), *OutPack.PeerDigest.Left(12));
    return true;
}

bool FArenaWeaponPack::LoadFromFile(const FString& FilePath, FArenaWeaponPack& OutPack, FString& OutError)
{
    FString Json;
    if (!FFileHelper::LoadFileToString(Json, *FilePath))
    {
        OutError = FString::Printf(TEXT("Unable to read weapon pack file '%s'."), *FilePath);
        return false;
    }
    return ParseAndValidate(Json, OutPack, OutError);
}

bool FArenaWeaponPack::VerifyPeerDigest(const FString& HostDigest, const FString& ClientDigest, FString& OutError)
{
    if (HostDigest.IsEmpty() && ClientDigest.IsEmpty())
    {
        return true;
    }
    if (HostDigest.Equals(ClientDigest, ESearchCase::IgnoreCase))
    {
        return true;
    }
    OutError = FString::Printf(TEXT("Weapon pack digest mismatch (host=%s, client=%s). Install matching version in Mods."),
        *HostDigest.Left(12), *ClientDigest.Left(12));
    return false;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArenaWeaponPackTest,
    "ModArena.Workshop.WeaponPack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArenaWeaponPackTest::RunTest(const FString&)
{
    const FString ExamplesDir = FPaths::ProjectDir() / TEXT("Mods/Examples");

    // 1. Validate both shipped community sample weapon packs.
    FArenaWeaponPack Rockets, Rails;
    FString Err;
    TestTrue(TEXT("Load BouncyRockets.weaponpack.json"),
        FArenaWeaponPack::LoadFromFile(ExamplesDir / TEXT("BouncyRockets.weaponpack.json"), Rockets, Err));
    TestTrue(TEXT("Rockets pack is active"), Rockets.IsActive());
    TestEqual(TEXT("Rockets digest length is 64"), Rockets.PeerDigest.Len(), 64);
    TestTrue(TEXT("Rockets review summary describes bounces"), Rockets.BuildReviewSummary().Contains(TEXT("bounces=5")));
    TestTrue(TEXT("Rockets allows rocket jump"), Rockets.Mutators.bAllowRocketJump);

    TestTrue(TEXT("Load VampireRails.weaponpack.json"),
        FArenaWeaponPack::LoadFromFile(ExamplesDir / TEXT("VampireRails.weaponpack.json"), Rails, Err));
    TestTrue(TEXT("Rails pack is active"), Rails.IsActive());
    TestTrue(TEXT("Rails vampire ratio > 0"), Rails.Mutators.VampireRatio > 0.4f);
    TestTrue(TEXT("Rails headshot-only enabled"), Rails.Mutators.bHeadshotOnly);
    TestNotEqual(TEXT("Distinct packs have distinct digests"), Rockets.PeerDigest, Rails.PeerDigest);

    // 2. Peer digest pinning accepts identical packs and rejects modified packs.
    FString PeerErr;
    TestTrue(TEXT("Identical peer digest admitted"),
        FArenaWeaponPack::VerifyPeerDigest(Rockets.PeerDigest, Rockets.ComputeCanonicalDigest(), PeerErr));
    TestFalse(TEXT("Mismatched peer digest refused"),
        FArenaWeaponPack::VerifyPeerDigest(Rockets.PeerDigest, Rails.PeerDigest, PeerErr));
    TestTrue(TEXT("Mismatch error explains cause"), PeerErr.Contains(TEXT("mismatch")));

    // 3. Strict rejection of malformed / out-of-bounds fields.
    FArenaWeaponPack Bad;
    TestFalse(TEXT("Reject malformed JSON"), FArenaWeaponPack::ParseAndValidate(TEXT("{not json"), Bad, Err));
    TestFalse(TEXT("Reject unsupported schemaVersion"),
        FArenaWeaponPack::ParseAndValidate(TEXT("{\"schemaVersion\":99,\"id\":\"x\",\"name\":\"x\",\"version\":\"1.0.0\",\"weapons\":[{\"slot\":1,\"name\":\"a\",\"fireMode\":\"hitscan\"}]}"), Bad, Err));
    TestFalse(TEXT("Reject out-of-bounds damage=9999"),
        FArenaWeaponPack::ParseAndValidate(TEXT("{\"schemaVersion\":1,\"id\":\"x\",\"name\":\"x\",\"version\":\"1.0.0\",\"weapons\":[{\"slot\":1,\"name\":\"a\",\"fireMode\":\"hitscan\",\"damage\":9999}]}"), Bad, Err));
    TestFalse(TEXT("Reject out-of-bounds maxBounces=99"),
        FArenaWeaponPack::ParseAndValidate(TEXT("{\"schemaVersion\":1,\"id\":\"x\",\"name\":\"x\",\"version\":\"1.0.0\",\"weapons\":[{\"slot\":4,\"name\":\"a\",\"fireMode\":\"projectile\",\"maxBounces\":99}]}"), Bad, Err));
    TestFalse(TEXT("Reject unknown fireMode"),
        FArenaWeaponPack::ParseAndValidate(TEXT("{\"schemaVersion\":1,\"id\":\"x\",\"name\":\"x\",\"version\":\"1.0.0\",\"weapons\":[{\"slot\":1,\"name\":\"a\",\"fireMode\":\"nuke\"}]}"), Bad, Err));
    TestFalse(TEXT("Reject unknown vfxPreset"),
        FArenaWeaponPack::ParseAndValidate(TEXT("{\"schemaVersion\":1,\"id\":\"x\",\"name\":\"x\",\"version\":\"1.0.0\",\"weapons\":[{\"slot\":1,\"name\":\"a\",\"fireMode\":\"hitscan\",\"vfxPreset\":\"rainbow\"}]}"), Bad, Err));
    TestFalse(TEXT("Reject duplicate slots"),
        FArenaWeaponPack::ParseAndValidate(TEXT("{\"schemaVersion\":1,\"id\":\"x\",\"name\":\"x\",\"version\":\"1.0.0\",\"weapons\":[{\"slot\":1,\"name\":\"a\",\"fireMode\":\"hitscan\"},{\"slot\":1,\"name\":\"b\",\"fireMode\":\"beam\"}]}"), Bad, Err));

    // 4. Clean unload restores stock defaults.
    Rockets.Reset();
    TestFalse(TEXT("Unloaded pack is inactive"), Rockets.IsActive());
    TestNull(TEXT("No slot overrides remain after unload"), Rockets.FindSlot(4));
    return true;
}
#endif
