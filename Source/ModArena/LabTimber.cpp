#include "GoreLab.h"
#include "LabSound.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

void AImpactRig::BuildTimber()
{
    FRandomStream Grain(5047+Pattern);
    // Two joined halves per board. Keep the grain vertical and stagger the splits.
    auto BoxPart=[&](FVector P,FVector Size,FLinearColor Color,UStaticMeshComponent* Parent=nullptr){
        auto* Mesh=Shape(P,Size,Color);
        Mesh->SetStaticMesh(Box);
        if(Parent) Mesh->AttachToComponent(Parent,FAttachmentTransformRules::KeepWorldTransform);
        else Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        return Mesh;
    };
    const FLinearColor Steel(.044f,.064f,.077f);
    for(double Side:{-1.,1.}){
        BoxPart({-45,Side*59,94},{6,5,188},Steel);
        BoxPart({-45,Side*59,3},{31,12,6},Steel);
        BoxPart({-45,0,94+Side*91},{5,113,5},Steel);
    }
    for(int32 Index=0;Index<7;++Index){
        const double Y=16.*(Index-3);
        const double Seam=Grain.FRandRange(77.f,123.f);
        const auto Wood=FLinearColor(.40f,.184f,.061f)*Grain.FRandRange(.79f,1.23f);
        auto& Plank=Timber.AddDefaulted_GetRef();
        for(int32 J=0;J<2;++J){
            const double Sign=J?1.:-1.;
            const double Extent=J?181-Seam:Seam-7;
            const FVector P(-45,Y,Seam+Sign*Extent*.5);
            auto* Piece=BoxPart(P,{4,15.82,Extent-.16},Wood);
            Piece->SetCollisionProfileName(TEXT("PhysicsActor"));
            Piece->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
            Piece->SetMassOverrideInKg(NAME_None,1.8f);
            Piece->SetUseCCD(true);
            Piece->SetAngularDamping(.45f);
            Plank.Parts[J]=Piece;
            for(int32 K=0;K<6;++K){
                const double Height=Extent*Grain.FRandRange(.19f,.72f);
                const double Shift=Grain.FRandRange(-.49f,.49f)*(Extent-Height);
                BoxPart(P+FVector(-2.03,-6.5+K*2.58,Shift),
                    {.09,Grain.FRandRange(.13f,.48f),Height},Wood*Grain.FRandRange(.49f,1.49f),Piece);
            }
            auto* Pin=Shape(P+FVector(-2,0,Sign*(Extent*.5-6)),{1.35,2,2},Steel);
            Pin->AttachToComponent(Piece,FAttachmentTransformRules::KeepWorldTransform);
            for(int32 K=0;K<3;++K){
                const FVector Tip(-45,Y-6.2+4.95*K+J*2.45,Seam);
                auto* Tooth=BoxPart(Tip,{3.87,2.25,Grain.FRandRange(4.f,14.f)},Wood*1.17f,Piece);
                Tooth->SetWorldRotation(FRotator(0,0,Grain.FRandRange(-4.f,4.f)));
            }
        }
    }
    Status=TEXT("TIMBER   /   COVER");
}

void AImpactRig::DamagePlank(FPlank& Plank,FVector Point,float Amount,FVector Direction)
{
    if(Plank.Broken) return;
    Plank.Stress+=Amount;
    auto* Low=Plank.Parts[0].Get();
    auto* High=Plank.Parts[1].Get();
    if(!Low || !High) return;
    if(Plank.Stress<1){
        if(!Plank.Chipped && Amount>.24f){
            Plank.Chipped=true;
            auto* Target=Point.Z>High->GetComponentLocation().Z-High->GetComponentScale().Z*50.?High:Low;
            const FVector Center=Target->GetComponentLocation();
            const FVector Dent(Center.X-2.,FMath::Clamp(Point.Y,Center.Y-4.,Center.Y+4.),Point.Z);
            auto* Chip=Shape(Dent,{1.2,4,9},{.087f,.034f,.009f});
            Chip->AttachToComponent(Target,FAttachmentTransformRules::KeepWorldTransform);
            for(double S:{-1.,1.}){
                auto* Sliver=Shape(Dent+FVector(-.6,S*.9,S*6),{.5,.9,10},{.67f,.39f,.15f});
                Sliver->SetWorldRotation(FRotator(0,0,-8));
                Sliver->AttachToComponent(Target,FAttachmentTransformRules::KeepWorldTransform);
            }
        }
        return;
    }
    Plank.Broken=true;
    ++BrokenPlanks;
    for(auto& Item:Plank.Parts){
        auto* Piece=Item.Get();
        const double Side=Piece==Low?-1.:1.;
        const double Across=Piece->GetComponentLocation().Y/50.;
        Piece->SetSimulatePhysics(true);
        Piece->SetPhysicsLinearVelocity(Direction*119+FVector(15,Across*85,70+Side*75));
        Piece->SetPhysicsAngularVelocityInRadians({Across*2.7,Side*5.,Across*4.5});
    }
}

