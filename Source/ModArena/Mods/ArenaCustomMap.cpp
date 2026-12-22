#include "Mods/ArenaCustomMap.h"
#include "Core/ArenaGameState.h"
#include "Core/ArenaLog.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Conversion/SaltBallistics.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
bool IsSafeMapToken(const FString& Value, int32 MaxLen)
{
    if (Value.IsEmpty() || Value.Len() > MaxLen) return false;
    for (const TCHAR C : Value)
    {
        if (!FChar::IsAlnum(C) && C != '_' && C != '-' && C != '.') return false;
    }
    return true;
}

bool ReadVec3(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, float MaxAbs, FVector& OutVec, FString& OutError)
{
    const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
    if (!Obj->TryGetArrayField(Field, Arr) || !Arr || Arr->Num() != 3)
    {
        OutError = FString::Printf(TEXT("Field '%s' must be a 3-number array [x,y,z]."), Field);
        return false;
    }
    double Vals[3];
    for (int32 I = 0; I < 3; ++I)
    {
        if (!(*Arr)[I].IsValid() || !(*Arr)[I]->TryGetNumber(Vals[I]) || !FMath::IsFinite(Vals[I]) || FMath::Abs(Vals[I]) > MaxAbs)
        {
            OutError = FString::Printf(TEXT("Field '%s'[%d] exceeds bounds +/-%.0f."), Field, I, MaxAbs);
            return false;
        }
    }
    OutVec = FVector(Vals[0], Vals[1], Vals[2]);
    return true;
}

bool ReadPositiveSize(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, float MaxDim, FVector& OutSize, FString& OutError)
{
    if (!ReadVec3(Obj, Field, MaxDim, OutSize, OutError)) return false;
    if (OutSize.X < 4.f || OutSize.Y < 4.f || OutSize.Z < 4.f)
    {
        OutError = FString::Printf(TEXT("Field '%s' components must be >= 4 cm."), Field);
        return false;
    }
    return true;
}

bool ReadColor(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, const FLinearColor& DefaultColor, FLinearColor& OutColor, FString& OutError)
{
    if (!Obj->HasField(Field))
    {
        OutColor = DefaultColor;
        return true;
    }
    const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
    if (!Obj->TryGetArrayField(Field, Arr) || !Arr || Arr->Num() < 3 || Arr->Num() > 4)
    {
        OutError = FString::Printf(TEXT("Color field '%s' must have 3 or 4 numbers in [0,1]."), Field);
        return false;
    }
    double C[4] = { 1, 1, 1, 1 };
    for (int32 I = 0; I < Arr->Num(); ++I)
    {
        if (!(*Arr)[I].IsValid() || !(*Arr)[I]->TryGetNumber(C[I]) || !FMath::IsFinite(C[I]) || C[I] < 0.0 || C[I] > 1.0)
        {
            OutError = FString::Printf(TEXT("Color field '%s'[%d] must be in [0,1]."), Field, I);
            return false;
        }
    }
    OutColor = FLinearColor(static_cast<float>(C[0]), static_cast<float>(C[1]), static_cast<float>(C[2]), static_cast<float>(C[3]));
    return true;
}
}

bool FArenaCustomMap::ParseMaterialKind(const FString& Name, int32& OutKind)
{
    if (Name.Equals(TEXT("concrete"), ESearchCase::IgnoreCase))     { OutKind = 0; return true; }
    if (Name.Equals(TEXT("rust"), ESearchCase::IgnoreCase))         { OutKind = 1; return true; }
    if (Name.Equals(TEXT("rock"), ESearchCase::IgnoreCase))         { OutKind = 2; return true; }
    if (Name.Equals(TEXT("gravel"), ESearchCase::IgnoreCase))       { OutKind = 3; return true; }
    if (Name.Equals(TEXT("wet_concrete"), ESearchCase::IgnoreCase)) { OutKind = 4; return true; }
    if (Name.Equals(TEXT("corrugated"), ESearchCase::IgnoreCase))   { OutKind = 5; return true; }
    if (Name.Equals(TEXT("soil"), ESearchCase::IgnoreCase))         { OutKind = 6; return true; }
    return false;
}

