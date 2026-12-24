#pragma once
#include "ArenaMode.h"

namespace ArenaReticle
{
// Use the same center and flash displacement in the preview and live game.
// The renderer never reads or writes camera orientation or input.
inline FLinearColor ColorFor(int32 Index,bool HighHUD,bool Bold)
{
    if(HighHUD || Bold) return FLinearColor::Yellow;
    switch(Index){
    case 1: return FLinearColor::White;
    case 2: return FLinearColor(.14f,1.f,.38f);
    case 3: return FLinearColor(1.f,.90f,.14f);
    case 4: return FLinearColor(1.f,.18f,.84f);
    default: return FLinearColor(.08f,.85f,1.f);
    }
}

template<typename FBox,typename FLine>
void Paint(float X,float Y,float S,bool HighHUD,bool Bold,float Flash,bool Hit,FBox Box,FLine Line,
           uint8 HitTier=0,int32 Style=0,int32 ColorIdx=0,float ExtraGapPx=0.f)
{
    const FLinearColor Ink=HighHUD || Bold?FLinearColor::Black:FLinearColor(.004f,.009f,.018f,.8f);
    const FLinearColor Dot=ColorFor(ColorIdx,HighHUD,Bold);
    const FLinearColor ArmCol=Bold?Dot:(ColorIdx==0?FLinearColor::White:Dot);
    const FLinearColor Red=HighHUD || Bold?FLinearColor(1,.47f,.23f):FLinearColor(1,.12f,.035f);
    const FLinearColor Gold=FLinearColor(1.f,.78f,.16f);
    const FLinearColor HitColor=HitTier>=2?Red:HitTier==1?Gold:HighHUD?FLinearColor::Yellow:FLinearColor::White;
    if(HighHUD || Bold){
        Box(FLinearColor::Black,X-5*S,Y-5*S,10*S,10*S);
        Box(FLinearColor::Yellow,X-3*S,Y-3*S,6*S,6*S);
    }
    const float Gap=((Bold?8.f:6.f)+Flash*90+ExtraGapPx)*S;
    if(Style==1){ // Dot only
        Box(Ink,X-3.5f*S,Y-3.5f*S,7.f*S,7.f*S);
        Box(Dot,X-2.f*S,Y-2.f*S,4.f*S,4.f*S);
    }else if(Style==2){ // Circle + Dot
        const float Rad=FMath::Max(10.f*S,Gap+4.f*S);
        constexpr int32 Segs=16;
        for(int32 I=0;I<Segs;++I){
            const float A0=UE_TWO_PI*I/Segs, A1=UE_TWO_PI*(I+1)/Segs;
            Line(X+FMath::Cos(A0)*Rad,Y+FMath::Sin(A0)*Rad,X+FMath::Cos(A1)*Rad,Y+FMath::Sin(A1)*Rad,Ink,3.6f*S);
            Line(X+FMath::Cos(A0)*Rad,Y+FMath::Sin(A0)*Rad,X+FMath::Cos(A1)*Rad,Y+FMath::Sin(A1)*Rad,ArmCol,1.8f*S);
        }
        Box(Dot,X-1.8f*S,Y-1.8f*S,3.6f*S,3.6f*S);
    }else if(Style==4){ // Precision Chevron
        const float Wing=9.f*S, Drop=7.f*S+ExtraGapPx*0.4f*S;
        Line(X-Wing,Y+Drop,X,Y+Drop-7.f*S,Ink,4.f*S);
        Line(X+Wing,Y+Drop,X,Y+Drop-7.f*S,Ink,4.f*S);
        Line(X-Wing,Y+Drop,X,Y+Drop-7.f*S,ArmCol,2.f*S);
        Line(X+Wing,Y+Drop,X,Y+Drop-7.f*S,ArmCol,2.f*S);
        Box(Dot,X-1.5f*S,Y-1.5f*S,3.f*S,3.f*S);
    }else{ // Style 0 = Classic Cross, Style 3 = T-Cross (no top arm)
        for(float D:{-1.f,1.f}){
            if(Bold){
                for(int I=0;I<2;++I){
                    const float Half=(I?2.f:4.f)*S;
                    const float Span=(I?5.f:7.f)*S;
                    const float At=D*(Gap+5*S);
                    const auto Color=I?Dot:Ink;
                    Box(Color,X+At-Span,Y-Half,2*Span,2*Half);
                    if(!(Style==3 && D<0.f)) Box(Color,X-Half,Y+At-Span,2*Half,2*Span);
                }
            }else{
                Line(X+D*(Gap-S),Y,X+D*(Gap+8*S),Y,Ink,4*S);
                Line(X+D*Gap,Y,X+D*(Gap+7*S),Y,ArmCol,2*S);
                if(!(Style==3 && D<0.f)){
                    Line(X,Y+D*(Gap-S),X,Y+D*(Gap+8*S),Ink,4*S);
                    Line(X,Y+D*Gap,X,Y+D*(Gap+7*S),ArmCol,2*S);
                }
            }
        }
        if(!Bold) Box(Dot,X-S,Y-S,2*S,2*S);
    }
    if(Hit) for(float D:{-1.f,1.f}) for(float E:{-1.f,1.f}){
        const float Inner=(HitTier>=2?8.f:HitTier==1?9.f:10.f)*S;
        const float Outer=(HitTier>=2?21.f:HitTier==1?20.f:18.f)*S;
        if(Bold || HitTier>=1)
            Line(X+D*(Inner-1.f*S),Y+E*(Inner-1.f*S),X+D*(Outer+1.f*S),Y+E*(Outer+1.f*S),Ink,(Bold?7.f:5.f)*S);
        Line(X+D*Inner,Y+E*Inner,X+D*Outer,Y+E*Outer,HitColor,(Bold?4.f:HitTier>=1?3.2f:3.f)*S);
    }
}

inline void Draw(AArenaHUD& HUD,float X,float Y,float S,bool HighHUD,bool Bold,float Flash,bool Hit,
                 uint8 HitTier=0,int32 Style=0,int32 ColorIdx=0,float ExtraGapPx=0.f)
{
    Paint(X,Y,S,HighHUD,Bold,Flash,Hit,
        [&HUD](FLinearColor C,float Left,float Top,float W,float H){HUD.DrawRect(C,Left,Top,W,H);},
        [&HUD](float X1,float Y1,float X2,float Y2,FLinearColor C,float Width){HUD.DrawLine(X1,Y1,X2,Y2,C,Width);},
        HitTier,Style,ColorIdx,ExtraGapPx);
}

// Quake III Defrag CGaz strafe-jump angle helper: plots optimal acceleration zones relative to current view yaw.
inline void DrawCGaz(AArenaHUD& HUD,float X,float Y,float S,bool HighHUD,const AArenaRunner& Hero,const AArenaState& State)
{
    const FVector Vel=Hero.GetVelocity();
    const double Speed2D=Vel.Size2D();
    const double WishSpeed=FMath::Max<double>(250.,State.Rules.Speed*Hero.MovementScale());
    const float BarW=240.f*S, BarH=10.f*S, Top=Y+34.f*S;
    const FLinearColor Bg=HighHUD?FLinearColor(0,0,0,.88f):FLinearColor(.005f,.011f,.022f,.72f);
    HUD.DrawRect(Bg,X-BarW*.5f,Top,BarW,BarH);
    if(Speed2D>WishSpeed*0.55){
        const float ViewYaw=Hero.GetControlRotation().Yaw;
        const float VelYaw=float(FMath::RadiansToDegrees(FMath::Atan2(Vel.Y,Vel.X)));
        const float DeltaDeg=FMath::FindDeltaAngleDegrees(ViewYaw,VelYaw);
        const float OptDeg=float(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(WishSpeed/FMath::Max(Speed2D,WishSpeed),0.,1.))));
        const float MaxSpanDeg=90.f;
        auto ToX=[&](float Deg){ return X+FMath::Clamp(Deg/MaxSpanDeg,-1.f,1.f)*(BarW*.5f); };
        const FLinearColor OptCol=HighHUD?FLinearColor::Yellow:FLinearColor(.12f,1.f,.44f,.85f);
        // Left & right optimal acceleration zones relative to velocity vector.
        for(float Sign:{-1.f,1.f}){
            const float A=ToX(DeltaDeg+Sign*OptDeg);
            const float B=ToX(DeltaDeg+Sign*FMath::Min(85.f,OptDeg+28.f));
            const float Left=FMath::Min(A,B), Width=FMath::Max(2.f*S,FMath::Abs(B-A));
            HUD.DrawRect(OptCol,Left,Top+1.5f*S,Width,BarH-3.f*S);
        }
        // Velocity direction tick (cyan)
        const float VelX=ToX(DeltaDeg);
        HUD.DrawRect(FLinearColor(.08f,.85f,1.f),VelX-1.5f*S,Top-2.f*S,3.f*S,BarH+4.f*S);
    }
    // Center view crosshair reference tick
    HUD.DrawRect(FLinearColor::White,X-1.f*S,Top-3.f*S,2.f*S,BarH+6.f*S);
    const FString Ups=FString::Printf(TEXT("%d u/s"),int32(FMath::RoundToInt(Speed2D)));
    HUD.DrawText(Ups,Speed2D>WishSpeed*1.15?FLinearColor(.14f,1.f,.48f):FLinearColor::White,X-26.f*S,Top+13.f*S,nullptr,0.92f*S);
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
