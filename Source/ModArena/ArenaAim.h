#pragma once
#include "CoreMinimal.h"

class AArenaState;
class AArenaRunner;

namespace ArenaAim
{
// Input intent is separate from the weapon's damage class. In particular an
// instant rail shot is a primary attack, even though it uses heavy damage.
enum class EMode : uint8 { Zoom, Sights, Alternate };
EMode Mode(const AArenaState* State);
bool HasUtility(const AArenaRunner* Runner);
const TCHAR* Hint(EMode Kind);

struct FFocus
{
    float Blend=0;
    bool Toggled=false;
    int32 Kit=INDEX_NONE;
    EMode Kind=EMode::Zoom;

    void Reset(){*this=FFocus{};}
    float Step(EMode NewMode,int32 NewKit,bool Held,bool Pressed,float Dt,float NormalFov,bool Stable)
    {
        if(NewMode!=Kind || NewKit!=Kit){
            Reset();
            Kind=NewMode;
            Kit=NewKit;
        }
        if(Kind==EMode::Sights && Pressed) Toggled=!Toggled;
        const bool Active=Kind==EMode::Zoom?Held:Toggled;
        const float Duration=Kind==EMode::Zoom?.12f:.165f;
        Blend=Stable?float(Active):FMath::Clamp(Blend+(Active?Dt:-Dt)/Duration,0.f,1.f);
        const float Target=Kind==EMode::Zoom?35.f:Kit==2?24.f:Kit==4?42.f:Kit==7?NormalFov:FMath::Clamp(NormalFov*.74f,52.f,76.f);
        return FMath::Lerp(NormalFov,Target,Fraction());
    }
    float Fraction() const {return Blend*Blend*(3.f-2.f*Blend);}
    float Sights() const {return Kind==EMode::Sights?Fraction():0.f;}
    static float MouseRatio(float Current,float Normal)
    {
        if(Current>=Normal || Current<=0) return 1.f;
        return FMath::Tan(FMath::DegreesToRadians(Current*.5f))/FMath::Tan(FMath::DegreesToRadians(Normal*.5f));
    }
};
}
