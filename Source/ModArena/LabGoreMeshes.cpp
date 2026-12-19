#include "GoreLab.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
// Shared gore material slots cached on each AImpactRig.
enum EGoreCoat : int32
{
    CoatTornRim = 0,
    CoatRawFlesh = 1,
    CoatBone = 2,
    CoatDeepCavity = 3,
    CoatArmorScrap = 4,
    CoatCount = 5
};

struct FGoreBuilder
{
    TArray<FVector> V, N;
    TArray<int32> Tri;
    TArray<FVector2D> UV;

    void AddTri(const FVector& A, const FVector& B, const FVector& C)
    {
        const FVector Normal = ((B - A) ^ (C - A)).GetSafeNormal();
        if (Normal.IsNearlyZero()) return;
        const int32 Base = V.Num();
        V.Add(A); V.Add(B); V.Add(C);
        N.Add(Normal); N.Add(Normal); N.Add(Normal);
        UV.Add(FVector2D(0.f, 0.f));
        UV.Add(FVector2D(1.f, 0.f));
        UV.Add(FVector2D(0.5f, 1.f));
        Tri.Add(Base); Tri.Add(Base + 1); Tri.Add(Base + 2);
    }

    void AddQuad(const FVector& A, const FVector& B, const FVector& C, const FVector& D)
    {
        AddTri(A, B, C);
        AddTri(A, C, D);
    }

    void Submit(UProceduralMeshComponent* Mesh, int32 Section, UMaterialInterface* Mat)
    {
        if (V.IsEmpty() || Tri.IsEmpty()) return;
        Mesh->CreateMeshSection(Section, V, Tri, N, UV, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
        if (Mat) Mesh->SetMaterial(Section, Mat);
    }
};

static void AddJaggedShaft(FGoreBuilder& Out, const FVector& Offset, double Radius, double Height, int32 Sides, FRandomStream& Rand)
{
    TArray<FVector> Bot, Top;
    Bot.Reserve(Sides);
    Top.Reserve(Sides);
    const double SkewX = Rand.FRandRange(-0.28, 0.28);
    const double SkewY = Rand.FRandRange(-0.28, 0.28);
    for (int32 I = 0; I < Sides; ++I)
    {
        const double A = UE_TWO_PI * I / Sides;
        const double R0 = Radius * Rand.FRandRange(0.84, 1.16);
        const double R1 = Radius * Rand.FRandRange(0.72, 1.12);
        const double C = FMath::Cos(A), S = FMath::Sin(A);
        const double JaggedZ = Height * (0.78 + 0.34 * FMath::Abs(FMath::Sin(A * 2.0 + SkewX * 4.0)) + Rand.FRandRange(-0.14, 0.22));
        Bot.Add(Offset + FVector(C * R0, S * R0, -Height * 0.25));
        Top.Add(Offset + FVector(C * R1 + SkewX * Radius, S * R1 + SkewY * Radius, JaggedZ));
    }
    FVector TopCenter = Offset + FVector(SkewX * Radius * 0.4, SkewY * Radius * 0.4, Height * 0.86);
    for (int32 I = 0; I < Sides; ++I)
    {
        const int32 J = (I + 1) % Sides;
        Out.AddQuad(Bot[I], Bot[J], Top[J], Top[I]);
        Out.AddTri(TopCenter, Top[I], Top[J]);
    }
}

static void AddSculptedLump(FGoreBuilder& Out, const FVector& Center, const FVector& Radii, FRandomStream& Rand, double Crag = 0.36)
{
    // Build a 12-vertex icosahedron, subdivide once into craggy flat-shaded faces.
    const double Phi = 1.61803398875;
    const FVector RawV[12] = {
        {-1,  Phi, 0}, { 1,  Phi, 0}, {-1, -Phi, 0}, { 1, -Phi, 0},
        { 0, -1,  Phi}, { 0,  1,  Phi}, { 0, -1, -Phi}, { 0,  1, -Phi},
        { Phi, 0, -1}, { Phi, 0,  1}, {-Phi, 0, -1}, {-Phi, 0,  1}
    };
    const int32 Faces[20][3] = {
        {0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},
        {1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},
        {3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},
        {4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}
    };
    const double P1 = Rand.FRandRange(0.0, UE_TWO_PI);
    const double P2 = Rand.FRandRange(0.0, UE_TWO_PI);
    const double P3 = Rand.FRandRange(0.0, UE_TWO_PI);
    auto Displace = [&](FVector Dir) -> FVector {
        Dir = Dir.GetSafeNormal();
        const double W1 = FMath::Sin(Dir.X * 4.3 + P1) * FMath::Cos(Dir.Y * 3.7 + P2);
        const double W2 = FMath::Sin(Dir.Z * 5.1 + P3) * FMath::Sin((Dir.X - Dir.Y) * 3.1 + P1);
        const double Gouge = Dir.X > 0.35 ? -0.22 : 0.0;
        const double Scale = FMath::Clamp(1.0 + Crag * (0.62 * W1 + 0.38 * W2) + Gouge, 0.42, 1.48);
        return Center + FVector(Dir.X * Radii.X, Dir.Y * Radii.Y, Dir.Z * Radii.Z) * Scale;
    };
    FVector V[12];
    for (int32 I = 0; I < 12; ++I) V[I] = Displace(RawV[I]);
    for (int32 F = 0; F < 20; ++F)
    {
        const FVector A = V[Faces[F][0]], B = V[Faces[F][1]], C = V[Faces[F][2]];
        const FVector AB = Displace((RawV[Faces[F][0]] + RawV[Faces[F][1]]) * 0.5);
        const FVector BC = Displace((RawV[Faces[F][1]] + RawV[Faces[F][2]]) * 0.5);
        const FVector CA = Displace((RawV[Faces[F][2]] + RawV[Faces[F][0]]) * 0.5);
        Out.AddTri(A, AB, CA);
        Out.AddTri(AB, B, BC);
        Out.AddTri(CA, BC, C);
        Out.AddTri(AB, BC, CA);
    }
}
}

