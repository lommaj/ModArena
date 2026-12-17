#pragma once
#include "ArenaMode.h"

namespace ArenaReticle
{
// Use the same center and flash displacement in the preview and live game.
// The renderer never reads or writes camera orientation or input.
template<typename FBox,typename FLine>
void Paint(float X,float Y,float S,bool HighHUD,bool Bold,float Flash,bool Hit,FBox Box,FLine Line)
{
    const FLinearColor Ink=HighHUD || Bold?FLinearColor::Black:FLinearColor(.004f,.009f,.018f,.8f);
    const FLinearColor Dot=HighHUD || Bold?FLinearColor::Yellow:FLinearColor(.08f,.85f,1);
    const FLinearColor Red=HighHUD || Bold?FLinearColor(1,.47f,.23f):FLinearColor(1,.12f,.035f);
    if(HighHUD || Bold){
        Box(FLinearColor::Black,X-5*S,Y-5*S,10*S,10*S);
        Box(FLinearColor::Yellow,X-3*S,Y-3*S,6*S,6*S);
    }
    const float Gap=((Bold?8.f:6.f)+Flash*90)*S;
    for(float D:{-1.f,1.f}){
        if(Bold){
            // Filled rectangles keep the end caps and the outline solid
            // even at low viewport resolutions.
            for(int I=0;I<2;++I){
                const float Half=(I?2.f:4.f)*S;
                const float Span=(I?5.f:7.f)*S;
                const float At=D*(Gap+5*S);
                const auto Color=I?Dot:Ink;
                Box(Color,X+At-Span,Y-Half,2*Span,2*Half);
                Box(Color,X-Half,Y+At-Span,2*Half,2*Span);
            }
        }else{
            Line(X+D*(Gap-S),Y,X+D*(Gap+8*S),Y,Ink,4*S);
            Line(X,Y+D*(Gap-S),X,Y+D*(Gap+8*S),Ink,4*S);
            Line(X+D*Gap,Y,X+D*(Gap+7*S),Y,FLinearColor::White,2*S);
            Line(X,Y+D*Gap,X,Y+D*(Gap+7*S),FLinearColor::White,2*S);
        }
        if(Hit) for(float E:{-1.f,1.f}){
            if(Bold) Line(X+D*9*S,Y+E*9*S,X+D*19*S,Y+E*19*S,Ink,7*S);
            Line(X+D*10*S,Y+E*10*S,X+D*18*S,Y+E*18*S,Red,(Bold?4:3)*S);
        }
    }
    if(!Bold) Box(Dot,X-S,Y-S,2*S,2*S);
}

inline void Draw(AArenaHUD& HUD,float X,float Y,float S,bool HighHUD,bool Bold,float Flash,bool Hit)
{
    Paint(X,Y,S,HighHUD,Bold,Flash,Hit,
        [&HUD](FLinearColor C,float Left,float Top,float W,float H){HUD.DrawRect(C,Left,Top,W,H);},
        [&HUD](float X1,float Y1,float X2,float Y2,FLinearColor C,float Width){HUD.DrawLine(X1,Y1,X2,Y2,C,Width);});
}
}
