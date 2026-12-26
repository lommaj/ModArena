#include "ArenaBeamTrails.h"
#include "Core/ArenaGameState.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Engine/World.h"

namespace ArenaBeam
{
using EStyle=FArenaBeamTrails::EStyle;
struct FPalette
{
    FLinearColor Core,Edge,Accent;
    float Life;
};
static FPalette Palette(EStyle Style)
{
    switch(Style){
    case EStyle::Lance:   return {{.95f,.98f,1.f},{.12f,.38f,1.f},{.76f,.88f,1.f},.90f};
    case EStyle::Glacier: return {{.85f,.98f,1.f},{.12f,.82f,1.f},{.15f,.35f,1.f},.90f};
    case EStyle::Surge:   return {{.72f,1.f,.23f},{.22f,1.f,.025f},{.02f,.88f,.29f},.088f};
    case EStyle::Prism:   return {{.78f,.96f,1.f},{.04f,.70f,1.f},{.49f,.13f,1.f},1.10f};
    default:              return {{.78f,.96f,1.f},{.04f,.70f,1.f},{.10f,.36f,1.f},.061f};
    }
}
// Tubes remain visible from either side of the firing line. Retain topology
// on subsequent frames and only move vertices as the discharge evolves.
struct FTube
{
    static constexpr int32 Sides=6;
    TArray<FVector> Vertices, Normals;
    TArray<int32> Indices;

    void Add(TConstArrayView<FVector> Path, double Radius, bool Build)
    {
        const int32 Start=Vertices.Num();
        FVector Right, Up;
        (Path[1]-Path[0]).GetSafeNormal().FindBestAxisVectors(Right,Up);
        for(int32 I=0;I<Path.Num();++I){
            const FVector Axis=(Path[FMath::Min(I+1,Path.Num()-1)]-Path[FMath::Max(0,I-1)]).GetSafeNormal();
            Up=(Axis^Right).GetSafeNormal();
            if(Up.IsNearlyZero()) Axis.FindBestAxisVectors(Right,Up);
            Right=Up^Axis;
            for(int32 J=0;J<Sides;++J){
                const double A=UE_TWO_PI*J/Sides;
                const FVector N=Right*FMath::Cos(A)+Up*FMath::Sin(A);
                Vertices.Add(Path[I]+N*Radius);
                Normals.Add(N);
                if(!Build || !I) continue;
                const int32 P=Start+(I-1)*Sides;
                const int32 B=P+J,C=P+(J+1)%Sides;
                Indices.Append({B,B+Sides,C, C,B+Sides,C+Sides});
            }
        }
    }

