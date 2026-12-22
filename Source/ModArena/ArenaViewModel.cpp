#include "ArenaViewModel.h"
#include "ArenaBarrelSmoke.h"
#include "ArenaCasings.h"
#include "Conversion/SaltBallistics.h"
#include "ArenaGripPose.h"
#include "ArenaMode.h"
#include "ArenaGear.h"
#include "ArenaViewFit.h"
#include "Engine/LocalPlayer.h"
#include "ArenaCatalog.h"
#include "ArenaCollector.h"
#include "Conversion/SaltRun.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "ProceduralMeshComponent.h"

// The view model and muzzle effects are cosmetic.
namespace ArenaView
{
using ArenaCatalog::EForm;
enum ECoat { Rubber, Graphite, Titanium, Porcelain, Signal, Flux, Glass, Count };

struct FPalette
{
    FLinearColor Light,Enamel;
    int32 Petals,Facets;
    double Radius,Height;
};

FPalette Palette(EForm Form)
{
    switch(Form){
    case EForm::Duet: return {ArenaCatalog::Circuit[0].Tint,{.018f,.39f,.34f},2,8,2.1,2.45};
    case EForm::Loop: return {ArenaCatalog::Circuit[1].Tint,{.64f,.024f,.17f},5,9,2.1,2.45};
    case EForm::Vault: return {ArenaCatalog::Circuit[2].Tint,{.89f,.39f,.021f},6,6,2.1,2.45};
    case EForm::Chorus: return {ArenaCatalog::Circuit[3].Tint,{.86f,.099f,.018f},3,6,2.1,2.45};
    case EForm::Needle: return {ArenaCatalog::Circuit[4].Tint,{.31f,.068f,.64f},3,3,2.1,2.45};
    case EForm::Nexus: return {ArenaCatalog::Circuit[5].Tint,{.025f,.31f,.71f},4,8,2.1,2.45};
    case EForm::Bloom: return {ArenaCatalog::Circuit[6].Tint,{.14f,.53f,.047f},5,5,2.1,2.45};
    case EForm::Wisp: return {ArenaCatalog::Circuit[7].Tint,{.29f,.48f,.75f},7,7,2.1,2.45};
    case EForm::Crown: return {ArenaCatalog::Circuit[8].Tint,{.62f,.24f,.031f},9,12,2.1,2.45};
    case EForm::Frost: return {{.10f,.84f,1.f},{.45f,.63f,.99f},6,6,2.12,2.78};
    case EForm::Courier:return {{.02f,.95f,.66f},{.22f,.39f,.47f},3,5,1.8,2.72};
    case EForm::Mender:return {{.16f,1.f,.66f},{.12f,.63f,.44f},4,6,2.1,2.45};
    case EForm::Anchor:return {{1.f,.54f,.09f},{.68f,.35f,.071f},6,8,2.1,2.45};
    case EForm::Kite:return {{.52f,.83f,1.f},{.53f,.65f,.76f},3,4,2.1,2.45};
    case EForm::Weaver:return {{.72f,.22f,1.f},{.33f,.068f,.64f},8,5,2.1,2.45};
    case EForm::Warden:return {{1,.68f,.12f},{.64f,.34f,.12f},4,8,2.98,3.12};
    case EForm::Beam:  return {{.29f,.38f,1.f},{.59f,.29f,1.f},2,5,1.52,3.65};
    case EForm::Spark: return {{1.f,.27f,.025f},{1.f,.63f,.052f},8,5,2.48,2.38};
    case EForm::Wave:  return {{.015f,.56f,1.f},{.055f,.36f,.79f},4,12,2.83,1.95};
    case EForm::Skip: return {{.59f,.13f,1.f},{.32f,.048f,.75f},6,7,2.2,2.45};
    case EForm::Reach: return {{.40f,.88f,1.f},{.10f,.46f,.77f},2,3,2.2,2.45};
    case EForm::Fold: return {{1.f,.32f,.085f},{.71f,.18f,.054f},5,5,2.2,2.45};
    case EForm::Chime: return {{.10f,1.f,.62f},{.036f,.53f,.30f},3,6,2.2,2.45};
    case EForm::Knot: return {{1.f,.024f,.086f},{.63f,.017f,.049f},4,8,2.2,2.45};
    case EForm::Veil: return {{1.f,.78f,.095f},{.90f,.49f,.024f},5,8,2.2,2.45};
    case EForm::SaltPrism: return {{1.f,.07f,.45f},{.92f,.22f,.59f},3,3,2.55,3.12};
    case EForm::Surge: return {{.45f,1.f,.038f},{.32f,.085f,.88f},5,5,2.3,2.66};
    case EForm::Tide:  return {ArenaCatalog::Base[1].Tint,{.07f,.82f,.94f},2,8,2.66,2.08};
    case EForm::Nova:  return {ArenaCatalog::Base[2].Tint,{.96f,.12f,.023f},6,4,2.27,2.93};
    case EForm::Flux:  return {{.54f,1.f,.05f},{.21f,.59f,.022f},3,5,2.27,2.25};
    case EForm::Comet: return {{1.f,.06f,.29f},{.79f,.019f,.075f},2,10,2.49,2.29};
    case EForm::Vortex:return {{.52f,.11f,1.f},{.25f,.02f,.63f},5,7,2.17,2.27};
    case EForm::Arc:   return {{.02f,.90f,1.f},{.044f,.34f,.66f},4,3,1.68,2.65};
    case EForm::Prism: return {{.82f,.69f,1.f},{.32f,.21f,.76f},4,4,1.64,2.75};
    case EForm::Eclipse:return {{1.f,.76f,.08f},{.91f,.38f,.028f},9,12,2.42,2.34};
    default:           return {ArenaCatalog::Base[0].Tint,{1.f,.255f,.043f},3,6,2.34,2.82};
    }
}

// Weapon-local muzzle positions, measured on the imported collector meshes.
FVector Muzzle(EForm Form)
{
    switch(Form){
    case EForm::Pulse: return {48.81,0,-1.86};
    case EForm::Arc: return {54.50,0,-1.41};
    case EForm::Flux: return {28.00,0,-3.84};
    case EForm::Eclipse: return {46.00,0,-0.14};
    case EForm::Nova: return {56.50,0,-1.04};
    case EForm::Comet: return {43.50,0,-1.61};
    case EForm::Spark: return {21.50,.24,3.55};
    case EForm::Wave: return {55.50,.08,3.625};
    case EForm::SaltPrism: return {68.50,0,-0.45};
    case EForm::Tide: return {48.00,0,1.92};
    case EForm::Vortex: return {41.76,0,-.81};
    case EForm::Courier: return {45.00,0,0.87};
    case EForm::Warden: return {56.50,0,-0.38};
    case EForm::Mender: return {43.00,0,1.15};
    case EForm::Anchor: return {45.50,0,0.14};
    case EForm::Kite: return {35.00,0,3.76};
    case EForm::Weaver: return {42.00,0,-0.59};
    case EForm::Skip: return {33.00,.72,1.645};
    case EForm::Reach: return {60.50,0,0.23};
    case EForm::Fold: return {41.50,.49,.66};
    case EForm::Chime: return {40.00,.24,1.63};
    case EForm::Knot: return {27.61,0,6.53};
    case EForm::Veil: return {28.50,0,0.60};
    case EForm::Beam: return {65.12,0,-1.31};
    case EForm::Frost: return {46.39,0,-1.18};
    case EForm::Surge: return {47.19,0,-1.18};
    case EForm::Duet: return {23.50,0,1.61};
    case EForm::Loop: return {44.50,0,-0.28};
    case EForm::Vault: return {40.50,0,-1.62};
    case EForm::Chorus: return {46.50,0,-2.22};
    case EForm::Needle: return {62.50,0,-1.02};
    case EForm::Nexus: return {50.50,0,-0.24};
    case EForm::Bloom: return {43.00,0,0.07};
    case EForm::Wisp: return {41.00,0,-0.59};
    case EForm::Crown: return {48.00,0,0.16};
    case EForm::Prism: return {62.35,0,-2.42};
    default: return FVector::ZeroVector;
    }
}

// For paired barrels Muzzle returns the midpoint, in weapon-local cm.
static FVector BarrelOffset(EForm Form)
{
    switch(Form){
    case EForm::Duet: return {0,3.48,0};
    case EForm::Tide: return {0,2.26,0};
    case EForm::Fold: return {0,0,.91};
    default: return FVector::ZeroVector;
    }
}

struct FBatch
{
    TArray<FVector> V,N;
    TArray<int32> Tri;
    void Face(FVector A,FVector B,FVector C,FVector D)
    {
        const int32 I=V.Num();
        const FVector Normal=((B-A)^(D-A)).GetSafeNormal();
        V.Append({A,B,C,D});
        N.Append({Normal,Normal,Normal,Normal});
        Tri.Append({I,I+2,I+1,I,I+3,I+2});
    }
};

struct FShape
{
    FBatch Batch[Count];
    FTransform Frame=FTransform::Identity;

    // Sweep an eight-sided chamfered section through an arc, including end caps.
    // The axial profile runs from the near inner lip to the near outer lip.
    void Band(ECoat Coat,double X,double Depth,double Inner,double Outer,
              double Start=0,double Sweep=360,double Bevel=.065)
    {
        const double B=FMath::Min3(Bevel,Depth*.36,(Outer-Inner)*.36);
        const double Lo=X-Depth*.5, Hi=X+Depth*.5;
        const FVector2D Profile[]={{Lo,Inner+B},{Lo,Outer-B},{Lo+B,Outer},{Hi-B,Outer},
                                   {Hi,Outer-B},{Hi,Inner+B},{Hi-B,Inner},{Lo+B,Inner}};
        auto& Faces=Batch[Coat];
        const int32 Steps=FMath::Max(1,FMath::CeilToInt(Sweep/6.0));
        FVector Edges[2][8];
        for(int32 I=0;I<=Steps;++I){
            const double A=FMath::DegreesToRadians(Start+Sweep*I/Steps);
            const FVector Radial(0,FMath::Cos(A),FMath::Sin(A));
            auto& E=Edges[I%2];
            const auto& Prev=Edges[1-I%2];
            for(int32 J=0;J<8;++J)
                E[J]=Frame.TransformPosition(FVector(Profile[J].X,0,0)+Radial*Profile[J].Y);
            if(I>0) for(int32 J=0;J<8;++J){
                const int32 K=(J+1)%8;
                Faces.Face(Prev[J],E[J],E[K],Prev[K]);
            }
            if(Sweep<360 && (I==0 || I==Steps)){
                for(int32 J=1;J<7;J+=2){
                    if(I==0) Faces.Face(E[0],E[J],E[J+1],E[J+2]);
                    else Faces.Face(E[0],E[J+2],E[J+1],E[J]);
                }
            }
        }
    }

