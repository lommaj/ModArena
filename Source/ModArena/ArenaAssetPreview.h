#pragma once

#include "CoreMinimal.h"

class UWorld;
struct FArenaAssetEntry;
struct FSlateBrush;

// Owned by the local browser. The returned brush is borrowed until the next
// selection. Selection never instantiates a gameplay actor in the match.
class FArenaAssetPreview
{
public:
    explicit FArenaAssetPreview(UWorld* World);
    ~FArenaAssetPreview();

    void Select(const FArenaAssetEntry& Entry);
    const FSlateBrush* Brush() const;
    FString Status() const;
    FString LoadedPath() const;
    TConstArrayView<int16> AudioSamples() const;
    bool CanOrbit() const;
    bool CanPlay() const;
    bool Playing() const;
    void TogglePlay();
    void Orbit(float YawDeltaDegrees,float PitchDeltaDegrees);
    void Zoom(float Multiplier);
    void Reset();
    void Tick(float DeltaSeconds);

private:
    struct FState;
    TUniquePtr<FState> State;
};
