#include "ArenaFacialMotion.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

float FArenaFacialState::NextRand01()
{
    // Deterministic LCG so contestants blink organically out of phase without global RNG drift.
    RngState = RngState * 1664525u + 1013904223u;
    return float((RngState >> 8) & 0x00FFFFFFu) / float(0x01000000u);
}

void FArenaFacialState::ResetForSpawn(int32 Seed)
{
    LifeState = EArenaFaceLifeState::Alive;
    BlinkAlpha = 0.f;
    BlinkPhase = -1.f;
    GazeYawDeg = 0.f;
    GazePitchDeg = 0.f;
    BrowTension = 0.f;
    bPendingDoubleBlink = false;
    RngState = uint32(Seed * 2654435761u) ^ 0x9E3779B9u;
    if (RngState == 0u) RngState = 1337u;
    BreathPhase = NextRand01() * UE_TWO_PI;
    BlinkTimer = 1.8f + NextRand01() * 2.6f;
}

void FArenaFacialState::Update(float Dt, EArenaFaceLifeState InLife, float TargetGazeYawDeg, float TargetGazePitchDeg, float HurtAlpha)
{
    const float SafeDt = FMath::Clamp(Dt, 0.f, 0.1f);
    const EArenaFaceLifeState PrevLife = LifeState;
    LifeState = InLife;

    // Frozen contestants hold exact blink, gaze, and expression posture until thawed.
    if (LifeState == EArenaFaceLifeState::Frozen)
    {
        return;
    }

    // Eliminated contestants smoothly close eyes and relax gaze/tension.
    if (LifeState == EArenaFaceLifeState::Eliminated)
    {
        BlinkPhase = -1.f;
        bPendingDoubleBlink = false;
        BlinkAlpha = FMath::FInterpTo(BlinkAlpha, 1.f, SafeDt, 14.f);
        GazeYawDeg = FMath::FInterpTo(GazeYawDeg, 0.f, SafeDt, 8.f);
        GazePitchDeg = FMath::FInterpTo(GazePitchDeg, 0.f, SafeDt, 8.f);
        BrowTension = FMath::FInterpTo(BrowTension, 0.f, SafeDt, 8.f);
        return;
    }

    // Thawed or restored back to Alive: immediately open eyes cleanly if coming from Eliminated.
    if (PrevLife == EArenaFaceLifeState::Eliminated)
    {
        BlinkAlpha = 0.f;
        BlinkPhase = -1.f;
        BlinkTimer = 2.2f + NextRand01() * 2.0f;
    }

    BreathPhase = FMath::Fmod(BreathPhase + SafeDt * 1.35f, UE_TWO_PI);

    // Clamp gaze within anatomical limits so hair, beard, and facial contour attachments never clip.
    const float ClampedYaw = FMath::Clamp(FRotator::NormalizeAxis(TargetGazeYawDeg), -26.f, 26.f);
    const float ClampedPitch = FMath::Clamp(FRotator::NormalizeAxis(TargetGazePitchDeg), -18.f, 18.f);
    GazeYawDeg = FMath::FInterpTo(GazeYawDeg, ClampedYaw, SafeDt, 10.f);
    GazePitchDeg = FMath::FInterpTo(GazePitchDeg, ClampedPitch, SafeDt, 10.f);
    BrowTension = FMath::FInterpTo(BrowTension, FMath::Clamp(HurtAlpha, 0.f, 1.f), SafeDt, 9.f);

    // Natural 140ms blink envelope (55ms close, 25ms hold, 60ms open) every 2.8-5.2s.
    constexpr float BlinkDuration = 0.14f;
    if (BlinkPhase >= 0.f)
    {
        BlinkPhase += SafeDt;
        if (BlinkPhase >= BlinkDuration)
        {
            BlinkPhase = -1.f;
            BlinkAlpha = 0.f;
            if (bPendingDoubleBlink)
            {
                bPendingDoubleBlink = false;
                BlinkTimer = 0.18f;
            }
            else
            {
                BlinkTimer = 2.8f + NextRand01() * 2.4f;
            }
        }
        else if (BlinkPhase < 0.055f)
        {
            const float T = BlinkPhase / 0.055f;
            BlinkAlpha = T * T * (3.f - 2.f * T);
        }
        else if (BlinkPhase < 0.080f)
        {
            BlinkAlpha = 1.f;
        }
        else
        {
            const float T = (BlinkPhase - 0.080f) / 0.060f;
            BlinkAlpha = 1.f - (T * T * (3.f - 2.f * T));
        }
    }
    else
    {
        BlinkAlpha = FMath::FInterpTo(BlinkAlpha, 0.f, SafeDt, 18.f);
        BlinkTimer -= SafeDt;
        if (BlinkTimer <= 0.f)
        {
            BlinkPhase = 0.f;
            bPendingDoubleBlink = NextRand01() < 0.18f;
        }
    }
}