void AImpactRig::EnsureGoreCoats()
{
    if (GoreCoats.Num() == CoatCount && GoreCoats[0] != nullptr) return;
    GoreCoats.SetNum(CoatCount);
    UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Foundry/M_Alloy.M_Alloy"));
    const bool HasAlloy = Base != nullptr;
    if (!Base) Base = Paint.Get();

    auto MakeCoat = [&](const FLinearColor& Tint, float Metal, float Rough) -> UMaterialInterface* {
        if (!Base) return nullptr;
        auto* Mat = UMaterialInstanceDynamic::Create(Base, this);
        Mat->SetVectorParameterValue(HasAlloy ? TEXT("Tint") : TEXT("Color"), Tint);
        if (HasAlloy)
        {
            Mat->SetScalarParameterValue(TEXT("Metal"), Metal);
            Mat->SetScalarParameterValue(TEXT("Rough"), Rough);
            Mat->SetScalarParameterValue(TEXT("Glow"), 0.f);
        }
        return Mat;
    };

    // Dark bruised torn tissue rim, glossy wet crimson muscle, pale ivory bone, deep cavity, dark gunmetal scrap.
    GoreCoats[CoatTornRim]    = MakeCoat(FLinearColor(0.095f, 0.008f, 0.012f), 0.0f, 0.34f);
    GoreCoats[CoatRawFlesh]   = MakeCoat(FLinearColor(0.36f, 0.006f, 0.014f), 0.0f, 0.14f);
    GoreCoats[CoatBone]       = MakeCoat(FLinearColor(0.78f, 0.72f, 0.61f), 0.0f, 0.44f);
    GoreCoats[CoatDeepCavity] = MakeCoat(FLinearColor(0.028f, 0.001f, 0.003f), 0.0f, 0.19f);
    GoreCoats[CoatArmorScrap] = MakeCoat(FLinearColor(0.08f, 0.095f, 0.11f), 0.72f, 0.34f);
}

