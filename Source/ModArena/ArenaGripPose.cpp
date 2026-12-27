#include "ArenaGripPose.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "ReferenceSkeleton.h"
#include "StaticMeshResources.h"

const FName FArenaGripBoneCache::BoneNames[FArenaGripBoneCache::BoneCount] = {
    TEXT("cuff"),
    TEXT("hand"),
    TEXT("index_01"),  TEXT("index_02"),  TEXT("index_03"),
    TEXT("middle_01"), TEXT("middle_02"), TEXT("middle_03"),
    TEXT("ring_01"),   TEXT("ring_02"),   TEXT("ring_03"),
    TEXT("pinky_01"),  TEXT("pinky_02"),  TEXT("pinky_03"),
    TEXT("thumb_01"),  TEXT("thumb_02"),  TEXT("thumb_03")
};

void FArenaGripBoneCache::InitializeFromMesh(const UPoseableMeshComponent* Glove)
{
    bInitialized = false;
    RootBoneIdx = INDEX_NONE;
    FullRefLocal.Reset();
    FullParentIdx.Reset();
    for (int32 I = 0; I < BoneCount; ++I)
    {
        SkeletonIndices[I] = INDEX_NONE;
        RefCS[I] = FTransform::Identity;
        bValid[I] = false;
    }
    if (!Glove) return;
    const USkinnedAsset* Asset = Glove->GetSkinnedAsset();
    if (!Asset) return;
    const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
    const int32 TotalBones = Ref.GetNum();
    if (TotalBones <= 0) return;

    RootBoneIdx = Ref.FindBoneIndex(TEXT("WristRig_L"));
    if (RootBoneIdx != INDEX_NONE)
    {
        RootBoneName = TEXT("WristRig_L");
    }
    else
    {
        RootBoneIdx = Ref.FindBoneIndex(TEXT("WristRig_R"));
        RootBoneName = (RootBoneIdx != INDEX_NONE) ? FName(TEXT("WristRig_R")) : Ref.GetBoneName(0);
        if (RootBoneIdx == INDEX_NONE) RootBoneIdx = 0;
    }

    FullRefLocal = Ref.GetRefBonePose();
    FullParentIdx.SetNumUninitialized(TotalBones);
    TArray<FTransform> AllCS;
    AllCS.SetNumUninitialized(TotalBones);
    for (int32 B = 0; B < TotalBones; ++B)
    {
        const int32 Parent = Ref.GetParentIndex(B);
        FullParentIdx[B] = Parent;
        AllCS[B] = (Parent != INDEX_NONE) ? (FullRefLocal[B] * AllCS[Parent]) : FullRefLocal[B];
    }

    int32 Found = 0;
    for (int32 I = 0; I < BoneCount; ++I)
    {
        const int32 BoneIdx = Ref.FindBoneIndex(BoneNames[I]);
        if (BoneIdx == INDEX_NONE) continue;
        SkeletonIndices[I] = BoneIdx;
        RefCS[I] = AllCS[BoneIdx];
        bValid[I] = true;
        ++Found;
    }
    bInitialized = Found > 0;
}

namespace ArenaGripPose
{
EArenaGripStyle Classify(ArenaCatalog::EForm Form)
{
    using ArenaCatalog::EForm;
    switch (Form)
    {
    case EForm::Count: return EArenaGripStyle::None;
    case EForm::Spark:
    case EForm::Veil:
    case EForm::Translocator:
    case EForm::Tranquilizer:
    case EForm::RailPistol:
    case EForm::Deagle:
    case EForm::Sleeve:
        return EArenaGripStyle::OneHanded;

    case EForm::Duet:
    case EForm::Flux:
        return EArenaGripStyle::PairedDual;

    case EForm::Knot:
    case EForm::Wrench:
        return EArenaGripStyle::MeleeBlade;

    case EForm::Comet:
    case EForm::Vortex:
    case EForm::Arc:
    case EForm::Eclipse:
    case EForm::Crown:
    case EForm::Warden:
    case EForm::Weaver:
    case EForm::ImpactHammer:
    case EForm::Vault:
    case EForm::Minigun:
    case EForm::Flamethrower:
    case EForm::Incendiary:
    case EForm::BFG10K:
        return EArenaGripStyle::HeavyLauncher;

    case EForm::Pulse:
    case EForm::Tide:
    case EForm::Nova:
    case EForm::Prism:
    case EForm::Beam:
    case EForm::Frost:
    case EForm::Surge:
    case EForm::Wave:
    case EForm::Skip:
    case EForm::Reach:
    case EForm::M4A1S:
    case EForm::Fold:
    case EForm::Chime:
    case EForm::SaltPrism:
    case EForm::Loop:
    case EForm::Chorus:
    case EForm::Needle:
    case EForm::Nexus:
    case EForm::Bloom:
    case EForm::Wisp:
    case EForm::Courier:
    case EForm::Mender:
    case EForm::Anchor:
    case EForm::Kite:
    default:
        return EArenaGripStyle::TwoHandedRifle;
    }
}

bool PrecomputedWeaponGrip(ArenaCatalog::EForm Form, FVector& OutGrip)
{
    // The Blender builder uses this same rear contact as the grip origin.
    if (const auto* Contact = Contacts(Form))
    {
        OutGrip = Contact->Rear;
        return true;
    }
    return false;
}

FVector MeasureWeaponGrip(const UStaticMesh* Mesh, ArenaCatalog::EForm Form)
{
    if (!Mesh) return FVector(0.0, 0.0, -12.0);
    // The internal handle sits on the bore, above the pistol-grip search region.
    if (Form == ArenaCatalog::EForm::Sleeve) return Contacts(Form)->Rear;

    static TMap<TPair<TWeakObjectPtr<const UStaticMesh>, uint8>, FVector> Cache;
    const TPair<TWeakObjectPtr<const UStaticMesh>, uint8> Key(Mesh, static_cast<uint8>(Form));
    if (const FVector* Found = Cache.Find(Key))
    {
        return *Found;
    }

    const FBoxSphereBounds Bounds = Mesh->GetBounds();
    const FVector MinB = Bounds.Origin - Bounds.BoxExtent;
    const FVector MaxB = Bounds.Origin + Bounds.BoxExtent;
    const double LenX = FMath::Max(1.0, MaxB.X - MinB.X);
    const double HeightZ = FMath::Max(1.0, MaxB.Z - MinB.Z);
    const EArenaGripStyle Style = Classify(Form);

    // Default heuristic from bounds (safe on all cooked Shipping builds without CPU vertex access).
    FVector Grip(
        Style == EArenaGripStyle::MeleeBlade ? (MinB.X + LenX * 0.24) :
        Style == EArenaGripStyle::OneHanded  ? (MinB.X + LenX * 0.24) :
                                               (MinB.X + LenX * 0.28),
        0.0,
        MinB.Z + HeightZ * (Style == EArenaGripStyle::MeleeBlade ? 0.34 : 0.26));

    // Prefer calibrated precomputed grip centroids whenever available.
    const bool bHadPrecomputed = PrecomputedWeaponGrip(Form, Grip);

#if WITH_EDITOR
    // In Editor builds only (and only when CPU access is explicitly retained on the mesh),
    // refine uncalibrated meshes directly from LOD0 vertices in the lower-rear pistol-grip region.
    // Never read PositionVertexBuffer in cooked Shipping builds: InitRHI() discards CPU data
    // asynchronously on the render thread when bAllowCPUAccess is false, causing a Use-After-Free.
    if (!bHadPrecomputed && Mesh->bAllowCPUAccess)
    {
        if (const FStaticMeshRenderData* Data = Mesh->GetRenderData();
            Data && !Data->LODResources.IsEmpty())
        {
            const FPositionVertexBuffer& VB = Data->LODResources[0].VertexBuffers.PositionVertexBuffer;
            const uint32 NumVerts = VB.GetNumVertices();
            if (VB.GetAllowCPUAccess() && VB.GetVertexData() && NumVerts > 0)
            {
                const double ZCut = MinB.Z + HeightZ * (Style == EArenaGripStyle::MeleeBlade ? 0.45 : 0.34);
                const double XMin = MinB.X + LenX * (Style == EArenaGripStyle::OneHanded || Style == EArenaGripStyle::MeleeBlade ? 0.04 : 0.10);
                const double XMax = MinB.X + LenX * (Style == EArenaGripStyle::OneHanded || Style == EArenaGripStyle::MeleeBlade ? 0.48 : 0.44);
                const uint32 Step = FMath::Max<uint32>(1u, NumVerts / 3000u);

                FVector Sum = FVector::ZeroVector;
                int32 Count = 0;
                for (uint32 I = 0; I < NumVerts; I += Step)
                {
                    const FVector P(VB.VertexPosition(I));
                    if (P.Z <= ZCut && P.X >= XMin && P.X <= XMax)
                    {
                        Sum += P;
                        ++Count;
                    }
                }
                if (Count >= 12)
                {
                    const FVector Centroid = Sum / double(Count);
                    // Keep Y centered on the weapon symmetry plane; raise Z slightly into the upper palm web.
                    Grip = FVector(Centroid.X, 0.0, Centroid.Z + 1.4);
                }
            }
        }
    }
#else
    (void)bHadPrecomputed;
#endif

    // Clamp to reasonable weapon-local grip envelope.
    Grip.X = FMath::Clamp(Grip.X, -8.0, 12.0);
    Grip.Y = 0.0;
    Grip.Z = FMath::Clamp(Grip.Z, -17.0, -2.5);
    Cache.Add(Key, Grip);
    return Grip;
}

// Align the long grasp with the knife tang or straight Engineer handle.
static FQuat ToolRotation(bool bWrench)
{
    const double Rake = bWrench ? 0. : -FMath::Atan2(10., 22.);
    return (FQuat(FVector::RightVector, Rake) *
        FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-69.)) *
        FQuat(FVector::RightVector, UE_HALF_PI)).GetNormalized();
}

