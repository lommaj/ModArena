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

// Radiating cracks, two uneven rings and a perimeter shared exactly by adjacent cells.
// Triangulating alternate wedges gives the long splinters in QuankFree's panel study.
TArray<FPolygon> PatternCells(FVector2D Focus,FRandomStream& Random)
{
    const FVector2D Corner[]={{-HalfW,-HalfH},{HalfW,-HalfH},{HalfW,HalfH},{-HalfW,HalfH}};
    FPolygon Rings[3];
    for(int I=0;I<4;I++){
        const int N=I%2?6:4;
        for(int J=0;J<N;J++){
            const double A=J?(J+Random.FRandRange(-.24,.24))/N:0.;
            const FVector2D End=FMath::Lerp(Corner[I],Corner[(I+1)%4],A);
            Rings[0].Add(FMath::Lerp(Focus,End,Random.FRandRange(.18,.32)));
            Rings[1].Add(FMath::Lerp(Focus,End,Random.FRandRange(.46,.72)));
            Rings[2].Add(End);
        }
    }
    TArray<FPolygon> Cells;
    for(int I=0;I<Rings[0].Num();I++){
        const int J=(I+1)%Rings[0].Num();
        Cells.Add(FPolygon{Focus,Rings[0][I],Rings[0][J]});
        for(int K=0;K<2;K++){
            const auto& In=Rings[K];
            const auto& Out=Rings[K+1];
            if((I+K)%2) Cells.Add(FPolygon{In[I],Out[I],Out[J],In[J]});
            else{
                Cells.Add(FPolygon{In[I],Out[I],Out[J]});
                Cells.Add(FPolygon{In[I],Out[J],In[J]});
            }
        }
    }
    return Cells;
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
    InstallPane(bOffsetPane?FVector(-56,-128,104):FVector(-86,-65,104),FRotator(0,bOffsetPane?-22:32,0));
}

void AImpactRig::BuildArenaPane(FVector Center,FRotator Rotation)
{
    if(Body || LabMode) return;
    Blasted=false;
    Sparks.Reset();
    Flare.Reset();
    RingTime=WaveRadius=0;
    Shards.Reset();
    Glass.Reset();
    for(auto& C:Effects) if(IsValid(C)) C->DestroyComponent();
    Effects.Reset();
    InstallPane(Center,Rotation);
}