    void Submit(UProceduralMeshComponent* Part,UMaterialInstanceDynamic** Paint)
    {
        Part->ClearAllMeshSections();
        int32 Section=0;
        for(int32 I=0;I<Count;++I){
            auto& Data=Batch[I];
            if(Data.V.IsEmpty()) continue;
            Part->CreateMeshSection(Section,Data.V,Data.Tri,Data.N,{},{},{},false);
            Part->SetMaterial(Section++,Paint[I]);
        }
    }

    void Cradle(EForm Form)
    {
        // Stacked flexible cuff, hard enamel skirt, recessed signal stripe.
        Frame=FTransform(FQuat::FindBetweenNormals(FVector::ForwardVector,FVector::UpVector));
        Band(Rubber,-12,10,.05,3.85);
        for(int32 I=0;I<5;++I) Band(Graphite,-15+I*.78,.65,3.8,4.3,0,360,.17);
        Band(Titanium,-11.18,.42,3.7,4.31);
        Band(Graphite,-9.95,1.97,3.6,4.48,0,360,.23);
        Band(Signal,-10.31,.39,4.36,4.57);
        Band(Porcelain,-9.45,1.04,4.28,4.82,0,360,.18);
        Band(Titanium,-8.65,.43,3.62,4.38);
        Frame=FTransform::Identity;

        const double Start=Form==EForm::Beam?134.:Form==EForm::Spark?175.:153.;
        const double Span=540.-2*Start;
        Band(Rubber,0,4.7,5.68,8.25,Start,Span,.32);
        Band(Graphite,-.04,4.9,5.79,7.95,Start+2,Span-4,.19);
        Band(Titanium,-2.49,.21,5.9,6.38,Start+3,Span-6);
        Band(Flux,-2.55,.2,6.42,6.58,Start+5,Span-10);
        Band(Signal,.82,.81,8.13,8.41,Start+1,Span-2);
        Band(Titanium,1.92,.42,8.02,8.4,Start+1,Span-2);
        // Left and right ceramic cheeks with dark joints, inset dials and scale marks.
        for(int32 Side:{-1,1}){
            const auto Mirror=[Side](double A,double Len){return Side<0?A:540.-A-Len;};
            auto Arc=[&](ECoat M,double X,double D,double R0,double R1,double A,double Len,double B=.07){
                Band(M,X,D,R0,R1,Mirror(A,Len),Len,B);
            };
            const double Length=235-Start;
            Arc(Porcelain,-1.13,3.36,6.72,8.78,Start+1,Length,.25);
            Arc(Titanium,-.25,5.32,6.2,8.46,Start-1,5.4,.14);
            Arc(Signal,-.62,4.65,6.39,8.77,Start+5.5,5.9,.13);
            Arc(Graphite,-2.87,.24,7.05,8.38,Start+16,Length-21);
            Arc(Rubber,-3.02,.14,7.31,8.05,Start+18,Length-25);
            for(int32 J=0;J<6;++J)
                Arc(J<4?Flux:Titanium,-3.12,.14,7.46,7.91,Start+20+J*(Length-30)/6,2.8,.035);
            Arc(Graphite,-1.33,2.73,6.76,8.8,238,11,.19);
            for(int32 J=0;J<3;++J) Arc(Titanium,-2.72,.14,7.06,8.41,239+J*3.3,1.6,.035);
            // Concentric side pivots with an undercut shadow and illuminated center.
            const double Angle=FMath::DegreesToRadians(Mirror(Start+10,0));
            Frame=FTransform(FVector(-3,7.54*FMath::Cos(Angle),7.54*FMath::Sin(Angle)));
            Band(Rubber,0,.37,.02,.78);
            Band(Titanium,-.21,.21,.4,.69);
            Band(Flux,-.26,.2,.03,.27);
            Frame=FTransform::Identity;
        }
        Band(Titanium,-1.63,2.2,6.82,8.53,251,38,.17);
        Band(Graphite,-2.71,.31,6.91,8.41,252,36);
        for(int32 I=-3;I<=3;++I)
            Band(I==0?Signal:Flux,-2.94,.16,I==0?7.08:7.34,8.08,269+I*4.3,2,.035);
    }

    void Orbit(EForm Form,int32 Petals)
    {
        Band(Titanium,.08,.65,4.39,4.71);
        Band(Flux,-.28,.17,4.43,4.57);
        const double Span=360./Petals;
        for(int32 I=0;I<Petals;++I){
            const double A=90+I*Span;
            Band(Graphite,.04,1.37,4.14,5.19,A,Span*.69,.13);
            Band(Signal,-.42,.83,4.48,5.27,A+.9,Span*.22,.09);
            Band(Porcelain,-.35,.79,4.58,5.21,A+Span*.25,Span*.38);
            Band(Flux,-.72,.19,4.16,4.34,A+2,Span*.58);
            Band(Flux,.1,.38,4.94,5.16,A+Span*.74,Span*.16);
            if(Form==EForm::Spark) Band(Signal,.33,.6,3.45,4.3,A+4,12);
            if(Form==EForm::Beam) Band(Titanium,.07,.49,3.9,4.32,A+23,73);
            if(Form==EForm::SaltPrism) Band(Flux,-.21,.23,3.64,4.27,A+79,7);
            if(Form==EForm::Frost){
                Band(Flux,0,.54,3.1,4.1,A+11,6);
                Band(Porcelain,0,.48,3.68,3.95,A+5,19);
            }
            if(Form==EForm::Courier){
                for(int32 J=0;J<3;++J) Band(Flux,.08,.35,3.02+J*.37,3.28+J*.37,A+10*J,32);
            }
            if(Form==EForm::Warden){
                Band(Titanium,.08,.7,3.28,4.17,A-2,54);
                Band(Flux,-.23,.72,3.6,3.84,A+8,33);
            }
            if(Form==EForm::Tide){
                Band(Signal,.18,.31,3.56,3.79,A-24,128);
                Band(Flux,-.05,.29,3.08,3.24,A-56,97);
            }
            if(Form==EForm::Nova){
                Band(Titanium,0,.53,3.25,4.31,A+26,9);
                Band(Flux,-.32,.2,3.09,3.74,A+28,5);
            }
            // Distinct radial symbols stay visible from either side of a pickup.
            if(Form==EForm::Flux){
                Band(Signal,0,.54,3.25,4.2,A+23,32);
                Band(Flux,0,.61,3.05,3.57,A+28,22);
            }
            if(Form==EForm::Comet){
                Band(Flux,0,.42,3.23,3.92,A,17);
                Band(Signal,0,.35,3.68,3.93,A+20,103);
                Band(Flux,0,.25,3.25,3.38,A+20,61);
            }
            if(Form==EForm::Vortex){
                for(int32 J=0;J<3;++J)
                    Band(J==1?Flux:Signal,0,J==1?.46:.35,3.02+.35*J,3.45+.35*J,A+14*J,27);
            }
            if(Form==EForm::Arc){
                Band(Flux,0,.44,3.42,4.23,A+11,7);
                Band(Flux,0,.36,3.42,3.64,A+17,19);
                Band(Flux,0,.44,3.18,3.64,A+35,7);
            }
            if(Form==EForm::Prism){
                Band(Titanium,0,.46,3.79,4.21,A-13,26);
                Band(Flux,0,.52,3.52,3.95,A-4,8);
            }
            if(Form==EForm::Eclipse)
                Band(Signal,0,.43,3.42,4.22,A+7,10);
        }
        if(Form==EForm::Eclipse) Band(Flux,0,.5,3.12,3.46);
        if(Form==EForm::Wave){
            Band(Flux,0,.21,3.43,3.58);
            Band(Titanium,0,.24,3.78,3.91);
        }
    }

    void Barrel(EForm Form,const FVector& Tip)
    {
        if(Form==EForm::Flux || Form==EForm::Knot){
            // Melee tools get a recessed pommel fastener instead of a bore.
            Frame=FTransform(FQuat::FindBetweenNormals(FVector::ForwardVector,-FVector::UpVector),
                FVector(0,0,Form==EForm::Flux?-18.55:-18.9));
            Band(Titanium,0,.33,.63,1.22);
            Band(Graphite,.04,.1,.01,.64);
            return;
        }
        // A dark recessed bore and beveled crown, along the actual barrel axis.
        const auto Offset=BarrelOffset(Form);
        for(int I=0;I<(Offset.IsZero()?1:2);++I){
            Frame=FTransform(Tip+(I?Offset:-Offset));
            Band(Graphite,-.14,.36,.38,.76);
            Band(Rubber,.02,.08,.01,.39);
        }
    }

    void FlashCone(FVector Center)
    {
        for(int I=0;I<8;++I){
            const double A=UE_TWO_PI*I/8.;
            const FVector D(0,FMath::Cos(A),FMath::Sin(A));
            const FVector T(0,-FMath::Sin(A),FMath::Cos(A));
            const FVector End=FVector(I%2?4:6,0,0)+D*(I%2?.6:1.8);
            const FVector Base=Center+D*.45;
            const FVector Point=Center+End;
            Batch[Flux].Face(Base-T*.28,Point-T*.04,Point+T*.04,Base+T*.28);
            Batch[Flux].Face(Base+T*.28,Point+T*.04,Point-T*.04,Base-T*.28);
        }
    }

    void Crystal(const FPalette& Style)
    {
        const int32 N=Style.Facets;
        const double R=Style.Radius,H=Style.Height;
        // Paired truncated facets spaced around a bright equatorial seam.
        for(int32 I=0;I<N;++I){
            auto P=[&](int32 J,double Z,double Scale){
                const double Angle=UE_TWO_PI*(I+J)/N;
                return FVector(R*Scale*FMath::Cos(Angle),R*Scale*FMath::Sin(Angle),H*Z);
            };
            for(int32 Dir:{-1,1}){
                auto Layer=[&](ECoat M,double Z1,double S1,double Z2,double S2){
                    const int32 A=Dir>0?0:1,B=1-A;
                    Batch[M].Face(P(A,Z1*Dir,S1),P(B,Z1*Dir,S1),P(B,Z2*Dir,S2),P(A,Z2*Dir,S2));
                };
                Layer(Flux,0,.95,.08,.95);
                Layer(Titanium,.08,.95,.115,1);
                Layer(Glass,.115,1,.69,.63);
                Layer(Flux,.69,.63,.72,.6);
                Layer(Glass,.72,.6,1,.005);
            }
        }
    }
};
}

