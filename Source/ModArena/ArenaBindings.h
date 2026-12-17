#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

// The original gameplay key is the action ID. Menu navigation and system
// shortcuts stay independent, even when they share a gameplay default.
struct FArenaBindings
{
    FKey Key(FKey Default) const;
    FString Hint(FKey Default) const;
    void Load();
    void Save() const;
    bool Assign(FKey Default,FKey NewKey,FString& Notice);

    static TArray<FKey> Choices();
    static TArray<FKey> Actions();
    static FString Label(FKey Default);
    static FString Display(FKey Key);

private:
    TMap<FKey,FKey> Overrides;
    FString Encode() const;
    void Decode(const FString& Layout);
    friend class FArenaBindingsTest;
};