float FArenaFacialState::EffectiveGazeYawDeg() const
{
    const float IdleScan = (LifeState == EArenaFaceLifeState::Alive) ? (1.1f * FMath::Sin(BreathPhase * 0.7f)) : 0.f;
    return FMath::Clamp(GazeYawDeg + IdleScan, -26.f, 26.f);
}

float FArenaFacialState::EffectiveGazePitchDeg() const
{
    const float IdleBreath = (LifeState == EArenaFaceLifeState::Alive) ? (0.85f * FMath::Sin(BreathPhase)) : 0.f;
    return FMath::Clamp(GazePitchDeg + IdleBreath, -18.f, 18.f);
}

namespace ArenaFacialMotion
{
FLinearColor OpenEyeTint(uint32 AppearanceStyle)
{
    static const FLinearColor Eyes[4] = {
        { 1.00f, 0.98f, 0.95f, 1.f },
        { 0.96f, 0.99f, 1.02f, 1.f },
        { 1.02f, 0.99f, 0.94f, 1.f },
        { 0.95f, 0.97f, 1.00f, 1.f }
    };
    return Eyes[AppearanceStyle % 4u];
}

FLinearColor EyelidSkinTint(uint32 AppearanceStyle)
{
    // Matches ArenaOpponent::Dress skin palette tones darkened slightly for eyelid crease shading.
    static const FLinearColor Lids[4] = {
        { 0.62f, 0.54f, 0.47f, 1.f },
        { 0.64f, 0.65f, 0.68f, 1.f },
        { 0.70f, 0.71f, 0.73f, 1.f },
        { 0.84f, 0.77f, 0.72f, 1.f }
    };
    return Lids[AppearanceStyle % 4u];
}

void ApplyMaterials(USkeletalMeshComponent* Mesh, const FArenaFacialState& State, uint32 AppearanceStyle)
{
    if (!IsValid(Mesh) || !Mesh->GetWorld() || Mesh->GetWorld()->GetNetMode() == NM_DedicatedServer) return;
    const int32 EyeIdx = Mesh->GetMaterialIndex(TEXT("Eyes"));
    if (EyeIdx != INDEX_NONE)
    {
        UMaterialInstanceDynamic* EyeMat = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(EyeIdx));
        if (!EyeMat) EyeMat = Mesh->CreateDynamicMaterialInstance(EyeIdx);
        if (EyeMat)
        {
            const float B = FMath::Clamp(State.BlinkAlpha, 0.f, 1.f);
            const FLinearColor Tint = FMath::Lerp(OpenEyeTint(AppearanceStyle), EyelidSkinTint(AppearanceStyle), B);
            EyeMat->SetVectorParameterValue(TEXT("Tint"), Tint);
            EyeMat->SetScalarParameterValue(TEXT("Rough"), FMath::Lerp(0.15f, 0.68f, B));
        }
    }
    const int32 BrowIdx = Mesh->GetMaterialIndex(TEXT("Brows"));
    if (BrowIdx != INDEX_NONE)
    {
        if (UMaterialInstanceDynamic* BrowMat = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(BrowIdx)))
        {
            const float Tension = FMath::Clamp(State.BrowTension, 0.f, 1.f);
            BrowMat->SetScalarParameterValue(TEXT("Rough"), FMath::Lerp(0.72f, 0.52f, Tension));
        }
    }
}

