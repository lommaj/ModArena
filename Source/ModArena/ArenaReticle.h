#pragma once
#include "ArenaMode.h"

namespace ArenaReticle
{
// Use the same center and flash displacement in the preview and live game.
// The renderer never reads or writes camera orientation or input.
template<typename FBox,typename FLine>
void Paint(float X,float Y,float S,bool HighHUD,bool Bold,float Flash,bool Hit,FBox Box,FLine Line,uint8 HitTier=0)
{
    const FLinearColor Ink=HighHUD || Bold?FLinearColor::Black:FLinearColor(.004f,.009f,.018f,.8f);
    const FLinearColor Dot=HighHUD || Bold?FLinearColor::Yellow:FLinearColor(.08f,.85f,1);
    const FLinearColor Red=HighHUD || Bold?FLinearColor(1,.47f,.23f):FLinearColor(1,.12f,.035f);
    const FLinearColor Gold=FLinearColor(1.f,.78f,.16f);
    const FLinearColor HitColor=HitTier>=2?Red:HitTier==1?Gold:HighHUD?FLinearColor::Yellow:FLinearColor::White;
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
            const float Inner=(HitTier>=2?8.f:HitTier==1?9.f:10.f)*S;
            const float Outer=(HitTier>=2?21.f:HitTier==1?20.f:18.f)*S;
            if(Bold || HitTier>=1)
                Line(X+D*(Inner-1.f*S),Y+E*(Inner-1.f*S),X+D*(Outer+1.f*S),Y+E*(Outer+1.f*S),Ink,(Bold?7.f:5.f)*S);
            Line(X+D*Inner,Y+E*Inner,X+D*Outer,Y+E*Outer,HitColor,(Bold?4.f:HitTier>=1?3.2f:3.f)*S);
        }
    }
    if(!Bold) Box(Dot,X-S,Y-S,2*S,2*S);
}

inline void Draw(AArenaHUD& HUD,float X,float Y,float S,bool HighHUD,bool Bold,float Flash,bool Hit,uint8 HitTier=0)
{
    Paint(X,Y,S,HighHUD,Bold,Flash,Hit,
        [&HUD](FLinearColor C,float Left,float Top,float W,float H){HUD.DrawRect(C,Left,Top,W,H);},
        [&HUD](float X1,float Y1,float X2,float Y2,FLinearColor C,float Width){HUD.DrawLine(X1,Y1,X2,Y2,C,Width);},HitTier);
}

inline float DamageArcYawDelta(const FVector& ViewerLocation,float ViewerYawDeg,const FVector& SourceLocation)
{
    const FVector Delta=SourceLocation-ViewerLocation;
    if(Delta.SizeSquared2D()<1.) return 0.f;
    const float AttackYaw=float(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y,Delta.X)));
    return FMath::FindDeltaAngleDegrees(ViewerYawDeg,AttackYaw);
}

inline void DrawDamageArcs(AArenaHUD& HUD,float X,float Y,float S,bool HighHUD,const AArenaRunner& Hero,float ViewYawDeg)
{
    if(Hero.DamageArcs.IsEmpty()) return;
    const FVector Here=Hero.GetActorLocation();
    const float Radius=78.f*S;
    const float HalfSpan=FMath::DegreesToRadians(16.f);
    constexpr int32 Segments=6;
    for(const auto& Arc:Hero.DamageArcs){
        if(Arc.Duration<=0.f || Arc.Age>=Arc.Duration) continue;
        const float T=FMath::Clamp(Arc.Age/Arc.Duration,0.f,1.f);
        const float Alpha=FMath::Pow(1.f-T,1.35f)*FMath::Clamp(.65f+.35f*Arc.Strength,0.f,1.f);
        if(Alpha<=.02f) continue;
        // 0 deg = straight ahead (top of screen, -Y); +90 deg = right (+X).
        const float CenterRad=FMath::DegreesToRadians(DamageArcYawDelta(Here,ViewYawDeg,Arc.Origin));
        auto PointAt=[&](float Rad,float R){
            return FVector2D(X+FMath::Sin(Rad)*R,Y-FMath::Cos(Rad)*R);
        };
        const float Thickness=(3.6f+2.4f*Arc.Strength)*S;
        const FLinearColor Fill=HighHUD?FLinearColor(1.f,.58f,.12f,Alpha):FLinearColor(1.f,.14f,.06f,Alpha);
        const FLinearColor Outline(0.f,0.f,0.f,Alpha*(HighHUD?.95f:.55f));
        for(int32 I=0;I<Segments;++I){
            const float A0=CenterRad-HalfSpan+(2.f*HalfSpan*I)/Segments;
            const float A1=CenterRad-HalfSpan+(2.f*HalfSpan*(I+1))/Segments;
            const FVector2D P0=PointAt(A0,Radius);
            const FVector2D P1=PointAt(A1,Radius);
            HUD.DrawLine(P0.X,P0.Y,P1.X,P1.Y,Outline,Thickness+2.5f*S);
            HUD.DrawLine(P0.X,P0.Y,P1.X,P1.Y,Fill,Thickness);
        }
        // Sharp outer chevron pointing directly toward the attacker.
        const FVector2D Tip=PointAt(CenterRad,Radius+13.f*S);
        const FVector2D L=PointAt(CenterRad-HalfSpan*.48f,Radius+1.f*S);
        const FVector2D R=PointAt(CenterRad+HalfSpan*.48f,Radius+1.f*S);
        HUD.DrawLine(L.X,L.Y,Tip.X,Tip.Y,Outline,Thickness+2.f*S);
        HUD.DrawLine(R.X,R.Y,Tip.X,Tip.Y,Outline,Thickness+2.f*S);
        HUD.DrawLine(L.X,L.Y,Tip.X,Tip.Y,Fill,Thickness);
        HUD.DrawLine(R.X,R.Y,Tip.X,Tip.Y,Fill,Thickness);
    }
}
}
