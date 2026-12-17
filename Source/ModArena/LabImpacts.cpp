#include "GoreLab.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

void AImpactRig::ResetSurfaces()
{
    for(auto& C:DropMeshes) if(IsValid(C)) C->DestroyComponent();
    for(auto& C:Stains) if(IsValid(C)) C->DestroyComponent();
    Drops.Reset(); DropMeshes.Reset(); Stains.Reset(); NextStain=0;
}

void AImpactRig::SpawnDrop(FVector Point,FVector Velocity,float Diameter,float Width)
{
    if(Drops.Num()>=DropLimit) return;
    const int32 Slot=Drops.Add({Velocity,0,Width});
    if(!DropMeshes.IsValidIndex(Slot)){
        auto* Mesh=Shape(Point,FVector(1),{.34f,.002f,.006f});
        Effects.Pop(EAllowShrinking::No); // Pool owns this component until reset.
        Mesh->SetCastShadow(false);
        DropMeshes.Add(Mesh);
    }
    auto* Mesh=DropMeshes[Slot].Get();
    Mesh->SetWorldLocation(Point);
    Mesh->SetWorldRotation(Velocity.Rotation());
    Mesh->SetWorldScale3D(FVector(1.7,1,1)*Diameter*.01);
    Mesh->SetVisibility(true);
}

void AImpactRig::Spray(FVector Point,FVector Normal,int32 Count,float Amount)
{
    const float Scale=FMath::Sqrt(Amount);
    for(int i=0;i<Count && Drops.Num()<DropLimit;++i){
        const float D=ImpactRandom.FRandRange(.65f,2.4f);
        const FVector Dir=ImpactRandom.VRand();
        const FVector V=Dir*ImpactRandom.FRandRange(60.f,205.f)*Scale+Normal*85+FVector(0,0,65);
        SpawnDrop(Point,V,D,ImpactRandom.FRandRange(2.f,9.f)*Scale);
    }
}

bool AImpactRig::TraceSurface(FVector Start,FVector End,FHitResult& Hit) const
{
    FCollisionQueryParams Params(SCENE_QUERY_STAT(LabSurface),false);
    if(Body) Params.AddIgnoredComponent(Body.Get());
    return GetWorld()->LineTraceSingleByChannel(Hit,Start,End,ECC_Visibility,Params)
        && !Hit.bStartPenetrating && Hit.GetComponent();
}