void ResetMaterialsToOpen(USkeletalMeshComponent* Mesh, uint32 AppearanceStyle)
{
    FArenaFacialState Neutral;
    Neutral.BlinkAlpha = 0.f;
    Neutral.BrowTension = 0.f;
    ApplyMaterials(Mesh, Neutral, AppearanceStyle);
}
} // namespace ArenaFacialMotion

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/World.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "ArenaAnimInstance.h"
#include "ArenaOpponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFacialMotionAndLODsTest, "ModArena.Cast.FacialMotionAndLODs",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaFacialMotionAndLODsTest::RunTest(const FString&)
{
    // 1. Verify 3-tier distance LODs on both SK_Rook and SK_RookSleeves preserving all 10 material slots.
    for (const TCHAR* MeshPath : { TEXT("/Game/Rigs/Rook/SK_Rook"), TEXT("/Game/Rigs/Rook/SK_RookSleeves") })
    {
        USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, MeshPath);
        if (!TestNotNull(FString::Printf(TEXT("Loaded %s"), MeshPath), Mesh)) return false;

        const FSkeletalMeshRenderData* RenderData = Mesh->GetResourceForRendering();
        if (!TestNotNull(FString::Printf(TEXT("%s has render data"), MeshPath), RenderData)) return false;
        const int32 NumLODs = RenderData->LODRenderData.Num();
        if (!TestTrue(FString::Printf(TEXT("%s has at least 3 LODs (found %d)"), MeshPath, NumLODs), NumLODs >= 3))
        {
            return false;
        }
        const uint32 Verts0 = RenderData->LODRenderData[0].GetNumVertices();
        const uint32 Verts1 = RenderData->LODRenderData[1].GetNumVertices();
        const uint32 Verts2 = RenderData->LODRenderData[2].GetNumVertices();
        TestTrue(FString::Printf(TEXT("%s monotonic LOD vertex reduction (%u > %u > %u)"), MeshPath, Verts0, Verts1, Verts2),
            Verts0 > Verts1 && Verts1 > Verts2 && Verts2 >= 1000);
        TestEqual(FString::Printf(TEXT("%s preserves all 10 material slots"), MeshPath), Mesh->GetMaterials().Num(), 10);
        for (int32 L = 0; L < 3; ++L)
        {
            TestEqual(FString::Printf(TEXT("%s LOD%d retains 10 render sections"), MeshPath, L),
                RenderData->LODRenderData[L].RenderSections.Num(), 10);
        }
    }

    // 2. Verify blink, gaze clamping, freeze lock, elimination close, and spawn restoration.
    FArenaFacialState Face;
    Face.ResetForSpawn(42);
    TestEqual(TEXT("Spawn starts Alive"), Face.LifeState, EArenaFaceLifeState::Alive);
    TestTrue(TEXT("Spawn opens eyes"), FMath::IsNearlyZero(Face.BlinkAlpha, 1e-4f));

    float PeakBlink = 0.f;
    bool SawReturnOpen = false;
    for (int32 I = 0; I < 360; ++I) // 6.0 seconds at 60 Hz
    {
        Face.Update(1.f / 60.f, EArenaFaceLifeState::Alive, 95.f, -75.f, 0.4f);
        PeakBlink = FMath::Max(PeakBlink, Face.BlinkAlpha);
        if (PeakBlink > 0.8f && Face.BlinkAlpha < 0.05f) SawReturnOpen = true;
    }
    TestTrue(TEXT("Natural blink closes and re-opens within 6s"), PeakBlink > 0.8f && SawReturnOpen);
    TestTrue(TEXT("Gaze yaw clamped within anatomical bounds"), FMath::Abs(Face.EffectiveGazeYawDeg()) <= 26.01f);
    TestTrue(TEXT("Gaze pitch clamped within anatomical bounds"), FMath::Abs(Face.EffectiveGazePitchDeg()) <= 18.01f);

    // Freeze locks blink & gaze cleanly.
    const float FrozenBlink = Face.BlinkAlpha;
    const float FrozenYaw = Face.GazeYawDeg;
    for (int32 I = 0; I < 120; ++I)
    {
        Face.Update(1.f / 60.f, EArenaFaceLifeState::Frozen, -20.f, 15.f, 0.f);
    }
    TestTrue(TEXT("Frozen holds blink unchanged"), FMath::IsNearlyEqual(Face.BlinkAlpha, FrozenBlink, 1e-5f));
    TestTrue(TEXT("Frozen holds gaze unchanged"), FMath::IsNearlyEqual(Face.GazeYawDeg, FrozenYaw, 1e-5f));

    // Elimination closes eyes cleanly.
    for (int32 I = 0; I < 60; ++I)
    {
        Face.Update(1.f / 60.f, EArenaFaceLifeState::Eliminated, 20.f, 10.f, 0.f);
    }
    TestTrue(TEXT("Eliminated closes eyelids"), Face.BlinkAlpha > 0.95f);

    // Restoration/spawn resets cleanly to open neutral eyes.
    Face.ResetForSpawn(99);
    TestEqual(TEXT("Restored to Alive"), Face.LifeState, EArenaFaceLifeState::Alive);
    TestTrue(TEXT("Restored eyelids open"), FMath::IsNearlyZero(Face.BlinkAlpha, 1e-4f));
    TestTrue(TEXT("Restored gaze neutral"), FMath::IsNearlyZero(Face.GazeYawDeg, 1e-4f));

    // 3. Verify all 4 appearances x both teams with UArenaLocomotionAnimInstance head gaze & eye materials.
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("FacialMotionTestWorld"));
    if (!TestNotNull(TEXT("Created facial test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    AActor* Host = World->SpawnActor<AActor>();
    USkeletalMesh* BaseMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Rigs/Rook/SK_Rook"));
    if (!TestNotNull(TEXT("Spawned host"), Host) || !TestNotNull(TEXT("Loaded SK_Rook"), BaseMesh)) return false;

    auto* Comp = NewObject<USkeletalMeshComponent>(Host);
    Comp->SetSkeletalMesh(BaseMesh);
    Comp->RegisterComponentWithWorld(World);

    for (int32 Style = 0; Style < 4; ++Style)
    {
        for (int32 Team : { 0, 1 })
        {
            ArenaOpponent::Dress(Comp, Style, Team);
            Comp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
            Comp->SetAnimInstanceClass(UArenaLocomotionAnimInstance::StaticClass());
            Comp->InitAnim(true);
            auto* Anim = Cast<UArenaLocomotionAnimInstance>(Comp->GetAnimInstance());
            if (!TestNotNull(TEXT("AnimInstance active on dressed Rook"), Anim)) return false;

            Anim->ResetFacialForSpawn(Style * 10 + Team);
            Anim->SetMotionState(FVector::ZeroVector, FVector::ForwardVector, 5.f, false);
            Anim->SetFacialState(EArenaFaceLifeState::Alive, 18.f, -8.f, 0.25f, uint32(Style));
            Comp->TickAnimation(0.25f, false);
            Comp->RefreshBoneTransforms();
            ArenaFacialMotion::ApplyMaterials(Comp, Anim->GetLocomotionProxy().Facial, uint32(Style));

            const FTransform HeadXform = Comp->GetBoneTransform(Comp->GetBoneIndex(TEXT("head")));
            TestFalse(TEXT("Head bone transform valid under gaze"), HeadXform.ContainsNaN());
            const int32 EyeSlot = Comp->GetMaterialIndex(TEXT("Eyes"));
            TestTrue(TEXT("Eyes dynamic material present"),
                EyeSlot != INDEX_NONE && Cast<UMaterialInstanceDynamic>(Comp->GetMaterial(EyeSlot)) != nullptr);
        }
    }

    return true;
}
#endif
