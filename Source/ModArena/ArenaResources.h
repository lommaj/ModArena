#pragma once

#include "CoreMinimal.h"

// The reviewed API 4 policy is indexed by physical slot, even for sparse
// catalogs. Only the authoritative rules hold it. Clients already receive
// their inventory and the pool's availability bits.
namespace ArenaResources
{
constexpr int32 Slots=9;
struct FPolicy
{
    int32 Mask=0;
    int32 Charges[Slots]={};
    int32 Seconds[Slots]={};
};

inline bool Parse(const FString& Data,int32 Mask,FPolicy& Out)
{
    Out=FPolicy{};
    // Same cardinality as the artwork contract. At least two selected slots,
    // at most eight, including the permanent starter in the first position.
    if(Mask<=1 || Mask>=(1<<Slots)-1 || !(Mask&1) || Data.Len()>8*6-1) return false;
    int32 At=0;
    auto Take=[&](TCHAR Expected){
        if(At>=Data.Len() || Data[At]!=Expected) return false;
        ++At;
        return true;
    };
    // Canonical unsigned decimal only. No surrounding whitespace, leading
    // zeros, signs, implicit terminators or overflowing conversions.
    auto Number=[&](int32& Value){
        if(At>=Data.Len() || Data[At]<'0' || Data[At]>'9') return false;
        Value=Data[At++]-'0';
        if(At<Data.Len() && Data[At]>='0' && Data[At]<='9'){
            if(!Value) return false;
            Value=Value*10+Data[At++]-'0';
        }
        return true;
    };
    FPolicy Next;
    for(int32 Slot=0;Slot<Slots;++Slot){
        if(!(Mask&(1<<Slot))) continue;
        if(Slot && !Take('|')) return false;
        int32& Charges=Next.Charges[Slot];
        int32& Seconds=Next.Seconds[Slot];
        if(!Number(Charges) || !Take(':') || !Number(Seconds)) return false;
        if((Slot==0 || Slot==3) ? Charges!=0 : Charges<1) return false;
        if(Slot==0 ? Seconds!=0 : (Seconds<2 || Seconds>60)) return false;
    }
    if(At!=Data.Len()) return false;
    Next.Mask=Mask;
    Out=Next;
    return true;
}

inline bool Valid(const FString& Data,int32 Mask)
{
    FPolicy Policy;
    return Parse(Data,Mask,Policy);
}
}
