#include "GoreLab.h"
#include "LabSound.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"

namespace LabPane
{
constexpr double HalfW=49, HalfH=82, HalfT=.52;
using FPolygon=TArray<FVector2D>;

// Intersect one Voronoi cell with a perpendicular bisector in pane coordinates.
void Clip(FPolygon& P,FVector2D Mid,FVector2D N)
{
    if(!P.Num()) return;
    FPolygon Out;
    FVector2D Last=P.Last();
    double A=(Last-Mid)|N;
    for(FVector2D V:P){
        const double B=(V-Mid)|N;
        if((A>0)!=(B>0)) Out.Add(Last+(V-Last)*(A/(A-B)));
        if(B<=0) Out.Add(V);
        Last=V;
        A=B;
    }
    P=MoveTemp(Out);
}

FPolygon Seeds(FVector2D Focus, FRandomStream& R)
{
    FPolygon Sites;
    auto Place=[&](FVector2D P){
        if(FMath::Abs(P.X)>HalfW-1 || FMath::Abs(P.Y)>HalfH-1) return;
        for(auto Site:Sites) if((Site-P).SizeSquared()<11) return;
        Sites.Add(P);
    };
    Place(Focus);
    const double Start=R.FRand()*UE_TWO_PI;
    // Tightly clustered splinters near contact, broad irregular cells at the perimeter.
    for(int Ring=0;Ring<3;Ring++){
        const int Count=7+4*Ring;
        for(int I=0;I<Count;I++){
            const double A=Start+UE_TWO_PI*(I+R.FRand()*.58)/Count;
            const double Radius=(Ring==0?6.:Ring==1?15.:30.)*(.78+.42*R.FRand());
            Place(Focus+FVector2D(FMath::Cos(A),FMath::Sin(A))*Radius);
        }
    }
    for(int Y=0;Y<9;Y++) for(int X=0;X<6;X++){
        const FVector2D V(((X+.1+.8*R.FRand())/3.-1)*HalfW,((Y+.1+.8*R.FRand())/4.5-1)*HalfH);
        if((V-Focus).Size()>30) Place(V);
    }
    return Sites;
}

struct FSection
{
    TArray<FVector> P,N;
    TArray<int32> Tri;
    void Face(FVector A,FVector B,FVector C,FVector Normal){
        const int32 I=P.Num();
        P.Append({A,B,C});
        N.Append({Normal,Normal,Normal});
        if((((B-A)^(C-A))|Normal) > 0) Tri.Append({I,I+2,I+1});
        else Tri.Append({I,I+1,I+2});
    }
    void Finish(UProceduralMeshComponent* Mesh,int32 Index){
        Mesh->CreateMeshSection(Index,P,Tri,N,{},{},{},false);
    }
};

// Give every shard two optical faces, polished edges and a matching Chaos convex hull.
void ShapeCell(UProceduralMeshComponent* C,const FPolygon& Poly,FVector2D Center)
{
    FSection Sides,Edges;
    TArray<FVector> Hull;
    const FVector X=FVector::ForwardVector;
    for(int I=0;I<Poly.Num();I++){
        const FVector2D A=Poly[I]-Center,B=Poly[(I+1)%Poly.Num()]-Center;
        const FVector P(0,A.X,A.Y), Q(0,B.X,B.Y);
        const FVector T=X*HalfT;
        Hull.Append({P+T,P-T});
        Sides.Face(T,P+T,Q+T,X);
        Sides.Face(-T,Q-T,P-T,-X);
        const FVector Normal=((Q-P)^X).GetSafeNormal();
        Edges.Face(P-T,Q-T,Q+T,Normal);
        Edges.Face(P-T,Q+T,P+T,Normal);
        // A thin bevel catches light even face-on.
        Edges.Face(P-T,Q-T,Q*.981-T*1.02,-X);
        Edges.Face(P-T,Q*.981-T*1.02,P*.981-T*1.02,-X);
    }
    Sides.Finish(C,0);
    Edges.Finish(C,1);
    for(FVector& Point:Hull) Point*=.967;
    C->AddCollisionConvexMesh(Hull);
}
}

