#include "GoreLab.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace Gauntlet
{
enum EFinish { Graphite, Ceramic, Alloy, Orange, Core, Count };
const FLinearColor Colors[]={{.034f,.045f,.052f},{.13f,.177f,.194f},{.47f,.51f,.52f},
    {.88f,.215f,.023f},{.026f,.86f,.76f}};

struct FSurface
{
    TArray<FVector> V,N;
    TArray<int32> Tri;
    void Face(FVector A,FVector B,FVector C,FVector D){
        const int32 I=V.Num();
        const FVector Normal=((B-A)^(D-A)).GetSafeNormal();
        V.Append({A,B,C,D});
        N.Append({Normal,Normal,Normal,Normal});
        Tri.Append({I,I+2,I+1,I,I+3,I+2});
    }
};

struct FShell
{
    FSurface Sections[Count];
    // Axial profile from the elbow toward the wrist. Winding follows the profile.
    void Ring(EFinish Finish,double Z0,double R0,double Z1,double R1,
        double Start=0,double Arc=UE_TWO_PI,int Steps=24,FVector Offset=FVector::ZeroVector){
        auto P=[&](double Angle,double Z,double R){
            return Offset+FVector(FMath::Cos(Angle)*R,FMath::Sin(Angle)*R,Z);
        };
        for(int I=0;I<Steps;++I){
            const double A=Start+Arc*I/Steps, B=Start+Arc*(I+1)/Steps;
            Sections[Finish].Face(P(A,Z0,R0),P(B,Z0,R0),P(B,Z1,R1),P(A,Z1,R1));
        }
    }
    void Collar(EFinish Finish,double Z,double R,double Height){
        const double Lip=FMath::Min(.24,.32*Height);
        Ring(Finish,Z,R-.65,Z+Lip,R);
        Ring(Finish,Z+Lip,R,Z+Height-Lip,R);
        Ring(Finish,Z+Height-Lip,R,Z+Height,R-.65);
    }
    void Coupling(int Sign){
        // Mirrored locking plates on the same pitch circle. Face normals point out.
        auto Face=[&](EFinish Finish,double Z,double Inner,double Outer,FVector Offset=FVector::ZeroVector){
            Ring(Finish,Z*Sign,Sign>0?Outer:Inner,Z*Sign,Sign>0?Inner:Outer,0,UE_TWO_PI,24,Offset);
        };
        Face(Graphite,0,.001,7.25);
        Face(Alloy,.05,6.07,6.93);
        Face(Orange,.07,4.58,5.05);
        Face(Alloy,.09,2.24,3.82);
        Face(Core,.12,.001,1.65);
        for(int32 I=0;I<8;++I){
            const double A=I*UE_PI/4;
            const FVector Pin(5.55*FMath::Cos(A),5.55*FMath::Sin(A),0);
            Face(Alloy,.12,.001,.38,Pin);
            Face(Graphite,.14,.001,.22,Pin);
        }
    }
    void Sleeve(double L){
        Ring(Graphite,0,7.2,L,5.6);
        Collar(Alloy,0,7.52,1.55);
        Collar(Orange,1.58,7.43,.92);
        for(int I=0;I<3;++I) Collar(Graphite,2.62+I*.85,7.42,.72);
        for(int I=0;I<6;++I){
            const double A=I*UE_PI/3+.043, Span=UE_PI/3-.086;
            const double Tip=L-5.2-(I%2)*2.4;
            Ring(Alloy,5.32,6.85,6.07,7.46,A,Span,4);
            Ring(Ceramic,6.07,7.46,Tip,6.36,A,Span,4);
            Ring(Alloy,Tip,6.36,Tip+.88,5.79,A,Span,4);
            Ring(I%2?Orange:Core,7.1,7.48,8.07,7.39,A+.15,Span-.30,4);
            for(double Edge:{A,A+Span}){
                auto P=[&](double Z,double R){return FVector(R*FMath::Cos(Edge),R*FMath::Sin(Edge),Z);};
                const FVector A0=P(6.07,6.5),B0=P(6.07,7.46),C0=P(Tip,6.36),D0=P(Tip,5.4);
                if(Edge==A) Sections[Graphite].Face(A0,B0,C0,D0);
                else Sections[Graphite].Face(D0,C0,B0,A0);
            }
        }
        Collar(Graphite,L-4.0,6.12,1.21);
        Collar(Orange,L-2.7,6.08,.86);
        Collar(Alloy,L-1.73,6.1,1.9);
        Ring(Graphite,L+.17,5.5,L+.17,.001);
        Coupling(-1);
    }
};
}

UProceduralMeshComponent* AImpactRig::BuildCoupling(FName Joint,bool Socket)
{
    const FName Wrist=Joint=="lowerarm_l"?FName("hand_l"):FName("hand_r");
    if(Body->GetBoneIndex(Joint)<0 || Body->GetParentBone(Wrist)!=Joint) return nullptr;
    const FVector Elbow=Body->GetBoneLocation(Joint);
    const FVector Reach=Body->GetBoneLocation(Wrist)-Elbow;
    const double L=Reach.Size();
    if(L<18 || L>42) return nullptr;
    Gauntlet::FShell Shell;
    if(Socket){
        Shell.Ring(Gauntlet::Graphite,-6,5.7,0,7.25);
        Shell.Collar(Gauntlet::Alloy,-2,7.45,1.8);
        Shell.Coupling(1);
    }else Shell.Sleeve(L);
    auto* Mesh=NewObject<UProceduralMeshComponent>(this);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCanEverAffectNavigation(false);
    const FVector Axis=Reach/L;
    const FQuat Frame=FRotationMatrix::MakeFromZX(Axis,-FVector::ForwardVector).ToQuat();
    Mesh->SetWorldLocationAndRotation(Elbow+Axis*(Socket?1.8:0.),Frame);
    for(int32 I=0;I<Gauntlet::Count;++I){
        auto& Section=Shell.Sections[I];
        Mesh->CreateMeshSection(I,Section.V,Section.Tri,Section.N,{},{},{},false);
        if(!ArmPaint.IsValidIndex(I)){
            auto* Mat=UMaterialInstanceDynamic::Create(Paint,this);
            Mat->SetVectorParameterValue(TEXT("Color"),Gauntlet::Colors[I]);
            ArmPaint.Add(Mat);
        }
        Mesh->SetMaterial(I,ArmPaint[I]);
    }
    Mesh->RegisterComponent();
    Mesh->AttachToComponent(Body,FAttachmentTransformRules::KeepWorldTransform,Socket?Body->GetParentBone(Joint):Joint);
    Effects.Add(Mesh);
    return Mesh;
}