UProceduralMeshComponent* AImpactRig::CreateStumpCap(FVector At, FVector Axis, float Diameter, bool DoubleBone, uint32 Seed, bool DetachedEnd)
{
    EnsureGoreCoats();
    auto* Mesh = NewObject<UProceduralMeshComponent>(this);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetCastShadow(false);

    const FVector Dir = Axis.IsNearlyZero() ? FVector::UpVector : Axis.GetSafeNormal();
    const FQuat Basis = FQuat::FindBetweenNormals(FVector::UpVector, Dir);
    Mesh->SetWorldLocationAndRotation(At, Basis);

    FRandomStream Rand{int32(Seed ^ (DetachedEnd ? 0x9e3779b9u : 0x517cc1b7u))};
    const double R = FMath::Max(2.5, double(Diameter) * 0.5);
    constexpr int32 Sides = 18;
    const double Phase = Rand.FRandRange(0.0, UE_TWO_PI);

    FGoreBuilder Rim, Flesh, Bone;
    TArray<FVector> OuterBot, OuterTop, InnerTop;
    OuterBot.Reserve(Sides);
    OuterTop.Reserve(Sides);
    InnerTop.Reserve(Sides);

    for (int32 I = 0; I < Sides; ++I)
    {
        const double A = UE_TWO_PI * I / Sides;
        const double C = FMath::Cos(A), S = FMath::Sin(A);
        const double Jag = 1.0 + 0.18 * FMath::Sin(3.0 * A + Phase) + 0.12 * FMath::Cos(5.0 * A - Phase) + Rand.FRandRange(-0.11, 0.15);
        const double ToothZ = R * (0.14 + 0.24 * FMath::Abs(FMath::Sin(4.0 * A + Phase)) + Rand.FRandRange(-0.08, 0.14));
        const double RimRadius = R * Jag;
        OuterBot.Add(FVector(C * RimRadius * 0.90, S * RimRadius * 0.90, -R * 0.42));
        OuterTop.Add(FVector(C * RimRadius * 1.04, S * RimRadius * 1.04, ToothZ));
        InnerTop.Add(FVector(C * RimRadius * 0.68, S * RimRadius * 0.68, ToothZ * 0.35 - R * 0.08));
    }

    const FVector CoreCenter(Rand.FRandRange(-R * 0.08, R * 0.08), Rand.FRandRange(-R * 0.08, R * 0.08), -R * 0.12);
    for (int32 I = 0; I < Sides; ++I)
    {
        const int32 J = (I + 1) % Sides;
        // Jagged outer torn cuff wall + lip thickness
        Rim.AddQuad(OuterBot[I], OuterBot[J], OuterTop[J], OuterTop[I]);
        Rim.AddQuad(OuterTop[I], OuterTop[J], InnerTop[J], InnerTop[I]);
        // Recessed uneven wet muscle cross-section
        const FVector Mid = (InnerTop[I] + InnerTop[J]) * 0.5 + FVector(0.0, 0.0, Rand.FRandRange(-R * 0.09, R * 0.12));
        Flesh.AddTri(CoreCenter, InnerTop[I], Mid);
        Flesh.AddTri(CoreCenter, Mid, InnerTop[J]);
    }

    // Add 3-4 irregular torn muscle lumps around the cross-section interior.
    for (int32 L = 0; L < 4; ++L)
    {
        const double A = Phase + L * 1.57 + Rand.FRandRange(-0.3, 0.3);
        const FVector Pos(FMath::Cos(A) * R * 0.44, FMath::Sin(A) * R * 0.44, R * Rand.FRandRange(-0.06, 0.10));
        AddSculptedLump(Flesh, Pos, FVector(R * 0.28, R * 0.24, R * 0.22), Rand, 0.32);
    }

    // Exposed snapped bone core(s): twin radius/ulna or tibia/fibula on distal limbs, thick single shaft elsewhere.
    if (DoubleBone)
    {
        AddJaggedShaft(Bone, FVector(-R * 0.24, 0.0, 0.0), R * 0.21, R * 0.62, 8, Rand);
        AddJaggedShaft(Bone, FVector(R * 0.25, R * 0.06, 0.0), R * 0.17, R * 0.52, 8, Rand);
    }
    else
    {
        AddJaggedShaft(Bone, FVector(0.0, 0.0, 0.0), R * 0.30, R * 0.68, 9, Rand);
    }

    Rim.Submit(Mesh, 0, GoreCoats[CoatTornRim]);
    Flesh.Submit(Mesh, 1, GoreCoats[CoatRawFlesh]);
    Bone.Submit(Mesh, 2, GoreCoats[CoatBone]);
    Mesh->RegisterComponent();
    Effects.Add(Mesh);
    return Mesh;
}

