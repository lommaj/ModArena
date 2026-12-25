#pragma once

#include "CoreMinimal.h"

// Floor positions in centimetres. X runs from red to blue. Both bridge
// branches climb to a single saddle, leaving an open fissure at each base.
namespace FacingWorlds
{
inline constexpr double Crest=680;
inline constexpr double Lane=760;
inline constexpr double Foot=2800;
inline constexpr double Ridge=260;

// Both ends of each ribbon narrow toward the centreline. Emit the exact
// collision polygons to the art exchange as well as the game.
template<class Visit>
void Ribbons(Visit Emit)
{
    for(double S:{-1.,1.}){
        for(double K:{-1.,1.}){
            auto P=[&](double X,double Y){return FVector(S*X,K*Y,Crest*(Foot-X)/(Foot-Ridge));};
            Emit(TArray<FVector>{P(Foot,0),P(Foot,1260),P(1530,1580),P(1530,500)});
            Emit(TArray<FVector>{P(1530,500),P(1530,1580),P(Ridge,1260),P(Ridge,0)});
        }
        Emit(TArray<FVector>{{S*Foot,-1260,0},{S*3600,-1840,0},{S*5680,-1840,0},{S*6280,-1120,0},
            {S*6280,1120,0},{S*5680,1840,0},{S*3600,1840,0},{S*Foot,1260,0}});
    }
    Emit(TArray<FVector>{{-Ridge,-1260,Crest},{Ridge,-1260,Crest},{Ridge,1260,Crest},{-Ridge,1260,Crest}});
}
inline constexpr double Mid=1240;
inline constexpr double Roof=2990;

// A carrier killed above a fissure must return the flag immediately.
bool FindDrop(UWorld& World,const FCollisionQueryParams& Query,FVector& Position);

inline FVector Flag(double S){return {S*5320.,0.,0.};}
inline FVector Portal(double S,bool Upper){return {S*5050.,Upper?851.:-851.,0.};}
inline FVector Overwatch(double S){return {S*3630.,0.,Roof};}
inline FVector Start(double S,int32 Slot){
    return {S*(4050.+750.*((Slot/2)%3)),(Slot%2?-1.:1.)*S*1480.,0.};
}

template<class Visit>
void Paths(Visit Connect)
{
    for(double K:{-1.,1.}){
        Connect(TArray<FVector>{{-3070,K*Lane,0},{-Foot,K*Lane,0},{-Ridge,K*Lane,Crest},
            {0,K*Lane,Crest},{Ridge,K*Lane,Crest},{Foot,K*Lane,0},{3070,K*Lane,0}});
        for(double S:{-1.,1.}){
            Connect(TArray<FVector>{Flag(S),{S*5320,K*510,0},{S*4420,K*510,0},
                {S*3970,K*285,0},{S*3070,K*285,0},{S*3070,K*Lane,0},
                {S*3070,K*1240,0},{S*3450,K*1480,0},{S*4050,K*1480,0},{S*4800,K*1480,0},{S*5550,K*1480,0},
                {S*5950,K*1300,0},{S*6030,0,0}});
            Connect(TArray<FVector>{{S*3070,K*285,0},{S*3070,0,0}});
            // The portal is a terminal approach. Teleportation is one-way and
            // the actual receiver, never a graph edge, moves a runner upstairs.
            Connect(TArray<FVector>{{S*4420,K*510,0},{S*4780,K*690,0},Portal(S,K>0)});
        }
    }
    Connect(TArray<FVector>{{0,-Lane,Crest},{0,0,Crest},{0,Lane,Crest}});
}
}

