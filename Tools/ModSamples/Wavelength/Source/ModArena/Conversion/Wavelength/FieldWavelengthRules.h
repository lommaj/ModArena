#pragma once
// Engine-independent rules shared by the actual mode, pawn, HUD and offline tests.
namespace FieldWavelength
{
    constexpr double Offset=520.;
    constexpr double Radius=190.;
    constexpr int Period=8;
    constexpr int Side(double Seconds) {return (int(Seconds)/Period)%2 ? 1 : -1;}
    constexpr bool InBay(double Seconds,double X,double Y)
    {
        const double DY=Y-Side(Seconds)*Offset;
        return X>=-Radius && X<=Radius && DY>=-Radius && DY<=Radius;
    }
    constexpr int Points(double Seconds,double X,double Y) {return InBay(Seconds,X,Y)?2:1;}
    constexpr float Lift(bool Active) {return Active?1.15f:1.f;}
    constexpr int Note(int ActiveSide) {return ActiveSide<0?440:660;}
}