UProceduralMeshComponent* AImpactRig::SurfaceMark(const FHitResult& Hit,FVector Velocity,float Width,bool Pool)
{
    auto* Target=Hit.GetComponent();
    if(!Target || Width<=0 || Target->IsA<USkeletalMeshComponent>() ||
       (!LabMode && Target->GetCollisionObjectType()==ECC_Pawn)) return nullptr;
    const FVector N=Hit.ImpactNormal.GetSafeNormal();
    FVector Axis=FVector::VectorPlaneProject(Velocity,N).GetSafeNormal();
    if(Axis.IsNearlyZero()) Axis=FMath::Abs(N.X)<.8?N^FVector::ForwardVector:N^FVector::RightVector;
    const FQuat Basis=FRotationMatrix::MakeFromZX(N,Axis).ToQuat();
    const int32 Sides=Pool?20:9;
    TArray<FVector> Verts,Normals;
    TArray<int32> Indices;
    TArray<FVector2D> UV;
    Verts.Add(FVector::ZeroVector);
    UV.Add({.5,.5});
    // Trim the fan against this receiver. No projected volume to cross thin slabs.
    FCollisionQueryParams Params(SCENE_QUERY_STAT(LabEdge),false);
    for(int32 i=0;i<Sides;++i){
        const float Angle=UE_TWO_PI*i/Sides;
        FVector Ray(FMath::Cos(Angle),FMath::Sin(Angle)*.68,0);
        Ray*=Width*.5*(.89+.11*FMath::Sin(3*Angle+1.2));
        for(int Attempt=0;;++Attempt){
            FHitResult Edge;
            const FVector P=Hit.ImpactPoint+Basis.RotateVector(Ray);
            if(Target->LineTraceComponent(Edge,P+N*.4,P-N*.4,Params) &&
                (Edge.ImpactNormal|N)>.992 && Edge.ImpactPoint.Equals(P,.06)) break;
            if(Attempt==3){ Ray=FVector::ZeroVector; break; }
            Ray*=.5;
        }
        Verts.Add(Ray);
        UV.Add({.5+Ray.X/Width,.5+Ray.Y/Width});
        Indices.Append({0,1+(i+1)%Sides,i+1});
    }
    Normals.Init(FVector::UpVector,Verts.Num());
    if(!StainPaint){
        auto* Mat=UMaterialInstanceDynamic::Create(Paint,this);
        Mat->SetVectorParameterValue(TEXT("Color"),FLinearColor(.17f,.001f,.004f));
        StainPaint=Mat;
    }
    UProceduralMeshComponent* Mark;
    if(!Pool && Stains.Num()>=StainLimit){
        Mark=Stains[NextStain].Get();
        NextStain=(NextStain+1)%StainLimit;
        Mark->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    }else{
        Mark=NewObject<UProceduralMeshComponent>(this);
        Mark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mark->SetCastShadow(false);
        Mark->SetMaterial(0,StainPaint);
        Mark->RegisterComponent();
        if(Pool) Effects.Add(Mark);
        else Stains.Add(Mark);
    }
    Mark->SetVisibility(true);
    Mark->SetWorldTransform(FTransform(Basis,Hit.ImpactPoint+N*.12));
    Mark->CreateMeshSection(0,Verts,Indices,Normals,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
    Mark->AttachToComponent(Target,FAttachmentTransformRules::KeepWorldTransform);
    return Mark;
}

void AImpactRig::AdvanceDrops(float Delta)
{
    for(auto& Mark:Stains)
        if(Mark->IsVisible() && !Mark->GetAttachParent()) Mark->SetVisibility(false);
    for(auto& Leak:Leaks){
        if(Leak.Pool.IsValid() && !Leak.Pool->GetAttachParent()){
            Leak.Pool->SetVisibility(false);
            continue;
        }
        auto* Source=Leak.Source.Get();
        if(!Source || Leak.Age>=5 || Leak.Width<=0) continue;
        Leak.Age+=Delta;
        const FVector Point=Source->GetComponentLocation();
        if(Leak.Age>=Leak.NextDrop && Leak.Age<3){
            Leak.NextDrop=Leak.Age+.1f+Leak.Age*.12f;
            SpawnDrop(Point,ImpactRandom.VRand()*30+FVector(0,0,-30),1.4f,4.f);
        }
        if(Leak.Age<.85f) continue;
        if(!Leak.Pool.IsValid()){
            FHitResult Hit;
            if(TraceSurface(Point,Point-FVector(0,0,1800),Hit) && Hit.ImpactNormal.Z>.5)
                Leak.Pool=SurfaceMark(Hit,FVector::ForwardVector,Leak.Width,true);
        }
        if(Leak.Pool.IsValid()){
            const float Scale=FMath::Sqrt(FMath::Clamp((Leak.Age-.85f)/4.15f,.001f,1.f));
            Leak.Pool->SetWorldScale3D(FVector(Scale,Scale,1));
        }
    }
    for(int32 i=Drops.Num()-1;i>=0;--i){
        auto& D=Drops[i];
        auto* Mesh=DropMeshes[i].Get();
        const FVector Start=Mesh->GetComponentLocation();
        D.Age+=Delta;
        const FVector End=Start+D.Velocity*Delta-FVector(0,0,490*Delta*Delta);
        D.Velocity.Z-=980*Delta;
        FHitResult Hit;
        if(TraceSurface(Start,End,Hit)) SurfaceMark(Hit,D.Velocity,D.Diameter,false);
        else if(D.Age<2.5f){
            Mesh->SetWorldLocationAndRotation(End,D.Velocity.Rotation());
            continue;
        }
        Mesh->SetVisibility(false);
        DropMeshes.Swap(i,Drops.Num()-1);
        Drops.RemoveAtSwap(i,1,EAllowShrinking::No);
    }
}

void AImpactRig::TestImpacts()
{
    const FName Joint("lowerarm_l");
    FArenaImpact Event{Joint,Body->GetBoneLocation(Joint),FVector::RightVector,1.f,728u,LastSequence+1,true};
    const bool First=PresentImpact(Event);
    const int32 Before=Effects.Num();
    const FVector Launch=Drops.IsEmpty()?FVector::ZeroVector:Drops[0].Velocity;
    if(!First || PresentImpact(Event) || Effects.Num()!=Before || Health!=100 || Hits!=1 ||
        Removed.Num()!=1 || Drops.Num()!=25)
        UE_LOG(LogTemp,Error,TEXT("LAB impact replay failed"));
    Rebuild();
    if(PresentImpact(Event)) UE_LOG(LogTemp,Error,TEXT("LAB stale sequence failed"));
    ++Event.Sequence;
    if(!PresentImpact(Event) || Drops.IsEmpty() || !Launch.Equals(Drops[0].Velocity,.001))
        UE_LOG(LogTemp,Error,TEXT("LAB impact seed failed"));
    Rebuild();
    auto* Walk=Shape({0,350,90},{128,100,6},{.3f,.3f,.4f},true);
    auto* Ramp=Shape({0,500,90},{128,100,6},{.3f,.3f,.4f},true);
    Ramp->SetWorldRotation(FRotator(25,0,0));
    SpawnDrop({170,325,173},{400,0,0},1,8);
    SpawnDrop({0,350,115},{0,0,-390},1,8);
    SpawnDrop({0,500,115},{0,0,-390},1,8);
    AdvanceDrops(.1f);
    if(Stains.Num()!=3 || !Drops.IsEmpty() ||
        Stains[0]->GetAttachParent()!=Ramp || !Stains[0]->GetUpVector().Equals(Ramp->GetUpVector(),.01) ||
        Stains[1]->GetAttachParent()!=Walk || !FMath::IsNearlyEqual(Stains[1]->GetComponentLocation().Z,93.12,.05) ||
        Stains[2]->GetUpVector().X>-.99)
        UE_LOG(LogTemp,Error,TEXT("LAB surface orientation failed"));
    for(int i=0;i<DropLimit+3;i++) SpawnDrop({5,350,110},{0,0,-390},1,6);
    AdvanceDrops(.1f);
    if(Stains.Num()!=StainLimit || DropMeshes.Num()!=DropLimit || !Drops.IsEmpty())
        UE_LOG(LogTemp,Error,TEXT("LAB pool reuse failed"));
    UE_LOG(LogTemp,Display,TEXT("LAB replay and wall, walkway, slope checks drops=%d marks=%d"),DropMeshes.Num(),Stains.Num());
    auto* Drip=Shape({-4,350,126},{1,1,1},{.34f,.002f,.006f});
    Leaks.Add({Drip,nullptr});
    AdvanceDrops(.95f);
    auto* Pool=Leaks[0].Pool.Get();
    if(!Pool || Pool->GetAttachParent()!=Walk || !FMath::IsNearlyEqual(Pool->GetComponentLocation().Z,93.12,.05))
        UE_LOG(LogTemp,Error,TEXT("LAB raised pooling failed"));
    Walk->DestroyComponent();
    Ramp->DestroyComponent();
    AdvanceDrops(.01f);
    if((Pool && Pool->IsVisible()) || Stains.ContainsByPredicate([](const auto& Mark){return Mark->IsVisible();}))
        UE_LOG(LogTemp,Error,TEXT("LAB removed receiver cleanup failed"));
    Rebuild();
    if(!Stains.IsEmpty() || !DropMeshes.IsEmpty() || !Leaks.IsEmpty())
        UE_LOG(LogTemp,Error,TEXT("LAB surface reset failed"));
}