FString FArenaCustomMap::ComputeCanonicalDigest() const
{
    FString Canonical = FString::Printf(TEXT("v=%d|id=%s|ver=%s|light=%s|b=%.0f,%.0f,%.0f|s=%d|p=%d|r=%d|l=%d|j=%d|sp=%d|fl=%d"),
        SchemaVersion, *Id, *Version, *LightingPreset, Bounds.X, Bounds.Y, Bounds.Z,
        Surfaces.Num(), Panels.Num(), Boulders.Num(), Lights.Num(), JumpPads.Num(), Spawns.Num(), Flags.Num());

    for (const FArenaCustomSurface& S : Surfaces)
    {
        Canonical += FString::Printf(TEXT("|S:%.0f,%.0f,%.0f/%.0f,%.0f,%.0f/k=%d/c=%d"),
            S.At.X, S.At.Y, S.At.Z, S.Size.X, S.Size.Y, S.Size.Z, S.MaterialKind, S.bSolid ? 1 : 0);
    }
    for (const FArenaCustomPanel& P : Panels)
    {
        Canonical += FString::Printf(TEXT("|P:%.0f,%.0f,%.0f/%.0f,%.0f,%.0f/g=%.1f/c=%d"),
            P.At.X, P.At.Y, P.At.Z, P.Size.X, P.Size.Y, P.Size.Z, P.Glow, P.bSolid ? 1 : 0);
    }
    for (const FVector& J : JumpPads)
    {
        Canonical += FString::Printf(TEXT("|J:%.0f,%.0f,%.0f"), J.X, J.Y, J.Z);
    }
    for (const FArenaCustomSpawn& Sp : Spawns)
    {
        Canonical += FString::Printf(TEXT("|SP:%.0f,%.0f,%.0f/t=%d"), Sp.At.X, Sp.At.Y, Sp.At.Z, Sp.Team);
    }
    for (const FVector& Fl : Flags)
    {
        Canonical += FString::Printf(TEXT("|FL:%.0f,%.0f,%.0f"), Fl.X, Fl.Y, Fl.Z);
    }

    FTCHARToUTF8 Utf8(*Canonical);
    FSHAHash Sha;
    FSHA1::HashBuffer(Utf8.Get(), Utf8.Length(), Sha.Hash);
    const FString PartA = Sha.ToString().ToLower();
    const FString PartB = FMD5::HashBytes(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length()).ToLower();
    return (PartA + PartB).Left(64);
}

int32 FArenaCustomMap::BuildIntoState(AArenaState& State) const
{
    int32 SolidCount = 0;
    for (const FArenaCustomSurface& S : Surfaces)
    {
        auto* Wall=State.Surface(S.At, S.Size, S.Tint, S.MaterialKind, S.bSolid);
        // Dust Basin's rusted screens and stack boxes share the Saltworks cover rule.
        if (Wall && Id==TEXT("DustBasin") && S.bSolid && S.MaterialKind==1 &&
            S.Size.Z>=150 && FMath::Min(S.Size.X,S.Size.Y)<=190)
            Wall->ComponentTags.AddUnique(SaltBallistics::CoverTag);
        if (S.bSolid) ++SolidCount;
    }
    for (const FArenaCustomPanel& P : Panels)
    {
        State.Panel(P.At, P.Size, P.Tint, P.Glow, P.bSolid);
        if (P.bSolid) ++SolidCount;
    }
    for (const FArenaCustomBoulder& B : Boulders)
    {
        State.Boulder(B.At, B.Size, B.Rotation, B.Tint);
    }
    for (const FArenaCustomLight& L : Lights)
    {
        if (auto* Light = NewObject<UPointLightComponent>(&State))
        {
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetWorldLocation(L.At);
            Light->SetLightColor(L.Color);
            Light->SetIntensity(L.Intensity);
            Light->SetAttenuationRadius(L.Radius);
            Light->SetSourceRadius(36.f);
            Light->SetCastShadows(L.bCastShadows);
            Light->RegisterComponent();
        }
    }

    State.Pads.Reset();
    for (const FVector& PadPos : JumpPads)
    {
        State.Pads.Add(PadPos);
        // Visual glowing launch pad rim
        State.Panel(PadPos + FVector(0.f, 0.f, -8.f), FVector(150.f, 150.f, 12.f), FLinearColor(0.12f, 0.92f, 0.78f, 1.f), 8.f, false);
    }

    State.Opponents.Reset();
    if (!Spawns.IsEmpty())
    {
        State.Spawn = Spawns[0].At + FVector(0.f, 0.f, 92.f);
        for (int32 I = 1; I < Spawns.Num(); ++I)
        {
            State.AddOpponent(Spawns[I].At + FVector(0.f, 0.f, 92.f));
        }
    }

    State.BuildHealthItem();
    UE_LOG(LogModArenaMods, Display, TEXT("Built custom JSON map '%s' v%s: solids=%d pads=%d spawns=%d flags=%d digest=%s"),
        *Id, *Version, SolidCount, JumpPads.Num(), Spawns.Num(), Flags.Num(), *PeerDigest.Left(12));
    return SolidCount;
}