void AImpactRig::BuildGlass()
{
    using namespace LabPane;
    GroundHits=FrameHits=Released=BodyHits=0;
    PaneCenter=bOffsetPane?FVector(-56,-128,104):FVector(-86,-65,104);
    const FRotator Rot(0,bOffsetPane?-22:32,0);
    PaneNormal=Rot.Vector();
    auto BoxAt=[&](FVector Offset,FVector Size,FLinearColor Tint){
        auto* C=Shape(PaneCenter+Rot.RotateVector(Offset),Size,Tint);
        C->SetStaticMesh(Box);
        C->SetWorldRotation(Rot);
        C->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        C->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
        return C;
    };
    const FLinearColor Steel(.061f,.085f,.11f), Silver(.35f,.41f,.44f);
    for(double S:{-1.,1.}){
        BoxAt({0,S*(HalfW+2),-8},{5,3.8,191},Steel);
        BoxAt({0,S*49,-101},{41,13,6},Steel);
        BoxAt({0,0,S*(HalfH+2)},{5,98,3.8},Silver);
        BoxAt({-3,S*51,-85},{2,6,15},{.91f,.38f,.055f});
    }
    if(!PaneMaterial){
        auto* M=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineDebugMaterials/M_SimpleTranslucent.M_SimpleTranslucent"));
        auto* Mat=UMaterialInstanceDynamic::Create(M?M:Paint.Get(),this);
        Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor(.2f,.54f,.62f,.21f));
        Mat->SetScalarParameterValue(TEXT("Opacity"),.21f);
        PaneMaterial=Mat;
        auto* Edge=UMaterialInstanceDynamic::Create(Paint,this);
        Edge->SetVectorParameterValue(TEXT("Color"),FLinearColor(.39f,.74f,.79f));
        EdgeMaterial=Edge;
    }
    auto* Panel=BoxAt({0,0,0},{2*HalfT,HalfW*2,HalfH*2},Steel);
    Panel->SetMaterial(0,PaneMaterial);
    Panel->SetCastShadow(false);
    Panel->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Glass=Panel;
}

bool AImpactRig::IsPane(UPrimitiveComponent* Hit) const
{
    if(!Hit) return false;
    if(Hit==Glass.Get()) return true;
    for(const auto& S:Shards) if(!S.Free && S.Mesh.Get()==Hit) return true;
    return false;
}

void AImpactRig::Shatter()
{
    BreakPane(PaneCenter+FVector(0,0,12),true);
}