namespace ArenaView
{
static float GunFlashScale(EForm Form)
{
    switch(Form){
    case EForm::Pulse: return 1.4f;
    case EForm::Tide: return 1.55f;
    case EForm::Nova: return 1.2f;
    case EForm::Spark: return .69f;
    case EForm::Wave: return 1.f;
    case EForm::Skip: return .58f;
    case EForm::Chime: return .78f;
    case EForm::Reach: return 1.08f;
    case EForm::SaltPrism: return 1.32f;
    case EForm::Fold: return .9f;
    default: return 0.f;
    }
}

// Reuse the translucent flame shader. Two narrow planes follow the bore,
// with a short end face for the view from behind the sights. No particles
// or lights remain in world space when the weapon kicks back.
int32 AddGunFlash(UProceduralMeshComponent* Part,EForm Form,FVector Tip)
{
    const float Scale=GunFlashScale(Form);
    if(!Scale) return INDEX_NONE;
    auto* Fire=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Effects/VFX/M_FireBloom.M_FireBloom"));
    if(!Fire) return INDEX_NONE;
    auto* Mat=UMaterialInstanceDynamic::Create(Fire,Part);
    Mat->SetScalarParameterValue(TEXT("Age"),.16f);
    Mat->SetScalarParameterValue(TEXT("Gain"),.68f);
    FBatch Faces;
    TArray<FVector2D> UV;
    const FVector Pair=BarrelOffset(Form);
    for(int32 I=0;I<(Pair.IsZero()?1:2);++I){
        const FVector Root=Tip+(I?Pair:-Pair)+FVector(.22,0,0);
        auto Card=[&](FVector Center,FVector U,FVector V){
            const FVector P=Root+Center*Scale;
            U*=Scale;
            V*=Scale;
            Faces.Face(P-U-V,P+U-V,P+U+V,P-U+V);
            UV.Append({{0,0},{1,0},{1,1},{0,1}});
        };
        Card({2.45,0,0},{3.15,0,0},{0,1.55,0});
        Card({2.45,0,0},{3.15,0,0},{0,0,1.55});
        Card({.65,0,0},{0,2.15,0},{0,0,2.15});
    }
    const int32 Section=Part->GetNumSections();
    Part->CreateMeshSection(Section,Faces.V,Faces.Tri,Faces.N,UV,{},{},false);
    Part->SetMaterial(Section,Mat);
    return Section;
}

static void ReportFallback(const ArenaCatalog::FRow& Entry,const TCHAR* Context,const TCHAR* Reason)
{
    // Factory calls run on the game thread. Bound repeat warnings by the
    // catalog and context, even when many bots switch to the same broken row.
    const TCHAR* Path=Entry.Collector && *Entry.Collector?Entry.Collector:TEXT("<unset>");
    const FString Key=FString::Printf(TEXT("%s context=%s action=%s reason=%s"),Path,Context,Entry.Action,Reason);
    static TSet<FString> Reported;
    if(Reported.Contains(Key)) return;
    Reported.Add(Key);
    UE_LOG(LogTemp,Warning,TEXT("COLLECTOR procedural fallback for %s"),*Key);
}

static UStaticMesh* CollectorMesh(const ArenaCatalog::FRow& Entry,const TCHAR* Context)
{
    const TCHAR* Path=Entry.Collector;
    if(!Path || !*Path || !FPackageName::DoesPackageExist(Path)){
        ReportFallback(Entry,Context,TEXT("package"));
        return nullptr;
    }
    auto* Mesh=LoadObject<UStaticMesh>(nullptr,Path);
    if(!Mesh){
        ReportFallback(Entry,Context,TEXT("mesh"));
        return nullptr;
    }
    const int32 Ion=Mesh->GetMaterialIndex(TEXT("Ion"));
    if(Ion==INDEX_NONE || !Mesh->GetMaterial(Ion)){
        ReportFallback(Entry,Context,TEXT("ion"));
        return nullptr;
    }
    return Mesh;
}

// Override only the four neutral surfaces. Each collector's authored Signal
// and Ion slots still own team colors and the live charge cue respectively.
static void FinishShell(UStaticMeshComponent* Shell)
{
    struct FFinish {
        FName Slot;
        const TCHAR* Path;
        TWeakObjectPtr<UMaterialInterface> Cached;
    };
    static FFinish Finishes[]={
        {TEXT("Carbon"),TEXT("/Game/Pickups/Aegis/M_MA_Carbon"),{}},
        {TEXT("Enamel"),TEXT("/Game/Pickups/Aegis/M_MA_Enamel"),{}},
        {TEXT("Titanium"),TEXT("/Game/Pickups/Aegis/M_MA_Titanium"),{}},
        {TEXT("Obsidian"),TEXT("/Game/Pickups/Aegis/M_MA_Obsidian"),{}}
    };
    for(auto& Finish:Finishes){
        const int32 Index=Shell->GetMaterialIndex(Finish.Slot);
        if(Index==INDEX_NONE) continue;
        if(!Finish.Cached.IsValid() && FPackageName::DoesPackageExist(Finish.Path))
            Finish.Cached=LoadObject<UMaterialInterface>(nullptr,Finish.Path);
        if(auto* Surface=Finish.Cached.Get()) Shell->SetMaterial(Index,Surface);
    }
}

// Preload both halves on equip. The intact mesh remains the authoritative
// grip/muzzle reference and the fallback if either cooked part is absent.
static void PrepareMagazine(UProceduralMeshComponent* Root,UStaticMeshComponent* Stock,EForm Form,bool Camera)
{
    Root->ComponentTags.Remove(TEXT("ArenaSplitReady"));
    TArray<USceneComponent*> Previous;
    Root->GetChildrenComponents(false,Previous);
    for(auto* Part:Previous)
        if(IsValid(Part) && Part->ComponentHasTag(TEXT("ArenaReloadPart"))) Part->DestroyComponent();
    Stock->SetVisibility(true);
    if(!Stock->GetStaticMesh() || !HasDetachableMagazine(Form)) return;
    const FString Prefix=TEXT("/Game/Pickups/Armory/Reloads/")+Stock->GetStaticMesh()->GetName();
    auto Load=[&](const FString& Suffix){
        const FString Path=Prefix+Suffix;
        return FPackageName::DoesPackageExist(Path)?LoadObject<UStaticMesh>(nullptr,*Path):nullptr;
    };
    auto* Receiver=Load(TEXT("_Open"));
    auto* Magazine=Load(TEXT("_Mag"));
    if(!Receiver || !Magazine) return;
    for(auto* Mesh:{Receiver,Magazine}){
        auto* Part=NewObject<UStaticMeshComponent>(Root->GetOwner());
        Part->ComponentTags.Add(TEXT("ArenaReloadPart"));
        if(Mesh==Magazine) Part->ComponentTags.Add(TEXT("ArenaReloadMag"));
        Part->SetupAttachment(Root);
        Part->SetStaticMesh(Mesh);
        FinishShell(Part);
        // Blender exports named materials, the parent uses short slot names.
        for(const auto& Slot:Part->GetMaterialSlotNames()){
            if(Slot.ToString().EndsWith(TEXT("_Ion"))){
                const int32 Ion=Stock->GetMaterialIndex(TEXT("Ion"));
                if(Ion!=INDEX_NONE) Part->SetMaterialByName(Slot,Stock->GetMaterial(Ion));
            }
        }
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(true);
        Part->SetAffectDynamicIndirectLighting(false);
        Part->SetOwnerNoSee(!Camera);
        if(Camera){
            Part->SetOnlyOwnerSee(true);
            Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
            Part->SetVisibleInRayTracing(false);
            Part->SetLightingChannels(true,false,true);
        }
        Part->SetVisibility(false);
        Part->RegisterComponent();
    }
    Root->ComponentTags.Add(TEXT("ArenaSplitReady"));
}

static void PoseMagazine(UProceduralMeshComponent* Root,const FReloadPose& Pose)
{
    if(!Root->ComponentHasTag(TEXT("ArenaSplitReady"))) return;
    for(const auto& Child:Root->GetAttachChildren()){
        if(!Child) continue;
        if(Child->ComponentHasTag(TEXT("ArenaCollector"))) Child->SetVisibility(!Pose.bSplit);
        if(!Child->ComponentHasTag(TEXT("ArenaReloadPart"))) continue;
        const bool Magazine=Child->ComponentHasTag(TEXT("ArenaReloadMag"));
        if(Magazine && Pose.bSplit) Child->SetRelativeTransform(Pose.Insert);
        Child->SetVisibility(Pose.bSplit && (!Magazine || Pose.bInsert));
    }
}

UStaticMeshComponent* CreateDrop(AArenaState* State,const ArenaCatalog::FRow& Entry,FVector Location)
{
    auto* Mesh=CollectorMesh(Entry,TEXT("drop"));
    auto* Model=NewObject<UStaticMeshComponent>(State);
    Model->ComponentTags.Add(TEXT("SaltDrop"));
    Model->SetMobility(EComponentMobility::Movable);
    Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Model->SetGenerateOverlapEvents(false);
    Model->SetCanEverAffectNavigation(false);
    Model->SetWorldLocation(Location);
    if(Mesh){
        Model->SetStaticMesh(Mesh);
        FinishShell(Model);
        Model->SetWorldScale3D(FVector(1.75));
    }else{
        Model->ComponentTags.Add(TEXT("ArenaCollectorFallback"));
        Model->SetStaticMesh(State->Sphere?State->Sphere.Get():State->Block.Get());
        Model->SetWorldScale3D(FVector(.28,.28,.38));
        Model->SetCastShadow(false);
        if(State->Alloy){
            auto* Marker=UMaterialInstanceDynamic::Create(State->Alloy,Model);
            Marker->SetVectorParameterValue(TEXT("Tint"),Entry.Tint);
            Marker->SetScalarParameterValue(TEXT("Glow"),1.8f);
            Model->SetMaterial(0,Marker);
        }
    }
    Model->RegisterComponent();
    return Model;
}

UStaticMeshComponent* MountCollector(UProceduralMeshComponent* Root,UStaticMesh* Mesh,bool Carried)
{
    auto* Shell=NewObject<UStaticMeshComponent>(Root->GetOwner());
    Shell->ComponentTags.Add(TEXT("ArenaCollector"));
    Shell->SetupAttachment(Root);
    Shell->SetStaticMesh(Mesh);
    FinishShell(Shell);
    Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Shell->SetGenerateOverlapEvents(false);
    Shell->SetCanEverAffectNavigation(false);
    Shell->SetCastShadow(Carried);
    Shell->SetOwnerNoSee(Carried);
    Shell->SetAffectDynamicIndirectLighting(false);
    Shell->RegisterComponent();
    return Shell;
}

void PaintCore(UObject* Owner,UMaterialInterface* Alloy,const FPalette& Style,UMaterialInstanceDynamic** Paint)
{
    auto Finish=[&](ECoat Coat,FLinearColor Tint,float Metal,float Roughness,float Glow){
        auto* M=UMaterialInstanceDynamic::Create(Alloy,Owner);
        M->SetVectorParameterValue(TEXT("Tint"),Tint);
        M->SetScalarParameterValue(TEXT("Metal"),Metal);
        M->SetScalarParameterValue(TEXT("Rough"),Roughness);
        M->SetScalarParameterValue(TEXT("Glow"),Glow);
        Paint[Coat]=M;
    };
    Finish(Rubber,{.008f,.012f,.019f},.04f,.76f,.12f);
    Finish(Graphite,{.046f,.066f,.093f},.56f,.39f,.16f);
    Finish(Titanium,{.36f,.44f,.51f},.77f,.29f,.12f);
    Finish(Porcelain,{.75f,.81f,.8f},.11f,.31f,.17f);
    Finish(Signal,Style.Enamel,.29f,.34f,.21f);
    Finish(Flux,Style.Light,.05f,.28f,2.15f);
    Finish(Glass,Style.Light*.42f,.57f,.16f,.75f);
}
}

