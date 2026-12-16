#pragma once

#include "ArenaMode.h"

// The live HUD uses edge anchors on a minimum 1440 x 810 surface. The
// standings are centered in that surface even at 4:3 or on an ultrawide.
namespace ArenaLiveLayout
{
constexpr float ObjectiveX=24, ObjectiveY=80, ObjectiveW=352, ObjectiveH=80;
constexpr float CenterHalf=320, SettingsTop=80, SettingsHeight=74;
constexpr float NoticeHeight=24;
inline float NoticeTop(bool Settings){return Settings?SettingsTop+SettingsHeight+2:SettingsTop;}
inline float VoteCenter(float Height,bool Standings){return Standings?(Height-810)*.5f+28:Height-179;}

inline bool MarkerClear(float Width,float Height,float X,float Y,float Margin,bool Alert,bool Settings)
{
    if(X<Margin || X>Width-Margin || Y<165 || Y>Height-168) return false;
    if(X+Margin>Width-390 && Y<270) return false;
    if(Alert && FMath::Abs(X-Width*.5f)<CenterHalf+Margin && Y-5<NoticeTop(Settings)+NoticeHeight) return false;
    return true;
}

struct FRoute
{
    FString Title;
    FVector At=FVector::ZeroVector;
    bool Directed=false;
};

inline FRoute Route(TConstArrayView<FArenaFlag> Flags,int32 Team,int32 Viewer)
{
    if(Flags.Num()!=2 || (Team!=0 && Team!=1) || Viewer<0) return {};
    const auto& Own=Flags[Team];
    const auto& Other=Flags[1-Team];
    // A capture requires our flag at home, even when we are the carrier.
    if(!Own.Home()) return {Own.Carrier>=0?TEXT("STOP THEIR CARRIER"):TEXT("RETURN OUR FLAG"),Own.Position,true};
    if(Other.Carrier==Viewer) return {TEXT("DELIVER TO BASE"),Own.Capture,true};
    if(Other.Carrier>=0) return {TEXT("ESCORT OUR CARRIER"),Other.Position,true};
    if(!Other.Home()) return {TEXT("GRAB DROPPED FLAG"),Other.Position,true};
    return {Team?TEXT("TAKE RED FLAG"):TEXT("TAKE BLUE FLAG"),Other.Position,true};
}

// Read the replicated server clock. On a late packet keep the flag away
// from home until the next authoritative flag update confirms its return.
inline FString Status(const FArenaFlag& Flag,float Now,int32 Viewer)
{
    if(Flag.Home()) return TEXT("HOME");
    if(Flag.Carrier>=0) return Flag.Carrier==Viewer?TEXT("YOU CARRY"):TEXT("CARRIED");
    const int32 Left=FMath::CeilToInt(Flag.ReturnAt-Now);
    return Left>0?FString::Printf(TEXT("DROPPED  /  %ds"),Left):FString(TEXT("RETURNING"));
}

// Keep the unique suffix on two otherwise identical wide aliases. Width
// includes the prefix so the status cannot disappear behind a long name.
inline FString Carrier(const FString& Name,TFunctionRef<bool(const FString&)> Fits)
{
    const FString Prefix=TEXT("WITH  ");
    if(Fits(Prefix+Name)) return Prefix+Name;
    for(int32 N=Name.Len()-5;N>0;--N){
        const FString Label=Prefix+Name.Left(N)+TEXT("...")+Name.Right(3);
        if(Fits(Label)) return Label;
    }
    return TEXT("CARRIED");
}
}