bool FArenaCustomMap::ParseAndValidate(const FString& JsonText, FArenaCustomMap& OutMap, FString& OutError)
{
    OutMap.Reset();
    OutError.Reset();

    if (JsonText.IsEmpty() || JsonText.Len() > 262144)
    {
        OutError = TEXT("Custom map JSON is empty or exceeds 256 KiB size budget.");
        return false;
    }

    TSharedPtr<FJsonObject> Root;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(JsonText), Root) || !Root.IsValid())
    {
        OutError = TEXT("Malformed custom map JSON.");
        return false;
    }

    double SchemaVer = 0.0;
    if (!Root->TryGetNumberField(TEXT("schemaVersion"), SchemaVer) || static_cast<int32>(SchemaVer) != CurrentSchemaVersion)
    {
        OutError = TEXT("Unsupported or missing 'schemaVersion' (expected 1).");
        return false;
    }
    if (!Root->TryGetStringField(TEXT("id"), OutMap.Id) || !IsSafeMapToken(OutMap.Id, 48))
    {
        OutError = TEXT("Invalid or missing map 'id'.");
        return false;
    }
    if (!Root->TryGetStringField(TEXT("name"), OutMap.Name) || OutMap.Name.IsEmpty() || OutMap.Name.Len() > 64)
    {
        OutError = TEXT("Invalid or missing map 'name'.");
        return false;
    }
    if (!Root->TryGetStringField(TEXT("version"), OutMap.Version) || !IsSafeMapToken(OutMap.Version, 24))
    {
        OutError = TEXT("Invalid or missing map 'version'.");
        return false;
    }
    Root->TryGetStringField(TEXT("author"), OutMap.Author);
    if (OutMap.Author.IsEmpty()) OutMap.Author = TEXT("Community");

    if (Root->TryGetStringField(TEXT("lightingPreset"), OutMap.LightingPreset))
    {
        static const TCHAR* AllowedLights[] = { TEXT("foundry"), TEXT("sunlock"), TEXT("spilled_dusk"), TEXT("night_neon") };
        bool bValidPreset = false;
        for (const TCHAR* P : AllowedLights)
        {
            if (OutMap.LightingPreset.Equals(P, ESearchCase::IgnoreCase)) { bValidPreset = true; break; }
        }
        if (!bValidPreset)
        {
            OutError = FString::Printf(TEXT("Unsupported 'lightingPreset' '%s'."), *OutMap.LightingPreset);
            return false;
        }
    }

    if (Root->HasField(TEXT("bounds")))
    {
        if (!ReadPositiveSize(Root, TEXT("bounds"), MaxExtentCm, OutMap.Bounds, OutError)) return false;
        if (OutMap.Bounds.X < 800.f || OutMap.Bounds.Y < 800.f || OutMap.Bounds.Z < 400.f)
        {
            OutError = TEXT("Map 'bounds' must be at least [800, 800, 400] cm.");
            return false;
        }
    }

    // Surfaces (required, bounded)
    const TArray<TSharedPtr<FJsonValue>>* SurfArr = nullptr;
    if (!Root->TryGetArrayField(TEXT("surfaces"), SurfArr) || !SurfArr || SurfArr->IsEmpty() || SurfArr->Num() > MaxSurfaces)
    {
        OutError = FString::Printf(TEXT("Field 'surfaces' must contain 1..%d entries."), MaxSurfaces);
        return false;
    }
    for (int32 I = 0; I < SurfArr->Num(); ++I)
    {
        const auto Obj = (*SurfArr)[I].IsValid() ? (*SurfArr)[I]->AsObject() : nullptr;
        if (!Obj.IsValid()) { OutError = TEXT("Surface entry must be an object."); return false; }
        FArenaCustomSurface S;
        if (!ReadVec3(Obj, TEXT("at"), MaxExtentCm, S.At, OutError)) return false;
        if (!ReadPositiveSize(Obj, TEXT("size"), MaxExtentCm * 2.f, S.Size, OutError)) return false;
        if (!ReadColor(Obj, TEXT("tint"), S.Tint, S.Tint, OutError)) return false;
        FString MatName = TEXT("concrete");
        Obj->TryGetStringField(TEXT("material"), MatName);
        if (!ParseMaterialKind(MatName, S.MaterialKind))
        {
            OutError = FString::Printf(TEXT("Unknown surface material '%s'."), *MatName);
            return false;
        }
        Obj->TryGetBoolField(TEXT("solid"), S.bSolid);
        OutMap.Surfaces.Add(S);
    }

    // Optional panels
    const TArray<TSharedPtr<FJsonValue>>* PanelArr = nullptr;
    if (Root->TryGetArrayField(TEXT("panels"), PanelArr) && PanelArr)
    {
        if (PanelArr->Num() > MaxPanels)
        {
            OutError = FString::Printf(TEXT("Field 'panels' exceeds budget (%d max)."), MaxPanels);
            return false;
        }
        for (const auto& Val : *PanelArr)
        {
            const auto Obj = Val.IsValid() ? Val->AsObject() : nullptr;
            if (!Obj.IsValid()) { OutError = TEXT("Panel entry must be an object."); return false; }
            FArenaCustomPanel P;
            if (!ReadVec3(Obj, TEXT("at"), MaxExtentCm, P.At, OutError)) return false;
            if (!ReadPositiveSize(Obj, TEXT("size"), MaxExtentCm * 2.f, P.Size, OutError)) return false;
            if (!ReadColor(Obj, TEXT("tint"), P.Tint, P.Tint, OutError)) return false;
            double Glow = 0.0;
            if (Obj->TryGetNumberField(TEXT("glow"), Glow))
            {
                if (!FMath::IsFinite(Glow) || Glow < 0.0 || Glow > 15.0) { OutError = TEXT("Panel 'glow' must be in [0,15]."); return false; }
                P.Glow = static_cast<float>(Glow);
            }
            Obj->TryGetBoolField(TEXT("solid"), P.bSolid);
            OutMap.Panels.Add(P);
        }
    }

    // Optional boulders
    const TArray<TSharedPtr<FJsonValue>>* BoulderArr = nullptr;
    if (Root->TryGetArrayField(TEXT("boulders"), BoulderArr) && BoulderArr)
    {
        if (BoulderArr->Num() > MaxBoulders)
        {
            OutError = FString::Printf(TEXT("Field 'boulders' exceeds budget (%d max)."), MaxBoulders);
            return false;
        }
        for (const auto& Val : *BoulderArr)
        {
            const auto Obj = Val.IsValid() ? Val->AsObject() : nullptr;
            if (!Obj.IsValid()) { OutError = TEXT("Boulder entry must be an object."); return false; }
            FArenaCustomBoulder B;
            if (!ReadVec3(Obj, TEXT("at"), MaxExtentCm, B.At, OutError)) return false;
            if (!ReadPositiveSize(Obj, TEXT("size"), 2000.f, B.Size, OutError)) return false;
            if (!ReadColor(Obj, TEXT("tint"), B.Tint, B.Tint, OutError)) return false;
            double Yaw = 0.0;
            Obj->TryGetNumberField(TEXT("yaw"), Yaw);
            B.Rotation = FRotator(0.f, static_cast<float>(Yaw), 0.f);
            OutMap.Boulders.Add(B);
        }
    }

    // Optional lights
    const TArray<TSharedPtr<FJsonValue>>* LightArr = nullptr;
    if (Root->TryGetArrayField(TEXT("lights"), LightArr) && LightArr)
    {
        if (LightArr->Num() > MaxLights)
        {
            OutError = FString::Printf(TEXT("Field 'lights' exceeds budget (%d max)."), MaxLights);
            return false;
        }
        for (const auto& Val : *LightArr)
        {
            const auto Obj = Val.IsValid() ? Val->AsObject() : nullptr;
            if (!Obj.IsValid()) { OutError = TEXT("Light entry must be an object."); return false; }
            FArenaCustomLight L;
            if (!ReadVec3(Obj, TEXT("at"), MaxExtentCm, L.At, OutError)) return false;
            if (!ReadColor(Obj, TEXT("color"), L.Color, L.Color, OutError)) return false;
            double Intensity = L.Intensity, Radius = L.Radius;
            if (Obj->TryGetNumberField(TEXT("intensity"), Intensity))
            {
                if (!FMath::IsFinite(Intensity) || Intensity < 0.0 || Intensity > 80000.0) { OutError = TEXT("Light 'intensity' out of [0,80000]."); return false; }
                L.Intensity = static_cast<float>(Intensity);
            }
            if (Obj->TryGetNumberField(TEXT("radius"), Radius))
            {
                if (!FMath::IsFinite(Radius) || Radius < 100.0 || Radius > 4000.0) { OutError = TEXT("Light 'radius' out of [100,4000]."); return false; }
                L.Radius = static_cast<float>(Radius);
            }
            Obj->TryGetBoolField(TEXT("castShadows"), L.bCastShadows);
            OutMap.Lights.Add(L);
        }
    }

    // Optional jump pads
    const TArray<TSharedPtr<FJsonValue>>* PadArr = nullptr;
    if (Root->TryGetArrayField(TEXT("jumpPads"), PadArr) && PadArr)
    {
        if (PadArr->Num() > MaxJumpPads)
        {
            OutError = FString::Printf(TEXT("Field 'jumpPads' exceeds budget (%d max)."), MaxJumpPads);
            return false;
        }
        for (const auto& Val : *PadArr)
        {
            const auto Obj = Val.IsValid() ? Val->AsObject() : nullptr;
            if (!Obj.IsValid()) { OutError = TEXT("JumpPad entry must be an object."); return false; }
            FVector At;
            if (!ReadVec3(Obj, TEXT("at"), MaxExtentCm, At, OutError)) return false;
            OutMap.JumpPads.Add(At);
        }
    }

    // Spawns (required: 2..16)
    const TArray<TSharedPtr<FJsonValue>>* SpawnArr = nullptr;
    if (!Root->TryGetArrayField(TEXT("spawns"), SpawnArr) || !SpawnArr || SpawnArr->Num() < 2 || SpawnArr->Num() > MaxSpawns)
    {
        OutError = FString::Printf(TEXT("Field 'spawns' must contain 2..%d spawn points."), MaxSpawns);
        return false;
    }
    for (const auto& Val : *SpawnArr)
    {
        const auto Obj = Val.IsValid() ? Val->AsObject() : nullptr;
        if (!Obj.IsValid()) { OutError = TEXT("Spawn entry must be an object."); return false; }
        FArenaCustomSpawn Sp;
        if (!ReadVec3(Obj, TEXT("at"), MaxExtentCm, Sp.At, OutError)) return false;
        double Team = -1.0;
        if (Obj->TryGetNumberField(TEXT("team"), Team))
        {
            const int32 T = static_cast<int32>(Team);
            if (T < -1 || T > 1) { OutError = TEXT("Spawn 'team' must be -1, 0, or 1."); return false; }
            Sp.Team = T;
        }
        OutMap.Spawns.Add(Sp);
    }

    // Optional CTF flags (0 or 2)
    const TArray<TSharedPtr<FJsonValue>>* FlagArr = nullptr;
    if (Root->TryGetArrayField(TEXT("flags"), FlagArr) && FlagArr && !FlagArr->IsEmpty())
    {
        if (FlagArr->Num() != 2)
        {
            OutError = TEXT("Field 'flags' must be omitted or contain exactly 2 flag bases (Red, Blue).");
            return false;
        }
        for (const auto& Val : *FlagArr)
        {
            const auto Obj = Val.IsValid() ? Val->AsObject() : nullptr;
            if (!Obj.IsValid()) { OutError = TEXT("Flag entry must be an object."); return false; }
            FVector At;
            if (!ReadVec3(Obj, TEXT("at"), MaxExtentCm, At, OutError)) return false;
            OutMap.Flags.Add(At);
        }
    }

    OutMap.PeerDigest = OutMap.ComputeCanonicalDigest();
    return true;
}

