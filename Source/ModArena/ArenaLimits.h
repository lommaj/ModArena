#pragma once
#include "CoreMinimal.h"
#include "Kismet/GameplayStatics.h"

namespace ArenaLimits
{
// A bare zero deliberately disables the clock. Never turn invalid text into
// an untimed game, or silently accept a partially numeric value.
inline int32 Read(const FString& Options,const TCHAR* Key,int32 Default,int32 Maximum,bool& Invalid)
{
    if(!UGameplayStatics::HasOption(Options,Key)) return Default;
    const FString Text=UGameplayStatics::ParseOption(Options,Key);
    int32 Parsed=0;
    if(!Text.IsEmpty() && Text.Len()<=5 && LexTryParseString(Parsed,*Text) &&
       Parsed>=0 && Parsed<=Maximum && FString::FromInt(Parsed)==Text) return Parsed;
    Invalid=true;
    return Default;
}
}