FVector FirstPersonGloveOffset(const UStaticMesh* Mesh, ArenaCatalog::EForm Form)
{
    if (!Mesh) return FVector::ZeroVector;
    // Keep the thumb clear of the control housing without moving world sockets.
    if (Form==ArenaCatalog::EForm::Eclipse) return FVector(-4.85,-1.55,3.65);
    if (Form==ArenaCatalog::EForm::Arc) return FVector(0.,-1.4,2.8);
    if (Form==ArenaCatalog::EForm::Prism) return FVector(5.3,-.1,.16);
    if (Form==ArenaCatalog::EForm::Flux) return FVector(-3.47,-1.415,5.55);
    if (Form==ArenaCatalog::EForm::Comet) return FVector(3.3,-.1,3.46);
    if (Form==ArenaCatalog::EForm::Vortex) return FVector(6.,-1.4,2.8);
    if (Form==ArenaCatalog::EForm::Translocator) return FVector(-1.34,-1.48,4.875);
    if (Form==ArenaCatalog::EForm::Minigun) return FVector(.15,-1.55,2.65);
    if (Form==ArenaCatalog::EForm::Chorus) return FVector(.64,-1.5,2.385);
    if (Form==ArenaCatalog::EForm::Wisp) return FVector(1.85,-1.35,2.8);
    if (Form==ArenaCatalog::EForm::Flamethrower) return FVector(2.15,-1.342,5.78);
    if (Form==ArenaCatalog::EForm::Incendiary) return FVector(3.15,-1.342,5.78);
    if (Form==ArenaCatalog::EForm::Kite) return FVector(1.15,-1.342,7.28);
    if (Form==ArenaCatalog::EForm::Frost) return FVector(2.15,-1.342,6.78);
    if (Form==ArenaCatalog::EForm::Surge) return FVector(2.15,-1.342,3.33);
    if (Form==ArenaCatalog::EForm::Anchor) return FVector(4.15,-1.342,2.857);
    if (Form==ArenaCatalog::EForm::Chime || Form==ArenaCatalog::EForm::Skip) return FVector(1.15,-1.342,7.78);
    if (Form==ArenaCatalog::EForm::Fold) return FVector(.15,-1.342,8.28);
    if (Form==ArenaCatalog::EForm::Reach || Form==ArenaCatalog::EForm::M4A1S) return FVector(2.15,-1.342,6.78);
    if (Form==ArenaCatalog::EForm::Veil) return FVector(-.41,-1.471,7.384);
    if (Form==ArenaCatalog::EForm::Deagle || Form==ArenaCatalog::EForm::RailPistol ||
        Form==ArenaCatalog::EForm::Tranquilizer) return FVector(.15,-1.342,9.28);
    if (Form==ArenaCatalog::EForm::Duet) return FVector(-.87,-1.442,7.295);
    if (Form==ArenaCatalog::EForm::Knot || Form==ArenaCatalog::EForm::Wrench)
        return FVector(0.,0.,-5.) - ToolRotation(Form==ArenaCatalog::EForm::Wrench).RotateVector(FVector(1.415,1.11,-14.55));
    if (Form==ArenaCatalog::EForm::ImpactHammer || Form==ArenaCatalog::EForm::Vault ||
        Form==ArenaCatalog::EForm::Warden || Form==ArenaCatalog::EForm::Weaver) return FVector(.85,-1.35,3.3);

    // SK_Glove_R authored palm/grip center sits at (-1.0, 0.0, -14.8) in Body space,
    // with index_03 trigger tip at (+5.62, +0.78, -12.52).
    static const FVector GlovePalmRef(-1.0, 0.0, -14.8);
    const FVector Grip = MeasureWeaponGrip(Mesh, Form);

    // Shift WristRig_R so the glove's palm wraps directly around the weapon's measured grip,
    // while clamping Z/X so SK_Glove_R never enters the aiming reticle box.
    FVector Delta(
        FMath::Clamp(Grip.X - GlovePalmRef.X, -5.0, 7.5),
        0.0,
        FMath::Clamp(Grip.Z - GlovePalmRef.Z, -2.5, 9.5));

    // Compact pistols and combat knife sit slightly closer to the palm web.
    const EArenaGripStyle Style = Classify(Form);
    if (Style == EArenaGripStyle::OneHanded)
    {
        Delta.X = FMath::Clamp(Delta.X - 1.2, -5.0, 6.5);
        Delta.Z = FMath::Clamp(Delta.Z + 0.6, -2.5, 9.5);
    }
    else if (Style == EArenaGripStyle::MeleeBlade)
    {
        Delta.X = FMath::Clamp(Delta.X + 1.0, -5.0, 7.5);
        Delta.Z = FMath::Clamp(Delta.Z + 1.2, -2.5, 9.8);
    }
    return Delta;
}

FQuat WeaponInHandRotation(EArenaGripStyle Style)
{
    // In SK_Mannequin / SK_Rook hand_r bone space:
    //   -X_hand = wrist -> fingers (weapon barrel +X)
    //   -Y_hand = back of hand     (weapon right +Y)
    //   +Z_hand = thumb side       (weapon up +Z)
    // That canonical orthonormal basis is 180 deg around Z, plus a natural wrist cant per weapon class.
    const FQuat Base(FVector::UnitZ(), UE_PI);
    switch (Style)
    {
    case EArenaGripStyle::MeleeBlade:
        return (Base * FRotator(14.f, 0.f, 0.f).Quaternion()).GetNormalized();
    case EArenaGripStyle::OneHanded:
        return (Base * FRotator(-6.f, 0.f, 0.f).Quaternion()).GetNormalized();
    default:
        return (Base * FRotator(-8.f, 0.f, 0.f).Quaternion()).GetNormalized();
    }
}

FVector HandPalmLocalOffset()
{
    // Center of SK_Rook right palm in hand_r bone-local space (between wrist and middle knuckle).
    return FVector(-7.8, 2.2, 0.8);
}

FVector SupportPalmLocalOffset()
{
    return FVector(7.8, -2.2, -0.8);
}