    void Draw(UProceduralMeshComponent& Mesh, int32 Section, bool Build)
    {
        if(Build) Mesh.CreateMeshSection_LinearColor(Section,Vertices,Indices,Normals,{}, {}, {},false);
        else Mesh.UpdateMeshSection_LinearColor(Section,Vertices,Normals,{}, {}, {});
    }
};

static void Paths(FArenaBeamTrails::FTrail& Trail, float T)
{
    auto& Mesh=*Trail.Mesh.Get();
    const bool Build=!Trail.Shown;
    const double D=Trail.Length;
    const double Phase=Trail.Phase+Trail.Age*(Trail.IsRail()?7.:74.);
    FTube Core, Edge, Accent;
    if(Trail.IsRail()){
        const FVector Line[]={FVector::ZeroVector,FVector(D,0,0)};
        Core.Add(Line,1.05*(1.-T),Build);
        const bool Frost=Trail.Style==EStyle::Glacier;
        const double Turns=FMath::Clamp(D/(Frost?195.:144.),1.,22.);
        const int32 Steps=FMath::CeilToInt(Turns*16.);
        TArray<FVector> Spiral;
        Spiral.Reserve(Steps+1);
        for(int32 I=0;I<=Steps;++I){
            const double F=double(I)/Steps;
            const double Angle=Phase+F*Turns*UE_TWO_PI;
            const double R=FMath::Min(Frost?12.:9.,D*.05)*(1.+T*.55)*FMath::Min(1.,FMath::Min(F,1.-F)*14.);
            Spiral.Emplace(D*F,R*FMath::Cos(Angle),R*FMath::Sin(Angle));
        }
        Edge.Add(Spiral,(Frost?1.7:1.1)*(1.-T),Build);
        for(auto& Point:Spiral){Point.Y*=-1.;Point.Z*=-1.;}
        Accent.Add(Spiral,(Trail.Style==EStyle::Prism?.62:1.05)*(1.-T),Build);
        if(!Trail.Normal.IsNearlyZero()){
            FVector A,B;
            Trail.Normal.FindBestAxisVectors(A,B);
            TArray<FVector,TInlineAllocator<33>> Rim;
            for(int32 I=0;I<=32;++I){
                const double Angle=UE_TWO_PI*I/32;
                Rim.Add(Line[1]+Trail.Normal*2.+(A*FMath::Cos(Angle)+B*FMath::Sin(Angle))*(7.+14.*T));
            }
            Edge.Add(Rim,1.35*(1.-T),Build);
        }
    }else{
        FVector Bolt[11];
        for(int32 I=0;I<=10;++I){
            const double F=I*.1;
            const double R=(I==0 || I==10)?0.:FMath::Min(15.,D*.05)*FMath::Sin(UE_DOUBLE_PI*F);
            Bolt[I]={D*F,R*FMath::Cos(Phase+I*2.9),R*FMath::Sin(Phase*1.37+I*4.3)};
        }
        Core.Add(Bolt,1.25,Build);
        for(int32 I:{3,7}){
            const double L=FMath::Min(40.,D*.09);
            const FVector Reach=FVector(1.,FMath::Cos(Phase+I*3.),FMath::Sin(Phase+I*3.))*L;
            const FVector Branch[]={Bolt[I],Bolt[I]+Reach*.45+FVector(0.,L*.24,0.),Bolt[I]+Reach};
            Edge.Add(Branch,.82,Build);
        }
        // A second, finer filament crosses the hot core at every other joint.
        for(int32 I=1;I<10;I+=2){Bolt[I].Y*=-.68; Bolt[I].Z*=-.68;}
        Accent.Add(Bolt,.68,Build);
    }
    Core.Draw(Mesh,0,Build);
    Edge.Draw(Mesh,1,Build);
    Accent.Draw(Mesh,2,Build);
}
}

void FArenaBeamTrails::Fire(AArenaState* State,FVector From,FVector End,FVector Normal,EStyle Style,
                            TFunction<FVector()> FirstOrigin)
{
    const FVector Axis=End-From;
    if(!State || !State->Alloy || Axis.SizeSquared()<1 || Axis.ContainsNaN()) return;
    int32 Index=Trails.IndexOfByPredicate([](const FTrail& E){return E.Age>=E.Life;});
    if(Index==INDEX_NONE){
        if(Trails.Num()<Limit) Index=Trails.AddDefaulted();
        else {Index=Cursor;Cursor=(Cursor+1)%Limit;}
    }
    auto& E=Trails[Index];
    if(!E.Mesh.IsValid()){
        auto* Mesh=NewObject<UProceduralMeshComponent>(State);
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCastShadow(false);
        Mesh->SetVisibleInRayTracing(false);
        Mesh->SetAffectDynamicIndirectLighting(false);
        Mesh->RegisterComponent();
        E.Mesh=Mesh;
    }
    const bool bRailShell=(Style==EStyle::Prism || Style==EStyle::Lance || Style==EStyle::Glacier);
    const bool bPrevRail=(E.Style==EStyle::Prism || E.Style==EStyle::Lance || E.Style==EStyle::Glacier);
    if(!E.Paint[0].IsValid() || bRailShell!=bPrevRail){
        auto* Shell=bRailShell?LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Effects/VFX/M_PlasmaShell.M_PlasmaShell")):nullptr;
        for(int32 I=0;I<3;++I){
            auto* Mat=UMaterialInstanceDynamic::Create(I && Shell?Shell:State->Alloy.Get(),E.Mesh.Get());
            Mat->SetScalarParameterValue(TEXT("Metal"),0);
            Mat->SetScalarParameterValue(TEXT("Rough"),1);
            E.Mesh->SetMaterial(I,Mat);
            E.Paint[I]=Mat;
        }
    }
    const FQuat Rot=Axis.Rotation().Quaternion();
    E.Mesh->SetVisibility(false);
    E.Mesh->SetWorldLocationAndRotation(From,Rot);
    E.Normal=Rot.UnrotateVector(Normal.GetSafeNormal());
    E.Length=Axis.Size();
    E.Style=Style;
    E.FirstOrigin=MoveTemp(FirstOrigin);
    const auto Palette=ArenaBeam::Palette(Style);
    E.Age=0;
    E.Life=Palette.Life;
    E.Phase=FMath::Fmod(double(State->GetWorld()->GetTimeSeconds())*33.,UE_TWO_PI);
    E.Shown=false;
    E.Paint[0]->SetVectorParameterValue(TEXT("Tint"),Palette.Core);
    E.Paint[1]->SetVectorParameterValue(TEXT("Tint"),Palette.Edge);
    E.Paint[2]->SetVectorParameterValue(TEXT("Tint"),Palette.Accent);
}