static UProceduralMeshComponent* MakePickupCore(AArenaState* State,const ArenaCatalog::FRow& Entry)
{
    using namespace ArenaView;
    auto* Mesh=CollectorMesh(Entry,TEXT("pickup"));
    const auto Form=Entry.Form;
    const FPalette Style=Palette(Form);
    UMaterialInstanceDynamic* Paint[Count];
    PaintCore(State,State->Alloy,Style,Paint);
    auto* Part=NewObject<UProceduralMeshComponent>(State);
    if(!Mesh) Part->ComponentTags.Add(TEXT("ArenaCollectorFallback"));
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCastShadow(false);
    Part->SetWorldScale3D(FVector(Mesh?2.15:6.4));
    FShape Pickup;
    if(Mesh && !Muzzle(Form).IsZero()) Pickup.Barrel(Form,Muzzle(Form));
    else{
        Pickup.Orbit(Form,Style.Petals);
        Pickup.Crystal(Style);
    }
    Pickup.Submit(Part,Paint);
    Part->RegisterComponent();
    if(Mesh) MountCollector(Part,Mesh,false);
    return Part;
}

UProceduralMeshComponent* CreateArenaCore(AArenaState* State,uint8 Slot)
{
    return MakePickupCore(State,ArenaCatalog::View(State,Slot,0));
}

static UProceduralMeshComponent* MakeHeldCore(AArenaState* State,USkeletalMeshComponent* Rig,const ArenaCatalog::FRow& Entry)
{
    using namespace ArenaView;
    if(!Rig || !Rig->GetOwner() || !Rig->GetSkeletalMeshAsset()) return nullptr;
    const FName Hand(TEXT("hand_r")),Arm(TEXT("lowerarm_r"));
    const FName Socket=Rig->GetBoneIndex(Hand)!=INDEX_NONE?Hand:Arm;
    if(Rig->GetBoneIndex(Socket)==INDEX_NONE) return nullptr;
    auto* Mesh=CollectorMesh(Entry,TEXT("hand"));
    const auto Form=Entry.Form;
    const auto Style=Palette(Form);
    auto* Outer=Rig->GetOwner();
    UMaterialInstanceDynamic* Paint[Count];
    PaintCore(Outer,State->Alloy,Style,Paint);
    auto* Part=NewObject<UProceduralMeshComponent>(Outer);
    if(!Mesh) Part->ComponentTags.Add(TEXT("ArenaCollectorFallback"));
    Part->ComponentTags.Add(FName(*(FString(TEXT("ArenaForm."))+Entry.Action)));
    Part->SetupAttachment(Rig,Socket);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    Part->SetOwnerNoSee(true);
    Part->SetCastShadow(true);
    Part->SetAffectDynamicIndirectLighting(false);
    // Place the weapon's measured pistol grip directly inside SK_Mannequin's closed hand_r palm
    // using the canonical hand_r <-> weapon basis shared with UArenaLocomotionAnimInstance's 2-bone IK.
    const double HeldScale=Mesh?ArenaGripPose::HeldScale:1.65;
    if(Socket==Hand && Mesh){
        const EArenaGripStyle GripStyle=ArenaGripPose::Classify(Form);
        const auto* Contact=ArenaGripPose::Contacts(Form);
        const FArenaHeldGripAnchor Anchor=Contact?FArenaHeldGripAnchor{}:ArenaGripPose::HeldAnchor(Form);
        const FQuat WeaponRot=(ArenaGripPose::WeaponInHandRotation(GripStyle)*Anchor.LocalRotation.Quaternion()).GetNormalized();
        const FVector GripLocal=Contact?Contact->Rear:ArenaGripPose::MeasureWeaponGrip(Mesh,Form);
        const FVector PalmInHand=ArenaGripPose::HandPalmLocalOffset();
        const FVector FinalLoc=PalmInHand-WeaponRot.RotateVector((GripLocal-Anchor.LocalOffset)*HeldScale);
        Part->SetRelativeLocationAndRotation(FinalLoc,WeaponRot);
    }else{
        const FTransform SocketFrame=Rig->GetSocketTransform(Socket);
        const FVector Axis=SocketFrame.InverseTransformVectorNoScale(
            SocketFrame.GetLocation()-Rig->GetSocketLocation(Rig->GetParentBone(Socket))).GetSafeNormal();
        const FVector Down=Axis.IsNearlyZero()?-FVector::UpVector:Axis;
        const FVector Up=-Down;
        const FVector Forward=SocketFrame.InverseTransformVectorNoScale(Rig->GetRightVector());
        const double Reach=Mesh?FMath::Clamp(Mesh->GetBounds().BoxExtent.Z*0.65+4.,7.,15.):14.;
        Part->SetRelativeLocationAndRotation(Down*(Reach+(Socket==Hand?0.:22.)),
            FRotationMatrix::MakeFromZX(Up,Forward).ToQuat());
    }
    Part->SetRelativeScale3D(FVector(HeldScale));
    FShape Piece;
    if(Mesh && !Muzzle(Form).IsZero()) Piece.Barrel(Form,Muzzle(Form));
    else{
        Piece.Orbit(Form,Style.Petals);
        Piece.Crystal(Style);
    }
    if(!Mesh){
        Piece.Band(Graphite,0,2.1,5.23,6.15,212,116,.15);
        Piece.Band(Signal,0,2.4,5.72,6.38,247,46,.12);
        Piece.Frame=FTransform(FQuat(FVector::UpVector,UE_PI*.5));
        Piece.Band(Titanium,0,.31,3.88,4.06);
        Piece.Band(Flux,0,.43,3.98,4.17,25,130);
    }
    Piece.Submit(Part,Paint);
    Part->RegisterComponent();
    if(Mesh) PrepareMagazine(Part,MountCollector(Part,Mesh,true),Form,false);
    return Part;
}

UProceduralMeshComponent* AttachArenaCore(AArenaState* State,USkeletalMeshComponent* Rig,uint8 Slot,int32 Kit)
{
    return MakeHeldCore(State,Rig,ArenaCatalog::View(State,Slot,Kit));
}

UProceduralMeshComponent* AttachArenaCoreRow(AArenaState* State,USkeletalMeshComponent* Rig,const ArenaCatalog::FRow& Entry)
{
    return MakeHeldCore(State,Rig,Entry);
}

void DestroyArenaCore(UProceduralMeshComponent* Part)
{
    if(!IsValid(Part)) return;
    // DestroyComponent reparents attached children. Remove our shell first.
    TArray<USceneComponent*> Children;
    Part->GetChildrenComponents(false,Children);
    for(auto* Child:Children)
        if(IsValid(Child) && (Child->ComponentHasTag(TEXT("ArenaCollector")) ||
            Child->ComponentHasTag(TEXT("ArenaReloadPart")) ||
            Child->ComponentHasTag(TEXT("ArenaHeldInsert")))) Child->DestroyComponent();
    Part->DestroyComponent();
}

void UArenaGear::BuildHeldFlash()
{
    FlashLeft=0.f;
    FlashSection=INDEX_NONE;
    auto* Part=Attachment.Get();
    if(!Part || Part->ComponentHasTag(TEXT("ArenaCollectorFallback"))) return;
    const auto Form=ArenaCatalog::EForm(Worn);
    FlashSection=ArenaView::AddGunFlash(Part,Form,ArenaView::Muzzle(Form));
    if(FlashSection!=INDEX_NONE) Part->SetMeshSectionVisible(FlashSection,false);
}

namespace ArenaView
{
// Camera-local motion only. The barrel, flash and firing hand are children of
// this same transform. These curves never alter aim, shot timing or spread.
struct FSaltKick
{
    double Travel, Lift, Pitch, Roll, Duration;

    static FSaltKick For(EForm Form)
    {
        // Centimeters back and up, degrees of rise and wrist roll, seconds.
        switch(Form){
        case EForm::Spark:     return {2.45,.78,4.25,-1.35,.126};
        case EForm::Veil:      return {1.36,.33,1.86, -.54,.094};
        case EForm::Skip:      return {1.63,.29,1.24,  .68,.078};
        case EForm::Chime:     return {2.28,.48,1.93,  .84,.133};
        case EForm::Reach:     return {3.16,.58,2.30,  .42,.165};
        case EForm::SaltPrism: return {4.74,.66,2.90, -.63,.242};
        case EForm::Fold:      return {4.29,.91,4.48, 1.14,.212};
        // Wave retains the existing shared kick plus its sight impulse.
        default: return {};
        }
    }