UProceduralMeshComponent* AImpactRig::CreateWoundMark(FVector At, FVector Normal, uint32 Seed)
{
    EnsureGoreCoats();
    auto* Mesh = NewObject<UProceduralMeshComponent>(this);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetCastShadow(false);

    const FVector N = Normal.IsNearlyZero() ? -FVector::ForwardVector : Normal.GetSafeNormal();
    FRandomStream Rand{int32(Seed ^ 0x2c1b3c6du)};
    const FQuat Align = FQuat::FindBetweenNormals(FVector::UpVector, N);
    const FQuat Spin(N, Rand.FRandRange(0.0f, UE_TWO_PI));
    Mesh->SetWorldLocationAndRotation(At + N * 0.35, Spin * Align);

    constexpr int32 Sides = 14;
    const double BaseR = Rand.FRandRange(3.2, 5.4);
    const double StretchX = Rand.FRandRange(0.82, 1.38);
    const double StretchY = Rand.FRandRange(0.68, 1.18);
    const double Phase = Rand.FRandRange(0.0, UE_TWO_PI);

    FGoreBuilder Lip, Cavity;
    TArray<FVector> Outer, Inner;
    Outer.Reserve(Sides);
    Inner.Reserve(Sides);

    for (int32 I = 0; I < Sides; ++I)
    {
        const double A = UE_TWO_PI * I / Sides;
        const double C = FMath::Cos(A), S = FMath::Sin(A);
        // Star-like torn laceration spikes so bullet hits never read as round dots.
        const double Tear = (I % 3 == 0) ? Rand.FRandRange(0.28, 0.72) : Rand.FRandRange(-0.18, 0.24);
        const double Rad = BaseR * (0.85 + 0.22 * FMath::Sin(3.0 * A + Phase) + Tear);
        Outer.Add(FVector(C * Rad * StretchX, S * Rad * StretchY, Rand.FRandRange(0.05, 0.42)));
        Inner.Add(FVector(C * BaseR * 0.44 * StretchX, S * BaseR * 0.44 * StretchY, Rand.FRandRange(0.45, 0.95)));
    }
    const FVector PitCenter(0.0, 0.0, -0.55);
    for (int32 I = 0; I < Sides; ++I)
    {
        const int32 J = (I + 1) % Sides;
        Lip.AddQuad(Outer[I], Outer[J], Inner[J], Inner[I]);
        Cavity.AddTri(PitCenter, Inner[I], Inner[J]);
    }

    Lip.Submit(Mesh, 0, GoreCoats[CoatRawFlesh]);
    Cavity.Submit(Mesh, 1, GoreCoats[CoatDeepCavity]);
    Mesh->RegisterComponent();
    Effects.Add(Mesh);
    return Mesh;
}

