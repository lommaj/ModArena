#pragma once

#include "CoreMinimal.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"

namespace ArenaRoomLayout
{
struct FSeat
{
    FString Name;
    int32 Team;
    bool Host,Ready,Local;
};

struct FPalette
{
    FLinearColor Ink,Accent,Muted,Tile;
};

// Keep name, identity and readiness in separate columns. If a very wide
// name cannot fit at body size, retain the server's unique " #2" suffix.
inline FString FitName(UCanvas& Canvas,const FString& Name,float Width)
{
    auto Fits=[&](const FString& Value){
        float W=0,H=0;
        Canvas.TextSize(GEngine->GetMediumFont(),Value,W,H,1,1);
        return 18*W<=Width*H;
    };
    if(Name.Len()<=7 || Fits(Name)) return Name;
    const FString End=TEXT("...")+Name.Right(3);
    int32 Low=1,High=Name.Len()-7;
    while(Low<High){
        const int32 Mid=(Low+High+1)/2;
        if(Fits(Name.Left(Mid)+End)) Low=Mid;
        else High=Mid-1;
    }
    return Name.Left(Low)+End;
}

// All positions share the front end's 1440 x 810 design surface. The notice
// begins at 675. Reserve a fixed header for match rules, even at eight seats.
template<typename TBox,typename TText>
void Draw(UCanvas& Canvas,const FPalette& Colors,TConstArrayView<FSeat> Seats,int32 Bots,int32 Switches,
    const FString& Mode,const FString& Detail,const FString& Location,TBox&& Box,TText&& Text)
{
    constexpr int32 MaxRows=8;
    const int32 Visible=FMath::Min(Seats.Num(),MaxRows);
    Text(TEXT("CURRENT MATCH"),810,215,18,235,Colors.Accent);
    if(Bots>=0) Text(Bots?FString::Printf(TEXT("Reserved bot slots  /  %d"),Bots):FString(TEXT("Humans only")),
        1323,215,18,268,Colors.Muted,true);
    Text(Mode,808,260,40,516,Colors.Ink);
    Text(Detail,810,304,21,514,Colors.Muted);
    Text(Location,810,349,23,298,Colors.Ink);
    Text(Visible==Seats.Num()?FString(TEXT("WAITING ROOM")):FString::Printf(TEXT("SHOWING %d / %d"),Visible,Seats.Num()),
        1323,349,18,195,Colors.Accent,true);
    FString Rules;
    const TCHAR* Labels[]={TEXT("Low gravity"),TEXT("Double jump"),TEXT("Rocket jump"),TEXT("Penetration"),TEXT("Offhand grapple")};
    for(int32 I=0;I<5;++I) if(Switches&(1<<I)){
        if(!Rules.IsEmpty()) Rules+=TEXT(" / ");
        Rules+=Labels[I];
    }
    Text(Rules.IsEmpty()?FString(TEXT("Gameplay switches off")):Rules,810,393,18,514,Colors.Muted);

    // An oversized server should still identify the local player.
    const int32 LocalIndex=Seats.IndexOfByPredicate([](const FSeat& Seat){return Seat.Local;});
    const float Pitch=FMath::Min(41.f,232.f/FMath::Max(Visible,1));
    for(int32 I=0;I<Visible;++I){
        const auto& Seat=Seats[I==Visible-1 && LocalIndex>=Visible?LocalIndex:I];
        const float Top=434+I*Pitch,Mid=Top+(Pitch-2)*.5f;
        Box(784,Top,566,Pitch-2,Colors.Tile);
        const FLinearColor Color=Seat.Ready?Colors.Accent:Colors.Ink;
        if(Seat.Team>=0) Text(Seat.Team==0?TEXT("RED"):TEXT("BLUE"),798,Mid,18,64,Colors.Muted);
        const float Left=Seat.Team>=0?872:798;
        const float Width=(Seat.Local?1168:1224)-Left;
        Text(FitName(Canvas,Seat.Name,Width),Left,Mid,19,Width,Color);
        if(Seat.Local) Text(TEXT("YOU"),1176,Mid,18,50,Colors.Accent);
        Text(Seat.Host?TEXT("HOST"):Seat.Ready?TEXT("READY"):TEXT("WAITING"),1336,Mid,18,102,Color,true);
    }
}
}