void AImpactRig::BreakPane(FVector Point,bool Entire,bool Pressure)
{
    using namespace LabPane;
    const FQuat Rot=PaneNormal.Rotation().Quaternion();
    const FVector Local=Rot.UnrotateVector(Point-PaneCenter);
    const FVector2D Focus(FMath::Clamp(Local.Y,1-HalfW,HalfW-1),FMath::Clamp(Local.Z,1-HalfH,HalfH-1));
    const FVector OriginPoint=PaneCenter+Rot.RotateVector({0,Focus.X,Focus.Y});
    FRandomStream R(1489+Pattern*3571+FMath::RoundToInt(Focus.X*9+Focus.Y*127));
    if(Glass.IsValid()){
        Glass->DestroyComponent();
        Glass.Reset();
        const FPolygon Sites=Seeds(Focus,R);
        double Total=0;
        TArray<FPolygon> Polygons;
        for(const auto& Seed:Sites){
            FPolygon Cell{{-HalfW,-HalfH},{HalfW,-HalfH},{HalfW,HalfH},{-HalfW,HalfH}};
            for(const auto& Other:Sites) if(Seed!=Other) Clip(Cell,(Seed+Other)*.5,Other-Seed);
            if(Cell.Num()<3) continue;
            double Area=0;
            FVector2D Center=FVector2D::ZeroVector;
            for(int I=0;I<Cell.Num();I++){
                Center+=Cell[I];
                Area+=Cell[I]^Cell[(I+1)%Cell.Num()];
            }
            Area*=.5;
            Total+=Area;
            Center/=Cell.Num();
            auto* C=NewObject<UProceduralMeshComponent>(this);
            C->SetMobility(EComponentMobility::Movable);
            C->bUseComplexAsSimpleCollision=false;
            C->bUseAsyncCooking=false;
            C->SetWorldLocationAndRotation(PaneCenter+Rot.RotateVector({0,Center.X,Center.Y}),Rot);
            C->SetCollisionProfileName(TEXT("PhysicsActor"));
            C->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
            C->SetCanEverAffectNavigation(false);
            C->SetCastShadow(false);
            ShapeCell(C,Cell,Center);
            C->SetMaterial(0,PaneMaterial);
            C->SetMaterial(1,EdgeMaterial);
            C->SetNotifyRigidBodyCollision(true);
            C->OnComponentHit.AddDynamic(this,&AImpactRig::GlassContact);
            C->RegisterComponent();
            C->SetMassOverrideInKg(NAME_None,FMath::Clamp(float(Area*.0024),.025f,1.2f));
            C->SetLinearDamping(.12f);
            C->SetAngularDamping(.52f);
            C->SetUseCCD(true);
            Effects.Add(C);
            auto& S=Shards.AddDefaulted_GetRef();
            S.Mesh=C;
            S.Width=FMath::Sqrt(Area);
            for(FVector2D V:Cell)
                S.Framed|=FMath::Abs(V.X)>HalfW-.01 || FMath::Abs(V.Y)>HalfH-.01;
            // A corner alone cannot support another piece. Require a shared edge.
            for(int32 I=0;I<Polygons.Num();I++){
                int32 Common=0;
                for(FVector2D V:Cell)
                    if(Polygons[I].ContainsByPredicate([V](FVector2D P){return P.Equals(V,.001);})) ++Common;
                if(Common<2) continue;
                Shards[I].Neighbors.Add(Shards.Num()-1);
                S.Neighbors.Add(I);
            }
            Polygons.Add(MoveTemp(Cell));
        }
        UE_LOG(LogTemp,Display,TEXT("LAB fracture cells=%d area=%.1f contact=%s"),Shards.Num(),Total,*OriginPoint.ToString());
        if(FMath::Abs(Total-4*HalfW*HalfH)>1) UE_LOG(LogTemp,Error,TEXT("LAB pane coverage failed"));
    }
    int32 Count=0;
    for(auto& S:Shards){
        auto* C=S.Mesh.Get();
        if(!C || S.Free || S.Delay>=0) continue;
        const FVector Delta=C->GetComponentLocation()-OriginPoint;
        const float Dist=Delta.Size();
        if(!Entire && Dist>R.FRandRange(24,39)) continue;
        const float Weight=FMath::Exp(-Dist/45.f);
        const FVector Axis=Pressure?(C->GetComponentLocation()-BlastCenter).GetSafeNormal():PaneNormal;
        S.Kick=Axis*(40+Weight*R.FRandRange(370,590))+Delta.GetSafeNormal()*R.FRandRange(23,129)
            +R.VRand()*R.FRandRange(25,109)+FVector(0,0,Weight*115);
        S.Spin=R.VRand()*R.FRandRange(125,740);
        S.Delay=Dist/1350.f+R.FRandRange(0,.012);
        ++Count;
    }
    if(Count && !Entire){
        // Drop islands which no longer have a path to the window frame.
        TArray<int32> Supported;
        for(int32 I=0;I<Shards.Num();I++)
            if(Shards[I].Framed && !Shards[I].Free && Shards[I].Delay<0) Supported.Add(I);
        for(int32 I=0;I<Supported.Num();I++){
            for(int32 J:Shards[Supported[I]].Neighbors)
                if(!Shards[J].Free && Shards[J].Delay<0) Supported.AddUnique(J);
        }
        for(int32 I=0;I<Shards.Num();I++){
            FShard& S=Shards[I];
            if(S.Free || S.Delay>=0 || Supported.Contains(I)) continue;
            S.Delay=.085f;
            S.Spin=R.VRand()*84;
            ++Count;
        }
    }
    if(Count){
        PlayLabSound(GetWorld(),ELabSound::Glass);
        if(!Pressure) Status=Entire?TEXT("GLASS   /   RELEASE"):TEXT("GLASS   /   FRACTURE");
        UE_LOG(LogTemp,Display,TEXT("LAB fracture scheduled=%d full=%d"),Count,Entire);
    }
}

void AImpactRig::TickGlass(float Dt)
{
    for(auto& S:Shards){
        auto* C=S.Mesh.Get();
        if(!C || S.Lodged) continue;
        if(S.Free){
            S.Speed=C->GetPhysicsLinearVelocity().Size();
            continue;
        }
        if(S.Delay<0 || (S.Delay-=Dt)>0) continue;
        S.Free=true;
        ++Released;
        C->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
        C->SetSimulatePhysics(true);
        C->SetPhysicsLinearVelocity(S.Kick);
        C->SetPhysicsAngularVelocityInDegrees(S.Spin);
        S.Speed=S.Kick.Size();
    }
}

