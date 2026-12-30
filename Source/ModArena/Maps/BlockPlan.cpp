#include "Maps/BlockPlan.h"
#include "Components/TextRenderComponent.h"

namespace BlockPlan
{
#include "Maps/OfficePlan.inl"
#include "Maps/BadlandsPlan.inl"
#include "Maps/DustbowlPlan.inl"
#include "Maps/MorpheusPlan.inl"

const FPlan* Find(const FString& Layout)
{
    for (const FPlan* P : {&OfficePlan::Plan, &BadlandsPlan::Plan, &DustbowlPlan::Plan, &MorpheusPlan::Plan})
        if (Layout == P->Map) return P;
    return nullptr;
}

void Build(AArenaState& S, const FPlan& Plan)
{
    using namespace SaltMapCommon;
    for (const FBlock& B : Plan.Blocks)
    {
        const FLook& L = Plan.Looks[B.Look];
        SaltBox(S, B.X0, B.Y0, B.X1, B.Y1, B.Z0, B.Z1, L.Tint, L.Kind, L.Mat);
    }
    for (const FBlock& B : Plan.Core)
        if (auto* C = SaltBox(S, B.X0, B.Y0, B.X1, B.Y1, B.Z0, B.Z1, FLinearColor::White, 0, ESaltMat::Brick))
        {
            C->SetVisibility(false);
            C->SetCastShadow(false);
            C->SetAffectDistanceFieldLighting(false);
            C->ComponentTags.Add(TEXT("BlockCore"));
        }
    if (!Plan.Core.IsEmpty())       // tall unseen sides, so nothing thrown over a wall leaves the map
    {
        const FBox& W = Plan.World;
        const double Low = W.Max.Z - 40., High = W.Max.Z + 3000.;
        for (const FBox& B : {FBox(FVector(W.Min.X - 100, W.Min.Y - 100, Low), FVector(W.Min.X + 60, W.Max.Y + 100, High)), FBox(FVector(W.Max.X - 60, W.Min.Y - 100, Low), FVector(W.Max.X + 100, W.Max.Y + 100, High)),
                              FBox(FVector(W.Min.X + 60, W.Min.Y - 100, Low), FVector(W.Max.X - 60, W.Min.Y + 60, High)), FBox(FVector(W.Min.X + 60, W.Max.Y - 60, Low), FVector(W.Max.X - 60, W.Max.Y + 100, High))})
            if (auto* C = SaltBox(S, B.Min.X, B.Min.Y, B.Max.X, B.Max.Y, B.Min.Z, B.Max.Z, FLinearColor::White, 0, ESaltMat::Brick))
            {
                C->SetVisibility(false);
                C->SetCastShadow(false);
                C->SetAffectDistanceFieldLighting(false);
                C->ComponentTags.Add(TEXT("BlockCore"));
            }
    }
    for (const FSlope& R : Plan.Slopes)
    {
        const FLook& L = Plan.Looks[R.Look];
        const FVector A = R.bEast ? FVector(R.From, R.Across, R.FromZ) : FVector(R.Across, R.From, R.FromZ);
        const FVector D = R.bEast ? FVector(R.To - R.From, 0, R.ToZ - R.FromZ) : FVector(0, R.To - R.From, R.ToZ - R.FromZ);
        const FRotator Tilt = D.Rotation();
        if (auto* Deck = S.Surface(A + D * .5 - Tilt.RotateVector(FVector(0, 0, 20)), {D.Size(), R.Width, 40}, L.Tint, L.Kind, true))
        {
            Deck->SetWorldRotation(Tilt);
            TagSaltSurface(Deck, L.Mat);
        }
        for (int32 I = 0; I < 10; ++I)       // filling under the slope
        {
            const double Top = FMath::Min(FMath::Lerp(R.FromZ, R.ToZ, I / 10.), FMath::Lerp(R.FromZ, R.ToZ, (I + 1) / 10.)) - 6.;
            if (Top < R.Base + 4.) continue;
            const double U = FMath::Lerp(R.From, R.To, I / 10.), V = FMath::Lerp(R.From, R.To, (I + 1) / 10.), H = R.Width * .5 - 3.;
            if (R.bEast) SaltBox(S, FMath::Min(U, V), R.Across - H, FMath::Max(U, V), R.Across + H, R.Base, Top, L.Tint, L.Kind, L.Mat);
            else SaltBox(S, R.Across - H, FMath::Min(U, V), R.Across + H, FMath::Max(U, V), R.Base, Top, L.Tint, L.Kind, L.Mat);
        }
    }
    // Ladders: rails and rungs to look at. The climbing itself belongs to the movement code.
    for (const auto& L : Plan.Ladders)
    {
        const FVector Side(-L.Out.Y, L.Out.X, 0), Mid = L.Foot + L.Out * 7.;
        const double H = L.Top - L.Foot.Z;
        auto Bar = [&](const FVector& At, double Wide, double High)
        {
            if (auto* P = S.Panel(At, FVector(FMath::Abs(Side.X) * Wide + FMath::Abs(L.Out.X) * 6., FMath::Abs(Side.Y) * Wide + FMath::Abs(L.Out.Y) * 6., High), FLinearColor(1.f, .22f, .06f), .25f, false))
                P->SetCastShadow(false);
        };
        for (double K : {-1., 1.}) Bar(Mid + Side * K * 32. + FVector(0, 0, H * .5), 6., H);
        for (double Z = 26.; Z < H - 6.; Z += 32.) Bar(Mid + FVector(0, 0, Z), 58., 5.);
    }
    if (S.GetNetMode() == NM_DedicatedServer) return;
    for (const FSign& G : Plan.Signs)
    {
        const FVector Out = FRotator(0, G.Yaw, 0).Vector(), Side(-Out.Y, Out.X, 0);
        const double Wide = 34. + FCString::Strlen(G.Words) * 19.;
        S.Panel(G.At + Out * 2., {FMath::Abs(Side.X) * Wide + FMath::Abs(Out.X) * 4., FMath::Abs(Side.Y) * Wide + FMath::Abs(Out.Y) * 4., 40.}, G.Col, .35f, false);
        auto* T = NewObject<UTextRenderComponent>(&S);
        T->SetWorldLocationAndRotation(G.At + Out * 5., FRotator(0, G.Yaw, 0));
        T->SetHorizontalAlignment(EHTA_Center);
        T->SetVerticalAlignment(EVRTA_TextCenter);
        T->SetWorldSize(32);
        T->SetText(FText::FromString(G.Words));
        T->SetTextRenderColor(FColor::Black);
        T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        T->SetCastShadow(false);
        T->RegisterComponent();
    }
    for (const FLampAt& L : Plan.Lamps) SaltLamp(&S, L.At, L.Col, L.Power, L.Radius);
}
}
