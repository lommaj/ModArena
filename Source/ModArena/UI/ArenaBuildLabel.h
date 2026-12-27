#pragma once

#include "CoreMinimal.h"
#include "Misc/ConfigCacheIni.h"

namespace ArenaBuildLabel
{
// Read the same project setting that the release tooling stamps into the
// cooked config. Only editor runs carry the current review iteration.
inline const FString& Version()
{
    static const FString Value=[]{
        FString Number;
        if(GConfig) GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"),
            TEXT("ProjectVersion"),Number,GGameIni);
        return Number.IsEmpty()?FString(TEXT("UNVERSIONED")):FString(TEXT("v"))+Number;
    }();
    return Value;
}

inline const FString& Iteration()
{
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    static const FString Value(TEXT("PLAYTEST 117"));
#else
    static const FString Value;
#endif
    return Value;
}

inline const FString& Full()
{
    static const FString Value=Iteration().IsEmpty()?Version():Version()+TEXT("   /   ")+Iteration();
    return Value;
}
}
