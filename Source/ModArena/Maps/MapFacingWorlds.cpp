#include "ArenaMode.h"
#include "Maps/ClassicHelpers.h"
#include "FacingWorlds.h"
#include "ProceduralMeshComponent.h"
#include "Skyline.h"

// -----------------------------------------------------------------------------
// 5. FacingWorlds (UT99 CTF-Face — iconic twin asteroid spires) [#368]
// -----------------------------------------------------------------------------
void AArenaState::BuildFacingWorlds()
{
    using namespace ArenaClassicHelpers;
    using namespace FacingWorlds;
    Spawn=Start(-1.,0)+FVector(0,0,92);
    for(int J=1;J<12;++J) AddOpponent(Start(J%2?1.:-1.,J/2));
    AddSpaceSky(*this);
    const FLinearColor Stone(.46f,.39f,.32f);
    auto Pylon=[&](double X,double Y,double Z,double W,double D,double H){
        Surface({X,Y,Z},{W,D,H},Stone,1,true);
    };
    // One stable movement base for all seven convex slabs. Keep collision on
    // servers and clients even if the optional Nanite shell is unavailable.
    auto* Ground=NewObject<UProceduralMeshComponent>(this,TEXT("FaceCauseway"));
    Ground->SetNetAddressable();
    Ground->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Ground->bUseComplexAsSimpleCollision=false;
    TArray<TArray<FVector>> Hulls;
    TArray<FVector> Points;
    TArray<int32> Indices;
    Ribbons([&](const TArray<FVector>& Ring){
        TArray<FVector> Hull=Ring;
        const int32 N=Ring.Num(),Base=Points.Num();
        for(const auto& V:Ring) Hull.Add(V-FVector(0,0,160));
        Points.Append(Hull);
        Hulls.Add(MoveTemp(Hull));
        const bool Flip=FVector::CrossProduct(Ring[1]-Ring[0],Ring[2]-Ring[0]).Z>0;
        auto Tri=[&](int A,int B,int C){
            Indices.Append({Base+A,Base+(Flip?C:B),Base+(Flip?B:C)});
        };
        for(int I=2;I<N;++I){ Tri(0,I-1,I); Tri(N,N+I,N+I-1); }
        for(int I=0;I<N;++I){
            const int J=(I+1)%N;
            Tri(I,N+I,J); Tri(J,N+I,N+J);
        }
    });
    Ground->CreateMeshSection(0,Points,Indices,{},{},{},{},true);
    Ground->SetCollisionConvexMeshes(Hulls);
    Ground->RegisterComponent();
    for(double S:{-1.,1.}){
        const auto Team=S<0?FLinearColor(1,.12f,.04f):FLinearColor(.08f,.41f,1);
        for(double K:{-1.,1.}){
            // Each portal is recessed to the outside of the two flag routes.
            Pylon(S*4800,K*1090,620,2000,180,1240);
            Pylon(S*3720,K*780,594,520,640,1188);
            // Keep the flared buttress and the low outer ribs solid at eye height.
            Pylon(S*3335,K*780,594,250,640,1188);
            Pylon(S*4570,K*1230,595,2070,218,1190);
            Pylon(S*4070,K*780,1460,1260,562,440);
            Pylon(S*3402,K*420,1481,117,135,365);
            Pylon(S*4890,K*705,2310,1350,200,1300);
            Pylon(S*3880,K*694,2310,670,220,1300);
            Pylon(S*3740,K*680,3040,520,180,100);
            const double Z=K<0?Mid:Roof;
            AddTeleporter(*this,{S*5050,K*851,0},{S*4350,0,Z},S<0?0.f:180.f,
                K<0?Team:FLinearColor(.23f,.91f,1.f));
        }
        // Walk around the central monolith to reach the rear flag chamber.
        Pylon(S*4730,0,500,360,570,1000);
        Pylon(S*5720,0,605,160,2000,1210);
        Pylon(S*4600,0,1214,2400,2170,52);
        Pylon(S*5200,0,1460,1060,1780,440);
        Pylon(S*3440,0,1287,80,1020,94);
        Pylon(S*4520,0,1720,2160,1850,80);
        Pylon(S*4920,0,2355,1220,1210,1190);
        Pylon(S*3750,0,2355,500,1168,1190);
        Pylon(S*4520,0,2970,2040,1570,40);
        // The low middle sill permits downward fire. Keep full cover at the sides.
        Pylon(S*3520,0,3007,40,460,34);
        for(double K:{-1.,1.}) Pylon(S*3520,K*412.5,3038,40,365,96);
        for(int I=0;I<4;++I) Pylon(S*5090,0,3065+150*I,832-118*I,1230-166*I,150);
        AddLamp(*this,{S*4120,0,670},FLinearColor(1,.78f,.59f),235,1160);
        AddLamp(*this,{S*5340,0,443},Team,144,903);
    }
    if(Skyline::CladArena(*this)){
        Ground->SetHiddenInGame(true);
        Ground->SetCastShadow(false);
    }
    HealthItemPos=FVector(0,DominationGame()?360:0,Crest);
    HazardZones.Add({FBox(FVector(-9500,-9500,-2500),FVector(9500,9500,-320)),TEXT("Void"),999,.2f,true,true});
    BuildHealthItem();
}
