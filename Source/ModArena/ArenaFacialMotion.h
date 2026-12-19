#pragma once

#include "CoreMinimal.h"

class USkeletalMeshComponent;

enum class EArenaFaceLifeState : uint8
{
    Alive = 0,
    Frozen,
    Eliminated
};

// Lightweight deterministic facial blink, idle micro-expression, and coherent gaze
// state machine for human contestants (SK_Rook).
struct FArenaFacialState
{
    EArenaFaceLifeState LifeState = EArenaFaceLifeState::Alive;
    float BlinkAlpha = 0.f;          // 0 = eyes open, 1 = eyelids closed
    float BlinkTimer = 2.4f;         // seconds until next blink
    float BlinkPhase = -1.f;         // >= 0 while executing a 0.14s blink pulse
    float BreathPhase = 0.f;         // idle micro-motion phase (radians)
    float GazeYawDeg = 0.f;          // smoothed head/gaze yaw (-26..+26 deg)
    float GazePitchDeg = 0.f;        // smoothed head/gaze pitch (-18..+18 deg)
    float BrowTension = 0.f;         // 0 = calm idle, 1 = combat/hurt focus
    uint32 RngState = 1337u;
    bool bPendingDoubleBlink = false;

    void ResetForSpawn(int32 Seed);
    void Update(float Dt, EArenaFaceLifeState InLife, float TargetGazeYawDeg, float TargetGazePitchDeg, float HurtAlpha);

    float EffectiveGazeYawDeg() const;
    float EffectiveGazePitchDeg() const;

private:
    float NextRand01();
};

namespace ArenaFacialMotion
{
    // Base open-eye tint and closed-eyelid skin blend per contestant appearance (0..3).
    FLinearColor OpenEyeTint(uint32 AppearanceStyle);
    FLinearColor EyelidSkinTint(uint32 AppearanceStyle);

    // Apply current blink/expression parameters to M_Rook_Eyes and M_Rook_Brows slots.
    void ApplyMaterials(USkeletalMeshComponent* Mesh, const FArenaFacialState& State, uint32 AppearanceStyle);

    // Reset eye material to open neutral (used by ArenaOpponent::Dress & portrait setup).
    void ResetMaterialsToOpen(USkeletalMeshComponent* Mesh, uint32 AppearanceStyle);
}