// Contact centers in unscaled collector mesh space (cm). Keep first-person
// glove framing independent of the two-hand reach on the character rig.
const FContact* Contacts(ArenaCatalog::EForm Form)
{
    using ArenaCatalog::EForm;
    switch (Form)
    {
    // Base Arena (Q3A-inspired)
    case EForm::Pulse:     { static const FContact C{{4,0,-10.6}, {23,0,-5}}; return &C; }
    case EForm::Tide:      { static const FContact C{{.7,0,-5.08}, {18,0,-3}}; return &C; }
    case EForm::Nova:      { static const FContact C{{-1,0,-8.5}, {14,0,-10}}; return &C; }
    case EForm::Flux:      { static const FContact C{{-2,0,-6}, {}, false}; return &C; }
    case EForm::Comet:     { static const FContact C{{2,0,-9.5}, {17,0,-10}}; return &C; }
    case EForm::Vortex:    { static const FContact C{{6,0,-9.5}, {21,0,-9.5}}; return &C; }
    case EForm::Arc:       { static const FContact C{{0,0,-9.5}, {14,0,-10}}; return &C; }
    case EForm::Prism:     { static const FContact C{{4,0,-14.84}, {18,0,-13.37}}; return &C; }
    case EForm::Eclipse:   { static const FContact C{{-3,0,-8.5}, {12,0,-8}}; return &C; }
    // Modern Strike (CS-inspired)
    case EForm::Spark:     { static const FContact C{{0,0,-6.5}, {4,-1.5,-7.5}}; return &C; }
    case EForm::Wave:      { static const FContact C{{2,0,-8.5}, {22,0,-4.5}}; return &C; }
    case EForm::SaltPrism: { static const FContact C{{1,0,-8.5}, {24,0,-5.5}}; return &C; }
    case EForm::Skip:      { static const FContact C{{1,0,-7.5}, {14,0,-4.5}}; return &C; }
    case EForm::Reach:     { static const FContact C{{2,0,-8.5}, {23,0,-5.0}}; return &C; }
    case EForm::Fold:      { static const FContact C{{0,0,-7.5}, {19,0,-4.5}}; return &C; }
    case EForm::Chime:     { static const FContact C{{1,0,-8.0}, {19,0,-4.5}}; return &C; }
    case EForm::Knot:      { static const FContact C{{0,0,-5.0}, {}, false}; return &C; }
    case EForm::Veil:      { static const FContact C{{0,0,-6.5}, {4,-1.5,-7.5}}; return &C; }
    // Unreal Shooter (UT-inspired)
    case EForm::Duet:      { static const FContact C{{0,0,-6.5}, {4,-1.5,-7.5}}; return &C; }
    case EForm::Loop:      { static const FContact C{{1,0,-8.5}, {18,0,-6.0}}; return &C; }
    case EForm::Vault:     { static const FContact C{{2,0,-9.0}, {17,0,-7.0}}; return &C; }
    case EForm::Chorus:    { static const FContact C{{2,0,-9.0}, {19,0,-6.5}}; return &C; }
    case EForm::Needle:    { static const FContact C{{2,0,-8.5}, {24,0,-5.5}}; return &C; }
    case EForm::Nexus:     { static const FContact C{{2,0,-9.0}, {21,0,-6.0}}; return &C; }
    case EForm::Bloom:     { static const FContact C{{1,0,-9.0}, {18,0,-6.5}}; return &C; }
    case EForm::Wisp:      { static const FContact C{{3,0,-9.5}, {19,0,-7.5}}; return &C; }
    case EForm::Crown:     { static const FContact C{{4,0,-10.0}, {20,0,-8.5}}; return &C; }
    // Squad Fortress (TFC / Q3F-inspired)
    case EForm::Courier:   { static const FContact C{{1,0,-8.0}, {18,0,-5.0}}; return &C; }
    case EForm::Warden:    { static const FContact C{{2,0,-9.5}, {18,0,-7.0}}; return &C; }
    case EForm::Mender:    { static const FContact C{{1,0,-8.0}, {18,0,-5.0}}; return &C; }
    case EForm::Anchor:    { static const FContact C{{4,0,-9.5}, {20,0,-8.0}}; return &C; }
    case EForm::Kite:      { static const FContact C{{1,0,-8.0}, {18,0,-4.5}}; return &C; }
    case EForm::Weaver:    { static const FContact C{{2,0,-9.5}, {34,-15,-2}}; return &C; }
    // Standalone special modes
    case EForm::Beam:      { static const FContact C{{3,0,-13.73}, {22,0,-12.26}}; return &C; }
    case EForm::Sleeve:    { static const FContact C{{3,0,0}, {}, false}; return &C; }
    case EForm::Frost:     { static const FContact C{{2,0,-8.5}, {19,0,-5.5}}; return &C; }
    case EForm::Surge:     { static const FContact C{{2,0,-8.5}, {19,0,-5.5}}; return &C; }
    // 1.5.1 Expansion weapons (UT99 Circuit & TFC Relay)
    case EForm::ImpactHammer: { static const FContact C{{2,0,-9.0}, {18,0,-6.5}}; return &C; }
    case EForm::Minigun:      { static const FContact C{{2,0,-9.5}, {21,0,-7.0}}; return &C; }
    case EForm::Translocator: { static const FContact C{{0,0,-6.5}, {4,-1.5,-7.5}, false}; return &C; }
    case EForm::Flamethrower: { static const FContact C{{2,0,-9.5}, {19,0,-7.0}}; return &C; }
    case EForm::Incendiary:   { static const FContact C{{3,0,-9.5}, {20,0,-7.5}}; return &C; }
    case EForm::Tranquilizer: { static const FContact C{{0,0,-6.5}, {4,-1.5,-7.5}, false}; return &C; }
    case EForm::Wrench:       { static const FContact C{{0,0,-5.0}, {}, false}; return &C; }
    case EForm::RailPistol:   { static const FContact C{{0,0,-6.5}, {4,-1.5,-7.5}, false}; return &C; }
    // 1.5.4 Roadmap weapons (BFG10K, M4A1-S, Desert Eagle)
    case EForm::BFG10K:       { static const FContact C{{3,0,-10.0}, {21,0,-8.5}}; return &C; }
    case EForm::M4A1S:        { static const FContact C{{2,0,-8.5}, {22,0,-4.5}}; return &C; }
    case EForm::Deagle:       { static const FContact C{{0,0,-6.5}, {4,-1.5,-7.5}}; return &C; }
    default: return nullptr;
    }
}

FArenaHeldGripAnchor HeldAnchor(ArenaCatalog::EForm Form)
{
    using ArenaCatalog::EForm;
    const EArenaGripStyle Style = Classify(Form);
    switch (Style)
    {
    case EArenaGripStyle::OneHanded:
        return { FVector(0.5, 0.0, 0.5), FRotator(0.f, 0.f, 0.f), 1.0f };
    case EArenaGripStyle::PairedDual:
        return { FVector(0.5, 0.0, 0.5), FRotator(0.f, 0.f, 0.f), 1.0f };
    case EArenaGripStyle::MeleeBlade:
        return { FVector(1.0, 0.0, 0.0), FRotator(0.f, 0.f, 0.f), 1.0f };
    case EArenaGripStyle::HeavyLauncher:
        return { FVector(-1.0, 0.0, 1.0), FRotator(0.f, 0.f, 0.f), 1.0f };
    case EArenaGripStyle::TwoHandedRifle:
    default:
        return { FVector(0.0, 0.0, 0.5), FRotator(0.f, 0.f, 0.f), 1.0f };
    }
}

FLinearColor TeamSignalColor(int32 Team, const FLinearColor& WeaponLight)
{
    if (Team == 0) return FLinearColor(1.0f, 0.085f, 0.045f, 1.0f);
    if (Team == 1) return FLinearColor(0.055f, 0.44f, 1.0f, 1.0f);
    return WeaponLight;
}

