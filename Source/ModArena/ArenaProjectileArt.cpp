#include "ArenaProjectileArt.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "ArenaVFX.h"
#include "Conversion/CircuitPlay.h"
#include "Core/ArenaGameState.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#endif
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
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
        AddQuad(P[4], P[5], P[6], P[7], Color);
        AddQuad(P[3], P[2], P[1], P[0], Color);
        AddQuad(P[1], P[2], P[6], P[5], Color);
        AddQuad(P[3], P[0], P[4], P[7], Color);
        AddQuad(P[2], P[3], P[7], P[6], Color);
        AddQuad(P[0], P[1], P[5], P[4], Color);
    }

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

    // Ring (flat polygon hoop) in the XY or YZ plane for Shock Core / Ripper sawblade.
    void AddRing(float Radius, float TubeHalf, int32 Segs, int32 PlaneAxis, const FLinearColor& Color)
    {
        for (int32 I = 0; I < Segs; ++I)
        {
            const float A0 = (2.f * PI * I) / Segs;
            const float A1 = (2.f * PI * ((I + 1) % Segs)) / Segs;
            auto Pt = [&](float A, float R) -> FVector {
                const float C0 = FMath::Cos(A) * R, S0 = FMath::Sin(A) * R;
                if (PlaneAxis == 0) return FVector(0.f, C0, S0);
                if (PlaneAxis == 1) return FVector(C0, 0.f, S0);
                return FVector(C0, S0, 0.f);
            };
            const FVector Axis = PlaneAxis == 0 ? FVector::ForwardVector : PlaneAxis == 1 ? FVector::RightVector : FVector::UpVector;
            const FVector Out0 = Pt(A0, Radius + TubeHalf), Out1 = Pt(A1, Radius + TubeHalf);
            const FVector In0  = Pt(A0, Radius - TubeHalf), In1  = Pt(A1, Radius - TubeHalf);
            const FVector H = Axis * TubeHalf;
            AddQuad(In0 + H, Out0 + H, Out1 + H, In1 + H, Color);
            AddQuad(Out0 - H, In0 - H, In1 - H, Out1 - H, Color);
            AddQuad(Out0 - H, Out0 + H, Out1 + H, Out1 - H, Color);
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

static bool IsVortexRocket(uint8 Kind, bool Circuit, bool Relay)
{
    return !Circuit && !Relay && Kind < ArenaCatalog::BaseSize &&
        ArenaCatalog::Base[Kind].Form == ArenaCatalog::EForm::Vortex;
}

static float FlightCandela(EArchetype Arch)
{
    return Arch == EArchetype::Nail ? 1.f : Arch == EArchetype::Grenade ? 10.f : 26.f;
}

// One viewport sample covers both the visible projectile and any subframe puffs.
// The simulation and the presentation proxy keep their exact positions.
struct FLaunchFrame
{
    FVector Eye = FVector::ZeroVector;
    FVector Forward = FVector::ZeroVector;

    double FullDepth = 524.;

    double ScaleAt(const FVector& Point) const
    {
        if (Forward.IsZero()) return 1.;
        const double Depth = FVector::DotProduct(Point - Eye, Forward);
        // At 1750 cm/s the rocket has traveled 87.5 cm by 50 ms.
        // SmoothStep(t)/t <= 1.125 keeps the 12.4 cm jet under .032 of
        // the nearest depth even with its 50 cm tail pointing at the eye.
        return FMath::SmoothStep(24., FullDepth, Depth);
    }

    float SmokeAt(const FVector& Exhaust) const
    {
        // Puffs expand and persist in world space. Leave the first 110 cm
        // clear even if a long tick crosses that boundary in one update.
        if (Forward.IsZero()) return 1.f;
        return float(FMath::SmoothStep(110., 494., FVector::DotProduct(Exhaust - Eye, Forward)));
    }

    void Apply(UStaticMeshComponent* Core, UProceduralMeshComponent* Visual, const FVector& At, EArchetype Arch)
    {
        // The narrow 46 cm dart can open up sooner than a tumbling pipe.
        FullDepth = Arch == EArchetype::Nail ? 290. : Arch == EArchetype::Grenade ? 650. : 524.;
        if (auto* PC = Core->GetWorld()->GetFirstPlayerController(); PC && PC->IsLocalController())
        {
            FRotator Facing;
            PC->GetPlayerViewPoint(Eye, Facing);
            Forward = Facing.Vector();
        }
        const double Scale = ScaleAt(At);
        const FVector Size(FMath::Max(.001, Scale));
        // The static shell and absolute-scale accents are independent.
        // In the procedural fallback leave the tiny sphere proxy hidden.
        if (!Visual->ComponentHasTag(TEXT("ArenaLaunchProxy")))
        {
            Core->SetWorldScale3D(Size);
            Core->SetVisibility(Scale > 0.);
        }
        Visual->SetWorldScale3D(Size);
        Visual->SetVisibility(Scale > 0.);
        for (USceneComponent* Child : Core->GetAttachChildren())
            if (auto* Light = Cast<UPointLightComponent>(Child); Light && Light->ComponentHasTag(TEXT("ArenaProjectileLight")))
                Light->SetIntensity(float(FlightCandela(Arch) * Scale * Scale));
    }
};

static bool IsEclipseBolt(uint8 Kind, bool Circuit, bool Relay)
{
    return !Circuit && !Relay && Kind < ArenaCatalog::BaseSize &&
        ArenaCatalog::Base[Kind].Form == ArenaCatalog::EForm::Eclipse;
}

// Only shrink the visible shell. The core is still at the simulated position
// for client-side contact, impact traces, replication and the next update.
static void FrameEclipseBolt(UStaticMeshComponent* Core, UProceduralMeshComponent* Visual,
                             const FVector& At)
{
    float Scale = 1.f;
    if (auto* PC = Core->GetWorld()->GetFirstPlayerController(); PC && PC->IsLocalController())
    {
        FVector Eye;
        FRotator Facing;
        PC->GetPlayerViewPoint(Eye, Facing);
        // A 22 cm vane span projects to about 37 px at 720p, 90 deg.
        // Leave clear space at the eye, then grow continuously into full size.
        const double Depth = FVector::DotProduct(At - Eye, Facing.Vector());
        Scale = float(FMath::Clamp((Depth - 18.) / 400., 0., 1.));
    }
    Visual->SetVisibility(Scale > 0.f);
    Visual->SetWorldScale3D(FVector(FMath::Max(.001f, Scale)));
    for (USceneComponent* Child : Core->GetAttachChildren())
    {
        auto* Light = Cast<UPointLightComponent>(Child);
        if (Light && Light->ComponentHasTag(TEXT("ArenaProjectileLight")))
            Light->SetIntensity(4.f * Scale * Scale);
    }
}
} // namespace

EArchetype Classify(uint8 Kind, bool bCircuit, bool bAlt, bool bShard, bool bRelay)
{
    if (bRelay)
    {
        switch (Kind)
        {
        case 3:  return EArchetype::Rocket;  // Q3F Anchor (Soldier Rocket)
        case 6:  return EArchetype::Rocket;  // Q3F Pyro Incendiary Rocket
        case 1:  return EArchetype::Grenade; // Q3F Bastion (Demoman Pipebomb)
        default: return EArchetype::Nail;    // Q3F Swift (Scout Nail) / Mender (Medic Syringe)
        }
    }
    if (bCircuit)
    {
        switch (Kind)
        {
        case CircuitPlay::Wisp:         return bAlt ? EArchetype::Grenade : EArchetype::Rocket;
        case CircuitPlay::Vault:        return EArchetype::BioGlob;
        case CircuitPlay::Loop:         return EArchetype::RipperBlade;
        case CircuitPlay::Chorus:       return EArchetype::PlasmaBolt;
        case CircuitPlay::Nexus:        return EArchetype::ShockCore;
        case CircuitPlay::Bloom:        return (bAlt && !bShard) ? EArchetype::FlakShell : EArchetype::FlakShard;
        case CircuitPlay::Crown:        return EArchetype::RedeemerNuke;
        case CircuitPlay::Translocator: return EArchetype::TranslocatorDisc;
        default:                        return EArchetype::PlasmaBolt;
        }
    }
    switch (Kind)
    {
    case 5:  return EArchetype::Rocket;     // Q3 Vortex (Rocket Launcher)
    case 4:  return EArchetype::Grenade;    // Q3 Comet (Grenade Launcher)
    case 8:  return EArchetype::PlasmaBolt; // Q3 Eclipse (Plasma Gun)
    case 9:  return EArchetype::PlasmaBolt; // Q3 BFG10K (Emerald Plasma Super-Weapon)
    default: return EArchetype::PlasmaBolt;
    }
}

void Dress(UStaticMeshComponent* Core, AArenaState* State, uint8 Kind, bool bCircuit, bool bField,
           bool bAlt, bool bShard, bool bRelay)
{
    if (!Core || !State || State->GetNetMode() == NM_DedicatedServer) return;
    if (FindChassis(Core)) return;

    const EArchetype Arch = Classify(Kind, bCircuit, bAlt, bShard, bRelay);
    const bool Eclipse = IsEclipseBolt(Kind, bCircuit, bRelay);
    auto* Chassis = NewObject<UProceduralMeshComponent>(Core->GetOwner() ? Core->GetOwner() : static_cast<AActor*>(State));
    Chassis->ComponentTags.Add(TEXT("ArenaProjectileChassis"));
    Chassis->SetMobility(EComponentMobility::Movable);
    Chassis->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Chassis->SetGenerateOverlapEvents(false);
    Chassis->SetCanEverAffectNavigation(false);
    Chassis->SetCastShadow(false);
    Chassis->SetUsingAbsoluteScale(true);
    Chassis->SetupAttachment(Core);
    // Dress can run at the eye, one render before the velocity is known.
    const bool Guarded = bRelay || IsVortexRocket(Kind, bCircuit, bRelay) ||
        (!bCircuit && !bField && Arch == EArchetype::Grenade);
    if (Eclipse || Guarded) Chassis->SetVisibility(false);
    if (Guarded) Core->SetVisibility(false);

    FMeshBuilder MetalPart, GlowPart, InnerHotPart;
    const FLinearColor Gunmetal(.14f, .16f, .19f);
    const FLinearColor DarkSteel(.06f, .07f, .09f);
    const FLinearColor SilverSteel(.62f, .68f, .74f);
    const FLinearColor OliveMetal(.18f, .24f, .14f);
    const FLinearColor ThrusterAmber(1.f, .44f, .06f);
    const FLinearColor WhiteHot(1.f, .96f, .86f);
    FLinearColor GlowTint = ThrusterAmber;
    FLinearColor HotTint = WhiteHot;
    float GlowPower = 10.f;
    float MetalValue = 0.85f;
    float LightCandela = 0.f;
    float LightRadius = 450.f;
    FLinearColor LightColor = ThrusterAmber;

    auto LoadAuthoredProj = [](const TCHAR* Path) -> UStaticMesh*
    {
        return FPackageName::DoesPackageExist(Path) ? LoadObject<UStaticMesh>(nullptr, Path) : nullptr;
    };
    bool bUsingAuthoredMesh = false;
    UStaticMesh* DiscAsset = nullptr;

    switch (Arch)
    {
    case EArchetype::Rocket:
        if (UStaticMesh* Authored = LoadAuthoredProj(TEXT("/Game/Projectiles/SM_Proj_Rocket")))
        {
            Core->EmptyOverrideMaterials();
            Core->SetStaticMesh(Authored);
            Core->SetWorldScale3D(FVector(1.0f));
            bUsingAuthoredMesh = true;
            // Blazing dual-layer jet thruster exhaust flame behind the PBR rocket nozzle!
            GlowPart.AddFrustumX(-50.f, -26.f, 1.2f, 6.2f, 10, ThrusterAmber);
            InnerHotPart.AddFrustumX(-40.f, -26.f, 0.7f, 3.4f, 8, WhiteHot);
        }
        else
        {
            MetalPart.AddFrustumX(15.f, 36.f, 6.4f, 0.8f, 12, Gunmetal);
            MetalPart.AddFrustumX(-18.f, 15.f, 6.0f, 6.4f, 12, DarkSteel);
            MetalPart.AddFrustumX(-24.f, -18.f, 7.2f, 5.2f, 12, Gunmetal);
            MetalPart.AddBox(FVector(-15.f, 0.f,  10.5f), FVector(8.5f, 0.9f, 5.8f), DarkSteel);
            MetalPart.AddBox(FVector(-15.f, 0.f, -10.5f), FVector(8.5f, 0.9f, 5.8f), DarkSteel);
            MetalPart.AddBox(FVector(-15.f,  10.5f, 0.f), FVector(8.5f, 5.8f, 0.9f), DarkSteel);
            MetalPart.AddBox(FVector(-15.f, -10.5f, 0.f), FVector(8.5f, 5.8f, 0.9f), DarkSteel);
            GlowPart.AddFrustumX(5.f, 11.f, 6.6f, 6.6f, 12, FLinearColor(1.f, .14f, .04f));
            GlowPart.AddFrustumX(-48.f, -22.f, 1.0f, 5.8f, 10, ThrusterAmber);
            InnerHotPart.AddFrustumX(-38.f, -22.f, 0.6f, 3.2f, 8, WhiteHot);
            Core->SetWorldScale3D(FVector(0.001f));
        }
        GlowTint = ThrusterAmber;
        GlowPower = 7.5f;
        LightCandela = FlightCandela(Arch); LightRadius = 500.f; LightColor = ThrusterAmber;
        break;

    case EArchetype::RedeemerNuke:
        if (UStaticMesh* Authored = LoadAuthoredProj(TEXT("/Game/Projectiles/SM_Proj_Redeemer")))
        {
            Core->EmptyOverrideMaterials();
            Core->SetStaticMesh(Authored);
            Core->SetWorldScale3D(FVector(1.0f));
            bUsingAuthoredMesh = true;
            GlowPart.AddFrustumX(-98.f, -54.f, 2.0f, 12.0f, 12, FLinearColor(.20f, .76f, 1.f));
            InnerHotPart.AddFrustumX(-80.f, -54.f, 1.2f, 6.5f, 10, WhiteHot);
        }
        else
        {
            MetalPart.AddFrustumX(26.f, 66.f, 13.f, 1.4f, 14, SilverSteel);
            MetalPart.AddFrustumX(-34.f, 26.f, 12.5f, 13.f, 14, Gunmetal);
            MetalPart.AddFrustumX(-44.f, -34.f, 14.5f, 10.5f, 14, DarkSteel);
            MetalPart.AddBox(FVector(-24.f, 0.f,  21.f), FVector(18.f, 1.5f, 12.f), DarkSteel);
            MetalPart.AddBox(FVector(-24.f, 0.f, -21.f), FVector(18.f, 1.5f, 12.f), DarkSteel);
            MetalPart.AddBox(FVector(-24.f,  21.f, 0.f), FVector(18.f, 12.f, 1.5f), DarkSteel);
            MetalPart.AddBox(FVector(-24.f, -21.f, 0.f), FVector(18.f, 12.f, 1.5f), DarkSteel);
            GlowPart.AddFrustumX(10.f, 19.f, 13.4f, 13.4f, 14, FLinearColor(1.f, .18f, .04f));
            GlowPart.AddFrustumX(-84.f, -40.f, 1.5f, 11.5f, 12, FLinearColor(.20f, .76f, 1.f));
            InnerHotPart.AddFrustumX(-66.f, -40.f, 1.0f, 6.2f, 10, WhiteHot);
            Core->SetWorldScale3D(FVector(0.001f));
        }
        GlowTint = FLinearColor(.22f, .78f, 1.f);
        GlowPower = 8.5f;
        LightCandela = 42.f; LightRadius = 720.f; LightColor = FLinearColor(1.f, .72f, .28f);
        break;

    case EArchetype::Grenade:
        GlowTint = bRelay ? FLinearColor(1.f, .64f, .04f) : FLinearColor(1.f, .10f, .06f);
        HotTint  = GlowTint;
        if (UStaticMesh* Authored = LoadAuthoredProj(TEXT("/Game/Projectiles/SM_Proj_Grenade")))
        {
            Core->EmptyOverrideMaterials();
            Core->SetStaticMesh(Authored);
            Core->SetWorldScale3D(FVector(1.0f));
            bUsingAuthoredMesh = true;
            // Pulsing glowing fuse LED cap on top of the PBR pineapple canister!
            InnerHotPart.AddBox(FVector(0.f, 0.f, 14.5f), FVector(2.2f, 2.2f, 1.6f), GlowTint);
        }
        else
        {
            MetalPart.AddFrustumX(-11.f, 11.f, 8.2f, 8.2f, 10, OliveMetal);
            MetalPart.AddFrustumX(11.f, 16.f, 6.6f, 3.6f, 10, DarkSteel);
            MetalPart.AddFrustumX(-16.f, -11.f, 3.6f, 6.6f, 10, DarkSteel);
            MetalPart.AddFrustumX(-7.f, -4.5f, 9.0f, 9.0f, 10, DarkSteel);
            MetalPart.AddFrustumX(4.5f, 7.f, 9.0f, 9.0f, 10, DarkSteel);
            GlowPart.AddFrustumX(-1.4f, 1.4f, 8.8f, 8.8f, 10, GlowTint);
            InnerHotPart.AddBox(FVector(16.8f, 0.f, 0.f), FVector(2.0f, 2.0f, 2.0f), GlowTint);
            Core->SetWorldScale3D(FVector(0.001f));
        }
        GlowPower = 4.5f;
        LightCandela = FlightCandela(Arch); LightRadius = 280.f; LightColor = GlowTint;
        break;

    case EArchetype::PlasmaBolt:
        // Q3 electric-cyan / UT99 Pulse emerald-green layered plasma bolt with white-hot core & fins.
        GlowTint = bCircuit ? FLinearColor(.05f, .96f, .26f) : FLinearColor(.04f, .68f, 1.f);
        HotTint  = bCircuit ? FLinearColor(.72f, 1.f, .80f) : FLinearColor(.74f, .94f, 1.f);
        GlowPart.AddFrustumX(-22.f, 20.f, 2.2f, 6.8f, 10, GlowTint);
        GlowPart.AddFrustumX(20.f, 28.f, 6.8f, 1.2f, 10, GlowTint);
        // Swept vanes rotate around the bore without changing the trajectory.
        for (int32 I = 0; I < 4; ++I)
        {
            const double Angle = I * UE_HALF_PI;
            const FVector Out(0, FMath::Cos(Angle), FMath::Sin(Angle));
            const FVector Side = FVector::UnitX() ^ Out;
            GlowPart.AddQuad(FVector(-20,0,0) + Out * 2., FVector(-15,0,0) + Out * 11. - Side * 2.,
                             FVector(6,0,0) + Out * 8., FVector(17,0,0) + Out * 5., GlowTint);
        }
        InnerHotPart.AddFrustumX(-18.f, 16.f, .5f, 3.8f, 12, HotTint);
        InnerHotPart.AddFrustumX(16.f, 26.f, 3.8f, .1f, 12, HotTint);
        GlowPower = 7.5f;
        LightCandela = 22.f; LightRadius = 420.f; LightColor = GlowTint;
        Core->SetWorldScale3D(FVector(0.001f));
        break;

    case EArchetype::BioGlob:
        // UT99 GES Bio-Rifle pulsing toxic neon-lime multi-lobe sludge glob (larger on Alt Mega-Glob!).
        {
            const float GScale = bAlt ? 1.60f : 1.0f;
            GlowTint = FLinearColor(.16f, .92f, .02f);
            HotTint  = FLinearColor(.52f, 1.f, .18f);
            GlowPart.AddFrustumX(-9.f * GScale, 9.f * GScale, 8.5f * GScale, 7.5f * GScale, 10, GlowTint);
            GlowPart.AddBox(FVector(5.f, 5.f, 3.f) * GScale, FVector(5.f, 5.f, 4.5f) * GScale, GlowTint);
            GlowPart.AddBox(FVector(-4.f, -5.f, 4.f) * GScale, FVector(4.5f, 4.5f, 4.f) * GScale, GlowTint);
            GlowPart.AddBox(FVector(2.f, -4.f, -5.f) * GScale, FVector(4.5f, 4.f, 4.5f) * GScale, GlowTint);
            InnerHotPart.AddBox(FVector::ZeroVector, FVector(4.8f, 4.8f, 4.8f) * GScale, HotTint);
            GlowPower = 4.6f;
            LightCandela = bAlt ? 24.f : 14.f; LightRadius = bAlt ? 440.f : 320.f; LightColor = GlowTint;
            Core->SetWorldScale3D(FVector(0.001f));
        }
        break;

    case EArchetype::RipperBlade:
        GlowTint = bAlt ? FLinearColor(1.f, .36f, .04f) : FLinearColor(1.f, .08f, .20f);
        if (UStaticMesh* Authored = LoadAuthoredProj(TEXT("/Game/Projectiles/SM_Proj_Ripper")))
        {
            Core->EmptyOverrideMaterials();
            Core->SetStaticMesh(Authored);
            Core->SetWorldScale3D(FVector(1.0f));
            bUsingAuthoredMesh = true;
            GlowPart.AddRing(17.5f, 0.9f, 16, 2, GlowTint);
        }
        else
        {
            MetalPart.AddRing(9.5f, 4.8f, 12, 2, SilverSteel);
            GlowPart.AddRing(15.5f, 1.6f, 16, 2, GlowTint);
            for (int32 TIdx = 0; TIdx < 8; ++TIdx)
            {
                const float Ang = (2.f * PI * TIdx) / 8.f;
                const FVector ToothPos(FMath::Cos(Ang) * 18.0f, FMath::Sin(Ang) * 18.0f, 0.f);
                MetalPart.AddBox(ToothPos, FVector(3.4f, 2.4f, 1.0f), SilverSteel);
            }
            InnerHotPart.AddRing(4.5f, 1.0f, 10, 2, GlowTint);
            Core->SetWorldScale3D(FVector(0.001f));
        }
        GlowPower = 6.5f;
        LightCandela = 15.f; LightRadius = 320.f; LightColor = GlowTint;
        break;

    case EArchetype::FlakShard:
        // Blazing UT99 incandescent molten shrapnel: exposed white-gold core + jagged fiery amber fins + velocity tail!
        GlowTint = FLinearColor(1.f, .46f, .05f);
        HotTint  = FLinearColor(1.f, .96f, .72f);
        InnerHotPart.AddBox(FVector(1.5f, 0.f, 0.f), FVector(6.2f, 3.6f, 2.8f), HotTint);
        InnerHotPart.AddFrustumX(-5.f, 9.5f, 3.4f, 1.2f, 6, HotTint);
        GlowPart.AddFrustumX(-22.f, 7.f, 0.9f, 5.2f, 6, GlowTint);
        GlowPart.AddBox(FVector(-1.5f, 0.f, 2.8f), FVector(4.6f, 1.4f, 2.0f), GlowTint);
        GlowPart.AddBox(FVector(-1.5f, 0.f, -2.8f), FVector(4.6f, 1.4f, 2.0f), GlowTint);
        GlowPower = 20.f;
        LightCandela = 30.f; LightRadius = 380.f; LightColor = FLinearColor(1.f, .58f, .14f);
        Core->SetWorldScale3D(FVector(0.001f));
        break;

    case EArchetype::FlakShell:
        GlowTint = FLinearColor(1.f, .56f, .05f);
        HotTint  = FLinearColor(1.f, .94f, .64f);
        if (UStaticMesh* Authored = LoadAuthoredProj(TEXT("/Game/Projectiles/SM_Proj_FlakShell")))
        {
            Core->EmptyOverrideMaterials();
            Core->SetStaticMesh(Authored);
            Core->SetWorldScale3D(FVector(1.0f));
            bUsingAuthoredMesh = true;
            GlowPart.AddFrustumX(-5.f, 5.f, 9.1f, 9.1f, 10, GlowTint);
            GlowPart.AddFrustumX(-34.f, -15.f, 1.6f, 6.2f, 8, GlowTint);
            InnerHotPart.AddFrustumX(-26.f, -15.f, 1.0f, 3.8f, 8, HotTint);
        }
        else
        {
            MetalPart.AddFrustumX(-12.f, 10.f, 8.2f, 8.2f, 10, Gunmetal);
            MetalPart.AddFrustumX(10.f, 17.f, 8.0f, 3.2f, 10, DarkSteel);
            GlowPart.AddFrustumX(-4.f, 4.f, 9.0f, 9.0f, 10, GlowTint);
            GlowPart.AddFrustumX(-32.f, -11.f, 1.6f, 6.0f, 8, GlowTint);
            InnerHotPart.AddFrustumX(-24.f, -11.f, 1.0f, 3.6f, 8, HotTint);
            Core->SetWorldScale3D(FVector(0.001f));
        }
        GlowPower = 18.f;
        LightCandela = 34.f; LightRadius = 460.f; LightColor = FLinearColor(1.f, .56f, .12f);
        break;

    case EArchetype::TranslocatorDisc:
        // Reuse the moving disc from the held device. Its exported origin is
        // the grip, so recenter about the axle before rotating in world space.
        if (auto* Disc = LoadAuthoredProj(TEXT("/Game/Pickups/Armory/Actions/SM_Translocator158_Action")))
        {
            DiscAsset = Disc;
            Chassis->ComponentTags.Add(TEXT("ArenaBeaconPivot"));
            Core->SetWorldScale3D(FVector(.001f));
            LightCandela = 2.4f;
            LightRadius = 140.f;
            LightColor = FLinearColor(.035f,.88f,1.f);
            break;
        }
        // Procedural fallback if the authored disc isn't installed.
        GlowTint = FLinearColor(.12f, .86f, 1.f);
        HotTint  = FLinearColor(.78f, .96f, 1.f);
        MetalPart.AddFrustumX(-1.5f, 1.5f, 11.5f, 11.5f, 16, SilverSteel);
        MetalPart.AddBox(FVector(0.f, 0.f, 2.2f), FVector(5.5f, 5.5f, 1.6f), DarkSteel);
        GlowPart.AddRing(11.8f, 1.5f, 18, 2, GlowTint);
        InnerHotPart.AddRing(4.2f, 1.4f, 12, 2, HotTint);
        GlowPower = 12.f;
        LightCandela = 14.f; LightRadius = 240.f; LightColor = GlowTint;
        Core->SetWorldScale3D(FVector(0.001f));
        break;

    case EArchetype::ShockCore:
        // Iconic UT99 ASMD Shock Core: blazing white core + deep violet plasma aura + twin orthogonal rings!
        GlowTint = FLinearColor(.68f, .14f, 1.f);
        HotTint  = FLinearColor(.92f, .82f, 1.f);
        GlowPart.AddRing(24.f, 2.2f, 16, 0, GlowTint);
        GlowPart.AddRing(24.f, 2.2f, 16, 1, FLinearColor(.34f, .52f, 1.f));
        GlowPart.AddRing(18.f, 1.8f, 14, 2, GlowTint);
        InnerHotPart.AddFrustumX(-9.f, 9.f, 8.5f, 8.5f, 12, HotTint);
        GlowPower = 9.5f;
        LightCandela = 34.f; LightRadius = 560.f; LightColor = GlowTint;
        Core->SetWorldScale3D(FVector(0.18f));
        break;

    case EArchetype::Nail:
        // Q3F Scout metallic nail / Medic glowing emerald syringe spike.
        GlowTint = (Kind == 2) ? FLinearColor(.08f, .96f, .46f) : FLinearColor(.42f, .84f, 1.f);
        MetalPart.AddFrustumX(-12.f, 12.f, 2.4f, 2.4f, 6, SilverSteel);
        MetalPart.AddFrustumX(12.f, 22.f, 2.4f, 0.3f, 6, SilverSteel);
        GlowPart.AddFrustumX(-24.f, -10.f, 0.6f, 2.8f, 6, GlowTint);
        GlowPower = 2.6f;
        LightCandela = FlightCandela(Arch); LightRadius = 120.f; LightColor = GlowTint;
        Core->SetWorldScale3D(FVector(0.001f));
        break;
    }

    if (Guarded && !bUsingAuthoredMesh) Chassis->ComponentTags.Add(TEXT("ArenaLaunchProxy"));
    int32 Sec = 0;
    if (!MetalPart.V.IsEmpty())
    {
        MetalPart.ApplyTo(Chassis, Sec);
        const FLinearColor BaseMetal = (Arch == EArchetype::Grenade) ? OliveMetal
            : (Arch == EArchetype::RipperBlade || Arch == EArchetype::Nail || Arch == EArchetype::RedeemerNuke) ? SilverSteel
            : Gunmetal;
        if (auto* Mat = MakeMat(State, Chassis, BaseMetal, MetalValue, 0.30f, 0.0f)) Chassis->SetMaterial(Sec, Mat);
        ++Sec;
    }
    if (!GlowPart.V.IsEmpty())
    {
        GlowPart.ApplyTo(Chassis, Sec);
        UMaterialInstanceDynamic* Surface = nullptr;
        if (Arch == EArchetype::PlasmaBolt)
        {
            if (auto* Shell = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/VFX/M_PlasmaShell.M_PlasmaShell")))
            {
                Surface = UMaterialInstanceDynamic::Create(Shell, Chassis);
                Surface->SetVectorParameterValue(TEXT("Tint"), GlowTint);
                Surface->SetScalarParameterValue(TEXT("Glow"), 3.8f);
                Surface->SetScalarParameterValue(TEXT("OpacityScale"), .74f);
            }
        }
        if (!Surface) Surface = MakeMat(State, Chassis, GlowTint, 0.08f, 0.16f, GlowPower);
        if (Surface) Chassis->SetMaterial(Sec, Surface);
        ++Sec;
    }
    if (!InnerHotPart.V.IsEmpty())
    {
        InnerHotPart.ApplyTo(Chassis, Sec);
        if (auto* Mat = MakeMat(State, Chassis, HotTint, 0.0f, 0.10f, GlowPower * 1.45f)) Chassis->SetMaterial(Sec, Mat);
    }
    Chassis->RegisterComponent();
    if (DiscAsset)
    {
        auto* Beacon = NewObject<UStaticMeshComponent>(Chassis->GetOwner());
        Beacon->SetupAttachment(Chassis);
        Beacon->SetStaticMesh(DiscAsset);
        Beacon->ComponentTags.Add(TEXT("ArenaBeaconDisc"));
        Beacon->SetRelativeLocation(FVector(-20.,0.,-.5));
        Beacon->SetMobility(EComponentMobility::Movable);
        Beacon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Beacon->SetGenerateOverlapEvents(false);
        Beacon->SetCanEverAffectNavigation(false);
        Beacon->SetCastShadow(false);
        Beacon->RegisterComponent();
    }

    // Update the root sphere material tint ONLY when using the procedural sphere core (never overwrite authored PBR meshes!).
    if (!bUsingAuthoredMesh)
    {
        if (auto* RootMat = Cast<UMaterialInstanceDynamic>(Core->GetMaterial(0)))
        {
            RootMat->SetVectorParameterValue(TEXT("Tint"), (Arch == EArchetype::ShockCore || Arch == EArchetype::PlasmaBolt) ? HotTint : GlowTint);
            RootMat->SetScalarParameterValue(TEXT("Glow"), GlowPower * 1.3f);
        }
    }

    if (LightCandela > 0.f)
    {
        auto* Light = NewObject<UPointLightComponent>(Core->GetOwner() ? Core->GetOwner() : static_cast<AActor*>(State));
        Light->ComponentTags.Add(TEXT("ArenaProjectileLight"));
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetIntensity((Eclipse || Guarded) ? 0.f : LightCandela);
        Light->SetAttenuationRadius(Eclipse ? 165.f : LightRadius);
        Light->SetLightColor(LightColor.ToFColor(true));
        Light->SetupAttachment(Core);
        Light->RegisterComponent();
    }
}

void Update(UStaticMeshComponent* Core, AArenaState* State, const FVector& At, const FVector& Velocity,
            uint8 Kind, bool bCircuit, bool bField, float& TrailTimer, float Dt,
            bool bAlt, bool bShard, bool bRelay, FVector BeaconNormal)
{
    if (!Core || !State || State->GetNetMode() == NM_DedicatedServer) return;
    auto* Visual = FindChassis(Core);
    if (!Visual)
    {
        Dress(Core, State, Kind, bCircuit, bField, bAlt, bShard, bRelay);
        Visual = FindChassis(Core);
    }

    const EArchetype Arch = Classify(Kind, bCircuit, bAlt, bShard, bRelay);
    FRotator Rot = Core->GetComponentRotation();
    const double Now = State->GetWorld() ? State->GetWorld()->GetTimeSeconds() : 0.0;
    if (Arch == EArchetype::ShockCore)
    {
        Rot = FRotator(float(FMath::Fmod(Now * 220.0, 360.0)), float(FMath::Fmod(Now * 310.0, 360.0)), float(FMath::Fmod(Now * 140.0, 360.0)));
        const float Pulse = 0.25f + 0.05f * FMath::Sin(float(Now) * 14.f);
        Core->SetWorldScale3D(FVector(Pulse));
    }
    else if (Arch == EArchetype::BioGlob)
    {
        if (bField || Velocity.IsNearlyZero())
        {
            // Stuck bio-sludge mine pulses organically on surface!
            const float P = 1.0f + 0.14f * FMath::Sin(float(Now) * 10.f);
            if (auto* Chassis = FindChassis(Core))
            {
                Chassis->SetWorldScale3D(FVector(P, P, P * 0.62f));
            }
        }
        else
        {
            Rot = FRotator(float(FMath::Fmod(Now * 240.0, 360.0)), float(FMath::Fmod(Now * 190.0, 360.0)), 0.f);
        }
    }
    else if (Arch == EArchetype::Grenade)
    {
        Rot = FRotator(float(FMath::Fmod(Now * 440.0, 360.0)), float(FMath::Fmod(Now * 286.0, 360.0)), float(FMath::Fmod(Now * 352.0, 360.0)));
    }
    else if (Arch == EArchetype::FlakShard)
    {
        // Keep the blazing incandescent tail locked behind the flight vector with fast axial roll!
        const FRotator DirRot = Velocity.IsNearlyZero() ? Rot : Velocity.Rotation();
        Rot = FRotator(DirRot.Pitch, DirRot.Yaw, float(FMath::Fmod(Now * 720.0, 360.0)));
    }
    else if (Arch == EArchetype::TranslocatorDisc)
    {
        const FVector Normal = bField ? BeaconNormal.GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector) : FVector::UpVector;
        Rot = bField ? FRotationMatrix::MakeFromZ(Normal).Rotator()
                     : FRotator(0.f, float(FMath::Fmod(Now * 540.0, 360.0)), 0.f);
    }
    else if (Arch == EArchetype::RipperBlade)
    {
        const FRotator DirRot = Velocity.IsNearlyZero() ? Rot : Velocity.Rotation();
        Rot = FRotator(DirRot.Pitch, float(FMath::Fmod(Now * 1800.0, 360.0)), DirRot.Roll);
    }
    else if (!Velocity.IsNearlyZero())
    {
        Rot = Velocity.Rotation();
        if (Arch == EArchetype::PlasmaBolt) Rot.Roll = FMath::Fmod(Now * 570., 360.);
    }
    if (Arch == EArchetype::Grenade)
    {
        if (auto* Chassis = FindChassis(Core))
        {
            if (auto* Fuse = Cast<UMaterialInstanceDynamic>(Chassis->GetMaterial(Chassis->GetNumSections()-1)))
            {
                const float T = FMath::Square(.5f + .5f * FMath::Sin(float(Now) * 18.f));
                Fuse->SetScalarParameterValue(TEXT("Glow"), 2.f + 10.f * T);
                Fuse->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.f,.045f + .39f * T,.015f));
            }
        }
    }
    // Only remote proxies need presentation-space contact. Local simulation
    // already checks each collision-clamped fixed step, including ricochets.
    if(Dt>0.f && !bField && !State->ActiveFalls.IsEmpty() && State->GetNetMode()==NM_Client && !Velocity.IsNearlyZero()){
        const FVector Previous=Core->GetComponentLocation();
        if((At-Previous).SizeSquared()<=FMath::Square(1.5*Velocity.Size()*Dt+4.))
            State->TraceRemains(Previous,At,Core,bCircuit && Kind==CircuitPlay::Bloom?1.6f:1.35f);
    }
    Core->SetWorldLocationAndRotation(At, Rot);
    if (Arch == EArchetype::TranslocatorDisc && Visual)
    {
        // PlayCore leaves the proxy 2 cm off the surface. Seat the 1.457 cm
        // lower half of the disc with a small gap, without moving the proxy.
        const bool Authored = Visual->ComponentHasTag(TEXT("ArenaBeaconPivot"));
        Visual->SetRelativeRotation(Authored ? FRotator::ZeroRotator : FRotator(90,0,0));
        Visual->SetWorldLocation(bField ? At - Core->GetUpVector()*.5 : At);
    }
    if (Visual && IsEclipseBolt(Kind, bCircuit, bRelay))
        FrameEclipseBolt(Core, Visual, At);
    FLaunchFrame LaunchView;
    const bool Guarded = Visual && (bRelay || IsVortexRocket(Kind, bCircuit, bRelay) ||
        (!bCircuit && !bField && Arch == EArchetype::Grenade));
    if (Guarded) LaunchView.Apply(Core, Visual, At, Arch);

    // Emit tailored trails (billowing smoke + embers for rockets/grenades/flak shells, sparks for flak shards, green drips for bio-globs).
    if (Dt > 0 && !bField && Arch != EArchetype::ShockCore && Arch != EArchetype::Nail && Arch != EArchetype::PlasmaBolt)
    {
        TrailTimer -= Dt;
        for (int32 Sample = 0; TrailTimer <= 0.f && Sample < 4; ++Sample)
        {
            const FVector SampleAt = At + Velocity * FMath::Max(TrailTimer, -Dt);
            TrailTimer += (Arch == EArchetype::Rocket || Arch == EArchetype::RedeemerNuke) ? 0.022f
                : (Arch == EArchetype::FlakShard) ? 0.016f
                : (Arch == EArchetype::Grenade || Arch == EArchetype::FlakShell) ? 0.036f
                : 0.048f;
            if (auto* Pool = State->FindComponentByClass<UArenaGearPool>())
            {
                const FVector Dir = Velocity.IsNearlyZero() ? FVector::ForwardVector : Velocity.GetSafeNormal();
                const double BackOff = (Arch == EArchetype::RedeemerNuke) ? 54.0 : (Arch == EArchetype::Rocket) ? 30.0 : 10.0;
                const double Tail = Guarded ? BackOff * LaunchView.ScaleAt(SampleAt) : BackOff;
                const FVector ExhaustAt = SampleAt - Dir * Tail;
                if (Arch == EArchetype::Rocket || Arch == EArchetype::RedeemerNuke || Arch == EArchetype::Grenade || Arch == EArchetype::FlakShell)
                {
                    const FLinearColor SmokeCol = (Arch == EArchetype::RedeemerNuke)
                        ? FLinearColor(.75f, .86f, .96f)
                        : FLinearColor(.42f, .44f, .48f);
                    const float SmokeScale = (Arch == EArchetype::RedeemerNuke) ? 1.75f : (Arch == EArchetype::Rocket) ? 1.10f : 0.72f;
                    const float Strength = Guarded ? LaunchView.SmokeAt(ExhaustAt) : 1.f;
                    if (Strength > 0.f) Pool->EmitProjectileTrail(ExhaustAt, -Dir, SmokeCol, SmokeScale * Strength);
                }
                else if (Arch == EArchetype::FlakShard)
                {
                    Pool->EmitProjectileTrail(ExhaustAt, -Dir, FLinearColor(1.f, .72f, .22f), 0.95f);
                }
                else if (Arch == EArchetype::BioGlob)
                {
                    Pool->EmitProjectileTrail(ExhaustAt, -Dir, FLinearColor(.30f, 1.f, .08f), bAlt ? 0.85f : 0.45f);
                }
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

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaVortexFlightArtTest, "ModArena.Gear.VortexFlightArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FArenaVortexFlightArtTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Rocket fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State = World->SpawnActor<AArenaState>();
    auto* PC = World->SpawnActor<APlayerController>();
    if (!TestTrue(TEXT("Rocket fixture actors"), State && PC)) return false;
    PC->SetAsLocalPlayerController();
    if (!TestTrue(TEXT("Rocket local viewport"), PC->IsLocalController() && World->GetFirstPlayerController() == PC)) return false;
    FVector Eye;
    FRotator Facing;
    PC->GetPlayerViewPoint(Eye, Facing);
    const FVector Aim = Facing.Vector();
    auto CheckRocket = [&](uint8 Kind, bool Circuit, bool Relay, bool Guarded)
    {
        auto* Core = NewObject<UStaticMeshComponent>(State);
        Core->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Core->RegisterComponent();
        ON_SCOPE_EXIT { Retire(Core); };
        Core->SetWorldLocation(Eye);
        Dress(Core, State, Kind, Circuit, false, false, false, Relay);
        auto* Visual = FindChassis(Core);
        UPointLightComponent* Light = nullptr;
        for (USceneComponent* Child : Core->GetAttachChildren())
            if (Child->ComponentHasTag(TEXT("ArenaProjectileLight"))) Light = Cast<UPointLightComponent>(Child);
        if (!TestTrue(TEXT("Authored warhead and plume"), Visual && Light && Visual->IsUsingAbsoluteScale() &&
            GetNameSafe(Core->GetStaticMesh()) == TEXT("SM_Proj_Rocket"))) return;
        TestTrue(TEXT("Dress guards close rockets before velocity arrives"), Core->IsVisible() == !Guarded &&
            Visual->IsVisible() == !Guarded && Light->Intensity == (Guarded ? 0.f : 26.f));
        float Timer = 0.f;
        FLaunchFrame View;
        View.Eye = Eye;
        View.Forward = Aim;
        for (double Depth : {-10., 12., 29., 58., 87.5, 150., 310., 524., 700., 15.})
        {
            // A lateral offset must not inflate the scale at shallow view depth.
            const FVector Point = Eye + Aim * Depth + Facing.Quaternion().GetRightVector() * 23.;
            const float Dt = Depth == 58. ? 0.f : 1.f/60;
            const float Before = Timer;
            Update(Core, State, Point, Aim * 1750., Kind, Circuit, false, Timer, Dt, false, false, Relay);
            TestTrue(TEXT("Sweep center, collision and sync timer unchanged"),
                Core->GetComponentLocation().Equals(Point,.001) && Visual->GetComponentLocation().Equals(Point,.001) &&
                Core->GetCollisionEnabled() == ECollisionEnabled::NoCollision && (Dt > 0.f || Timer == Before));
            const double Scale = Guarded ? View.ScaleAt(Point) : 1.;
            const bool Visible = Scale > 0.;
            TestTrue(TEXT("Both layers and tagged light follow guarded rocket depth"),
                Core->IsVisible() == Visible && Visual->IsVisible() == Visible &&
                Core->GetComponentScale().Equals(FVector(FMath::Max(.001,Scale)),.0001) &&
                Visual->GetComponentScale().Equals(Core->GetComponentScale(),.0001) &&
                FMath::Abs(Light->Intensity - 26. * Scale * Scale) < .001);
            if (Guarded && Visible)
            {
                const double Near = Depth - 50. * Scale;
                TestTrue(TEXT("Bounded bright exhaust"), Near > 0. && 12.4 * Scale / Near < .032);
                const float Smoke = View.SmokeAt(Point - Aim * (30. * Scale));
                if (Depth <= 87.5) TestTrue(TEXT("First 50 ms stay clear"), Scale < .05 && Smoke == 0.f);
                if (Depth == 310.) TestTrue(TEXT("Visible flight ramp"), Scale > .5 && Smoke > 0.f && Smoke < 1.f);
                if (Depth >= 524.) TestTrue(TEXT("Full rocket and trail"), Scale > .9999 && Smoke > .9999f);
            }
        }
    };
    CheckRocket(5,false,false,true);
    CheckRocket(CircuitPlay::Wisp,true,false,false);
    CheckRocket(3,false,true,true);
    CheckRocket(6,false,true,true);
    TestTrue(TEXT("No slot aliasing"), !IsVortexRocket(5,true,false) && !IsVortexRocket(5,false,true) &&
        !IsVortexRocket(4,false,false) && !IsVortexRocket(8,false,false));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaRelayLaunchArtTest, "ModArena.Gear.RelayLaunchArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FArenaRelayLaunchArtTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Relay fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State = World->SpawnActor<AArenaState>();
    auto* PC = World->SpawnActor<APlayerController>();
    if (!TestTrue(TEXT("Relay fixture actors"), State && PC)) return false;
    PC->SetAsLocalPlayerController();
    if (!TestTrue(TEXT("Relay local viewport"), PC->IsLocalController() && World->GetFirstPlayerController() == PC)) return false;
    FVector Eye;
    FRotator Facing;
    PC->GetPlayerViewPoint(Eye, Facing);
    const FVector Aim = Facing.Vector();
    {
        // Salt's missing-prop fallback calls Dress alone, without a flight tick.
        auto* Shell = NewObject<UStaticMeshComponent>(State);
        Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Shell->SetStaticMesh(State->Sphere);
        Shell->RegisterComponent();
        ON_SCOPE_EXIT { Retire(Shell); };
        Dress(Shell, State, 4, false, true);
        auto* Visual = FindChassis(Shell);
        TestTrue(TEXT("Stationary grenade fallback visible immediately"),
            Shell->IsVisible() && Visual && Visual->IsVisible());
    }
    for (uint8 Kind : {0,1,2,4})
    {
        const bool Relay = Kind != 4;
        const bool Pipe = Kind == 1 || !Relay;
        auto* Core = NewObject<UStaticMeshComponent>(State);
        Core->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Core->SetStaticMesh(State->Sphere);
        Core->RegisterComponent();
        ON_SCOPE_EXIT { Retire(Core); };
        Core->SetWorldLocation(Eye);
        Dress(Core, State, Kind, false, false, false, false, Relay);
        auto* Visual = FindChassis(Core);
        UPointLightComponent* Light = nullptr;
        for (USceneComponent* Child : Core->GetAttachChildren())
            if (Child->ComponentHasTag(TEXT("ArenaProjectileLight"))) Light = Cast<UPointLightComponent>(Child);
        if (!TestTrue(TEXT("Relay visual, light and expected shell"), Visual && Visual->IsUsingAbsoluteScale() &&
            Light && (Pipe ? GetNameSafe(Core->GetStaticMesh()) == TEXT("SM_Proj_Grenade") :
                Core->GetStaticMesh() == State->Sphere))) return false;
        TestTrue(TEXT("No full-size first draw"), !Core->IsVisible() && !Visual->IsVisible() && Light->Intensity == 0.f);
        float Timer = 0.f;
        for (double Depth : {12.,28.,58.,80.,145.,240.,300.,410.,660.,24.})
        {
            const FVector Point = Eye + Aim * Depth + Facing.Quaternion().GetRightVector() * (Pipe ? 0. : Kind ? 6. : -6.);
            const FVector Velocity = Pipe ? Aim * 1350. + FVector(0,0,250) : Aim * (Kind ? 2600. : 2800.);
            Update(Core, State, Point, Velocity, Kind, false, false, Timer, 0.f, false, false, Relay);
            const double Scale = FMath::SmoothStep(24., Pipe ? 650. : 290., Depth);
            TestTrue(TEXT("Proxy and absolute accents stay centered on the wire position"),
                Core->GetComponentLocation().Equals(Point,.001) && Visual->GetComponentLocation().Equals(Point,.001) &&
                Core->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Timer == 0.f);
            TestTrue(TEXT("Visible shell or hidden nail proxy, with matching emitter power"),
                Core->IsVisible() == (Pipe && Scale > 0.) && Visual->IsVisible() == (Scale > 0.) &&
                Visual->GetComponentScale().Equals(FVector(FMath::Max(.001,Scale)),.0001) &&
                Core->GetComponentScale().Equals(Pipe ? Visual->GetComponentScale() : FVector(.001),.0001) &&
                FMath::Abs(Light->Intensity - (Pipe ? 10. : 1.) * Scale * Scale) < .001);
            const double Near = Depth - (Pipe ? 19. : 24.) * Scale;
            TestTrue(TEXT("Small projected end-on silhouette through launch and approach"),
                Near > 0. && (Pipe ? 38. : 5.6) * Scale / Near < (Pipe ? .07 : .025));
        }
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaBeaconArtTest, "ModArena.Gear.BeaconArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FArenaBeaconArtTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Beacon world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State = World->SpawnActor<AArenaState>();
    if (!TestNotNull(TEXT("Beacon fixture"), State)) return false;
    auto* Core = NewObject<UStaticMeshComponent>(State);
    Core->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Core->RegisterComponent();
    constexpr uint8 Slot = CircuitPlay::Translocator;
    float Timer = 0.f;
    const FVector Surface(175.,-512.,100.);
    for (FVector Normal : {FVector::ZeroVector,FVector::UpVector,FVector::ForwardVector,-FVector::UpVector})
    {
        const bool Landed = !Normal.IsZero();
        const FVector At=Surface+Normal*2.;
        Update(Core, State, At, Landed ? FVector::ZeroVector : FVector(80,30,120), Slot, true,
               Landed, Timer, 0.f, false, false, false, Normal);
        auto* Pivot = FindChassis(Core);
        if (!TestTrue(TEXT("Exactly one deployed disc"), Pivot && Pivot->GetNumChildrenComponents()==1)) return false;
        auto* Disc = Cast<UStaticMeshComponent>(Pivot->GetChildComponent(0));
        if (!TestTrue(TEXT("Same indexed disc as the controller"), Disc && Disc->GetStaticMesh() &&
            Disc->GetStaticMesh()->GetFName()==TEXT("SM_Translocator158_Action") &&
            Disc->GetCollisionEnabled()==ECollisionEnabled::NoCollision)) return false;
        const FVector Hub=Disc->GetComponentTransform().TransformPosition(FVector(20,0,.5));
        TestTrue(TEXT("Disc stays on the flight axis and clears contact surface"),
            Core->GetComponentLocation().Equals(At,.001) && Hub.Equals(Surface+Normal*1.5,.001) &&
            Disc->GetUpVector().Equals(Landed?Normal:FVector::UpVector,.001));
    }
    Retire(Core);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaEclipseFlightArtTest, "ModArena.Gear.EclipseFlightArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FArenaEclipseFlightArtTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Eclipse fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State = World->SpawnActor<AArenaState>();
    auto* PC = World->SpawnActor<APlayerController>();
    if (!TestTrue(TEXT("Eclipse fixture actors"), State && PC)) return false;
    PC->SetAsLocalPlayerController();
    if (!TestTrue(TEXT("Eclipse local viewport"), PC->IsLocalController() && World->GetFirstPlayerController() == PC)) return false;
    FVector Eye;
    FRotator Facing;
    PC->GetPlayerViewPoint(Eye, Facing);
    const FVector Aim = Facing.Vector();
    auto* Core = NewObject<UStaticMeshComponent>(State);
    Core->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Core->RegisterComponent();
    Core->SetWorldLocation(Eye);
    Dress(Core, State, 8, false, false);
    auto* Visual = FindChassis(Core);
    UPointLightComponent* Light = nullptr;
    for (USceneComponent* Child : Core->GetAttachChildren())
        if (Child->ComponentHasTag(TEXT("ArenaProjectileLight"))) Light = Cast<UPointLightComponent>(Child);
    if (!TestTrue(TEXT("Eclipse shell and light mounted"), Visual && Light)) return false;
    TestTrue(TEXT("No unaligned launch shell or light"), !Visual->IsVisible() && Light->Intensity == 0.f);
    TestTrue(TEXT("Only Base Eclipse"),
        IsEclipseBolt(8,false,false) && !IsEclipseBolt(8,true,false) && !IsEclipseBolt(8,false,true) &&
        !IsEclipseBolt(CircuitPlay::Chorus,true,false) && !IsEclipseBolt(5,false,false));
    float Timer = 0.f;
    for (double Distance : {0., 12., 40., 80., 160., 300., 420., 600., 8.})
    {
        const FVector Point = Eye + Aim * Distance;
        Update(Core, State, Point, Aim * 2400., 8, false, false, Timer, 1.f/60);
        TestTrue(TEXT("Flight and proxy center unchanged"), Core->GetComponentLocation().Equals(Point,.001) &&
            Visual->GetComponentLocation().Equals(Point,.001));
        TestEqual(TEXT("Eye clearance in both directions"), Visual->IsVisible(), Distance > 18.);
        const double Scale = Visual->GetComponentScale().X;
        if (Distance <= 18.)
            TestTrue(TEXT("No spill inside camera"), Light->Intensity == 0.f);
        else
            TestTrue(TEXT("Finite near-view footprint and local light"), Scale > 0. &&
                22.4 * Scale / (Distance - 22. * Scale) < .061 && Light->Intensity > 0.f && Light->Intensity <= 4.f);
        if (Distance >= 420.) TestTrue(TEXT("Full flight shape"), FMath::IsNearlyEqual(Scale,1.,.0001));
    }
    Retire(Core);
    return !HasAnyErrors();
}
#endif
} // namespace ArenaProjectileArt
