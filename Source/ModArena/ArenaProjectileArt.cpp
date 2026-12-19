#include "ArenaProjectileArt.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "Conversion/CircuitPlay.h"
#include "Core/ArenaGameState.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace ArenaProjectileArt
{
namespace
{
struct FMeshBuilder
{
    TArray<FVector> V;
    TArray<int32> T;
    TArray<FVector> N;
    TArray<FVector2D> UV;
    TArray<FLinearColor> C;

    void AddQuad(const FVector& A, const FVector& B, const FVector& D, const FVector& E, const FLinearColor& Color)
    {
        const FVector Normal = FVector::CrossProduct(B - A, D - A).GetSafeNormal();
        const int32 Base = V.Num();
        V.Add(A); V.Add(B); V.Add(D); V.Add(E);
        for (int32 I = 0; I < 4; ++I) { N.Add(Normal); C.Add(Color); }
        UV.Add({0,0}); UV.Add({1,0}); UV.Add({1,1}); UV.Add({0,1});
        T.Add(Base); T.Add(Base + 1); T.Add(Base + 2);
        T.Add(Base); T.Add(Base + 2); T.Add(Base + 3);
    }

    void AddBox(const FVector& Center, const FVector& Half, const FLinearColor& Color)
    {
        const FVector P[8] = {
            Center + FVector(-Half.X, -Half.Y, -Half.Z),
            Center + FVector( Half.X, -Half.Y, -Half.Z),
            Center + FVector( Half.X,  Half.Y, -Half.Z),
            Center + FVector(-Half.X,  Half.Y, -Half.Z),
            Center + FVector(-Half.X, -Half.Y,  Half.Z),
            Center + FVector( Half.X, -Half.Y,  Half.Z),
            Center + FVector( Half.X,  Half.Y,  Half.Z),
            Center + FVector(-Half.X,  Half.Y,  Half.Z),
        };
        AddQuad(P[4], P[5], P[6], P[7], Color); // +Z
        AddQuad(P[3], P[2], P[1], P[0], Color); // -Z
        AddQuad(P[1], P[2], P[6], P[5], Color); // +X
        AddQuad(P[3], P[0], P[4], P[7], Color); // -X
        AddQuad(P[2], P[3], P[7], P[6], Color); // +Y
        AddQuad(P[0], P[1], P[5], P[4], Color); // -Y
    }

    // Builds a cylinder or frustum along +X from X0 (radius R0) to X1 (radius R1).
    void AddFrustumX(float X0, float X1, float R0, float R1, int32 Sides, const FLinearColor& Color)
    {
        for (int32 I = 0; I < Sides; ++I)
        {
            const float A0 = (2.f * PI * I) / Sides;
            const float A1 = (2.f * PI * ((I + 1) % Sides)) / Sides;
            const FVector D0(0.f, FMath::Cos(A0), FMath::Sin(A0));
            const FVector D1(0.f, FMath::Cos(A1), FMath::Sin(A1));
            const FVector P0 = FVector(X0, 0.f, 0.f) + D0 * R0;
            const FVector P1 = FVector(X1, 0.f, 0.f) + D0 * R1;
            const FVector P2 = FVector(X1, 0.f, 0.f) + D1 * R1;
            const FVector P3 = FVector(X0, 0.f, 0.f) + D1 * R0;
            AddQuad(P0, P1, P2, P3, Color);
        }
    }

    void ApplyTo(UProceduralMeshComponent* Comp, int32 Section) const
    {
        TArray<FProcMeshTangent> Tangents;
        Comp->CreateMeshSection_LinearColor(Section, V, T, N, UV, C, Tangents, false);
    }
};

static UMaterialInstanceDynamic* MakeMat(AArenaState* State, UObject* Outer, const FLinearColor& Tint, float Metal, float Rough, float Glow)
{
    if (!State || !State->Alloy) return nullptr;
    auto* Mat = UMaterialInstanceDynamic::Create(State->Alloy, Outer);
    if (!Mat) return nullptr;
    Mat->SetVectorParameterValue(TEXT("Tint"), Tint);
    Mat->SetScalarParameterValue(TEXT("Metal"), Metal);
    Mat->SetScalarParameterValue(TEXT("Rough"), Rough);
    Mat->SetScalarParameterValue(TEXT("Glow"), Glow);
    return Mat;
}

static UProceduralMeshComponent* FindChassis(UStaticMeshComponent* Core)
{
    if (!Core) return nullptr;
    TArray<USceneComponent*> Kids;
    Core->GetChildrenComponents(false, Kids);
    for (USceneComponent* Kid : Kids)
    {
        if (auto* PMC = Cast<UProceduralMeshComponent>(Kid); PMC && PMC->ComponentHasTag(TEXT("ArenaProjectileChassis")))
        {
            return PMC;
        }
    }
    return nullptr;
}
} // namespace

EArchetype Classify(uint8 Kind, bool bCircuit)
{
    if (bCircuit)
    {
        switch (Kind)
        {
        case CircuitPlay::Wisp:  return EArchetype::Rocket;
        case CircuitPlay::Vault: return EArchetype::Grenade;
        case CircuitPlay::Loop:  return EArchetype::Disc;
        case CircuitPlay::Nexus:
        case CircuitPlay::Crown: return EArchetype::Plasma;
        default:                 return EArchetype::Bolt;
        }
    }
    switch (Kind)
    {
    case 5:  return EArchetype::Rocket;  // Vortex (Rocket Launcher)
    case 4:  return EArchetype::Grenade; // Comet (Grenade Launcher)
    case 8:  return EArchetype::Plasma;  // Eclipse (Plasma Cannon)
    default: return EArchetype::Bolt;
    }
}

void Dress(UStaticMeshComponent* Core, AArenaState* State, uint8 Kind, bool bCircuit, bool bField)
{
    if (!Core || !State || State->GetNetMode() == NM_DedicatedServer) return;
    if (FindChassis(Core)) return;

    const EArchetype Arch = Classify(Kind, bCircuit);
    const FLinearColor Accent = (bCircuit && Kind < ArenaCatalog::Size)
        ? ArenaCatalog::Circuit[Kind].Tint
        : (Kind < ArenaCatalog::Size ? ArenaCatalog::Base[Kind].Tint : FLinearColor(1.f, .42f, .08f));

    auto* Chassis = NewObject<UProceduralMeshComponent>(Core->GetOwner() ? Core->GetOwner() : static_cast<AActor*>(State));
    Chassis->ComponentTags.Add(TEXT("ArenaProjectileChassis"));
    Chassis->SetMobility(EComponentMobility::Movable);
    Chassis->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Chassis->SetGenerateOverlapEvents(false);
    Chassis->SetCanEverAffectNavigation(false);
    Chassis->SetCastShadow(false);
    Chassis->SetUsingAbsoluteScale(true);
    Chassis->SetupAttachment(Core);

    FMeshBuilder MetalPart, GlowPart;
    const FLinearColor Gunmetal(.11f, .13f, .16f);
    const FLinearColor DarkSteel(.05f, .06f, .08f);
    const FLinearColor ThrusterAmber(1.f, .48f, .08f);

    switch (Arch)
    {
    case EArchetype::Rocket:
        // Tapered warhead nose (+X forward), cylindrical missile body, nozzle collar, and 4 swept stabilizer fins.
        MetalPart.AddFrustumX(12.f, 29.f, 5.2f, 0.6f, 10, Gunmetal);   // Nose cone
        MetalPart.AddFrustumX(-14.f, 12.f, 5.0f, 5.2f, 10, DarkSteel); // Main fuselage
        MetalPart.AddFrustumX(-19.f, -14.f, 6.0f, 4.4f, 10, Gunmetal); // Exhaust bell
        // 4 swept fins at tail
        MetalPart.AddBox(FVector(-12.f, 0.f,  8.5f), FVector(6.5f, 0.7f, 4.5f), DarkSteel);
        MetalPart.AddBox(FVector(-12.f, 0.f, -8.5f), FVector(6.5f, 0.7f, 4.5f), DarkSteel);
        MetalPart.AddBox(FVector(-12.f,  8.5f, 0.f), FVector(6.5f, 4.5f, 0.7f), DarkSteel);
        MetalPart.AddBox(FVector(-12.f, -8.5f, 0.f), FVector(6.5f, 4.5f, 0.7f), DarkSteel);
        // Glowing hazard stripe & bright exhaust plume cone
        GlowPart.AddFrustumX(4.f, 10.f, 5.45f, 5.45f, 10, Accent);
        GlowPart.AddFrustumX(-34.f, -17.f, 0.8f, 4.8f, 8, ThrusterAmber);
        Core->SetWorldScale3D(FVector(0.13f));
        break;

    case EArchetype::Grenade:
        // Compact ribbed launcher canister with glowing band.
        MetalPart.AddFrustumX(-9.f, 9.f, 6.2f, 6.2f, 8, Gunmetal);
        MetalPart.AddFrustumX(9.f, 12.f, 5.4f, 3.0f, 8, DarkSteel);
        MetalPart.AddFrustumX(-12.f, -9.f, 3.0f, 5.4f, 8, DarkSteel);
        GlowPart.AddFrustumX(-2.5f, 2.5f, 6.6f, 6.6f, 8, Accent);
        Core->SetWorldScale3D(FVector(0.12f));
        break;

    case EArchetype::Disc:
        // Razor spinning disc.
        MetalPart.AddBox(FVector(0.f, 0.f, 0.f), FVector(10.f, 10.f, 1.0f), Gunmetal);
        GlowPart.AddBox(FVector(0.f, 0.f, 0.f), FVector(12.5f, 12.5f, 0.45f), Accent);
        Core->SetWorldScale3D(FVector(0.10f));
        break;

    case EArchetype::Plasma:
        // Twin orthogonal containment rings around the bright plasma sphere.
        GlowPart.AddBox(FVector(0.f, 0.f, 14.f), FVector(12.f, 1.4f, 1.4f), Accent);
        GlowPart.AddBox(FVector(0.f, 0.f, -14.f), FVector(12.f, 1.4f, 1.4f), Accent);
        GlowPart.AddBox(FVector(0.f, 14.f, 0.f), FVector(12.f, 1.4f, 1.4f), Accent);
        GlowPart.AddBox(FVector(0.f, -14.f, 0.f), FVector(12.f, 1.4f, 1.4f), Accent);
        Core->SetWorldScale3D(FVector(bField ? 0.65f : 0.28f));
        break;

    default:
        // Sleek elongated energy bolt.
        GlowPart.AddFrustumX(-14.f, 14.f, 1.2f, 3.2f, 6, Accent);
        Core->SetWorldScale3D(FVector(0.12f));
        break;
    }

    int32 Sec = 0;
    if (!MetalPart.V.IsEmpty())
    {
        MetalPart.ApplyTo(Chassis, Sec);
        if (auto* Mat = MakeMat(State, Chassis, Gunmetal, 0.85f, 0.34f, 0.0f)) Chassis->SetMaterial(Sec, Mat);
        ++Sec;
    }
    if (!GlowPart.V.IsEmpty())
    {
        GlowPart.ApplyTo(Chassis, Sec);
        const FLinearColor GlowColor = (Arch == EArchetype::Rocket) ? ThrusterAmber : Accent;
        if (auto* Mat = MakeMat(State, Chassis, GlowColor, 0.1f, 0.18f, Arch == EArchetype::Rocket ? 9.5f : 7.5f))
        {
            Chassis->SetMaterial(Sec, Mat);
        }
    }
    Chassis->RegisterComponent();

    // Dynamic flight illumination for rockets, grenades, and plasma bolts (no shadows = negligible GPU cost).
    if (Arch == EArchetype::Rocket || Arch == EArchetype::Grenade || Arch == EArchetype::Plasma)
    {
        auto* Light = NewObject<UPointLightComponent>(Core->GetOwner() ? Core->GetOwner() : static_cast<AActor*>(State));
        Light->ComponentTags.Add(TEXT("ArenaProjectileLight"));
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetIntensity(Arch == EArchetype::Rocket ? 16.f : Arch == EArchetype::Plasma ? 20.f : 9.f);
        Light->SetAttenuationRadius(Arch == EArchetype::Plasma ? 520.f : 420.f);
        Light->SetLightColor((Arch == EArchetype::Rocket ? ThrusterAmber : Accent).ToFColor(true));
        Light->SetupAttachment(Core);
        Light->RegisterComponent();
    }
}

void Update(UStaticMeshComponent* Core, AArenaState* State, const FVector& At, const FVector& Velocity,
            uint8 Kind, bool bCircuit, bool bField, float& TrailTimer, float Dt)
{
    if (!Core || !State || State->GetNetMode() == NM_DedicatedServer) return;
    if (!FindChassis(Core)) Dress(Core, State, Kind, bCircuit, bField);

    const EArchetype Arch = Classify(Kind, bCircuit);
    FRotator Rot = Core->GetComponentRotation();
    const double Now = State->GetWorld() ? State->GetWorld()->GetTimeSeconds() : 0.0;
    if (bField || Arch == EArchetype::Plasma)
    {
        Rot = FRotator(float(FMath::Fmod(Now * 190.0, 360.0)), float(FMath::Fmod(Now * 270.0, 360.0)), 0.f);
    }
    else if (Arch == EArchetype::Grenade)
    {
        Rot = FRotator(float(FMath::Fmod(Now * 420.0, 360.0)), float(FMath::Fmod(Now * 260.0, 360.0)), float(FMath::Fmod(Now * 310.0, 360.0)));
    }
    else if (Arch == EArchetype::Disc)
    {
        const FRotator DirRot = Velocity.IsNearlyZero() ? Rot : Velocity.Rotation();
        Rot = FRotator(DirRot.Pitch, float(FMath::Fmod(Now * 1080.0, 360.0)), DirRot.Roll);
    }
    else if (!Velocity.IsNearlyZero())
    {
        Rot = Velocity.Rotation();
    }
    Core->SetWorldLocationAndRotation(At, Rot);

    // Emit crisp Niagara smoke/ember contrail behind rockets & grenades in flight.
    if (!bField && (Arch == EArchetype::Rocket || Arch == EArchetype::Grenade))
    {
        TrailTimer -= Dt;
        if (TrailTimer <= 0.f)
        {
            TrailTimer = (Arch == EArchetype::Rocket) ? 0.028f : 0.055f;
            if (auto* Pool = State->FindComponentByClass<UArenaGearPool>())
            {
                const FVector Dir = Velocity.IsNearlyZero() ? FVector::ForwardVector : Velocity.GetSafeNormal();
                const FVector ExhaustAt = At - Dir * (Arch == EArchetype::Rocket ? 24.0 : 8.0);
                const FLinearColor TrailTint = (Arch == EArchetype::Rocket)
                    ? FLinearColor(1.f, 0.56f, 0.16f)
                    : FLinearColor(1.f, 0.22f, 0.28f);
                Pool->EmitProjectileTrail(ExhaustAt, -Dir, TrailTint, Arch == EArchetype::Rocket ? 0.95f : 0.55f);
            }
        }
    }
}

void Retire(UStaticMeshComponent* Core)
{
    if (!Core) return;
    TArray<USceneComponent*> Kids;
    Core->GetChildrenComponents(true, Kids);
    for (USceneComponent* Kid : Kids)
    {
        if (IsValid(Kid)) Kid->DestroyComponent();
    }
    Core->DestroyComponent();
}
} // namespace ArenaProjectileArt