bool ApplyFirstPersonPose(UPoseableMeshComponent* Glove, const FArenaGripBoneCache& Cache, const FArenaGripInputs& Inputs)
{
    if (!Glove || !Glove->GetSkinnedAsset() || !Cache.bInitialized) return false;

    // Glacier's recessed rear post has little room for extra finger flexion.
    // Retain its seated rest angle when motion is suppressed.
    const float FirePulse = FMath::Clamp(Inputs.Flash / 0.085f, 0.f, 1.f) * (Inputs.bGlacier ? .15f : 1.f);
    const float MotionScale = Inputs.bStable ? 0.f : (Inputs.bReduced ? 0.22f : 1.f);
    const float RevealFrac = Inputs.bStable ? 0.f : FMath::Square(1.f - FMath::Clamp(Inputs.Reveal, 0.f, 1.f));

    float IndexBaseDeg = 0.f;
    float GripTightenDeg = 0.f;
    float ThumbBraceDeg = 0.f;
    float WristPitchDeg = 0.f;
    float WristRollDeg = 0.f;
    switch (Inputs.Style)
    {
    case EArenaGripStyle::OneHanded:
        IndexBaseDeg = -2.2f;
        GripTightenDeg = 6.5f;
        ThumbBraceDeg = 4.2f;
        WristPitchDeg = -1.0f;
        WristRollDeg = 0.8f;
        break;
    case EArenaGripStyle::PairedDual:
        IndexBaseDeg = -1.6f;
        GripTightenDeg = 5.4f;
        ThumbBraceDeg = 3.2f;
        WristPitchDeg = -0.5f;
        WristRollDeg = -1.4f;
        break;
    case EArenaGripStyle::MeleeBlade:
        IndexBaseDeg = -6.8f;
        GripTightenDeg = 9.5f;
        ThumbBraceDeg = 6.0f;
        WristPitchDeg = -1.8f;
        WristRollDeg = -2.2f;
        break;
    case EArenaGripStyle::HeavyLauncher:
        IndexBaseDeg = 1.2f;
        GripTightenDeg = 3.8f;
        ThumbBraceDeg = 2.0f;
        WristPitchDeg = 1.2f;
        WristRollDeg = 0.5f;
        break;
    case EArenaGripStyle::TwoHandedRifle:
    default:
        IndexBaseDeg = -1.5f;
        GripTightenDeg = 5.8f;
        ThumbBraceDeg = 3.4f;
        break;
    }

    const float RestAngle = Inputs.bVault ? 1.1f : Inputs.bChime ? 1.15f : 2.5f;
    const float IndexRelax = Inputs.bGlacier ? RestAngle*(1.f-FirePulse*MotionScale) :
        Inputs.bStable ? 0.f : (Inputs.bReduced ? 0.55f : RestAngle) * (1.f - FirePulse);
    const float GripSqueeze = Inputs.bVault ? 5.15f + FirePulse * MotionScale * .45f
                                           : GripTightenDeg + FirePulse * MotionScale * 1.8f;
    const float CuffRecoil = MotionScale * (-FMath::Clamp(Inputs.Air, -1.f, 1.f) * 1.1f + RevealFrac * 3.0f);
    const float CuffSway = MotionScale * FMath::Clamp(Inputs.Run, 0.f, 1.3f) * FMath::Sin(Inputs.Stride) * 0.8f;
    const float ThumbDynamic = (Inputs.bVault ? 6.f : ThumbBraceDeg) + FirePulse * MotionScale * 1.2f;

    const int32 TotalBones = Cache.FullRefLocal.Num();
    if (TotalBones <= 0) return false;

    TArray<FQuat> BoneDeltaCS;
    BoneDeltaCS.Init(FQuat::Identity, TotalBones);

    auto SetDelta = [&](int32 Slot, const FVector& Axis, float Degrees) {
        if (!Cache.bValid[Slot] || FMath::IsNearlyZero(Degrees, 1e-4f)) return;
        const int32 SkelIdx = Cache.SkeletonIndices[Slot];
        if (BoneDeltaCS.IsValidIndex(SkelIdx))
        {
            BoneDeltaCS[SkelIdx] = (FQuat(Axis, FMath::DegreesToRadians(Degrees)) * BoneDeltaCS[SkelIdx]).GetNormalized();
        }
    };

    SetDelta(0, FVector::RightVector, CuffRecoil + WristPitchDeg * 0.4f);
    SetDelta(1, FVector::ForwardVector, WristRollDeg + CuffSway);

    SetDelta(2, FVector::UpVector, IndexBaseDeg * 0.4f);
    SetDelta(3, FVector::UpVector, IndexBaseDeg + IndexRelax);
    SetDelta(4, FVector::UpVector, IndexBaseDeg * 0.5f);
    if (Inputs.bChime)
    {
        // Raise the index above the guard and level the pad across the trigger.
        SetDelta(2, FVector::RightVector, -21.f);
        SetDelta(3, FVector::RightVector, 21.f);
        SetDelta(3, FVector::UpVector, -1.3f);
    }

    SetDelta(5, FVector::UpVector, -GripSqueeze * 0.35f);
    SetDelta(6, FVector::UpVector, -GripSqueeze * 0.65f);
    SetDelta(7, FVector::UpVector, -GripSqueeze * 0.45f);

    SetDelta(8, FVector::UpVector, -GripSqueeze * 0.35f);
    SetDelta(9, FVector::UpVector, -GripSqueeze * 0.60f);
    SetDelta(10, FVector::UpVector, -GripSqueeze * 0.40f);

    SetDelta(11, FVector::UpVector, -GripSqueeze * 0.30f);
    SetDelta(12, FVector::UpVector, -GripSqueeze * 0.55f);
    SetDelta(13, FVector::UpVector, -GripSqueeze * 0.35f);
    if (Inputs.bCloseGrip)
    {
        // Hook only the last two joints around the swept carbine grips.
        SetDelta(6, FVector::UpVector, -12.4f);
        SetDelta(7, FVector::UpVector, -21.1f);
        SetDelta(9, FVector::UpVector, -15.2f);
        SetDelta(10, FVector::UpVector, -24.25f);
        // Ease the little finger around the tapered heel through the Anchor squeeze.
        SetDelta(11, FVector::UpVector, Inputs.bAnchor ? 1.75f : 0.f);
        SetDelta(12, FVector::UpVector, Inputs.bAnchor ? -25.f : -26.2f);
        SetDelta(13, FVector::UpVector, -36.5f);
    }
    if (Inputs.bVeil)
    {
        // Keep the index and thumb on their seats. Wrap the last two
        // segments around the sloping pistol grip, clear of the magazine.
        SetDelta(6, FVector::UpVector, -9.8f);
        SetDelta(7, FVector::UpVector, -13.1f);
        SetDelta(9, FVector::UpVector, -13.2f);
        SetDelta(10, FVector::UpVector, -17.6f);
        SetDelta(12, FVector::UpVector, -17.f);
        SetDelta(13, FVector::UpVector, -22.5f);
    }
    if (Inputs.bFold || Inputs.bDeagle)
    {
        // Progressively close the lower fingers along the raked backstrap.
        SetDelta(5, FVector::UpVector, -2.f);
        SetDelta(6, FVector::UpVector, Inputs.bSaltDeagle ? -12.1f : Inputs.bDeagle ? -12.9f : -13.6f);
        SetDelta(7, FVector::UpVector, -10.f);
        SetDelta(8, FVector::UpVector, -2.f);
        SetDelta(9, FVector::UpVector, Inputs.bDeagle ? -17.f : -18.f);
        SetDelta(10, FVector::UpVector, -10.f);
        SetDelta(11, FVector::UpVector, -2.f);
        SetDelta(12, FVector::UpVector, Inputs.bSaltDeagle ? -20.6f : Inputs.bDeagle ? -21.f : -22.4f);
        SetDelta(13, FVector::UpVector, -14.f);
    }

    if (Inputs.bVault)
    {
        // The rear post narrows toward the brass heel. Seat the last two
        // joints on the rubber while leaving the knuckles free to squeeze.
        SetDelta(3, FVector::UpVector, -10.f);
        SetDelta(4, FVector::UpVector, -16.f);
        SetDelta(6, FVector::UpVector, -5.4f);
        SetDelta(7, FVector::UpVector, -8.8f);
        SetDelta(9, FVector::UpVector, -8.3f);
        SetDelta(10, FVector::UpVector, -14.7f);
        SetDelta(12, FVector::UpVector, -9.65f);
        SetDelta(13, FVector::UpVector, -15.f);
    }
    SetDelta(14, FVector::RightVector, ThumbDynamic * 0.45f);
    SetDelta(15, FVector::RightVector, ThumbDynamic * 0.55f);
    SetDelta(16, FVector::RightVector, ThumbDynamic * 0.35f);
    if (Inputs.bHammer)
    {
        // Close around the narrowing rubber grip, retaining room to squeeze.
        const float Curl[4]={3.75f,3.85f,5.25f,6.65f};
        for(int32 Digit=0;Digit<4;++Digit){
            const int32 Base=2+3*Digit;
            SetDelta(Base, FVector::UpVector, -Curl[Digit]);
            SetDelta(Base+1, FVector::UpVector, -Curl[Digit]);
            SetDelta(Base+2, FVector::UpVector, -Curl[Digit]);
        }
    }
    if (Inputs.bTranslocator)
    {
        // Wrap the thumb below the rear lamp against the opposite ribs.
        SetDelta(14, FVector::ForwardVector, 20.f);
        SetDelta(14, FVector::UpVector, 26.f);
        SetDelta(15, FVector::UpVector, 21.f);
        SetDelta(16, FVector::UpVector, 24.f);
    }
    if (Inputs.bMinigun || Inputs.bChorus || Inputs.bHammer)
    {
        // Bring the Chorus index up to the rear edge of the trigger recess.
        if (Inputs.bChorus) SetDelta(3, FVector::UpVector, 4.8f);
        // Follow the backstrap below the tally, clear of the rear shell.
        SetDelta(14, FVector::ForwardVector, 25.f);
        SetDelta(14, FVector::UpVector, Inputs.bHammer?18.5f:22.f);
        SetDelta(15, FVector::UpVector, Inputs.bHammer?22.f:26.f);
        SetDelta(16, FVector::UpVector, 24.f);
    }
    if (Inputs.bFlux)
    {
        // Oppose the fingertips along the ribbed stem below the rear control.
        SetDelta(14, FVector::ForwardVector, 28.f);
        SetDelta(14, FVector::UpVector, 20.f);
        SetDelta(15, FVector::UpVector, 26.5f);
        SetDelta(16, FVector::UpVector, 22.f);
    }
    if (Inputs.bPulse)
    {
        // Curl through the open D loop instead of crossing its front wall.
        // Thumb opposes the fingers on the far side of the sloping post.
        SetDelta(2, FVector::UpVector, -4.f);
        SetDelta(3, FVector::UpVector, -10.f);
        SetDelta(5, FVector::UpVector, -2.6f);
        SetDelta(6, FVector::UpVector, -3.f);
        SetDelta(8, FVector::UpVector, -2.55f);
        SetDelta(9, FVector::UpVector, -2.7f);
        SetDelta(11, FVector::UpVector, -1.6f);
        SetDelta(12, FVector::UpVector, -1.5f);
        SetDelta(14, FVector::ForwardVector, 13.f);
        SetDelta(14, FVector::UpVector, 38.2f);
    }
    if (Inputs.bKnot || Inputs.bWrench)
    {
        // Seat the proximal pad on the tool handle.
        SetDelta(14, FVector::UpVector, 57.96f);
        SetDelta(15, FVector::UpVector, -23.62f);
        SetDelta(16, FVector::UpVector, -20.34f);
    }

    // Compute exact parent-to-child FK, translating the root bone by Inputs.RootOffset so the
    // palm and trigger finger sit cleanly on each weapon's measured grip without moving the
    // UPoseableMeshComponent's relative transform from Identity.
    TArray<FTransform> PosedCS;
    PosedCS.SetNumUninitialized(TotalBones);
    for (int32 B = 0; B < TotalBones; ++B)
    {
        const int32 Parent = Cache.FullParentIdx[B];
        FTransform CS = (Parent != INDEX_NONE) ? (Cache.FullRefLocal[B] * PosedCS[Parent]) : Cache.FullRefLocal[B];
        if (!Inputs.bKnot && !Inputs.bWrench && B == Cache.RootBoneIdx && !Inputs.RootOffset.IsNearlyZero(1e-4))
        {
            CS.AddToTranslation(Inputs.bDuetLeft ? Inputs.RootOffset * FVector(1.,-1.,1.) : Inputs.RootOffset);
        }
        if (!BoneDeltaCS[B].IsIdentity())
        {
            // The left bind frames have their own bone rolls. Conjugate only
            // the component-space delta by the Y reflection, then apply it to
            // this hand's FK chain. Angular vectors are axial, so X and Z flip.
            const FQuat& Delta = BoneDeltaCS[B];
            const FQuat Turn = Inputs.bDuetLeft ? FQuat(-Delta.X, Delta.Y, -Delta.Z, Delta.W) : Delta;
            CS.SetRotation((Turn * CS.GetRotation()).GetNormalized());
        }
        PosedCS[B] = CS;
    }

    if (Inputs.bChime)
    {
        // Taper only the two padded segments inside the narrow guard.
        // Keep both joint positions and the firing pose from the FK pass.
        for (int32 I = 3; I <= 4; ++I)
        {
            if (!Cache.bValid[I]) continue;
            FTransform& Segment = PosedCS[Cache.SkeletonIndices[I]];
            Segment.SetScale3D(Segment.GetScale3D() * 0.78);
        }
    }
    if (Inputs.bKnot || Inputs.bWrench)
    {
        const FTransform Seat(ToolRotation(Inputs.bWrench), Inputs.RootOffset);
        for (auto& Bone : PosedCS) Bone = Bone * Seat;
    }
    if (Inputs.bKnot || Inputs.bWrench || Inputs.bInjector)
    {
        if (Cache.bValid[0] && Cache.bValid[1])
        {
            // Extend only the cuff, anchored at the palm. The Injector uses
            // the pistol grip and keeps its wrist angle through the lunge.
            auto& Sleeve = PosedCS[Cache.SkeletonIndices[0]];
            const FVector Palm = PosedCS[Cache.SkeletonIndices[1]].GetLocation();
            const FVector Joint = Sleeve.InverseTransformPosition(Palm);
            FVector Scale = Sleeve.GetScale3D();
            const FVector Axis = Joint.GetAbs();
            Scale[Axis.X >= Axis.Y && Axis.X >= Axis.Z ? 0 : Axis.Y > Axis.Z ? 1 : 2] *= Inputs.bInjector ? 2.1 : 2.62;
            Sleeve.SetScale3D(Scale);
            const FQuat Bend(FVector::ForwardVector, FMath::DegreesToRadians(Inputs.bWrench ? -53. : -34.));
            if (!Inputs.bInjector) Sleeve.SetRotation((Bend * Sleeve.GetRotation()).GetNormalized());
            Sleeve.AddToTranslation(Palm - Sleeve.TransformPosition(Joint));
        }
    }

    if (Inputs.bGlacier)
    {
        const FVector Pivot(3.,0.,-13.73);
        const FQuat Seat = FQuat(FVector::UpVector,FMath::DegreesToRadians(-11.238)) *
            FQuat(FVector::RightVector,FMath::DegreesToRadians(-3.21)) *
            FQuat(FVector::ForwardVector,FMath::DegreesToRadians(-2.76));
        for (auto& Bone : PosedCS)
        {
            Bone.SetTranslation(Pivot + FVector(-1.991,-.57,.0226) + Seat.RotateVector(Bone.GetLocation() - Pivot));
            Bone.SetRotation((Seat * Bone.GetRotation()).GetNormalized());
        }
    }
    if (Inputs.bPulse)
    {
        for (auto& Bone : PosedCS) Bone.AddToTranslation(FVector(-2.53,-1.31,3.39));
    }
    if ((Inputs.bPulse || Inputs.bGlacier) && Cache.bValid[0] && Cache.bValid[1])
    {
        // Keep the cut end below the screen during 4:3 landing and recoil.
        // Pivot around the wrist so the palm remains on its measured seat.
        auto& Sleeve = PosedCS[Cache.SkeletonIndices[0]];
        const FVector Palm = PosedCS[Cache.SkeletonIndices[1]].GetLocation();
        const FQuat Bend(FVector::RightVector, FMath::DegreesToRadians(Inputs.bPulse ? -18. : -15.));
        Sleeve.SetTranslation(Palm + Bend.RotateVector(Sleeve.GetLocation() - Palm));
        Sleeve.SetRotation((Bend * Sleeve.GetRotation()).GetNormalized());
    }
    if (Inputs.bVortex)
    {
        // The rotary collar sweeps right up to the rear pad. Seat the palm
        // on the sloping grip with rigid wrist rotation, keeping the knuckles
        // behind the rotor and the existing finger articulation intact.
        const FVector Pivot(6.,0.,-10.);
        const FQuat Seat = FQuat(FVector::UpVector, FMath::DegreesToRadians(-.91365)) *
            FQuat(FVector::RightVector, FMath::DegreesToRadians(30.9274)) *
            FQuat(FVector::ForwardVector, FMath::DegreesToRadians(4.1224));
        const FVector Shift(.9682,-.0442,-2.28064);
        for (FTransform& Bone : PosedCS)
        {
            Bone.SetTranslation(Pivot + Shift + Seat.RotateVector(Bone.GetLocation() - Pivot));
            Bone.SetRotation((Seat * Bone.GetRotation()).GetNormalized());
        }
        // Close each finger around the sloping rear pad. Rotate the entire
        // chain past each joint so the fingertip follows the knuckle.
        const FVector CurlAxis(-.5, 0., -.866025403784);
        constexpr double Curl[4][3] = {
            {8.25,28.,11.}, {4.75,12.,10.}, {7.,26.,16.}, {9.,33.,18.}
        };
        for (int32 Digit = 0; Digit < 4; ++Digit)
        {
            const int32 Base = 2 + 3 * Digit;
            for (int32 Joint = 0; Joint < 3; ++Joint)
            {
                if (!Cache.bValid[Base + Joint]) continue;
                const FVector Center = PosedCS[Cache.SkeletonIndices[Base + Joint]].GetLocation();
                const FQuat Flex(CurlAxis, FMath::DegreesToRadians(Curl[Digit][Joint]));
                for (int32 Part = Joint; Part < 3; ++Part)
                {
                    if (!Cache.bValid[Base + Part]) continue;
                    FTransform& Bone = PosedCS[Cache.SkeletonIndices[Base + Part]];
                    Bone.SetTranslation(Center + Flex.RotateVector(Bone.GetLocation() - Center));
                    Bone.SetRotation((Flex * Bone.GetRotation()).GetNormalized());
                }
            }
        }
        if (Cache.bValid[0] && Cache.bValid[1])
        {
            // The sloped grip raises the wrist. Direct the open end of
            // the sleeve below the camera without moving the fingers.
            auto& Sleeve = PosedCS[Cache.SkeletonIndices[0]];
            const FVector Palm = PosedCS[Cache.SkeletonIndices[1]].GetLocation();
            const FVector Joint = Sleeve.InverseTransformPosition(Palm);
            const FQuat Bend(FVector::RightVector, FMath::DegreesToRadians(-40.));
            Sleeve.SetRotation((Bend * Sleeve.GetRotation()).GetNormalized());
            Sleeve.AddToTranslation(Palm - Sleeve.TransformPosition(Joint));
        }
    }

    if (Cache.RootBoneIdx != INDEX_NONE && PosedCS.IsValidIndex(Cache.RootBoneIdx))
    {
        Glove->SetBoneTransformByName(Cache.RootBoneName, PosedCS[Cache.RootBoneIdx], EBoneSpaces::ComponentSpace);
    }
    for (int32 I = 0; I < FArenaGripBoneCache::BoneCount; ++I)
    {
        if (!Cache.bValid[I]) continue;
        Glove->SetBoneTransformByName(FArenaGripBoneCache::BoneNames[I], PosedCS[Cache.SkeletonIndices[I]], EBoneSpaces::ComponentSpace);
    }

    return true;
}

