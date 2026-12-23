#pragma once
#include "RelayMode.h"

namespace RelayMenu
{
constexpr int32 Support=Relay::Count, Close=Support+1;
inline FKey Key(int32 Index)
{
    static const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
    static_assert(UE_ARRAY_COUNT(Keys)==Relay::Count);
    return Keys[Index];
}

// A centered 1440x810 reference surface leaves the flag status, clock,
// event feed, compact role strip and vitals clear at the minimum aspect.
struct FRect
{
    float X,Y,W,H;
    bool Contains(float U,float V) const {return U>=X && U<X+W && V>=Y && V<Y+H;}
};
inline FRect Target(int32 Action)
{
    if(Action==Support) return {418,594,604,48};
    if(Action==Close) return {889,181,133,41};
    return {418,250+36.f*Action,604,33};
}
inline int32 Hit(int32 Width,int32 Height,float X,float Y)
{
    const float S=FMath::Min(Width/1440.f,Height/810.f);
    if(S<=0) return INDEX_NONE;
    const float U=(X-Width*.5f)/S+720, V=(Y-Height*.5f)/S+405;
    for(int32 I=0;I<=Close;++I) if(Target(I).Contains(U,V)) return I;
    return INDEX_NONE;
}
}