void AImpactRig::InstallPane(FVector Center,FRotator Rot)
{
    using namespace LabPane;
    Anchors.Reset(); SkinPositions.Reset(); SkinFrame=MAX_uint64; FollowUpdates=0;
    GlassCuts=0; PaneStress=0; CutsByRegion.Reset();
    GroundHits=FrameHits=Released=BodyHits=0;
    PaneCenter=Center;
    PaneRotation=Rot.Quaternion();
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

void AImpactRig::BreakPane(FVector Point,bool Entire,bool Pressure,bool CrackOnly)
{
    using namespace LabPane;
    const FQuat Rot=PaneRotation;
    const FVector Local=Rot.UnrotateVector(Point-PaneCenter);
    const FVector2D Focus(FMath::Clamp(Local.Y,6-HalfW,HalfW-6),FMath::Clamp(Local.Z,6-HalfH,HalfH-6));
    const FVector OriginPoint=PaneCenter+Rot.RotateVector({0,Focus.X,Focus.Y});
    FRandomStream R(1489+Pattern*3571+FMath::RoundToInt(Focus.X*9+Focus.Y*127));
    if(Glass.IsValid()){
        Glass->DestroyComponent();
        Glass.Reset();
        double Total=0;
        TArray<FPolygon> Polygons;
        for(FPolygon& Cell:PatternCells(Focus,R)){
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
            if(Body){
                C->SetNotifyRigidBodyCollision(true);
                C->OnComponentHit.AddDynamic(this,&AImpactRig::GlassContact);
            }
            C->RegisterComponent();
            C->SetMassOverrideInKg(NAME_None,FMath::Clamp(float(Area*.0024),.025f,1.2f));
            C->SetLinearDamping(.12f);
            C->SetAngularDamping(.52f);
            C->SetUseCCD(true);
            Effects.Add(C);
            auto& S=Shards.AddDefaulted_GetRef();
            S.Mesh=C;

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
    if(CrackOnly){
        Status=TEXT("GLASS   /   CRACKED");
        PlayLabSound(GetWorld(),ELabSound::Impact);
        return;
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
    if(Body) FollowContacts();
    for(auto& S:Shards){
        auto* C=S.Mesh.Get();
        if(!C || S.Lodged) continue;
        if(S.Free){
            S.Linear=C->GetPhysicsLinearVelocity();
            S.Angular=C->GetPhysicsAngularVelocityInRadians();
            S.Center=C->GetCenterOfMass();
            continue;
        }
        if(S.Delay<0 || (S.Delay-=Dt)>0) continue;
        S.Free=true;
        ++Released;
        if(!Body) C->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
        C->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
        C->SetSimulatePhysics(true);
        C->SetPhysicsLinearVelocity(S.Kick);
        C->SetPhysicsAngularVelocityInDegrees(S.Spin);
        S.Linear=S.Kick;
        S.Angular=S.Spin*(UE_PI/180.);
        S.Center=C->GetCenterOfMass();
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
    // Use the pre-solver point velocity. The solver may already have reversed the shard.
    const FVector V=S->Linear+(S->Angular^(Hit.ImpactPoint-S->Center))
        -Body->GetPhysicsLinearVelocityAtPoint(Hit.ImpactPoint,Hit.BoneName);
    const float Approach=FMath::Abs(V|Hit.ImpactNormal);
    if(S->Touched || GlassCuts>=12 || Approach<100 || V.Size()<200 || Hit.BoneName.IsNone()
        || Body->IsBoneHiddenByName(Hit.BoneName)) return;
    const FName Region=SelectJoint(Hit.BoneName);
    int32& Count=CutsByRegion.FindOrAdd(Region.IsNone()?FName("torso"):Region);
    if(Count>=3) return;
    S->Touched=true;
    ++Count;
    ++GlassCuts;
    const bool Lodge=Embedded<8 && Approach>=315 && Approach>V.Size()*.52;
    Contact=Hit.ImpactPoint;
    MarkerTime=.22f;
    if(Lodge){
        S->Lodged=true;
        Part->SetSimulatePhysics(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        // Leave a small visible tip in the moving region instead of an entire panel cell.
        const FVector Away=-V.GetSafeNormal();
        Part->SetWorldScale3D({.55,.42,.42});
        Part->SetWorldLocation(Contact+Away*1.4);
        Part->AttachToComponent(Body,FAttachmentTransformRules::KeepWorldTransform,Hit.BoneName);
        ++Embedded;
    }
    if(Effects.Num()<CosmeticLimit){
        auto* Mark=Shape(Contact,{2.5,3,2},{.19f,.003f,.005f});
        Mark->AttachToComponent(Body,FAttachmentTransformRules::KeepWorldTransform,Hit.BoneName);
        BindContact(Hit.BoneName,Contact,Mark,Lodge?Part:nullptr);
    }
    Hurt(Lodge?4:2);
    Spray(Contact,Hit.ImpactNormal,4);
    OnImpact(Hit.BoneName,Contact,false);
    Status=FString::Printf(TEXT("GLASS   /   %d CUTS    %d LODGED"),GlassCuts,Embedded);
    UE_LOG(LogTemp,Display,TEXT("LAB Chaos contact %s at %s hp=%d"),*Hit.BoneName.ToString(),*Contact.ToString(),Health);
}

void AImpactRig::SetWaveSize(int32 Size)
{
    WaveSize=FMath::Clamp(Size,1,3);
    Status=WaveSize==1?TEXT("WAVE   /   SMALL"):WaveSize==2?TEXT("WAVE   /   MEDIUM"):TEXT("WAVE   /   LARGE");
}

void AImpactRig::Wave(float Dt)
{
    if(!Blasted || WaveRadius>=WaveRange) return;
    WaveRadius=FMath::Min(WaveRange,WaveRadius+Dt*(WaveRange/.51f));
    auto Load=[&](double Distance){
        return WaveStrength*FMath::Pow(FMath::Max(0.f,1.f-float(Distance)/WaveRange),1.35f);
    };
    WaveTimber();
    const FVector Right=FVector::UpVector^PaneNormal;
    const FVector Offset=BlastCenter-PaneCenter;
    const FVector Nearest=PaneCenter+Right*FMath::Clamp(Offset|Right,-LabPane::HalfW,LabPane::HalfW)
        +FVector::UpVector*FMath::Clamp(Offset.Z,-LabPane::HalfH,LabPane::HalfH);
    const float PaneDist=FVector::Distance(Nearest,BlastCenter);
    if(!WavePane && WaveRadius>=PaneDist){
        WavePane=true;
        PaneStress+=Load(PaneDist)*Transmission(Nearest);
        if(PaneStress>.22f && (Glass.IsValid() || Released<Shards.Num()))
            BreakPane(Nearest,true,true,PaneStress<.61f);
    }
    const float Distance=Body?FVector::Distance(Body->GetBoneLocation(TEXT("spine_03")),BlastCenter):0.f;
    if(Body && !WaveBody && WaveRadius>=Distance){
        WaveBody=true;
        const float Gain=Load(Distance)*Transmission(Body->GetBoneLocation(TEXT("spine_03")));
        if(Gain>.1f){
            // Freeze the joint ranking before changing the pose or enabling ragdoll physics.
            struct FCandidate { FName Bone; FVector Position; float Score; };
            TArray<FCandidate> Candidates;
            for(FName Bone:{FName("upperarm_l"),FName("upperarm_r"),FName("thigh_l"),FName("thigh_r"),FName("head")}){
                if(Removed.Contains(Bone) || Body->GetBoneIndex(Bone)==INDEX_NONE) continue;
                const FVector P=Body->GetBoneLocation(Bone);
                const float Hold=Bone==TEXT("head")?.76f:Bone.ToString().StartsWith(TEXT("thigh"))?.81f:.68f;
                float Score=Load((P-BlastCenter).Size())*Transmission(P)/Hold;
                if(CutsByRegion.Contains(Bone)) Score*=1.14f;
                if(Score>=1) Candidates.Add({Bone,P,Score});
            }
            Candidates.Sort([](const FCandidate& A,const FCandidate& B){return A.Score>B.Score;});
            const int Before=Removed.Num();
            for(int I=0;I<FMath::Min(CutLimit,Candidates.Num());I++)
                Strike(Candidates[I].Bone,Candidates[I].Position,true);
            const int NewCuts=Removed.Num()-Before;
            Hurt(FMath::RoundToInt(86*Gain));
            if(Fallen || Gain>.65f) Collapse(((Body->GetBoneLocation(TEXT("pelvis"))-BlastCenter).GetSafeNormal()*170+FVector(68,0,265))*Gain);
            if(NewCuts){
                const FVector Center=Body->GetBoneLocation(TEXT("spine_03"));
                Gibs(Center,4*NewCuts);
                ExtraFragments(Center,nullptr,LastSequence*4079u,2*NewCuts);
            }
            UE_LOG(LogTemp,Display,TEXT("LAB shockwave size=%d cuts=%d removed=%d loose=%d"),ActiveSize,NewCuts,Removed.Num(),LooseCount());
        }
    }
    for(auto& M:Flying){
        if(M.WaveHit || !M.Part.IsValid()) continue;
        auto* C=M.Rigid.Get();
        const FVector D=(C?C->GetComponentLocation():M.JointPosition())-BlastCenter;
        if(D.Size()>WaveRadius) continue;
        M.WaveHit=true;
        const FVector Kick=(D.GetSafeNormal()*172+FVector(45,0,135))*Load(D.Size())*Transmission(BlastCenter+D);
        if(C) C->AddImpulse(Kick,NAME_None,true);
        else M.Launch((M.Velocity+Kick).GetClampedToMaxSize(820),FVector::ZeroVector);
    }
    for(auto& Item:Cases){
        auto* C=Item.Mesh.Get();
        if(!C || Item.WaveHit) continue;
        const FVector D=C->GetComponentLocation()-BlastCenter;
        if(D.Size()>WaveRadius) continue;
        Item.WaveHit=true;
        C->AddImpulseAtLocation((D.GetSafeNormal()*820+FVector(0,0,840))*Load(D.Size())*Transmission(BlastCenter+D,true),
            C->GetComponentLocation()+FVector(-8,0,7));
    }
    for(auto& S:Shards){
        auto* C=S.Mesh.Get();
        if(!S.Free || S.Lodged || S.WaveHit || !C) continue;
        const FVector D=C->GetComponentLocation()-BlastCenter;
        if(D.Size()>WaveRadius) continue;
        S.WaveHit=true;
        C->AddImpulse((D.GetSafeNormal()*236+FVector(0,0,109))*Load(D.Size())*Transmission(BlastCenter+D),NAME_None,true);
    }
}