void AImpactRig::EnsureGibMeshes()
{
    if (GibMeshes.Num() == 3) return;
    static const TCHAR* const Paths[3] = {
        TEXT("/Game/Effects/Gore/SM_GibFlesh.SM_GibFlesh"),
        TEXT("/Game/Effects/Gore/SM_GibBone.SM_GibBone"),
        TEXT("/Game/Effects/Gore/SM_GibArmor.SM_GibArmor")
    };
    GibMeshes.SetNum(3);
    for (int32 I = 0; I < 3; ++I)
    {
        GibMeshes[I] = LoadObject<UStaticMesh>(nullptr, Paths[I]);
    }
}

USceneComponent* AImpactRig::CreateGibChunk(FVector At, double Diameter, int32 Variant, uint32 Seed)
{
    FRandomStream Rand{int32(Seed)};
    EnsureGibMeshes();
    // Mix all three authored 2K PBR Meshy gib archetypes (torn muscle slab, fractured bone, sheared armor plate).
    const int32 Slot = (Variant % 3 + 3) % 3;
    if (UStaticMesh* Authored = GibMeshes.IsValidIndex(Slot) ? GibMeshes[Slot].Get() : nullptr)
    {
        auto* Part = NewObject<UStaticMeshComponent>(this);
        Part->SetStaticMesh(Authored);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(true);
        Part->SetAffectDynamicIndirectLighting(false);
        const double BaseScale = FMath::Clamp(Diameter / 7.5, 0.55, 2.35);
        const FVector Stretch(
            BaseScale * Rand.FRandRange(0.86, 1.18),
            BaseScale * Rand.FRandRange(0.86, 1.18),
            BaseScale * Rand.FRandRange(0.86, 1.18));
        Part->SetWorldLocationAndRotation(At, FRotator(Rand.FRandRange(0.f, 360.f), Rand.FRandRange(0.f, 360.f), Rand.FRandRange(0.f, 360.f)));
        Part->SetWorldScale3D(Stretch);
        Part->RegisterComponent();
        Effects.Add(Part);
        return Part;
    }

    EnsureGoreCoats();
    auto* Mesh = NewObject<UProceduralMeshComponent>(this);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetCastShadow(false);

    const double R = FMath::Max(1.6, Diameter * 0.5);
    FGoreBuilder Primary, Secondary;
    int32 PrimaryCoat = CoatRawFlesh;
    int32 SecondaryCoat = CoatTornRim;

    switch (Variant & 3)
    {
    case 0:
        // Torn asymmetrical muscle/flesh chunk with deep clotted core facet.
        AddSculptedLump(Primary, FVector::ZeroVector,
            FVector(R * Rand.FRandRange(0.95, 1.45), R * Rand.FRandRange(0.55, 0.95), R * Rand.FRandRange(0.65, 1.25)),
            Rand, 0.44);
        AddSculptedLump(Secondary, FVector(R * 0.35, -R * 0.15, R * 0.1),
            FVector(R * 0.55, R * 0.42, R * 0.48), Rand, 0.38);
        PrimaryCoat = CoatRawFlesh;
        SecondaryCoat = CoatTornRim;
        break;
    case 1:
        // Curved jagged bone splinter / rib shard with bloody broken ends.
        PrimaryCoat = CoatBone;
        SecondaryCoat = CoatRawFlesh;
        {
            const double Len = R * Rand.FRandRange(2.1, 3.1);
            const double Thick = R * Rand.FRandRange(0.28, 0.44);
            const double Bow = R * Rand.FRandRange(0.32, 0.72);
            constexpr int32 Rings = 5, Sides = 7;
            TArray<FVector> Prev;
            for (int32 K = 0; K < Rings; ++K)
            {
                const double T = double(K) / (Rings - 1);
                const double X = (T - 0.5) * Len;
                const double Y = FMath::Sin(T * UE_PI) * Bow;
                const double Tap = (K == 0 || K == Rings - 1) ? 0.55 : (0.9 + 0.25 * FMath::Sin(T * UE_PI));
                TArray<FVector> Ring;
                Ring.Reserve(Sides);
                for (int32 I = 0; I < Sides; ++I)
                {
                    const double A = UE_TWO_PI * I / Sides;
                    const double E = Thick * Tap * Rand.FRandRange(0.75, 1.25);
                    Ring.Add(FVector(X + Rand.FRandRange(-0.25, 0.25) * Thick, Y + FMath::Cos(A) * E, FMath::Sin(A) * E * 0.72));
                }
                if (K > 0)
                {
                    auto& Target = (K == 1 || K == Rings - 1) ? Secondary : Primary;
                    for (int32 I = 0; I < Sides; ++I)
                    {
                        const int32 J = (I + 1) % Sides;
                        Target.AddQuad(Prev[I], Prev[J], Ring[J], Ring[I]);
                    }
                }
                Prev = MoveTemp(Ring);
            }
        }
        break;
    case 2:
        // Torn dark meat chunk with a snapped pale bone shaft jutting out one side.
        PrimaryCoat = CoatTornRim;
        SecondaryCoat = CoatBone;
        AddSculptedLump(Primary, FVector(-R * 0.25, 0.0, 0.0),
            FVector(R * 1.15, R * 0.85, R * 0.78), Rand, 0.42);
        AddJaggedShaft(Secondary, FVector(0.0, 0.0, R * 0.2), R * 0.34, R * 1.45, 7, Rand);
        break;
    default:
        // Bent jagged armor plate fragment with torn wet tissue stuck to the back.
        PrimaryCoat = CoatArmorScrap;
        SecondaryCoat = CoatRawFlesh;
        {
            const double W = R * Rand.FRandRange(1.2, 1.8);
            const double H = R * Rand.FRandRange(0.9, 1.4);
            const double T = R * 0.22;
            const double Bend = R * Rand.FRandRange(0.25, 0.55);
            const FVector P0(-W, -H * 0.7, 0), P1(0, -H, Bend), P2(W * 0.9, -H * 0.5, 0);
            const FVector P3(-W * 0.85, H * 0.65, 0), P4(0.1 * W, H * 0.95, Bend), P5(W, H * 0.45, 0);
            const FVector Off(0, 0, -T);
            Primary.AddQuad(P0, P1, P4, P3);
            Primary.AddQuad(P1, P2, P5, P4);
            Primary.AddQuad(P3 + Off, P4 + Off, P1 + Off, P0 + Off);
            Primary.AddQuad(P4 + Off, P5 + Off, P2 + Off, P1 + Off);
            Primary.AddQuad(P0, P0 + Off, P1 + Off, P1);
            Primary.AddQuad(P1, P1 + Off, P2 + Off, P2);
            Primary.AddQuad(P2, P2 + Off, P5 + Off, P5);
            Primary.AddQuad(P5, P5 + Off, P4 + Off, P4);
            Primary.AddQuad(P4, P4 + Off, P3 + Off, P3);
            Primary.AddQuad(P3, P3 + Off, P0 + Off, P0);
            AddSculptedLump(Secondary, FVector(0.0, 0.0, -T * 1.8), FVector(R * 0.78, R * 0.62, R * 0.42), Rand, 0.45);
        }
        break;
    }

    Mesh->SetWorldLocationAndRotation(At, FRotator(Rand.FRandRange(0.f, 360.f), Rand.FRandRange(0.f, 360.f), Rand.FRandRange(0.f, 360.f)));
    Primary.Submit(Mesh, 0, GoreCoats[PrimaryCoat]);
    Secondary.Submit(Mesh, 1, GoreCoats[SecondaryCoat]);
    Mesh->RegisterComponent();
    Effects.Add(Mesh);
    return Mesh;
}