    void Apply(FTransform& Body,double Age,double Fit,double Sights) const
    {
        if(Age<0 || Age>=Duration) return;
        const double T=Age/Duration;
        // The stock returns first. Rotation trails it by a few milliseconds,
        // followed by a small settling motion. No accumulation in a burst.
        const double Back=1.-FMath::SmoothStep(0.,.84,T);
        const double Rise=1.-FMath::SmoothStep(.08,.92,T);
        const double Settle=FMath::Square(FMath::Sin(UE_DOUBLE_PI*FMath::Clamp((T-.56)/.44,0.,1.)));
        const double Free=1.-Sights;
        Body.AddToTranslation(FVector(-Travel*Back*(1.-.40*Sights),0,Lift*Rise*Free)*Fit);
        const FRotator Arc(Pitch*(Rise-.045*Settle)*Free,0,Roll*(Back-.09*Settle)*Free);
        Body.SetRotation(Arc.Quaternion()*Body.GetRotation());
    }
};
}

static void BuildReloadInsert(UProceduralMeshComponent* Insert,const AArenaState* State,ArenaCatalog::EForm Form)
{
    using namespace ArenaView;
    FShape Shape;
    UMaterialInstanceDynamic* Paint[Count];
    PaintCore(Insert,State->Alloy,Palette(Form),Paint);
    Paint[Porcelain]->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.68f,.39f,.107f));
    Paint[Porcelain]->SetScalarParameterValue(TEXT("Metal"),.84f);
    if(Form==EForm::Fold){
        // Red ribbed smoothbore shell with a stepped brass rim and primer.
        Paint[Signal]->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.42f,.023f,.015f));
        Shape.Band(Signal,0,5.4,.03,1.12);
        for(int32 I=0;I<7;++I) Shape.Band(Signal,-1.9+I*.61,.14,1.1,1.16);
        Shape.Band(Porcelain,-3.12,1.15,.05,1.14);
        Shape.Band(Porcelain,-3.71,.19,.05,1.23);
        Shape.Band(Titanium,-3.82,.1,.01,.42);
        Shape.Band(Graphite,2.69,.09,.04,.9);
    }
    Shape.Submit(Insert,Paint);
}

void ArenaView::DrawHeldReload(UProceduralMeshComponent* Gun,const AArenaState* State,EForm Form,float Progress)
{
    if(!Gun || !State || !State->Alloy) return;
    const auto Pose=HeldReloadPose(Form,Progress);
    if(Form!=EForm::Fold){
        PoseMagazine(Gun,Pose);
        return;
    }
    UProceduralMeshComponent* Insert=nullptr;
    for(const auto& Child:Gun->GetAttachChildren()){
        if(Child && Child->ComponentHasTag(TEXT("ArenaHeldInsert"))){
            Insert=Cast<UProceduralMeshComponent>(Child);
            break;
        }
    }
    if(!Pose.bInsert){
        if(Insert && Insert->IsVisible()) Insert->SetVisibility(false);
        return;
    }
    if(!Insert){
        Insert=NewObject<UProceduralMeshComponent>(Gun->GetOwner());
        Insert->ComponentTags.Add(TEXT("ArenaHeldInsert"));
        Insert->SetupAttachment(Gun);
        Insert->SetOwnerNoSee(true);
        Insert->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Insert->SetGenerateOverlapEvents(false);
        Insert->SetCanEverAffectNavigation(false);
        BuildReloadInsert(Insert,State,Form);
        Insert->RegisterComponent();
    }
    Insert->SetRelativeTransform(Pose.Insert);
    Insert->SetVisibility(true);
}

struct FArenaViewModel
{
    FArenaCasings Casings;
    FArenaBarrelSmoke Smoke;
    uint64 ShotFrame=MAX_uint64;
    void ClearShotEffects()
    {
        Casings.Clear();
        Smoke.Clear();
    }
    double CosmeticShotAt=-1.;
    TWeakObjectPtr<UProceduralMeshComponent> Body,Ring,Core;
    TWeakObjectPtr<UStaticMeshComponent> Collector;
    TWeakObjectPtr<UPoseableMeshComponent> Grip;
    TWeakObjectPtr<UMaterialInstanceDynamic> GripSignal;
    FArenaGripBoneCache GripBones;
    FTransform ClosedIndex=FTransform::Identity;
    int32 LastGripTeam=-2;
    ArenaView::EForm LastGripForm=ArenaView::EForm::Count;
    float LastGripStamp=-1.f;
    FVector BarrelTip=FVector::ZeroVector;

    void UpdateGrip(float Flash,bool Stable,bool Reduced)
    {
        UpdateGrip(Flash,1.f,0.f,0.f,0.f,Stable,Reduced,-1,false);
    }

    void UpdateGrip(float Flash,float Reveal,float Run,float Stride,float Air,bool Stable,bool Reduced,int32 Team,bool bAlignToWeapon=true)
    {
        if(!Grip.IsValid() || !Grip->GetSkinnedAsset()) return;
        if(!GripBones.bInitialized) GripBones.InitializeFromMesh(Grip.Get());
        if(GripSignal.IsValid() && (LastGripTeam!=Team || LastGripForm!=Form)){
            LastGripTeam=Team;
            LastGripForm=Form;
            const FLinearColor TeamSig=ArenaGripPose::TeamSignalColor(Team,LightColor);
            GripSignal->SetVectorParameterValue(TEXT("Tint"),TeamSig);
            GripSignal->SetVectorParameterValue(TEXT("Signal"),TeamSig*1.35f);
        }
        FArenaGripInputs Inputs;
        Inputs.Style=ArenaGripPose::Classify(Form);
        Inputs.RootOffset=(bAlignToWeapon && Collector.IsValid() && Collector->GetStaticMesh())
            ? ArenaGripPose::FirstPersonGloveOffset(Collector->GetStaticMesh(),Form)
            : FVector::ZeroVector;
        Inputs.Flash=Flash;
        Inputs.Reveal=Reveal;
        Inputs.Run=Run;
        Inputs.Stride=Stride;
        Inputs.Air=Air;
        Inputs.bStable=Stable;
        Inputs.bReduced=Reduced;
        const float Stamp=Stable?(float(Inputs.Style)*100.f+float(Inputs.RootOffset.Z)*19.f+float(Inputs.RootOffset.X)*11.f)
            :(float(Inputs.Style)*100.f+float(Inputs.RootOffset.Z)*19.f+float(Inputs.RootOffset.X)*11.f+Flash*37.f+Reveal*13.f+Run*7.f+Stride*3.f+Air*5.f+(Reduced?0.5f:0.f));
        if(FMath::IsNearlyEqual(Stamp,LastGripStamp,1e-4f)) return;
        LastGripStamp=Stamp;
        ArenaGripPose::ApplyFirstPersonPose(Grip.Get(),GripBones,Inputs);
    }
    TWeakObjectPtr<UMaterialInstanceDynamic> Charge,Trim;
    FLinearColor LightColor=FLinearColor::White;
    static_assert(uint32(ArenaCatalog::EForm::Count)<=64);
    uint64 LoggedForms=0;
    ArenaView::EForm Form=ArenaView::EForm::Pulse;
    ArenaView::FViewMotion Motion;

    // Only the viewed pawn needs a feed prop and support glove. These are
    // allocated lazily and reused across shots, shells and changed kits.
    TWeakObjectPtr<UProceduralMeshComponent> Insert;
    TWeakObjectPtr<UPoseableMeshComponent> Support;
    ArenaView::EForm InsertForm=ArenaView::EForm::Count;
    double ShellDeadline=-1.;
    bool bChainingShells=false;

    void DrawReload(AArenaRunner* Hero,const AArenaState* State,const ArenaView::FReloadPose& Pose,const FTransform& Parent)
    {
        using namespace ArenaView;
        const bool Show=Pose.bSupport && Grip.IsValid() && !Grip->bHiddenInGame && Grip->GetSkinnedAsset();
        PoseMagazine(Body.Get(),Show?Pose:FReloadPose{});
        if(Insert.IsValid() && !(Show && Pose.bInsert && Form==EForm::Fold)) Insert->SetVisibility(false);
        if(!Show){
            if(Support.IsValid()) Support->SetVisibility(false);
            return;
        }
        auto Mount=[this](UPrimitiveComponent* Part){
            Part->SetupAttachment(Body.Get());
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
            Part->SetOnlyOwnerSee(true);
            Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
            Part->SetCastShadow(false);
            Part->SetVisibleInRayTracing(false);
            Part->SetAffectDynamicIndirectLighting(false);
            Part->SetLightingChannels(true,false,true);
            Part->SetVisibility(false);
            Part->RegisterComponent();
        };
        if(!Support.IsValid()){
            auto* Hand=NewObject<UPoseableMeshComponent>(Hero);
            Hand->SetSkinnedAssetAndUpdate(Grip->GetSkinnedAsset());
            Mount(Hand);
            FArenaGripInputs Closed;
            Closed.Style=EArenaGripStyle::OneHanded;
            Closed.bStable=true;
            ArenaGripPose::ApplyFirstPersonPose(Hand,GripBones,Closed);
            Support=Hand;
        }
        // Mirror the right glove's authored palm center across Y. Counter-rotate
        // the wrist as the receiver rolls, keeping the forearm below the frame.
        const FVector PalmRef(-1,0,-14.8);
        const FQuat Wrist=Parent.GetRotation().Inverse()*FRotator(25,18,-10).Quaternion();
        const FVector Mirror(1,-1,1);
        Support->SetRelativeTransform(FTransform(Wrist,Pose.Palm-Wrist.RotateVector(PalmRef*Mirror),Mirror));
        const int32 SignalIndex=Support->GetMaterialIndex(TEXT("Signal"));
        if(SignalIndex!=INDEX_NONE && GripSignal.IsValid()) Support->SetMaterial(SignalIndex,GripSignal.Get());
        Support->SetVisibility(true);
        if(!Pose.bInsert || Form!=EForm::Fold) return;

        if(!Insert.IsValid()){
            Insert=NewObject<UProceduralMeshComponent>(Hero);
            Insert->ComponentTags.Add(TEXT("ArenaViewInsert"));
            Mount(Insert.Get());
            InsertForm=EForm::Count;
        }
        if(InsertForm!=Form){
            BuildReloadInsert(Insert.Get(),State,Form);
            InsertForm=Form;
        }
        Insert->SetRelativeTransform(Pose.Insert);
        Insert->SetVisibility(true);
    }

