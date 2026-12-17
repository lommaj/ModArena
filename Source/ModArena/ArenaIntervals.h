#pragma once

#include "CoreMinimal.h"
#include "ArenaResources.h"

// API 5 records milliseconds in selected-slot order. Materialize absolute
// indices once so skipped slots never inherit a neighbor's action rate.
namespace ArenaIntervals
{
constexpr int32 Min=80;
constexpr int32 Max=3000;
constexpr int32 Count=2*ArenaResources::Slots;

inline bool Parse(const FString& Text,int32 Mask,TArray<int32>& Out)
{
    Out.Reset();
    if(Mask<=1 || Mask>=(1<<ArenaResources::Slots)-1 || !(Mask&1) || Text.Len()>79) return false;
    TArray<int32> Values;
    Values.SetNumZeroed(Count);
    int32 At=0;
    for(int32 I=0; I<Count; ++I){
        if(!(Mask&(1<<(I/2)))) continue;
        if(I && (At>=Text.Len() || Text[At++]!=(I%2?':':'|'))) return false;
        const int32 Start=At;
        if(At>=Text.Len() || Text[At]=='0') return false;
        while(At<Text.Len() && Text[At]>='0' && Text[At]<='9'){
            if(At-Start>=4) return false;
            Values[I]=Values[I]*10+Text[At++]-'0';
        }
        if(Values[I]<Min || Values[I]>Max) return false;
    }
    if(At!=Text.Len()) return false;
    Out=MoveTemp(Values);
    return true;
}

inline float Period(const TArray<int32>& Values,int32 Slot,bool Alternate,float Default)
{
    if(Values.Num()!=Count || Slot<0 || Slot>=ArenaResources::Slots) return Default;
    const int32 Ms=Values[2*Slot+int32(Alternate)];
    return Ms>=Min && Ms<=Max?Ms*.001f:Default;
}
}