bool FArenaCustomMap::LoadFromFile(const FString& FilePath, FArenaCustomMap& OutMap, FString& OutError)
{
    FString Json;
    if (!FFileHelper::LoadFileToString(Json, *FilePath))
    {
        OutError = FString::Printf(TEXT("Unable to read custom map file '%s'."), *FilePath);
        return false;
    }
    return ParseAndValidate(Json, OutMap, OutError);
}

bool FArenaCustomMap::VerifyPeerDigest(const FString& HostDigest, const FString& ClientDigest, FString& OutError)
{
    if (HostDigest.IsEmpty() && ClientDigest.IsEmpty()) return true;
    if (HostDigest.Equals(ClientDigest, ESearchCase::IgnoreCase)) return true;
    OutError = FString::Printf(TEXT("Custom map digest mismatch (host=%s, client=%s)."),
        *HostDigest.Left(12), *ClientDigest.Left(12));
    return false;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FArenaCustomMapTest,
    "ModArena.Workshop.CustomMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FArenaCustomMapTest::RunTest(const FString&)
{
    const FString SamplePath = FPaths::ProjectDir() / TEXT("Mods/Examples/TwinTowers.custommap.json");
    FArenaCustomMap Map;
    FString Err;
    TestTrue(TEXT("Load sample TwinTowers.custommap.json"), FArenaCustomMap::LoadFromFile(SamplePath, Map, Err));
    TestTrue(TEXT("Sample map is valid"), Map.IsValidMap());
    TestEqual(TEXT("Digest length is 64"), Map.PeerDigest.Len(), 64);
    TestTrue(TEXT("Sample map has >= 4 jump pads"), Map.JumpPads.Num() >= 4);
    TestTrue(TEXT("Sample map has >= 8 spawns"), Map.Spawns.Num() >= 8);
    TestEqual(TEXT("Sample map has 2 CTF flag bases"), Map.Flags.Num(), 2);

    // Peer digest verification
    FString PeerErr;
    TestTrue(TEXT("Matching custom map digest accepted"),
        FArenaCustomMap::VerifyPeerDigest(Map.PeerDigest, Map.ComputeCanonicalDigest(), PeerErr));
    TestFalse(TEXT("Tampered custom map digest rejected"),
        FArenaCustomMap::VerifyPeerDigest(Map.PeerDigest, TEXT("0000000000000000"), PeerErr));

    // Reject malformed, unknown material, oversized light budget, insufficient spawns
    FArenaCustomMap Bad;
    TestFalse(TEXT("Reject malformed JSON"), FArenaCustomMap::ParseAndValidate(TEXT("{bad"), Bad, Err));
    TestFalse(TEXT("Reject unknown material"),
        FArenaCustomMap::ParseAndValidate(TEXT("{\"schemaVersion\":1,\"id\":\"m\",\"name\":\"m\",\"version\":\"1.0.0\",\"surfaces\":[{\"at\":[0,0,0],\"size\":[100,100,10],\"material\":\"lava\"}],\"spawns\":[{\"at\":[0,0,0]},{\"at\":[200,0,0]}]}"), Bad, Err));
    TestFalse(TEXT("Reject < 2 spawns"),
        FArenaCustomMap::ParseAndValidate(TEXT("{\"schemaVersion\":1,\"id\":\"m\",\"name\":\"m\",\"version\":\"1.0.0\",\"surfaces\":[{\"at\":[0,0,0],\"size\":[100,100,10],\"material\":\"concrete\"}],\"spawns\":[{\"at\":[0,0,0]}]}"), Bad, Err));
    TestFalse(TEXT("Reject out-of-bounds surface coordinate"),
        FArenaCustomMap::ParseAndValidate(TEXT("{\"schemaVersion\":1,\"id\":\"m\",\"name\":\"m\",\"version\":\"1.0.0\",\"surfaces\":[{\"at\":[99999,0,0],\"size\":[100,100,10],\"material\":\"concrete\"}],\"spawns\":[{\"at\":[0,0,0]},{\"at\":[200,0,0]}]}"), Bad, Err));

    // Clean unload back to stock
    Map.Reset();
    TestFalse(TEXT("Unloaded custom map resets cleanly"), Map.IsValidMap());
    return true;
}
#endif