    TWeakObjectPtr<UPointLightComponent> PrivateFill;
    void SyncLight(AArenaRunner* Hero,bool Owner)
    {
        if(!Owner){
            if(auto* Fill=PrivateFill.Get()) Fill->DestroyComponent();
            PrivateFill.Reset();
        }else if(!PrivateFill.IsValid()){
            // A local fill isolates the edge highlights in unlit corners. Channel
            // two excludes the world, so this never advertises a player's location.
            auto* Fill=NewObject<UPointLightComponent>(Hero);
            Fill->SetupAttachment(Body.Get());
            Fill->SetRelativeLocation({-14,-9,14});
            Fill->SetLightingChannels(false,false,true);
            Fill->SetCastShadows(false);
            Fill->SetAffectGlobalIllumination(false);
            Fill->SetAffectReflection(false);
            Fill->SetUseInverseSquaredFalloff(false);
            Fill->SetAttenuationRadius(53);
            Fill->SetLightFalloffExponent(2);
            Fill->SetSourceRadius(3.4f);
            Fill->SetLightColor({.73f,.89f,1.f});
            Fill->SetIntensity(3.3f);
            Fill->RegisterComponent();
            PrivateFill=Fill;
        }
    }

    bool EquipCollector(const ArenaCatalog::FRow& Entry)
    {
        Trim.Reset();
        Collector->EmptyOverrideMaterials();
        UStaticMesh* Mesh=ArenaView::CollectorMesh(Entry,TEXT("camera"));
        Collector->SetStaticMesh(Mesh);
        if(Mesh){
            ArenaView::FinishShell(Collector.Get());
            const int32 IonIndex=Collector->GetMaterialIndex(TEXT("Ion"));
            if(IonIndex!=INDEX_NONE) Trim=Collector->CreateDynamicMaterialInstance(IonIndex);
            if(!Trim.IsValid()){
                Collector->SetStaticMesh(nullptr);
                ArenaView::ReportFallback(Entry,TEXT("camera"),TEXT("trim"));
            }
        }
        ArenaView::PrepareMagazine(Body.Get(),Collector.Get(),Form,true);
        const uint64 Bit=uint64(1)<<uint32(Form);
        if(Trim.IsValid() && !(LoggedForms&Bit)){
            LoggedForms|=Bit;
            UE_LOG(LogTemp,Display,TEXT("COLLECTOR equipped %s slots=%d"),*Mesh->GetName(),Collector->GetNumMaterials());
        }
        return Trim.IsValid();
    }

    void Build(AArenaRunner* Hero,UMaterialInterface* Alloy,const ArenaCatalog::FRow& Entry)
    {
        using namespace ArenaView;
        Form=Entry.Form;
        const FPalette Style=Palette(Form);
        LightColor=Style.Light;
        UMaterialInstanceDynamic* Paint[Count];
        PaintCore(Hero,Alloy,Style,Paint);
        Charge=Paint[Flux];
        if(!Body.IsValid()){
            auto Make=[](auto* Part,USceneComponent* Parent){
                Part->SetupAttachment(Parent);
                Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Part->SetGenerateOverlapEvents(false);
                Part->SetCanEverAffectNavigation(false);
                Part->SetOnlyOwnerSee(true);
                Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
                Part->SetCastShadow(true);
                Part->SetVisibleInRayTracing(false);
                Part->SetAffectDynamicIndirectLighting(false);
                Part->SetLightingChannels(true,false,true);
                Part->RegisterComponent();
                return Part;
            };
            Body=Make(NewObject<UProceduralMeshComponent>(Hero),Hero->Eyes);
            Ring=Make(NewObject<UProceduralMeshComponent>(Hero),Body.Get());
            Core=Make(NewObject<UProceduralMeshComponent>(Hero),Body.Get());
            Collector=Make(NewObject<UStaticMeshComponent>(Hero),Body.Get());
            Collector->ComponentTags.Add(TEXT("ArenaCollector"));
            constexpr const TCHAR* GripPath=TEXT("/Game/Rigs/Grip/SK_Glove_R");
            auto* Mesh=FPackageName::DoesPackageExist(GripPath)?LoadObject<USkeletalMesh>(nullptr,GripPath):nullptr;
            if(Mesh && Mesh->GetRefSkeleton().FindBoneIndex(TEXT("index_02"))!=INDEX_NONE){
                auto* Glove=NewObject<UPoseableMeshComponent>(Hero);
                Glove->SetSkinnedAssetAndUpdate(Mesh);
                Glove->ComponentTags.Add(TEXT("ArenaGrip"));
                Grip=Make(Glove,Body.Get());
                GripBones.InitializeFromMesh(Glove);
                if(GripBones.bValid[3]) ClosedIndex=GripBones.RefCS[3];
                const int32 SigIdx=Glove->GetMaterialIndex(TEXT("Signal"));
                if(SigIdx!=INDEX_NONE) GripSignal=Glove->CreateDynamicMaterialInstance(SigIdx);
                LastGripTeam=-2;
                LastGripForm=ArenaView::EForm::Count;
                LastGripStamp=-1.f;
            }else{
                UE_LOG(LogTemp,Warning,TEXT("GRIP unavailable %s"),GripPath);
            }
            Hero->Eyes->SetEnableFirstPersonFieldOfView(true);
            Hero->Eyes->SetFirstPersonFieldOfView(76.f);
            Hero->Eyes->SetEnableFirstPersonScale(true);
            Hero->Eyes->SetFirstPersonScale(.309f);
        }
        // Body remains the shared transform and visibility parent. Removing the
        // inactive geometry keeps the previous form hidden after any menu closes.
        if(EquipCollector(Entry)){
            if(Grip.IsValid()) Grip->SetHiddenInGame(false);
            Body->ComponentTags.Remove(TEXT("ArenaCollectorFallback"));
            Body->ClearAllMeshSections();
        }else{
            if(Grip.IsValid()) Grip->SetHiddenInGame(true);
            Body->ComponentTags.AddUnique(TEXT("ArenaCollectorFallback"));
            FShape Shell;
            Shell.Cradle(Form);
            Shell.Submit(Body.Get(),Paint);
        }
        FShape Orbit,Gem;
        BarrelTip=Trim.IsValid()?Muzzle(Form):FVector::ZeroVector;
        if(!BarrelTip.IsZero()){
            Orbit.Barrel(Form,BarrelTip);
            const FVector Offset=BarrelOffset(Form);
            if(!GunFlashScale(Form) && Form!=EForm::Veil && Form!=EForm::Knot){
                Gem.FlashCone(-Offset);
                if(!Offset.IsZero()) Gem.FlashCone(Offset);
            }
            Charge->SetVectorParameterValue(TEXT("Tint"),Form==EForm::Prism || Form==EForm::Beam?
                Style.Light:FLinearColor(1.f,.36f,.046f));
            Ring->SetRelativeRotation(FRotator::ZeroRotator);
            Core->SetRelativeTransform(FTransform(FQuat::Identity,BarrelTip,FVector::ZeroVector));
        }else{
            Orbit.Orbit(Form,Style.Petals);
            Gem.Crystal(Style);
        }
        Orbit.Submit(Ring.Get(),Paint);
        Gem.Submit(Core.Get(),Paint);
        const bool Gun=GunFlashScale(Form)>0 && !BarrelTip.IsZero();
        Core->SetCastShadow(!Gun);
        if(Gun){
            AddGunFlash(Core.Get(),Form,FVector::ZeroVector);
            Charge.Reset();
        }
        CosmeticShotAt=-1.;
        Motion.Reveal=0;
        Motion.LastYaw=Hero->GetControlRotation().Yaw;
    }
};

ArenaView::FViewPose ArenaView::FViewMotion::Advance(float Dt,double Fit,float Yaw,float Speed,float VerticalSpeed,
    bool Grounded,bool Stable,bool Reduced,float Flash,float Confirm,float Hurt,float NextPulse)
{
    const float Pulse=FMath::Clamp(Flash/.085f,0.f,1.f);
    const float FeedbackGlow=FMath::Clamp(Confirm/.17f,0.f,1.f);
    const float Refill=1-FMath::Clamp(NextPulse/.67f,0.f,1.f);
    const float ReadyGlow=.75f+Refill*1.44f;
    const FRotator Aim(2,-5.5,-15);
    if(Stable){
        // Reset rather than pause. Leaving stable view should not replay a
        // previous turn, mid-air lean, selection dip or stored spin phase.
        *this=FViewMotion{};
        LastYaw=Yaw;
        Reveal=1;
        return {
            FTransform(Aim,MountPivot+FVector(0,0,-12.25)*Fit,FVector(Fit)),
            FRotator(0,21,0),
            FTransform(FRotator(0,0,12),FVector::ZeroVector),
            ReadyGlow+.52f*Pulse+.22f*FeedbackGlow
        };
    }
    const float Pan=FMath::FindDeltaAngleDegrees(LastYaw,Yaw)/FMath::Max(Dt,.001f);
    LastYaw=Yaw;
    Turn=FMath::FInterpTo(Turn,FMath::Clamp(Pan/425.f,-1.f,1.f),Dt,10.f);
    Air=FMath::FInterpTo(Air,FMath::Clamp(VerticalSpeed/670.f,-1.f,1.f),Dt,8.f);
    Run=FMath::FInterpTo(Run,Grounded?Speed:0.f,Dt,8.f);
    Stride=FMath::Fmod(Stride+Dt*Run*12.f,2.f*PI);
    Phase=FMath::Fmod(Phase+Dt*1.7f,2.f*PI);
    Reveal=FMath::Min(1.f,Reveal+Dt*4.4f);
    const float Motion=Reduced?.22f:1.f;
    const float Float=FMath::Sin(Phase);
    const float Sway=Run*FMath::Sin(Stride);
    const float Bob=Run*FMath::Cos(2*Stride);
    const float Rise=FMath::Square(1-Reveal);
    const float Kick=FMath::Pow(Pulse,.65f);
    const float KickBack=-Motion*3.8f*Kick;
    const float Lateral=Motion*(.43f*Sway-.74f*Turn);
    const float Vertical=Motion*(.19f*Float+.29f*Bob-.82f*Air+1.25f*Kick-1.35f*Hurt);
    const FVector Place=MountPivot+FVector(KickBack,Lateral,-12.25+Vertical-11*Rise)*Fit;
    const FRotator Attitude(Aim.Pitch+Motion*(Air*1.4f+Kick*5.4f),Aim.Yaw+Motion*Turn*2,
                            Aim.Roll+Motion*(1.4f*Sway+2.2f*Turn+Kick*3.2f)+Rise*17);
    Spin=FMath::Fmod(Spin+Dt*(11+Motion*(Run*9+Pulse*545+FeedbackGlow*180)),360.f);
    const float Size=1.f+Motion*(.11f*Pulse+.04f*FeedbackGlow)-.13f*(1-Refill);
    return {
        FTransform(Attitude,Place,FVector(Fit)),
        FRotator(9*Float,14+7*FMath::Cos(Phase),Spin),
        FTransform(FRotator(0,-2*Spin,12),FVector(0,0,.23f*Float),FVector(Size)),
        ReadyGlow+.16f*Float+Motion*(Pulse*4+FeedbackGlow*1.7f)
    };
}

