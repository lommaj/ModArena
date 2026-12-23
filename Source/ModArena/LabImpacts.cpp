#include "GoreLab.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace ArenaBlood
{
// Linear scene colors. Thick pools absorb more light than thin edges.
static const FLinearColor Tones[]={
    {.045f,.0030f,.0036f}, {.069f,.0040f,.0048f}, {.095f,.0044f,.0055f},
    {.123f,.0060f,.0054f}, {.157f,.0085f,.0065f}
};
}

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
        auto* Mesh=Shape(Point,FVector(1),ArenaBlood::Tones[2]);
        Effects.Pop(EAllowShrinking::No); // Pool owns this component until reset.
        Mesh->SetCastShadow(false);
        DropMeshes.Add(Mesh);
    }
    auto* Mesh=DropMeshes[Slot].Get();
    // Appearance must not consume the replicated event's random stream.
    FRandomStream Look{int32(GetTypeHash(Velocity))};
    auto* PaintDrop=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
    if(PaintDrop) PaintDrop->SetVectorParameterValue(TEXT("Color"),ArenaBlood::Tones[Look.RandRange(1,4)]);
    const float Stretch=FMath::Clamp(float(Velocity.Size())/205.f,.75f,2.f)*Look.FRandRange(1.1f,1.65f);
    Mesh->SetWorldLocation(Point);
    Mesh->SetWorldRotation(Velocity.Rotation());
    Mesh->SetWorldScale3D(FVector(Stretch,.72,.62)*Diameter*.01);
    Mesh->SetVisibility(true);
}

