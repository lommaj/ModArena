#pragma once
#include "CoreMinimal.h"

// Pattern position advances once per primary trigger. The client predicts
// only the reticle. The server computes the actual trajectory independently.
struct FSaltRecoil
{
    FVector2D Offset(double Now,int32 Kit,int32 Phase) const;
    FVector Fire(FVector Aim,double Now,int32 Kit,int32 Phase);
    static FVector Apply(FVector Aim,FVector2D Degrees);
private:
    int32 LastKit=INDEX_NONE, LastPhase=INDEX_NONE;
    double LastShot=-1., Step=0.;
    double Position(double Now,int32 Kit,int32 Phase) const;
};
