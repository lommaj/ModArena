#pragma once
#include "CoreMinimal.h"

class ARelayRunner;
class ARelayMode;
struct FPoseContext;

namespace RelayField
{
    bool NeedsCare(const ARelayRunner& Runner);
    int32 Treat(ARelayRunner& Patient,int32 Dose,bool Overheal,double Now);
    bool Infect(ARelayRunner& Medic,ARelayRunner& Victim,double Now,double Expires);
    int32 Scan(ARelayMode& Mode,ARelayRunner& Scout,double Range);
    void ApplyFeign(FPoseContext& Output,float Phase);
}