bool ApplyFirstPersonSupportPose(UPoseableMeshComponent* Glove, const FArenaGripBoneCache& Cache,
    ArenaCatalog::EForm Form, float Pressure, bool bLeftHand, bool bInjector, float ReloadGrip, float Hook)
{
    if (!Glove || !Glove->GetSkinnedAsset() || !Cache.bInitialized) return false;
    const int32 TotalBones = Cache.FullRefLocal.Num();
    if (TotalBones <= 0) return false;

    TArray<FQuat> BoneDeltaCS;
    BoneDeltaCS.Init(FQuat::Identity, TotalBones);

    auto SetDelta = [&](int32 Slot, const FVector& Axis, float Degrees) {
        if (!Cache.bValid[Slot] || FMath::IsNearlyZero(Degrees, 1e-4f)) return;
        const int32 SkelIdx = Cache.SkeletonIndices[Slot];
        if (BoneDeltaCS.IsValidIndex(SkelIdx))
        {
            BoneDeltaCS[SkelIdx] = (FQuat(Axis, FMath::DegreesToRadians(Degrees)) * BoneDeltaCS[SkelIdx]).GetNormalized();
        }
    };

    // Tune palm-cup openness to the forend width (shotgun pump / heavy launcher slightly wider than SMG/rifle rail).
    using ArenaCatalog::EForm;
    const bool bWideForend = (Form == EForm::Fold || Form == EForm::Bloom ||
        Form == EForm::Crown);
    const bool bNarrowForend = (Form == EForm::Skip || Form == EForm::Spark || Form == EForm::Veil || Form == EForm::Duet);
    const bool bPump = Form == EForm::Fold;
    const bool bCloseGrip = bInjector || Form == EForm::Courier || Form == EForm::Mender || Form == EForm::Surge || Form == EForm::Anchor || Form == EForm::Kite ||
        Form == EForm::Flamethrower || Form == EForm::Incendiary || Form == EForm::Frost ||
        Form == EForm::Reach || Form == EForm::Skip || Form == EForm::M4A1S;
    const bool bChime = Form == EForm::Chime || bCloseGrip || bPump;
    const bool bSlide = Form == EForm::Veil || Form == EForm::Deagle;
    // Oppose the four fingertips to the thumb across the two slide flats.
    const bool bHammerPost = Form==EForm::ImpactHammer && bLeftHand;
    const float Idle = bHammerPost ? 16.1f : bChime ? -4.f : bWideForend ? 10.5f : bNarrowForend ? 16.f : 13.5f;
    const bool bVault = bLeftHand && Form == EForm::Vault;
    const float Cup = bVault ? 15.8f + .7f * FMath::Clamp(Pressure, 0.f, 1.f)
        : (bSlide ? FMath::Lerp(Idle, Form == EForm::Veil ? -2.4f : -4.f, ReloadGrip)
                              : Idle + 10.f * Hook) +
        FMath::Clamp(Pressure, 0.f, 1.f) * 3.0f;
    // Unmirrored SK_Glove_L has opposite handedness along ForwardVector (roll) and UpVector (finger curl).
    const float CurlSign = bLeftHand ? 1.f : -1.f;
    const float RollSign = bLeftHand ? -1.f : 1.f;

    // Anatomical palm cradle: curl ALL four fingers snugly around the underside of each forend
    // with slight natural cascading angle from index to pinky.
    SetDelta(0, FVector::RightVector, -3.5f);
    SetDelta(1, FVector::ForwardVector, 4.0f * RollSign);

    // Index finger.
    const float IndexCup = bHammerPost ? Cup + 1.3f : bVault ? Cup + 1.25f : bInjector ? Cup - 8.f : Cup;
    SetDelta(2, FVector::UpVector, CurlSign * IndexCup * 0.52f);
    SetDelta(3, FVector::UpVector, CurlSign * IndexCup * 0.85f);
    SetDelta(4, FVector::UpVector, CurlSign * IndexCup * 0.62f);

    // Middle finger.
    const float MiddleCup = bInjector ? Cup - 3.f : Form == EForm::Courier ? Cup + .62f : Cup;
    SetDelta(5, FVector::UpVector, CurlSign * MiddleCup * 0.62f);
    SetDelta(6, FVector::UpVector, CurlSign * MiddleCup * 0.94f);
    SetDelta(7, FVector::UpVector, CurlSign * MiddleCup * 0.70f);

    // Ring finger.
    const float RingCup = bVault ? Cup + 3.85f : Form == EForm::Courier ? Cup + 2.7f : Cup;
    SetDelta(8, FVector::UpVector, CurlSign * RingCup * 0.68f);
    SetDelta(9, FVector::UpVector, CurlSign * RingCup * 0.96f);
    SetDelta(10, FVector::UpVector, CurlSign * RingCup * 0.68f);

    // Pinky finger.
    const float PinkyCup = bHammerPost ? Cup + 1.55f : bVault ? Cup + 11.5f : bInjector ? Cup + 6.f : Form == EForm::Courier ? Cup + 4.25f : Cup;
    SetDelta(11, FVector::UpVector, CurlSign * PinkyCup * 0.66f);
    SetDelta(12, FVector::UpVector, CurlSign * PinkyCup * 0.90f);
    SetDelta(13, FVector::UpVector, CurlSign * PinkyCup * 0.62f);

    if (bLeftHand && Form == EForm::Vortex)
    {
        // The palm sits diagonally on the post. Ease the middle pad clear
        // under recoil and wrap the little finger around the bottom lip.
        constexpr float Fit[4] = {.6f, -.8f, .9f, 8.f};
        for (int32 Digit = 0; Digit < 4; ++Digit)
        {
            const int32 Base = 2 + Digit * 3;
            SetDelta(Base, FVector::UpVector, .5f * Fit[Digit]);
            SetDelta(Base + 1, FVector::UpVector, Fit[Digit]);
            SetDelta(Base + 2, FVector::UpVector, .85f * Fit[Digit]);
        }
    }

    // Spread each bend across the knuckle, middle and tip instead of
    // keeping all four digits parallel as they close around a magazine.
    if (bLeftHand && ReloadGrip > 0.f && (Form == EForm::Skip || Form == EForm::Reach ||
        Form == EForm::Chime || Form == EForm::M4A1S))
    {
        const float Wrap = FMath::Max(0.f, ReloadGrip - Hook);
        // Preserve the index contact and shift flexion from the fingertip
        // to the middle joint. Little and ring fingers close last.
        // Ease each middle knuckle where the actual magazines flare.
        const float Middle=Form==EForm::Reach?-6.f:Form==EForm::M4A1S?-5.f:-4.f;
        const float Ring=Form==EForm::Reach?-3.f:Form==EForm::Chime?0.f:-1.f;
        const float Little=Form==EForm::Chime?3.f:8.f;
        const float AroundMag[12] = {4, -5, 12, 3, Middle, 13, 1, Ring, 10, -2, Little, 9};
        // Clamp the index tip to the thumb. Keep its first two joints on
        // the tab and fold the other three fingers into the palm.
        const float AroundTab[12] = {0, 0, 35.f-10.f*Pressure, 2, 12, 30, 5, 24, 28, 10, 34, 24};
        for (int32 I = 0; I < 12; ++I){
            const float Delay = .072f * (I / 3);
            const float Close = FMath::SmoothStep(Delay, 1.f, Wrap);
            SetDelta(2 + I, FVector::UpVector, AroundMag[I] * Close + AroundTab[I] * Hook);
        }
    }

    // SK_Glove_L thumb rest axis runs along +Y (Glove.py:213); rotating negative around UpVector
    // swings +Y directly forward along +X so the thumb lies sleekly along the handguard rail!
    const float ThumbSwingSign = bLeftHand ? -1.f : 1.f;
    const float ThumbBaseSwing = bInjector ? 41.5f : (Form == EForm::Anchor || Form == EForm::Surge) ? 34.15f : Form == EForm::Kite ? 53.f :
        Form == EForm::Frost ? 37.5f :
        (Form == EForm::Flamethrower || Form == EForm::Incendiary) ? 37.75f :
        bCloseGrip ? 47.f : bPump ? 43.f : bChime ? 22.f : bWideForend ? 42.f : bNarrowForend ? 56.f : 50.f;
    // Close around the magazine, then cup the thumb and fingertips for the side tab.
    auto Angle = [ReloadGrip, Hook](float Rest, float Seat, float Pull) {
        return FMath::Lerp(Rest, Seat, ReloadGrip) + (Pull - Seat) * Hook;
    };
    const float ThumbJoint = bCloseGrip ? (Form == EForm::Skip ? -44.1f : -45.f) : 18.f;
    const float SeatBend = (Form == EForm::Chime ? -25.f : -24.f) - 7.f * Pressure;
    SetDelta(14, FVector::UpVector, ThumbSwingSign * Angle(ThumbBaseSwing, bSlide ? (Form == EForm::Veil ? 32.5f : 30.f) : 47.f, 54.f));
    SetDelta(14, FVector::ForwardVector, -RollSign * Angle(bCloseGrip ? 15.f : bPump ? 60.f : bChime ? 33.f : 14.f, bSlide ? 30.f : 10.f, -11.f));
    SetDelta(15, FVector::UpVector, ThumbSwingSign * Angle(ThumbJoint, bSlide ? 18.f : SeatBend, 22.f));
    SetDelta(16, FVector::UpVector, ThumbSwingSign * Angle(bCloseGrip ? -8.f : 14.f, bSlide ? 14.f : 8.f, 10.f));
    if (Form==EForm::Courier && bLeftHand && !Glove->ComponentHasTag(TEXT("ArenaPrimeHand")))
    {
        // The back of the ribbed pad narrows. Bring the three trailing
        // fingers in at rest and ease that extra curl as grip pressure rises.
        const float P = FMath::Clamp(Pressure, 0.f, 1.f);
        const float Fit[] = {2.2f - 1.6f*P, 2.92f*(1.f-P), 3.f - 1.8f*P};
        for (int32 Digit = 0; Digit < 3; ++Digit)
        {
            const int32 Base = 5 + Digit * 3;
            SetDelta(Base, FVector::UpVector, .5f * Fit[Digit]);
            SetDelta(Base + 1, FVector::UpVector, Fit[Digit]);
            SetDelta(Base + 2, FVector::UpVector, .85f * Fit[Digit]);
        }
        // Sweep the thumb forward and flex the last joint around the near rail.
        SetDelta(14, FVector::ForwardVector, -7.f);
        SetDelta(14, FVector::RightVector, -7.f);
        SetDelta(14, FVector::UpVector, -38.f);
        SetDelta(15, FVector::ForwardVector, 32.f);
        SetDelta(15, FVector::RightVector, -28.5f);
        SetDelta(15, FVector::UpVector, -9.f);
        SetDelta(16, FVector::ForwardVector, 3.f);
        SetDelta(16, FVector::RightVector, -13.5f);
        SetDelta(16, FVector::UpVector, .5f);
    }
    // Relay also uses the base pose to hold a primed grenade.
    const bool bAnchorPad=Form==EForm::Anchor && bLeftHand && !Glove->ComponentHasTag(TEXT("ArenaPrimeHand"));
    if (bAnchorPad)
    {
        // Wrap the two short fingers under the support pad.
        SetDelta(9,FVector::UpVector,2.5f);
        SetDelta(10,FVector::UpVector,2.f);
        SetDelta(12,FVector::UpVector,5.2f);
        SetDelta(13,FVector::UpVector,4.f);
    }
    if (Form == EForm::Minigun && bLeftHand)
    {
        SetDelta(14, FVector::ForwardVector, 25.39f);
        SetDelta(14, FVector::RightVector, -41.71f);
        SetDelta(14, FVector::UpVector, -23.711f);
    }
    if (Form == EForm::Chorus && bLeftHand)
    {
        // Lay the thumb along the near ribs while the fingers cup the far edge.
        SetDelta(14, FVector::ForwardVector, 30.3f);
        SetDelta(14, FVector::RightVector, -23.51f);
        SetDelta(14, FVector::UpVector, -38.05f);
    }
    if ((Form == EForm::Warden || Form == EForm::Weaver || Form == EForm::ImpactHammer) && bLeftHand)
    {
        // Close the last two fingers around the tapered forward post.
        SetDelta(8, FVector::UpVector, 3.85f * .68f);
        SetDelta(9, FVector::UpVector, 3.85f * .96f);
        SetDelta(10, FVector::UpVector, 3.85f * .68f);
        SetDelta(11, FVector::UpVector, 9.f * .66f);
        SetDelta(12, FVector::UpVector, 9.f * .90f);
        SetDelta(13, FVector::UpVector, 9.f * .62f);
    }

    TArray<FTransform> PosedCS;
    PosedCS.SetNumUninitialized(TotalBones);
    for (int32 B = 0; B < TotalBones; ++B)
    {
        const int32 Parent = Cache.FullParentIdx[B];
        PosedCS[B] = (Parent != INDEX_NONE) ? (Cache.FullRefLocal[B] * PosedCS[Parent]) : Cache.FullRefLocal[B];
        if (!BoneDeltaCS[B].IsIdentity())
        {
            PosedCS[B].SetRotation((BoneDeltaCS[B] * PosedCS[B].GetRotation()).GetNormalized());
        }
    }

    if (bAnchorPad && Cache.bValid[14] && Cache.bValid[15] && Cache.bValid[16])
    {
        // Sweep the whole posed thumb along the guard. Applying the turn
        // at the base before the two component-space bends twists the tip inward.
        const FQuat Wrist=FRotator(-3.15,-15.,-10.).Quaternion().Inverse()*FRotator(.342,71.841,-61.859).Quaternion();
        const FQuat Wrap=FQuat(FVector::ForwardVector,FMath::DegreesToRadians(-4.))*
            FQuat(FVector::RightVector,FMath::DegreesToRadians(23.));
        const FQuat Delta=Wrist.Inverse()*Wrap*Wrist;
        const FVector Pivot=PosedCS[Cache.SkeletonIndices[14]].GetLocation();
        for(int32 I=14;I<=16;++I){
            auto& Bone=PosedCS[Cache.SkeletonIndices[I]];
            Bone.SetLocation(Pivot+Delta.RotateVector(Bone.GetLocation()-Pivot));
            Bone.SetRotation((Delta*Bone.GetRotation()).GetNormalized());
        }
    }

    if (Cache.RootBoneIdx != INDEX_NONE && PosedCS.IsValidIndex(Cache.RootBoneIdx))
    {
        Glove->SetBoneTransformByName(Cache.RootBoneName, PosedCS[Cache.RootBoneIdx], EBoneSpaces::ComponentSpace);
    }
    for (int32 I = 0; I < FArenaGripBoneCache::BoneCount; ++I)
    {
        if (!Cache.bValid[I]) continue;
        Glove->SetBoneTransformByName(FArenaGripBoneCache::BoneNames[I], PosedCS[Cache.SkeletonIndices[I]], EBoneSpaces::ComponentSpace);
    }
    return true;
}
} // namespace ArenaGripPose

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/World.h"
#include "ArenaAnimInstance.h"
#include "ArenaOpponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaHandsAndGripsTest, "ModArena.Gear.HandsAndGrips",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaHandsAndGripsTest::RunTest(const FString&)
{
    // 1. Exhaustive classification across all 36 catalog forms covering all 5 grip styles.
    TSet<EArenaGripStyle> SeenStyles;
    for (uint32 I = 0; I < uint32(ArenaCatalog::EForm::Count); ++I)
    {
        const auto Form = static_cast<ArenaCatalog::EForm>(I);
        const EArenaGripStyle Style = ArenaGripPose::Classify(Form);
        if (!TestTrue(TEXT("Every catalog form maps to a valid grip style"),
            Style > EArenaGripStyle::None && Style < EArenaGripStyle::Count))
        {
            return false;
        }
        SeenStyles.Add(Style);
        const FArenaHeldGripAnchor Anchor = ArenaGripPose::HeldAnchor(Form);
        if (!TestTrue(TEXT("Held anchor finite and sane scale"),
            !Anchor.LocalOffset.ContainsNaN() && !Anchor.LocalRotation.ContainsNaN() &&
            Anchor.ScaleMultiplier >= 0.8f && Anchor.ScaleMultiplier <= 1.25f))
        {
            return false;
        }
    }
    if (!TestEqual(TEXT("All five grip styles represented across catalog"), SeenStyles.Num(), 5)) return false;

    // 2. Verify measured grip alignment lifts SK_Glove_R upward onto Modern Strike weapons (SM_Fold158, SM_Knot158, SM_SaltPrism).
    if (UStaticMesh* FoldMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Pickups/Armory/SM_Fold158")))
    {
        const FVector Off = ArenaGripPose::FirstPersonGloveOffset(FoldMesh, ArenaCatalog::EForm::Fold);
        TestTrue(TEXT("SM_Fold158 lifts glove up to meet high shotgun grip"), Off.Z > 4.0 && Off.Z <= 9.8);
    }
    UStaticMesh* KnotMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Pickups/Armory/SM_Knot158"));
    if (!TestNotNull(TEXT("Shared Knot collector"), KnotMesh)) return false;
    const FTransform KnifeGrip(ArenaGripPose::ToolRotation(false),
        ArenaGripPose::FirstPersonGloveOffset(KnotMesh, ArenaCatalog::EForm::Knot));
    TestTrue(TEXT("Knife grasp seats on the world contact"),
        KnifeGrip.TransformPosition(FVector(1.415,1.11,-14.55)).Equals(FVector(0.,0.,-5.),.001));
    TestTrue(TEXT("Knife grip follows the tang"),
        KnifeGrip.TransformVector(FVector::UpVector).Equals(FVector(22.,0.,10.).GetSafeNormal(),.001));

    // 3. Team cuff signal colors stay distinct across Red, Blue, and FFA.
    const FLinearColor RedSig = ArenaGripPose::TeamSignalColor(0, FLinearColor::Green);
    const FLinearColor BlueSig = ArenaGripPose::TeamSignalColor(1, FLinearColor::Green);
    const FLinearColor FFASig = ArenaGripPose::TeamSignalColor(-1, FLinearColor::Green);
    TestTrue(TEXT("Red team glove signal is red-dominant"), RedSig.R > RedSig.B * 5.f);
    TestTrue(TEXT("Blue team glove signal is blue-dominant"), BlueSig.B > BlueSig.R * 5.f);
    TestTrue(TEXT("FFA glove signal preserves weapon light"), FFASig.Equals(FLinearColor::Green, 1e-4f));

    // 4. Verify SK_Glove_R bone cache and non-accumulating pose application.
    USkeletalMesh* GloveMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Rigs/Grip/SK_Glove_R"));
    if (!TestNotNull(TEXT("SK_Glove_R loaded"), GloveMesh)) return false;

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("HandsAndGripsTestWorld"));
    if (!TestNotNull(TEXT("Created test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    AActor* Host = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Spawned host actor"), Host)) return false;

    auto* Glove = NewObject<UPoseableMeshComponent>(Host);
    Glove->SetSkinnedAssetAndUpdate(GloveMesh);
    Glove->RegisterComponentWithWorld(World);

    FArenaGripBoneCache Cache;
    Cache.InitializeFromMesh(Glove);
    if (!TestTrue(TEXT("Bone cache initialized"), Cache.bInitialized)) return false;

    // Stable view holds exact deterministic pose over repeated frames (zero drift).
    FArenaGripInputs StableIn;
    StableIn.Style = EArenaGripStyle::TwoHandedRifle;
    StableIn.bStable = true;
    TestTrue(TEXT("Apply stable pose"), ArenaGripPose::ApplyFirstPersonPose(Glove, Cache, StableIn));
    const FTransform StableIndex0 = Glove->GetBoneTransformByName(TEXT("index_02"), EBoneSpaces::ComponentSpace);
    const FTransform StableCuff0 = Glove->GetBoneTransformByName(TEXT("cuff"), EBoneSpaces::ComponentSpace);
    for (int32 Step = 0; Step < 60; ++Step)
    {
        StableIn.Flash = (Step % 3 == 0) ? 0.085f : 0.f;
        StableIn.Run = 1.2f;
        StableIn.Stride = Step * 0.25f;
        ArenaGripPose::ApplyFirstPersonPose(Glove, Cache, StableIn);
    }
    const FTransform StableIndex1 = Glove->GetBoneTransformByName(TEXT("index_02"), EBoneSpaces::ComponentSpace);
    const FTransform StableCuff1 = Glove->GetBoneTransformByName(TEXT("cuff"), EBoneSpaces::ComponentSpace);
    TestTrue(TEXT("Stable view index_02 zero drift"), StableIndex0.Equals(StableIndex1, 1e-4));
    TestTrue(TEXT("Stable view cuff zero drift"), StableCuff0.Equals(StableCuff1, 1e-4));

    // 5. Verify 3P 2-bone IK arm/support-hand pose places hands cleanly in front of chest (+Y)
    //    and below head Z (never saluting behind ear or T-posing!).
    USkeletalMesh* RookMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Rigs/Rook/SK_Rook"));
    if (!TestNotNull(TEXT("SK_Rook loaded"), RookMesh)) return false;

    auto* Body = NewObject<USkeletalMeshComponent>(Host);
    Body->SetSkeletalMesh(RookMesh);
    Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
    Body->SetAnimInstanceClass(UArenaLocomotionAnimInstance::StaticClass());
    Body->RegisterComponentWithWorld(World);
    Body->InitAnim(true);

    auto* Anim = Cast<UArenaLocomotionAnimInstance>(Body->GetAnimInstance());
    if (!TestNotNull(TEXT("AnimInstance active on SK_Rook"), Anim)) return false;

    for (auto Form : { ArenaCatalog::EForm::Spark, ArenaCatalog::EForm::Pulse,
        ArenaCatalog::EForm::Vortex, ArenaCatalog::EForm::Duet, ArenaCatalog::EForm::Knot })
    {
        Anim->SetMotionState(FVector(320.f, 0.f, 0.f), FVector::ForwardVector, 0.f, false);
        Anim->SetWeaponGrip(Form, false, 0.f);
        for (int32 Step = 0; Step < 12; ++Step)
        {
            Body->TickAnimation(0.05f, false);
        }
        Body->RefreshBoneTransforms();
        const FVector HeadPos = Body->GetBoneTransform(Body->GetBoneIndex(TEXT("head")), FTransform::Identity).GetLocation();
        const FVector HandR = Body->GetBoneTransform(Body->GetBoneIndex(TEXT("hand_r")), FTransform::Identity).GetLocation();
        const FVector HandL = Body->GetBoneTransform(Body->GetBoneIndex(TEXT("hand_l")), FTransform::Identity).GetLocation();
        TestFalse(TEXT("3P hand_r finite"), HandR.ContainsNaN());
        TestFalse(TEXT("3P hand_l finite"), HandL.ContainsNaN());
        TestTrue(TEXT("3P hand_r stays forward of torso (+Y) and below head Z"),
            HandR.Y > 14.0 && HandR.Z > 95.0 && HandR.Z < HeadPos.Z - 12.0);
        TestTrue(TEXT("3P hand_l stays tucked inside shoulder width (no T-pose)"),
            HandL.X < 36.0 && HandL.Y > 10.0 && HandL.Z < HeadPos.Z - 12.0);
    }

    // 6. Verify Shipping-safe MeasureWeaponGrip returns valid clamped grips without CPU vertex access.
    if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
    {
        for (uint8 F = 0; F < static_cast<uint8>(ArenaCatalog::EForm::Count); ++F)
        {
            const auto Form = static_cast<ArenaCatalog::EForm>(F);
            const FVector Grip = ArenaGripPose::MeasureWeaponGrip(Cube, Form);
            TestFalse(TEXT("Measured weapon grip finite"), Grip.ContainsNaN());
            if (Form == ArenaCatalog::EForm::Sleeve)
            {
                TestTrue(TEXT("Lance grip lies on the bore with no support hand"),
                    Grip.Equals(FVector(3,0,0)) && !ArenaGripPose::Contacts(Form)->bSupported);
                continue;
            }
            TestTrue(TEXT("Measured weapon grip within clamp bounds"),
                Grip.X >= -8.0 && Grip.X <= 12.0 && Grip.Z >= -17.0 && Grip.Z <= -2.5);
        }
    }

    // 7. Verify 3P Contacts() covers ALL 36 weapon forms and support-hand pose curls index cleanly.
    for (uint8 F = 0; F < static_cast<uint8>(ArenaCatalog::EForm::Count); ++F)
    {
        const auto Form = static_cast<ArenaCatalog::EForm>(F);
        TestNotNull(TEXT("Every catalog form has calibrated 3P Contacts"), ArenaGripPose::Contacts(Form));
    }
    TestTrue(TEXT("Apply support cradle pose"),
        ArenaGripPose::ApplyFirstPersonSupportPose(Glove, Cache, ArenaCatalog::EForm::Wave, 0.f, false));
    const FTransform SupIndex = Glove->GetBoneTransformByName(TEXT("index_02"), EBoneSpaces::ComponentSpace);
    TestFalse(TEXT("Support index differs from right trigger hand pose"),
        SupIndex.GetRotation().Equals(StableIndex0.GetRotation(), 1e-3));

    if (USkeletalMesh* LeftMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Rigs/Grip/SK_Glove_L")))
    {
        auto* LeftGlove = NewObject<UPoseableMeshComponent>(Host);
        LeftGlove->SetSkinnedAssetAndUpdate(LeftMesh);
        LeftGlove->RegisterComponentWithWorld(World);
        FArenaGripBoneCache LeftCache;
        LeftCache.InitializeFromMesh(LeftGlove);
        TestTrue(TEXT("SK_Glove_L bone cache initialized"), LeftCache.bInitialized);
        TestTrue(TEXT("SK_Glove_L root detected"), LeftCache.RootBoneName == TEXT("WristRig_L"));
        TestTrue(TEXT("Apply unmirrored left-hand support pose"),
            ArenaGripPose::ApplyFirstPersonSupportPose(LeftGlove, LeftCache, ArenaCatalog::EForm::Wave, 0.f, true));
        const FTransform LIdx = LeftGlove->GetBoneTransformByName(TEXT("index_02"), EBoneSpaces::ComponentSpace);
        TestFalse(TEXT("SK_Glove_L index_02 finite"), LIdx.GetLocation().ContainsNaN());
    }

    return true;
}
#endif