void AImpactRig::GlassContact(UPrimitiveComponent* Part,AActor* OtherActor,UPrimitiveComponent* Other,
    FVector Impulse,const FHitResult& Hit)
{
    if(!Other || !Part || !Body) return;
    FShard* S=Shards.FindByPredicate([&](const FShard& Item){return Item.Mesh.Get()==Part;});
    if(!S || !S->Free || S->Lodged) return;
    if(Other!=Body){
        if(!S->Touched && !Other->IsA<UProceduralMeshComponent>()){
            S->Touched=true;
            if(Hit.ImpactPoint.Z<2) ++GroundHits; else ++FrameHits;
        }
        return;
    }
    ++BodyHits;
    // Glancing contact and broad-face impacts bounce. A chip can lodge only on first contact.
    const bool First=!S->Touched;
    S->Touched=true;
    const double Flat=FMath::Abs(Part->GetForwardVector()|Hit.ImpactNormal);
    if(!First || S->Speed<205 || S->Width>13 || Flat>.52 || Hit.BoneName.IsNone() ||
       Body->IsBoneHiddenByName(Hit.BoneName)) return;
    S->Lodged=true;
    Part->SetSimulatePhysics(false);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetWorldLocation(FMath::Lerp(Part->GetComponentLocation(),Hit.ImpactPoint,.33));
    Part->AttachToComponent(Body,FAttachmentTransformRules::KeepWorldTransform,Hit.BoneName);
    ++Embedded;
    Hurt(4);
    Contact=Hit.ImpactPoint;
    MarkerTime=.22f;
    Spray(Contact,Hit.ImpactNormal,4);
    OnImpact(Hit.BoneName,Contact,false);
    Status=FString::Printf(TEXT("GLASS   /   %d EMBEDDED"),Embedded);
    UE_LOG(LogTemp,Display,TEXT("LAB Chaos contact %s at %s hp=%d"),*Hit.BoneName.ToString(),*Contact.ToString(),Health);
}

void AImpactRig::Wave(float Dt)
{
    if(!Blasted || WaveRadius>=385) return;
    WaveRadius+=Dt*760;
    const float Distance=FVector::Distance(Body->GetBoneLocation(TEXT("spine_03")),BlastCenter);
    if(!WavePane && WaveRadius>=FVector::Distance(PaneCenter,BlastCenter)){
        WavePane=true;
        BreakPane(BlastCenter,true,true);
    }
    if(!WaveBody && WaveRadius>=Distance){
        WaveBody=true;
        const float Gain=FMath::Clamp(1-Distance/270.f,0.f,1.f);
        if(Gain>.1f){
            for(FName Bone:{FName("upperarm_l"),FName("upperarm_r"),FName("thigh_l"),FName("thigh_r"),FName("head")}){
                const FVector P=Body->GetBoneLocation(Bone);
                if((P-BlastCenter).Size()<128) Strike(Bone,P,true);
            }
            Hurt(FMath::RoundToInt(135*Gain));
            if(Fallen || Gain>.65f) Collapse(((Body->GetBoneLocation(TEXT("pelvis"))-BlastCenter).GetSafeNormal()*170+FVector(68,0,265))*Gain);
            if(Removed.Num()) Gibs(Body->GetBoneLocation(TEXT("spine_03")),20);
            UE_LOG(LogTemp,Display,TEXT("LAB shockwave removed=%d loose=%d"),Removed.Num(),LooseCount());
        }
        Status=TEXT("SHOCKWAVE   /   RESET  R");
    }
    for(auto& M:Flying){
        if(M.Droplet || M.WaveHit || !M.Part.IsValid()) continue;
        const FVector D=M.Part->GetComponentLocation()+M.Pivot-BlastCenter;
        if(D.Size()>WaveRadius) continue;
        M.WaveHit=true;
        M.Resting=false;
        M.Age=0;
        M.Velocity=M.Velocity*.41+(D.GetSafeNormal()*255+FVector(45,0,238))*FMath::Max(0.,1-D.Size()/410.);
    }
    for(auto& S:Shards){
        auto* C=S.Mesh.Get();
        if(!S.Free || S.Lodged || S.WaveHit || !C) continue;
        const FVector D=C->GetComponentLocation()-BlastCenter;
        if(D.Size()>WaveRadius) continue;
        S.WaveHit=true;
        C->AddImpulse((D.GetSafeNormal()*275+FVector(0,0,132))*FMath::Max(0.,1-D.Size()/410.),NAME_None,true);
    }
}