void AImpactRig::Spray(FVector Point,FVector Normal,int32 Count,float Amount)
{
    const float Scale=FMath::Sqrt(Amount);
    for(int i=0;i<Count && Drops.Num()<DropLimit;++i){
        const float Mass=FMath::Square(ImpactRandom.FRand());
        const float D=.32f+Mass*1.42f;
        const FVector Dir=ImpactRandom.VRand();
        const float Speed=ImpactRandom.FRandRange(75.f,220.f)*Scale;
        const FVector V=Dir*Speed*(.62+.36*Mass)+Normal*Speed*(1.08-.66*Mass)+FVector(0,0,52);
        SpawnDrop(Point,V,D,(1.1f+Mass*ImpactRandom.FRandRange(4.5f,9.f))*Scale);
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
    if(N.IsNearlyZero()) return nullptr;
    const FVector Tangent=FVector::VectorPlaneProject(Velocity,N);
    const double Skid=Pool?0.:Tangent.Size()/FMath::Max(1.,Velocity.Size());
    FVector Axis=Tangent.GetSafeNormal();
    if(Axis.IsNearlyZero()) Axis=FMath::Abs(N.X)<.8?N^FVector::ForwardVector:N^FVector::RightVector;
    const FQuat Basis=FRotationMatrix::MakeFromZX(N,Axis).ToQuat();
    // A separate location seed leaves the lab's replay and fragment streams untouched.
    const FIntVector Cell(FMath::RoundToInt(Hit.ImpactPoint.X*4.),FMath::RoundToInt(Hit.ImpactPoint.Y*4.),
        FMath::RoundToInt(Hit.ImpactPoint.Z*4.));
    FRandomStream PatternStream(static_cast<int32>(GetTypeHash(Cell)));
    const bool Broad=Pool || Width>=12.f;
    if(!Pool && Width>38.f) Width*=PatternStream.FRandRange(.54f,.82f);
    const double Aspect=PatternStream.FRandRange(Pool?.84f:.53f,1.f);
    const int32 Spur=PatternStream.RandRange(0,3);
    const int32 Sides=Broad?26:10;
    const double Lip=PatternStream.FRandRange(.01f,.05f);
    TArray<FVector> Verts,Normals;
    TArray<int32> Indices;
    TArray<FVector2D> UV;
    const int32 VertCapacity=Broad?152:11;
    Verts.Reserve(VertCapacity); Normals.Reserve(VertCapacity); UV.Reserve(VertCapacity);
    Indices.Reserve(Broad?498:30);
    auto Vertex=[&](FVector P,FVector Facing){
        Verts.Add(P);
        Normals.Add(Facing);
        UV.Add({.5+P.X/Width,.5+P.Y/Width});
    };
    // Keep every island on the original receiver and plane, even on thin slabs.
    FCollisionQueryParams Params(SCENE_QUERY_STAT(LabEdge),false);
    auto Supported=[&](FVector Local){
        FHitResult Edge;
        const FVector P=Hit.ImpactPoint+Basis.RotateVector(Local);
        return Target->LineTraceComponent(Edge,P+N*.4,P-N*.4,Params) &&
            (Edge.ImpactNormal|N)>.992 && Edge.ImpactPoint.Equals(P,.06);
    };
    const float Phase=PatternStream.FRandRange(0.f,UE_TWO_PI);
    Vertex(FVector(0,0,Lip+.06),FVector::UpVector);
    for(int32 i=0;i<Sides;++i){
        const float Angle=UE_TWO_PI*i/Sides;
        const double C=FMath::Cos(Angle),S=FMath::Sin(Angle);
        const double Lobe=.13*FMath::Sin(3*Angle+Phase)+.08*FMath::Sin(5*Angle-Phase);
        const double Ripple=PatternStream.FRandRange(-.10f,.09f);
        const double Spike=!Pool && i%4==Spur?PatternStream.FRandRange(.08f,.37f):0.;
        FVector Ray=FVector(C*(1.+Skid*(.36+.29*C)),S*Aspect*(.94-.39*Skid),0)*
            (Width*.5*(.88+Lobe+Ripple+Spike));
        for(int Attempt=0;!Supported(Ray);++Attempt){
            if(Attempt==3){ Ray=FVector::ZeroVector; break; }
            Ray*=.5;
        }
        // A shallow curved lip gives grazing highlights without a second material.
        const FVector Out=Ray.GetSafeNormal();
        if(Broad) Vertex(Ray*.89+FVector(0,0,Lip+.045),(FVector::UpVector+Out*.025).GetSafeNormal());
        Vertex(Ray+FVector(0,0,Lip),(FVector::UpVector+Out*.34).GetSafeNormal());
        const int32 A=1+i*(Broad?2:1),B=1+((i+1)%Sides)*(Broad?2:1);
        Indices.Append({0,B,A});
        if(Broad) Indices.Append({A,B,B+1,A,B+1,A+1});
    }
    if(Broad){
        // Teardrops, glancing trails and wall runs share section zero and the stain limit.
        auto Bead=[&](FVector Mid,FVector Along,double Length,double Radius){
            const FVector Across(-Along.Y,Along.X,0);
            const FVector X=Along*Length,Y=Across*Radius;
            if(!Supported(Mid+X+Y) || !Supported(Mid+X-Y) ||
               !Supported(Mid-X+Y) || !Supported(Mid-X-Y)) return;
            const int32 Center=Verts.Num();
            Vertex(Mid+FVector(0,0,Lip+.08),FVector::UpVector);
            for(int32 I=0;I<8;++I){
                const double Angle=UE_TWO_PI*I/8.;
                const double C=FMath::Cos(Angle),S=FMath::Sin(Angle);
                Vertex(Mid+X*C+Y*(S*(.72+.28*C))+FVector(0,0,Lip+.012),
                    (FVector::UpVector+(Along*C+Across*S)*.36).GetSafeNormal());
                Indices.Append({Center,Center+1+(I+1)%8,Center+1+I});
            }
        };
        for(int32 I=0;I<7;++I){
            const float Angle=I*2.4f+Phase+PatternStream.FRandRange(-.36f,.36f);
            const FVector Dir=FVector(FMath::Cos(Angle)+Skid*.68,FMath::Sin(Angle),0).GetSafeNormal();
            const double Offset=Width*PatternStream.FRandRange(.62f,1.02f);
            const double R=Width*PatternStream.FRandRange(.021f,.063f);
            Bead(Dir*Offset,Dir,R*(1.2+Skid),R);
        }
        if(Skid>.15){
            for(double Side:{-1.,1.}){
                const double Offset=PatternStream.FRandRange(.11f,.23f)*Side;
                const double Extent=Width*(.165+.21*Skid)*PatternStream.FRandRange(.68f,1.f);
                Bead(FVector(.28*Width+Extent,Offset*Width,0),FVector::ForwardVector,Extent,.034*Width);
            }
        }
        if(FMath::Abs(N.Z)<.6){
            const FVector Down=Basis.UnrotateVector(FVector::VectorPlaneProject(-FVector::UpVector,N).GetSafeNormal());
            for(double Side:{-1.,1.}){
                const FVector Start=FVector(-Down.Y,Down.X,0)*(.16*Width*Side);
                const double Reach=Width*PatternStream.FRandRange(.28f,.56f);
                Bead(Start+Down*Reach,Down,Reach,Width*.032);
            }
        }
    }
    if(StainPalette.IsEmpty()){
        auto* Wet=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Foundry/M_Alloy.M_Alloy"));
        for(const auto& Tone:ArenaBlood::Tones){
            auto* Mat=UMaterialInstanceDynamic::Create(Wet?Wet:Paint.Get(),this);
            Mat->SetVectorParameterValue(Wet?TEXT("Tint"):TEXT("Color"),Tone);
            if(Wet){
                Mat->SetScalarParameterValue(TEXT("Metal"),0.f);
                Mat->SetScalarParameterValue(TEXT("Rough"),.31f+Tone.R);
                Mat->SetScalarParameterValue(TEXT("Glow"),0.f);
            }
            StainPalette.Add(Mat);
        }
    }
    UProceduralMeshComponent* Mark;
    if(!Pool && Stains.Num()>=StainLimit){
        Mark=Stains[NextStain].Get();
        NextStain=(NextStain+1)%StainLimit;
        Mark->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    }else{
        Mark=NewObject<UProceduralMeshComponent>(this);
        Mark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mark->SetGenerateOverlapEvents(false);
        Mark->SetCanEverAffectNavigation(false);
        Mark->SetCastShadow(false);
        Mark->RegisterComponent();
        if(Pool) Effects.Add(Mark);
        else Stains.Add(Mark);
    }
    const int32 Tone=PatternStream.RandRange(Pool?0:1,Broad?2:4);
    Mark->SetMaterial(0,StainPalette[Tone]);
    Mark->SetVisibility(true);
    // Foundry and Spillway's nonblocking floor plates top out 3 mm
    // above the arena's collision slab. Clear that dressing on upward
    // floor hits without moving wall, stair or lab marks off their planes.
    const bool ArenaFloor=N.Z>.99 && FMath::Abs(Hit.ImpactPoint.Z)<.5 && !LabMode;
    Mark->SetWorldTransform(FTransform(Basis,Hit.ImpactPoint+N*(ArenaFloor?.56:.12)));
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
    // Exercise a broad, glancing strike on the same isolated walkway. The original
    // spray used up the rack, so this must reuse a component without changing the RNG.
    const int32 SavedSeed=ImpactRandom.GetCurrentSeed();
    FHitResult FloorHit;
    auto* Wide=TraceSurface({0,350,115},{0,350,80},FloorHit)?
        SurfaceMark(FloorHit,FVector(0,300,-100),26.f,false):nullptr;
    const auto* Section=Wide?Wide->GetProcMeshSection(0):nullptr;
    if(!Section || Wide->GetAttachParent()!=Walk || !Wide->GetForwardVector().Equals(FVector::RightVector,.01) ||
       Wide->GetNumSections()!=1 || Wide->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
       Section->ProcVertexBuffer.Num()!=53+9*9 || Section->ProcIndexBuffer.Num()!=234+9*24 ||
       Stains.Num()!=StainLimit || ImpactRandom.GetCurrentSeed()!=SavedSeed){
        UE_LOG(LogTemp,Error,TEXT("LAB directional splatter failed"));
    }else{
        for(int32 I=0;I<7;++I)
            if(Section->ProcVertexBuffer[53+I*9].Position.Size2D()<15.)
                UE_LOG(LogTemp,Error,TEXT("LAB satellite spacing failed"));
        UE_LOG(LogTemp,Display,TEXT("LAB directional splatter satellites=7 trails=2 sections=1"));
    }
    Walk->DestroyComponent();
    Ramp->DestroyComponent();
    AdvanceDrops(.01f);
    if((Pool && Pool->IsVisible()) || Stains.ContainsByPredicate([](const auto& Mark){return Mark->IsVisible();}))
        UE_LOG(LogTemp,Error,TEXT("LAB removed receiver cleanup failed"));
    Rebuild();
    if(!Stains.IsEmpty() || !DropMeshes.IsEmpty() || !Leaks.IsEmpty())
        UE_LOG(LogTemp,Error,TEXT("LAB surface reset failed"));
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaSplatterTest,"ModArena.Reactions.Splatter",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FArenaSplatterTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Splatter world"),World)) return false;
    ON_SCOPE_EXIT {World->DestroyWorld(false);};
    World->InitializeActorsForPlay(FURL());
    auto* Rig=World->SpawnActor<AImpactRig>();
    if(!TestNotNull(TEXT("Spray fixture"),Rig)) return false;
    Rig->ImpactRandom.Initialize(728);
    Rig->Spray({0,0,90},FVector::ForwardVector,32);
    if(!TestEqual(TEXT("Requested drops"),Rig->Drops.Num(),32)) return false;
    int32 Fine=0,Large=0;
    for(const auto& Drop:Rig->Drops){
        if(Drop.Diameter<3.f) ++Fine;
        if(Drop.Diameter>5.f) ++Large;
    }
    TestTrue(TEXT("Fine specks outnumber broad marks"),Fine>Large && Large>0);
    const auto Launch=Rig->Drops[0].Velocity;
    const int32 Seed=Rig->ImpactRandom.GetCurrentSeed();
    auto* Floor=Rig->Shape({0,0,-6},{800,800,12},FLinearColor::White,true);
    TSet<UMaterialInterface*> Used;
    for(int32 I=0;I<18;++I){
        const FVector Point(I*11.,100,0);
        FHitResult Hit(Rig,Floor,Point,FVector::UpVector);
        auto* Mark=Rig->SurfaceMark(Hit,FVector(70,0,-185),6.f,false);
        if(!TestNotNull(TEXT("Contact mark"),Mark)) return false;
        Used.Add(Mark->GetMaterial(0));
    }
    TestTrue(TEXT("Bounded palette with varied tones"),Used.Num()>=3 && Rig->StainPalette.Num()==5);
    TestEqual(TEXT("Pigment selection preserves replay sequence"),Rig->ImpactRandom.GetCurrentSeed(),Seed);
    Rig->ResetSurfaces();
    Rig->ImpactRandom.Initialize(728);
    Rig->Spray({0,0,90},FVector::ForwardVector,32);
    TestTrue(TEXT("Seeded spray repeats after pool cleanup"),Rig->Drops.Num()==32 &&
        Rig->Drops[0].Velocity.Equals(Launch,.001) && Rig->Stains.IsEmpty());
    return !HasAnyErrors();
}
#endif