namespace ArenaView
{
// Grenade release is a single server-timed action. Ease down quickly, leave
// the center clear through release, then restore the current pose, even in ADS.
static float ThrowWeight(double Remaining,bool Stable,bool Reduced)
{
    if(Stable || Remaining<=0. || Remaining>=.55) return 0.f;
    const float T=float(.55-Remaining);
    const float Lower=FMath::SmoothStep(0.f,.135f,T);
    const float Recover=FMath::SmoothStep(.275f,.55f,T);
    return (Lower-Recover)*(Reduced?.16f:1.f);
}
}

void AArenaRunner::UpdateViewModel(const AArenaState* State,float Dt)
{
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC || !PC->IsLocalController()) PC=GetWorld()->GetFirstPlayerController();
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const auto* SaltViewer=Cast<ASaltRunner>(Viewer);
    const bool Teammate=SaltViewer && SaltViewer->CanFollowSalt(this,State);
    const bool Watched=Teammate || (Viewer && Viewer->CanFollowFrag(this,State));
    const bool Visible=PC && PC->IsLocalController() && (Viewer==this || Watched) && State && State->bFromLobby && State->Ready &&
        !State->bLobbyOpen && State->Winner<0 && !Viewer->bMenu && !Viewer->bFrontTravel && !Viewer->bCleanView && Health>0 &&
        State->Alloy && Eyes && PC->GetViewTarget()==this;
    if(!Visible){
        if(ViewModel && ViewModel->Body.IsValid() && ViewModel->Body->IsVisible()){
            ViewModel->ClearShotEffects();
            ViewModel->Body->SetVisibility(false,true);
            ViewModel->CosmeticShotAt=-1.;
            ViewModel->Motion.Reveal=0;
        }
        return;
    }
    using ArenaView::EForm;
    const auto* Gear=FindComponentByClass<UArenaGear>();
    const uint8 VisualSlot=Gear?(Watched?Gear->ConfirmedSlot():Gear->DisplaySlot()):0;
    const auto& Entry=ArenaCatalog::View(State,VisualSlot,ArenaCatalog::Kit(this));
    if(!ViewModel) ViewModel=MakeShared<FArenaViewModel>();
    auto& Model=*ViewModel;
    if(!Model.Body.IsValid() || Model.Form!=Entry.Form) Model.Build(this,State->Alloy,Entry);
    Model.SyncLight(this,Viewer==this);
    if(!Model.Body->IsVisible()) Model.Body->SetVisibility(true,true);

    int32 W=0,H=0;
    PC->GetViewportSize(W,H);
    const double Ratio=W>0 && H>0?double(W)/H:16./9.;
    const ULocalPlayer* Local=PC->GetLocalPlayer();
    const EAspectRatioAxisConstraint Axis=Eyes->bOverrideAspectRatioAxisConstraint
        ? Eyes->AspectRatioAxisConstraint.GetValue()
        : (Local?Local:GetDefault<ULocalPlayer>())->AspectRatioAxisConstraint.GetValue();
    const bool bMaintainX=Axis==AspectRatio_MaintainXFOV || (Axis==AspectRatio_MajorAxisFOV && W>H);
    const double Fit=ArenaView::ViewFit(Ratio,bMaintainX);
    const FVector V=GetVelocity();
    const float Speed=FMath::Clamp(float(V.Size2D())/FMath::Max(State->Rules.Speed,1.f),0.f,1.3f);
    // The viewed pawn supplies the item and feedback. Only the local viewer
    // decides whether it moves, including during a teammate or frag follow.
    const bool FullMotion=!Viewer->bStableView && !Viewer->bReduced && Viewer->EffectsPreset!=0;
    const auto KickProfile=ArenaView::FSaltKick::For(Entry.Form);
    const bool LocalKick=FullMotion && Viewer==this && SaltViewer && KickProfile.Duration>0.;
    if(!LocalKick) Model.CosmeticShotAt=-1.;
    else if(SaltViewer->LocalShotFrame==GFrameCounter) Model.CosmeticShotAt=GetWorld()->GetTimeSeconds();
    const auto Pose=Model.Motion.Advance(Dt,Fit,GetControlRotation().Yaw,Speed,float(V.Z),
        GetCharacterMovement()->IsMovingOnGround(),Viewer->bStableView,Viewer->bReduced || Viewer->EffectsPreset==0,
        LocalKick?0.f:Flash,Confirm,Hurt,State->Rules.IntervalsMS.IsEmpty()?NextPulse:NextPulse*.67f/LocalPulsePeriod);
    const int32 GripTeam=Scorecard()?Scorecard()->Team:-1;
    Model.UpdateGrip(Flash,Model.Motion.Reveal,Model.Motion.Run,Model.Motion.Stride,Model.Motion.Air,
        Viewer->bStableView,Viewer->bReduced || Viewer->EffectsPreset==0,GripTeam);
    FTransform Ready=Pose.Body;
    if(Viewer==this && WeaponFocus.Sights()>0){
        // Raise and square the entire assembly around each model's authored
        // sight line. Keep the top of the sight just below the center dot.
        double Sight=4.;
        switch(Entry.Form){
        case EForm::Spark: Sight=2.39; break;
        case EForm::Wave: Sight=5.7; break;
        case EForm::SaltPrism: Sight=7.02; break;
        case EForm::Skip: Sight=4.31; break;
        case EForm::Reach: Sight=6.68; break;
        case EForm::Fold: Sight=4.73; break;
        case EForm::Chime: Sight=4.72; break;
        case EForm::Veil: Sight=4.09; break;
        default: break;
        }
        const bool Blade=Entry.Form==EForm::Knot;
        const FRotator Rotation=Blade?FRotator(0,-4,-8):FRotator::ZeroRotator;
        const FVector At=Blade?FVector(54,12,-10.5):FVector(54,0,-(Sight+2.9)*Fit);
        Ready.Blend(Pose.Body,FTransform(Rotation,At,FVector(Fit)),WeaponFocus.Sights());
    }
    if(Entry.Form==EForm::Knot){
        if(const auto* Salt=Cast<ASaltRunner>(this); Salt && FullMotion){
            const double Thrust=SaltShop::BladeThrust(GetWorld()->GetTimeSeconds()-Salt->BladeStartedAt);
            Ready.AddToTranslation(FVector(16.,-6.,3.)*(Thrust*Fit));
            Ready.SetRotation((FRotator(-12.*Thrust,-5.*Thrust,8.*Thrust).Quaternion()*Ready.GetRotation()).GetNormalized());
        }
    }else if(LocalKick){
        if(Model.CosmeticShotAt>=0.)
            KickProfile.Apply(Ready,GetWorld()->GetTimeSeconds()-Model.CosmeticShotAt,Fit,WeaponFocus.Sights());
    }else if(State->Playlist=="SALTRUN" && FullMotion){
        const float Kick=SaltBallistics::Profile(ArenaCatalog::Kit(this)).Kick;
        const float Impulse=FMath::Clamp(Flash/.085f,0.f,1.f)*(Kick-1.f+WeaponFocus.Sights());
        Ready.AddToTranslation(FVector(-2.5*Impulse,0,.45*Impulse));
    }
    ArenaView::FReloadPose Reload;
    if(const auto* Salt=Cast<ASaltRunner>(this)){
        const double Now=State->GetServerWorldTimeSeconds();
        const bool Reduced=Viewer->bReduced || Viewer->EffectsPreset==0;
        const float Dip=ArenaView::ThrowWeight(Salt->GrenadeReadyAt-Now,Viewer->bStableView,Reduced);
        if(Entry.Form!=EForm::Fold || !Salt->Ammo.Reloading()) Model.ShellDeadline=-1.;
        if(Dip>0){
            const FTransform Base=Ready;
            const FTransform Stowed(FRotator(-25.,6.,-27.),FVector(52.,16.2+Fit*6.,-Fit*32.),FVector(Fit));
            Ready.Blend(Base,Stowed,Dip);
        }else if(Salt->Ammo.Reloading() && Salt->Ammo.Kit==Salt->Kit){
            const float Progress=Salt->Ammo.Progress(Now);
            Reload=ArenaView::ReloadPose(Entry.Form,Progress,Fit,Viewer->bStableView,Reduced);
            if(Entry.Form==EForm::Fold){
                // Keep the receiver canted between consecutive inserts. Only
                // the first and last shell should swing the whole gun.
                const auto& Ammo=Salt->Ammo;
                if(Model.ShellDeadline!=Ammo.ReloadEnd){
                    Model.bChainingShells=Model.ShellDeadline==Ammo.ReloadStart;
                    Model.ShellDeadline=Ammo.ReloadEnd;
                }
                const bool More=Ammo.Loaded+1<Ammo.Capacity() && Ammo.Reserve>1;
                if((Model.bChainingShells && Progress<.26f) || (More && Progress>.81f)){
                    const auto Held=ArenaView::ReloadPose(Entry.Form,.5f,Fit,Viewer->bStableView,Reduced);
                    Reload.Weight=Held.Weight;
                    Reload.Weapon=Held.Weapon;
                }
            }
            if(Reload.Weight>0){
                const FTransform Base=Ready;
                Ready.Blend(Base,Reload.Weapon,Reload.Weight);
            }
        }
    }
    Model.DrawReload(this,State,Reload,Ready);
    Model.Body->SetRelativeTransform(Ready);
    if(SaltViewer && Viewer==this && FullMotion && Model.Trim.IsValid()){
        const bool Fired=SaltViewer->LocalShotFrame==GFrameCounter && Model.ShotFrame!=GFrameCounter;
        if(Fired) Model.ShotFrame=GFrameCounter;
        Model.Casings.Update(this,State,Model.Collector.Get(),Entry.Form,Dt,Fired);
        Model.Smoke.Update(this,Model.Collector.Get(),Entry.Form,Dt,Fired);
    }else if(Model.ShotFrame!=MAX_uint64){
        Model.ClearShotEffects();
        Model.ShotFrame=MAX_uint64;
    }
    if(Model.BarrelTip.IsZero()){
        Model.Ring->SetRelativeRotation(Pose.Ring);
        Model.Core->SetRelativeTransform(Pose.Core);
    }else if(ArenaView::GunFlashScale(Model.Form)){
        const float Remaining=Watched && Gear?Gear->RemoteFlashTime():Flash-.060f;
        const float Strength=Viewer->bStableView || Viewer->bReduced || Viewer->EffectsPreset==0
            ?0.f:FMath::Clamp(Remaining/.025f,0.f,1.f);
        Model.Core->SetRelativeTransform(FTransform(FQuat::Identity,Model.BarrelTip,FVector(FMath::Sqrt(Strength))));
    }else{
        const float Burst=Model.Form==EForm::Flux || Model.Form==EForm::Knot || Model.Form==EForm::Veil || Viewer->bStableView || Viewer->bReduced || Viewer->EffectsPreset==0?0.f:FMath::Clamp((Flash-.035f)*20.f,0.f,1.f);
        // Collapse the flare along the bore so paired muzzles stay aligned.
        const double Width=Burst>0?1.:0.;
        Model.Core->SetRelativeTransform(FTransform(FQuat::Identity,Model.BarrelTip,FVector(Burst,Width,Width)));
    }
    if(Model.Charge.IsValid()) Model.Charge->SetScalarParameterValue(TEXT("Glow"),Pose.Glow);
    if(Model.Trim.IsValid()){
        const float Glow=State->Playlist=="SALTRUN"?1.f:Pose.Glow;
        Model.Trim->SetVectorParameterValue(TEXT("Signal"),Model.LightColor*Glow);
    }
}