void AImpactRig::BuildGauntlets()
{
    for(FName Joint:{FName("lowerarm_l"),FName("lowerarm_r")})
        if(auto* Mesh=BuildCoupling(Joint,false)) Sleeves.Add(Joint,Mesh);
}

void AImpactRig::StartSettleChecks()
{
    SettleChecks.Reset();
    // Exercise the arena path without mannequin contacts on an independent pane.
    auto* Pane=GetWorld()->SpawnActor<AImpactRig>();
    const FVector Center(0,340,160);
    Pane->BuildArenaPane(Center,FRotator(0,32,0));
    FHitResult Hit;
    const FVector D=Pane->PaneNormal*80;
    if(Pane->Body || !GetWorld()->LineTraceSingleByChannel(Hit,Center-D,Center+D,ECC_Visibility)
        || !Pane->IsPane(Hit.GetComponent()))
        UE_LOG(LogTemp,Error,TEXT("LAB empty arena pane failed"));
    Pane->BreakPane(Center,true);
    Pane->Advance(.35f);
    if(Pane->Released!=80 || Pane->Health!=100 || !Pane->Anchors.IsEmpty())
        UE_LOG(LogTemp,Error,TEXT("LAB empty pane release failed"));
    Pane->BuildArenaPane(Center,FRotator::ZeroRotator);
    if(!Pane->Glass.IsValid() || Pane->Released || !Pane->Shards.IsEmpty())
        UE_LOG(LogTemp,Error,TEXT("LAB empty pane reset failed"));
    Pane->Destroy();

    for(int32 I=0;I<3;++I){
        const FVector P(0,300.+165*I,95.);
        auto Deck=[&](FVector Top,double Width,double Pitch){
            auto* Floor=Shape(Top-FVector(0,0,4),{Width,132,8},{.21f,.25f,.28f});
            Floor->SetStaticMesh(Box);
            Floor->SetWorldRotation(FRotator(Pitch,0,0));
            Floor->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            return Floor;
        };
        auto* Platform=Deck(P,I==0?46.:208.,I==1?7.:0.);
        if(!I){
            Deck(P+FVector(-46,0,-19),46,0);
            Deck(P+FVector(46,0,19),46,0);
        }
        auto* Sample=GetWorld()->SpawnActor<AImpactRig>();
        SettleChecks.Add({Sample,Platform});
        Sample->Models=Models;
        Sample->Model=Model;
        Sample->Origin=P+FVector(-205,0,0);
        Sample->Rebuild();
        const FName Joint=I==1?FName("lowerarm_r"):FName("lowerarm_l");
        Sample->Strike(Joint,Sample->Body->GetBoneLocation(Joint),true);
        auto* Sleeve=Sample->Sleeves.FindRef(Joint).Get();
        if(Sample->Flying.IsEmpty() || !Sample->Flying[0].Authored || !Sample->LastSocket.IsValid() ||
            !Sleeve || Sleeve->GetAttachParent()!=Sample->Flying[0].Part.Get() ||
            Sample->LastSocket->GetAttachParent()!=Sample->Body || !Sample->Flying[0].Rigid.IsValid()){
            UE_LOG(LogTemp,Error,TEXT("LAB authored arm missing"));
            continue;
        }
        auto& Arm=Sample->Flying[0];
        auto* C=Arm.Rigid.Get();
        const FVector Along=I==0?FVector::RightVector:Platform->GetForwardVector();
        C->SetWorldLocationAndRotation(P+FVector(0,0,47),
            FQuat::FindBetweenNormals(FVector::UpVector,Along),false,nullptr,ETeleportType::TeleportPhysics);
        Arm.Launch(FVector::ZeroVector,FVector::ZeroVector);
    }
}

void AImpactRig::FinishSettleChecks()
{
    int32 Settled=0;
    for(auto& Check:SettleChecks){
        auto* Sample=Check.Sample.Get();
        auto* Floor=Check.Floor.Get();
        if(!Sample) continue;
        if(Floor && !Sample->Flying.IsEmpty() && Sample->Flying[0].Rigid.IsValid()){
            const auto& Part=Sample->Flying[0];
            auto* C=Part.Rigid.Get();
            const FVector Offset=C->GetComponentLocation()-Floor->GetComponentLocation();
            const double Clearance=(Offset|Floor->GetUpVector())-4.-Part.Radius;
            const double Speed=C->GetPhysicsLinearVelocity().Size();
            UE_LOG(LogTemp,Display,TEXT("LAB gauntlet floor clearance=%.3f speed=%.2f"),Clearance,Speed);
            if(Part.Authored && FMath::Abs(Clearance)<1.5 && Speed<15) ++Settled;
        }
        Sample->Destroy();
    }
    if(Settled!=3) UE_LOG(LogTemp,Error,TEXT("LAB gauntlet settle failed count=%d"),Settled);
    SettleChecks.Reset();
    Rebuild();
}