bool AImpactRig::HitTimber(const FHitResult& Hit,bool Break,FVector Direction)
{
    for(auto& Plank:Timber){
        if(Plank.Broken || (Hit.GetComponent()!=Plank.Parts[0].Get() && Hit.GetComponent()!=Plank.Parts[1].Get())) continue;
        DamagePlank(Plank,Hit.ImpactPoint,Break?1.f:.55f,Direction);
        Contact=Hit.ImpactPoint;
        MarkerTime=.24f;
        PlayLabSound(GetWorld(),ELabSound::Impact);
        Status=Plank.Broken?TEXT("TIMBER   /   SPLIT"):TEXT("TIMBER   /   CHIPPED");
        return true;
    }
    return false;
}

void AImpactRig::CaptureCover()
{
    // Snapshot the collision boxes once. A wave cannot remove its own cover.
    Cover.Reset();
    for(auto& Plank:Timber){
        Plank.WaveHit=false;
        if(Plank.Broken) continue;
        for(auto& Piece:Plank.Parts) if(Piece.IsValid()) Cover.Add(Piece->GetComponentTransform());
    }
    TimberBounds=Cover.Num();
    for(const auto& Item:Cases) if(Item.Mesh.IsValid()) Cover.Add(Item.Mesh->GetComponentTransform());
}

float AImpactRig::Transmission(FVector End,bool SkipCases) const
{
    // Arena cover shares the visibility collision used by the game. Ignore
    // this pane and its fragments so it cannot shield itself.
    if(!LabMode && !End.Equals(BlastCenter,.1)){
        FHitResult Hit;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ArenaWaveCover),false,this);
        if(GetWorld()->LineTraceSingleByChannel(Hit,BlastCenter,End,ECC_Visibility,Query)
            && Hit.Distance+1.f<FVector::Distance(BlastCenter,End)) return 0.f;
    }
    const FBox Bounds(FVector(-50),FVector(50));
    // The touching cases move as a stack. Only a screen shields that stack.
    const int32 Count=SkipCases?TimberBounds:Cover.Num();
    for(int32 I=0;I<Count;++I){
        const auto& Block=Cover[I];
        const FVector A=Block.InverseTransformPosition(BlastCenter);
        const FVector B=Block.InverseTransformPosition(End);
        if(!Bounds.IsInside(B) && FMath::LineBoxIntersection(Bounds,A,B,B-A)) return .18f;
    }
    return 1.f;
}

void AImpactRig::WaveTimber()
{
    for(auto& Plank:Timber){
        if(Plank.Broken || Plank.WaveHit || !Plank.Parts[0].IsValid()) continue;
        const double Y=Plank.Parts[0]->GetComponentLocation().Y;
        const FVector Point(-45,FMath::Clamp(BlastCenter.Y,Y-7.9,Y+7.9),FMath::Clamp(BlastCenter.Z,7.,181.));
        const FVector Diff=Point-BlastCenter;
        if(Diff.Size()>WaveRadius) continue;
        Plank.WaveHit=true;
        const float Load=WaveStrength*FMath::Pow(FMath::Max(0.f,1.f-float(Diff.Size())/WaveRange),1.35f);
        DamagePlank(Plank,Point,Load,Diff.GetSafeNormal());
    }
}

void AImpactRig::TestTimber()
{
    bTimber=true;
    bOffsetPane=true;
    Rebuild();
    FHitResult Hit;
    if(!GetWorld()->LineTraceSingleByChannel(Hit,{-150,32,100},{0,32,100},ECC_Visibility) ||
        !HitTimber(Hit,false,FVector::ForwardVector) || BrokenPlanks ||
        !HitTimber(Hit,false,FVector::ForwardVector) || BrokenPlanks!=1 ||
        HitTimber(Hit,true,FVector::ForwardVector))
        UE_LOG(LogTemp,Error,TEXT("LAB timber chip and split failed"));
    Rebuild();
    const FVector Point(-95,0,119);
    BlastAt(Point);
    Wave(.53f);
    const int32 Protected=Health;
    UE_LOG(LogTemp,Display,TEXT("LAB timber split=%d protected hp=%d"),BrokenPlanks,Protected);
    if(BrokenPlanks!=7 || Removed.Num() || Protected<70 || !Timber[0].Parts[0]->IsSimulatingPhysics())
        UE_LOG(LogTemp,Error,TEXT("LAB timber cover failed"));
    RingTime=0;
    BlastAt(Point);
    Wave(.53f);
    if(Health>=Protected || Removed.IsEmpty() || !Cover.IsEmpty())
        UE_LOG(LogTemp,Error,TEXT("LAB exposed wave failed"));
    bTimber=false;
    bOffsetPane=false;
    Rebuild();
}