#if WITH_EDITOR
bool ASaltRunner::VerifyWaveReload(bool Detached) const
{
    const auto* Model=ViewModel.Get();
    if(!Model || Model->Form!=ArenaCatalog::EForm::Wave || !Model->Body.IsValid() ||
       !Model->Collector.IsValid() || Model->Collector->IsVisible()==Detached) return false;
    int32 Parts=0,Magazines=0;
    for(const auto& Child:Model->Body->GetAttachChildren()){
        if(!Child || !Child->ComponentHasTag(TEXT("ArenaReloadPart"))) continue;
        auto* Part=Cast<UStaticMeshComponent>(Child);
        if(!Part || !Part->GetStaticMesh() || !Part->IsRegistered() || !Part->bOnlyOwnerSee ||
           Part->IsVisible()!=Detached) return false;
        ++Parts;
        if(Part->ComponentHasTag(TEXT("ArenaReloadMag"))){
            ++Magazines;
            if(Detached && Part->GetRelativeLocation().Size()<5.) return false;
        }
    }
    return Parts==2 && Magazines==1 && (!Detached || (Model->Support.IsValid() && Model->Support->IsVisible()));
}

bool ASaltRunner::VerifyWaveFlash(bool Fired) const
{
    const auto* Model=ViewModel.Get();
    if(!Model || Model->Form!=ArenaCatalog::EForm::Wave || !Model->Collector.IsValid() ||
       !Model->Collector->GetStaticMesh() || !Model->Core.IsValid()) return false;
    const auto* Core=Model->Core.Get();
    const FVector Tip=Model->Collector->GetComponentTransform().TransformPosition(ArenaView::Muzzle(Model->Form));
    return Core->IsRegistered() && Core->IsVisible() && Core->GetNumSections()==1 && Core->GetMaterial(0) &&
        Core->GetMaterial(0)->GetBlendMode()==BLEND_Translucent &&
        Core->GetAttachParent()==Model->Collector->GetAttachParent() &&
        Core->GetComponentLocation().Equals(Tip,.01) &&
        Core->GetRelativeScale3D().IsNearlyZero()!=Fired;
}

bool ASaltRunner::VerifySpectatorGear(const AArenaRunner* Focus,const AArenaState* State) const
{
    if(!State || !State->bFromLobby || !Focus || !Focus->Scorecard() || !Scorecard() ||
       Focus->Scorecard()->Team!=Scorecard()->Team || Focus->Health<=0) return false;
    const bool Watching=Focus!=this;
    const auto Expected=Watching?ArenaCatalog::EForm::SaltPrism:ArenaCatalog::EForm::Spark;
    const FName Tag(Watching?TEXT("ArenaForm.saltprism"):TEXT("ArenaForm.spark"));
    int32 Bodies=0,Hands=0;
    for(const auto& PS:State->PlayerArray){
        const auto* P=PS?Cast<AArenaRunner>(PS->GetPawn()):nullptr;
        if(!P) continue;
        const auto* Model=P->ViewModel.Get();
        if(Model && Model->Body.IsValid() && Model->Body->IsVisible()){
            if(P!=Focus || Model->Form!=Expected || !Model->Body->IsRegistered() ||
               !Model->Body->bOnlyOwnerSee || Model->Body->GetAttachParent()!=P->Eyes ||
               Model->Body->GetNumSections()!=0 || !Model->Collector.IsValid() ||
               !Model->Collector->IsRegistered() || !Model->Collector->IsVisible() ||
               !Model->Collector->bOnlyOwnerSee || !Model->Collector->GetStaticMesh() ||
               Model->Collector->GetStaticMesh()!=ArenaView::CollectorMesh(ArenaCatalog::Rows(TEXT("salt"))[Watching?2:0],TEXT("camera")) ||
               !Model->Ring.IsValid() || !Model->Core.IsValid() ||
               !Model->Ring->IsVisible() || !Model->Core->IsVisible()) return false;
            ++Bodies;
        }
        if(P!=this && P!=Focus) continue;
        TInlineComponentArray<UProceduralMeshComponent*> Parts(P);
        for(const auto* Part:Parts){
            if(Part->GetAttachSocketName()!=TEXT("hand_r")) continue;
            if(P!=Focus || !Part->ComponentHasTag(Tag) || !Part->IsRegistered() || !Part->bOwnerNoSee ||
               Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return false;
            ++Hands;
        }
    }
    if(Bodies!=1 || Hands!=1) return false;
    UE_LOG(LogTemp,Display,TEXT("SESSION salt gear %s bodies=1 hands=1"),Watching?TEXT("teammate-prism"):TEXT("own-spark"));
    return true;
}
#endif

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaCollectorProof.inl"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaThrowMotionTest,"ModArena.Salt.GrenadeMotion",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaThrowMotionTest::RunTest(const FString&)
{
    using ArenaView::ThrowWeight;
    TestEqual(TEXT("Ready before release"),ThrowWeight(.55,false,false),0.f);
    TestEqual(TEXT("Clears the sight line"),ThrowWeight(.35,false,false),1.f);
    TestEqual(TEXT("Recovers on deadline"),ThrowWeight(0.,false,false),0.f);
    TestEqual(TEXT("Stable weapon"),ThrowWeight(.35,true,false),0.f);
    TestTrue(TEXT("Small dip in reduced mode"),ThrowWeight(.35,false,true)<=.16f);
    return true;
}
#endif

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "StaticMeshCompiler.h"
#include "StaticMeshResources.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltWeaponRecoilTest,"ModArena.Salt.WeaponRecoil",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSaltWeaponRecoilTest::RunTest(const FString&)
{
    using ArenaCatalog::EForm;
    TSet<int32> Travel;
    for(const auto& Row:ArenaCatalog::Rows(TEXT("salt"))){
        const auto Kick=ArenaView::FSaltKick::For(Row.Form);
        if(Row.Form==EForm::Wave || Row.Form==EForm::Knot){
            TestTrue(TEXT("Wave and knife use separate motion"),Kick.Duration==0.);
            continue;
        }
        TestTrue(Row.Action,Kick.Duration>0 && Kick.Duration<=Row.DelayMS*.001);
        FTransform Hip=FTransform::Identity;
        Kick.Apply(Hip,0.,1.,0.);
        Travel.Add(FMath::RoundToInt(-100.*Hip.GetLocation().X));
        TestTrue(TEXT("Bounded backward impulse"),Hip.GetLocation().X<0 && Hip.GetLocation().X>=-5.);
        for(double T:{0.,.2,.5,.8,1.}){
            FTransform ADS=FTransform::Identity;
            Kick.Apply(ADS,Kick.Duration*T,.88,1.);
            TestTrue(TEXT("ADS keeps the sight line"),ADS.GetRotation().IsIdentity() &&
                ADS.GetLocation().Y==0. && ADS.GetLocation().Z==0.);
        }
        FTransform Recovered=FTransform::Identity;
        Kick.Apply(Recovered,Kick.Duration,1.,0.);
        TestTrue(TEXT("Settled before next shot"),Recovered.Equals(FTransform::Identity));
    }
    TestEqual(TEXT("Seven independent profiles alongside Wave"),Travel.Num(),7);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltMuzzleTest,"ModArena.Salt.Muzzle",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSaltMuzzleTest::RunTest(const FString&)
{
    for(const auto& Row:ArenaCatalog::Rows(TEXT("salt"))){
        if(Row.Form==ArenaCatalog::EForm::Knot) continue;
        auto* Mesh=ArenaView::CollectorMesh(Row,TEXT("camera"));
        if(!TestNotNull(Row.Action,Mesh)) continue;
        TArray<UStaticMesh*> Pending{Mesh};
        FStaticMeshCompilingManager::Get().FinishCompilation(Pending);
        const auto* Data=Mesh->GetRenderData();
        if(!Data || Data->LODResources.IsEmpty()){ AddError(Mesh->GetName()+TEXT(" missing LOD0")); continue; }
        const auto& VB=Data->LODResources[0].VertexBuffers.PositionVertexBuffer;
        if(!VB.GetVertexData()){ AddError(Mesh->GetName()+TEXT(" missing CPU vertices")); continue; }
        FBox Rim(ForceInit);
        const double Tip=Mesh->GetBoundingBox().Max.X;
        // Include the full circumference behind a slanted brake. The pistol
        // slide starts immediately behind the lip, so sample only its rim.
        const double Depth=Row.Form==ArenaCatalog::EForm::Spark?.12:1.5;
        for(uint32 I=0;I<VB.GetNumVertices();++I){
            const FVector V(VB.VertexPosition(I));
            if(V.X>=Tip-Depth) Rim+=V;
        }
        Rim.Min.X=Rim.Max.X;
        const FVector Anchor=ArenaView::Muzzle(Row.Form);
        if(!Rim.IsValid || !Anchor.Equals(Rim.GetCenter(),.12))
            AddError(FString::Printf(TEXT("%s anchor %s rim %s extent %s"),Row.Action,*Anchor.ToString(),
                *Rim.GetCenter().ToString(),*Rim.GetExtent().ToString()));
    }
    return true;
}
#endif