void FArenaBeamTrails::Update(float Dt,bool Stop)
{
    for(auto& E:Trails){
        if(E.Age>=E.Life) continue;
        E.Age=Stop?E.Life:E.Age+Dt;
        if(!Stop && !E.Shown && E.Age>=E.Life) E.Age=E.Life*.5f;
        if(!E.Mesh.IsValid() || E.Age>=E.Life){
            E.FirstOrigin=nullptr;
            if(E.Mesh.IsValid()) E.Mesh->SetVisibility(false);
#if WITH_EDITOR
            if(E.Shown && E.IsRail() && FParse::Param(FCommandLine::Get(),TEXT("PulseProof")))
                UE_LOG(LogTemp,Display,TEXT("BEAM_CLEAR visible=%d"),int(E.Mesh.IsValid() && E.Mesh->IsVisible()));
#endif
            E.Age=E.Life;
            continue;
        }
        if(E.FirstOrigin){
            // The first weapon pose includes the recoil applied after input.
            // Freeze the beam there, retaining the original world hit and normal.
            const FVector End=E.Mesh->GetComponentLocation()+E.Mesh->GetForwardVector()*E.Length;
            const FVector From=E.FirstOrigin();
            E.FirstOrigin=nullptr;
            if(!From.ContainsNaN() && FVector::DistSquared(End,From)>=1.){
                const FVector Normal=E.Mesh->GetComponentQuat().RotateVector(E.Normal);
                const FQuat Rotation=(End-From).Rotation().Quaternion();
                E.Length=FVector::Distance(End,From);
                E.Mesh->SetWorldLocationAndRotation(From,Rotation);
                E.Normal=Rotation.UnrotateVector(Normal);
            }
        }
        const float T=E.Age/E.Life;
        ArenaBeam::Paths(E,T);
        const float Light=1.f-T*T;
        const bool bRail=E.IsRail();
        E.Paint[0]->SetScalarParameterValue(TEXT("Glow"),(bRail?16.f:12.f)*Light);
        E.Paint[1]->SetScalarParameterValue(TEXT("Glow"),(bRail?8.f:6.f)*Light);
        E.Paint[2]->SetScalarParameterValue(TEXT("Glow"),(bRail?5.5f:4.f)*Light);
        if(bRail){
            E.Paint[1]->SetScalarParameterValue(TEXT("OpacityScale"),(E.Style==EStyle::Glacier?.88f:.92f)*Light);
            E.Paint[2]->SetScalarParameterValue(TEXT("OpacityScale"),(E.Style==EStyle::Glacier?.72f:.78f)*Light);
        }
        if(!E.Shown){
            E.Mesh->SetVisibility(true);
#if WITH_EDITOR
            static const bool Audit=FParse::Param(FCommandLine::Get(),TEXT("PulseProof"));
            if(Audit){
                const auto* Core=E.Mesh->GetProcMeshSection(0);
                const auto* Edge=E.Mesh->GetProcMeshSection(1);
                const auto* Accent=E.Mesh->GetProcMeshSection(2);
                const bool Valid=Core && Edge && Accent && !Edge->ProcIndexBuffer.IsEmpty() &&
                    !Accent->ProcIndexBuffer.IsEmpty() && E.Mesh->IsRegistered() && E.Mesh->IsVisible() &&
                    E.Mesh->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                    Core->ProcVertexBuffer.Num()==(E.IsRail()?2:11)*ArenaBeam::FTube::Sides;
                UE_LOG(LogTemp,Display,TEXT("BEAM_DRAW rail=%d length=%.2f valid=%d"),int(E.IsRail()),E.Length,int(Valid));
                if(Valid && E.IsRail() && FParse::Param(FCommandLine::Get(),TEXT("RemoteReel"))){
                    auto Center=[&](int32 Base){
                        FVector Sum=FVector::ZeroVector;
                        for(int32 K=0;K<ArenaBeam::FTube::Sides;++K)
                            Sum+=Core->ProcVertexBuffer[Base+K].Position;
                        return E.Mesh->GetComponentTransform().TransformPosition(Sum/double(ArenaBeam::FTube::Sides));
                    };
                    const FVector Head=Center(0),Tail=Center(ArenaBeam::FTube::Sides);
                    UE_LOG(LogTemp,Display,TEXT("REMOTE draw span=0 start=%.5f,%.5f,%.5f end=%.5f,%.5f,%.5f engine=%llu"),
                        Head.X,Head.Y,Head.Z,Tail.X,Tail.Y,Tail.Z,GFrameCounter);
                }
            }
#endif
        }
        E.Shown=true;
    }
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaBeamTrailTest,"ModArena.Gear.BeamTrails",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaBeamTrailTest::RunTest(const FString&)
{
    AArenaState* State=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts())
        if(auto* World=Context.World(); Context.WorldType==EWorldType::Game && World && World->GetNetMode()==NM_Standalone)
            State=World->GetGameState<AArenaState>();
    if(!State || !State->Alloy) {AddError(TEXT("Needs isolated game world"));return false;}
    FArenaBeamTrails Pool;
    using EStyle=FArenaBeamTrails::EStyle;
    const FVector Start(22,10,135);
    for(bool Rail:{false,true}){
        const FVector End=Start+(Rail?FVector(8000,0,0):FVector(0,0,1966));
        Pool.Fire(State,Start,End,FVector(-1,0,0),Rail?EStyle::Prism:EStyle::Arc);
        Pool.Update(.01f,false);
        auto* Mesh=Pool.Trails[0].Mesh.Get();
        if(!TestNotNull(TEXT("Pooled beam"),Mesh)) return false;
        TestTrue(TEXT("Visible, cosmetic only"),Mesh->IsVisible() && Mesh->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        TestEqual(TEXT("Core, edge and accent"),Mesh->GetNumSections(),3);
        const auto Midpoint=[&](int32 Section,int32 Ring){
            FVector Sum=FVector::ZeroVector;
            constexpr int32 N=ArenaBeam::FTube::Sides;
            const auto& V=Mesh->GetProcMeshSection(Section)->ProcVertexBuffer;
            for(int32 I=0;I<N;++I) Sum+=V[Ring*N+I].Position;
            return Mesh->GetComponentTransform().TransformPosition(Sum/N);
        };
        const FVector First=Midpoint(Rail?1:0,5);
        Pool.Update(.01f,false);
        TestFalse(TEXT("Interior moves between shots"),First.Equals(Midpoint(Rail?1:0,5),.01));
        TestTrue(TEXT("Fixed endpoints"),Midpoint(0,0).Equals(Start,.01) && Midpoint(0,Rail?1:10).Equals(End,.01));
        if(!Rail) TestEqual(TEXT("Two three-point forks"),Mesh->GetProcMeshSection(1)->ProcVertexBuffer.Num(),6*ArenaBeam::FTube::Sides);
        Pool.Update(Rail?1.07f:.039f,false);
        TestTrue(TEXT("Trail still lit"),Mesh->IsVisible());
        Pool.Update(.012f,false);
        TestFalse(TEXT("Expired"),Mesh->IsVisible());
    }
    for(int32 I=0;I<40;++I) Pool.Fire(State,Start,Start+FVector(440,0,0),FVector::ZeroVector,EStyle::Arc);
    TestEqual(TEXT("Bounded event storm"),Pool.Trails.Num(),FArenaBeamTrails::Limit);
    Pool.Update(.15f,false);
    TestTrue(TEXT("Hitch retains first display"),Pool.Trails[0].Mesh->IsVisible());
    Pool.Update(0,true);
    for(auto& Trail:Pool.Trails){
        TestFalse(TEXT("Clear on reset"),Trail.Mesh->IsVisible());
        Trail.Mesh->DestroyComponent();
    }
    return !HasAnyErrors();
}
#endif
