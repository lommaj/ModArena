#include "GoreLab.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace LabSoft
{
constexpr double Step=1./120.;
constexpr int32 Sides=8;
constexpr float Lifetime=5.75f;
constexpr float FadeStart=4.75f;
const FLinearColor Coats[]={{.41f,.028f,.037f},{.28f,.009f,.021f},{.124f,.003f,.011f},{.56f,.15f,.082f}};
}

void AImpactRig::ResetSoftPieces()
{
    for(auto& C:SoftMeshes) if(IsValid(C)) C->DestroyComponent();
    SoftMeshes.Reset();
    SoftPieces.Reset();
    SoftCursor=0;
    SoftBloodHits=0;
    SoftRemainder=0;
}

bool AImpactRig::PresentElimination(uint32 Seed,int32 Count)
{
    if(LabMode || !Body || GetNetMode()==NM_DedicatedServer) return false;
    if(bEliminationPresented) return false;
    bEliminationPresented=true;
    const FVector Point=Body->GetBoneIndex("spine_03")!=INDEX_NONE?
        Body->GetBoneLocation("spine_03"):Body->GetComponentLocation()+FVector(0,0,100);
    ExtraFragments(Point,nullptr,Seed,Count);
    return !SoftPieces.IsEmpty();
}

void AImpactRig::ResolveArenaContacts(FSoftPiece& Piece,const FVector* Start)
{
    // Queries only. Neither players nor simulated physics bodies participate.
    FCollisionObjectQueryParams WorldGeometry;
    WorldGeometry.AddObjectTypesToQuery(ECC_WorldStatic);
    WorldGeometry.AddObjectTypesToQuery(ECC_WorldDynamic);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ArenaSoftContact),false,this);
    const float Radius=Piece.Radius*(Piece.Kind==1?.34f:.85f);
    const FCollisionShape Sphere=FCollisionShape::MakeSphere(Radius);
    for(int32 J=0;J<=Links;++J){
        auto& Point=Piece.Position[J];
        auto& Old=Piece.Previous[J];
        if(Point.Equals(Start[J],.001)) continue;
        FHitResult Hit;
        if(!GetWorld()->SweepSingleByObjectType(Hit,Start[J],Point,FQuat::Identity,WorldGeometry,Sphere,Params)) continue;
        // The age-zero sweep only fits the freshly generated chain into the
        // level. Measure incoming speed over one Verlet step, independent of
        // the number of steps this frame. Resting contacts only correct pose.
        const FVector Velocity=(Point-Old)/LabSoft::Step;
        const double SpeedIntoSurface=-(Velocity|Hit.ImpactNormal);
        if(!Piece.bBloodMarked && Piece.Age>0 && Hit.IsValidBlockingHit() && SpeedIntoSurface>35. &&
           Hit.GetComponent() && !Hit.GetComponent()->IsSimulatingPhysics() && GetNetMode()!=NM_DedicatedServer){
            const float Width=FMath::Clamp(Piece.Radius*4.f+float(SpeedIntoSurface)*.042f,14.f,48.f);
            if(auto* Marks=LandingMarks(); Marks && Marks->SurfaceMark(Hit,Velocity,Width,false)){
                Piece.bBloodMarked=true;
                ++SoftBloodHits;
            }
        }
        const FVector Tangent=FVector::VectorPlaneProject(Point-Old,Hit.Normal);
        Point=Hit.Location+Hit.Normal*(Hit.PenetrationDepth+.035);
        Old=Point-Tangent*.73;
    }
}

void AImpactRig::ExtraFragments(FVector At,USceneComponent* Root,uint32 Seed,int32 Count)
{
    if(!Body || (!LabMode && !bEliminationPresented)) return;
    // A private stream keeps cosmetic variation out of the rigid parts and spray.
    FRandomStream Rand(int32(Seed^0x9317bd17u));
    if(SoftCoats.IsEmpty()){
        for(const auto& Color:LabSoft::Coats){
            auto* Mat=UMaterialInstanceDynamic::Create(Paint,this);
            Mat->SetVectorParameterValue(TEXT("Color"),Color);
            SoftCoats.Add(Mat);
        }
    }
    for(int32 I=0;I<FMath::Min(Count,SoftLimit);++I){
        const int32 Slot=SoftCursor;
        SoftCursor=(SoftCursor+1)%SoftLimit;
        const bool NewSlot=!SoftMeshes.IsValidIndex(Slot);
        if(NewSlot){
            auto* Mesh=NewObject<UProceduralMeshComponent>(this);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetCanEverAffectNavigation(false);
            Mesh->SetCastShadow(false);
            Mesh->RegisterComponent();
            SoftMeshes.Add(Mesh);
            SoftPieces.AddDefaulted();
        }
        auto& P=SoftPieces[Slot];
        P.Active=true;
        P.bBloodMarked=false;
        P.Age=0;
        P.Kind=I%4;
        P.Anchor=I==0?Root:nullptr;
        const bool Strand=P.Kind<2;
        P.Length=Rand.FRandRange(Strand?3.3f:.8f,Strand?5.7f:1.8f);
        P.Radius=Rand.FRandRange(Strand?1.38f:2.6f,Strand?2.15f:4.6f);
        if(!LabMode && Count>8){
            P.Radius*=1.55f;
            P.Length*=1.32f;
        }
        const double Side=I%2?1.:-1.;
        FVector Direction=FVector(-.6,Side*.86,Rand.FRandRange(-.42f,.62f)).GetSafeNormal();
        if(!LabMode) Direction=Direction.RotateAngleAxis(double(Seed%360u)+I*137.5,FVector::UpVector);
        const FVector Velocity=Rand.VRand()*134+Direction*143+FVector(0,0,162);
        const double Phase=Rand.FRandRange(0.f,6.28f);
        FVector Pos=At;
        for(int32 J=0;J<=Links;++J){
            const double Angle=Phase+J*.61;
            const FVector Curl(FMath::Sin(Angle),0,FMath::Cos(Angle));
            if(J) Pos+=(Direction+Curl*(Strand?1.26:.28)).GetSafeNormal()*P.Length;
            P.Position[J]=Pos;
            P.Previous[J]=Pos-(Velocity+Curl*(J*11.))*LabSoft::Step;
        }
        if(!LabMode){
            FVector Start[Links+1];
            for(auto& Node:Start) Node=At;
            ResolveArenaContacts(P,Start);
        }
        auto* Mesh=SoftMeshes[Slot].Get();
        Mesh->SetWorldLocation(At);
        Mesh->SetMaterial(0,SoftCoats[P.Kind]);
        Mesh->SetVisibility(true);
        DrawSoftPiece(Slot,NewSlot);
    }
}

void AImpactRig::AdvanceSoftPieces(float Delta)
{
    using namespace LabSoft;
    if(SoftPieces.IsEmpty()) return;
    SoftRemainder+=FMath::Min(double(Delta),.1);
    const int32 Steps=FMath::Min(12,FMath::FloorToInt(SoftRemainder/Step));
    if(!Steps) return;
    SoftRemainder-=Steps*Step;
    for(int32 Slot=0;Slot<SoftPieces.Num();++Slot){
        auto& P=SoftPieces[Slot];
        if(!P.Active) continue;
        FVector Start[Links+1];
        if(!LabMode) for(int32 J=0;J<=Links;++J) Start[J]=P.Position[J];
        for(int32 K=0;K<Steps;++K){
            P.Age+=float(Step);
            if(P.Age>=Lifetime){
                SoftMeshes[Slot]->SetVisibility(false);
                P.Active=false;
                P.Anchor.Reset();
                break;
            }
            // A short tether follows the departing joint before coming free.
            const bool Pinned=P.Anchor.IsValid() && P.Age<.52f;
            if(Pinned){
                P.Previous[0]=P.Position[0];
                P.Position[0]=P.Anchor->GetComponentLocation();
            }
            for(int32 J=Pinned?1:0;J<=Links;++J){
                auto& V=P.Position[J];
                auto& Old=P.Previous[J];
                const FVector Move=(V-Old).GetClampedToMaxSize(6.)*.995;
                Old=V;
                V+=Move-FVector(0,0,980.*Step*Step);
            }
            // Fixed-length links, bend resistance, and contact against the lab
            // floor and rear wall. Cosmetic pieces never push gameplay colliders.
            for(int Pass=0;Pass<5;++Pass){
                for(int32 J=1;J<Links;++J){
                    const FVector Mid=(P.Position[J-1]+P.Position[J+1])*.5;
                    P.Position[J]+=(Mid-P.Position[J])*(P.Kind<2?.027:.18);
                }
                for(int32 J=1;J<=Links;++J){
                    FVector& A=P.Position[J-1];
                    FVector& B=P.Position[J];
                    const FVector D=B-A;
                    const FVector Error=D-D.GetSafeNormal()*P.Length;
                    if(Pinned && J==1) B-=Error;
                    else{ A+=Error*.5; B-=Error*.5; }
                }
                if(!LabMode) continue;
                for(int32 J=Pinned?1:0;J<=Links;++J){
                    auto& V=P.Position[J];
                    auto& Old=P.Previous[J];
                    const double Floor=P.Radius*(P.Kind==1?.3:.82);
                    if(V.Z<Floor){
                        V.Z=Floor;
                        Old=FMath::Lerp(Old,V,.36);
                        Old.Z=V.Z;
                    }
                    if(V.X>188-P.Radius) Old.X=V.X=188-P.Radius;
                }
            }
        }
        if(!P.Active) continue;
        // Sweep the full integrated segment once per visible update, even
        // when a long frame took several constraint steps.
        if(!LabMode) ResolveArenaContacts(P,Start);
        DrawSoftPiece(Slot,false);
    }
}

void AImpactRig::DrawSoftPiece(int32 Index,bool Initialize)
{
    using namespace LabSoft;
    auto* Mesh=SoftMeshes[Index].Get();
    const auto& P=SoftPieces[Index];
    const float Fade=FMath::Clamp((Lifetime-P.Age)/(Lifetime-FadeStart),.001f,1.f);
    TArray<FVector> Vertices,Normals;
    TArray<int32> Triangles;
    Vertices.Reserve((Links+1)*Sides);
    Normals.Reserve((Links+1)*Sides);
    FVector Radial=FVector::ForwardVector;
    for(int32 J=0;J<=Links;++J){
        const double T=double(J)/Links;
        const FVector Tangent=(P.Position[FMath::Min(J+1,Links)]-P.Position[FMath::Max(J-1,0)]).GetSafeNormal();
        FVector Binormal=(Tangent^Radial).GetSafeNormal();
        if(Binormal.IsNearlyZero()) Tangent.FindBestAxisVectors(Radial,Binormal);
        Radial=(Binormal^Tangent).GetSafeNormal();
        const double Bell=FMath::Sin(T*UE_PI);
        const double Profile=P.Kind==0?.8+.21*FMath::Cos(T*23.):P.Kind==1?.34+.74*Bell:
            P.Kind==2?.15+.94*Bell*(1+.17*FMath::Sin(T*15.)):.08+1.4*(1-T);
        const double Width=P.Radius*Profile*Fade;
        const double Flat=P.Kind==1?.27:P.Kind==3?.55:.95;
        const FVector Center=P.Position[J]-Mesh->GetComponentLocation();
        for(int32 I=0;I<Sides;++I){
            const double Angle=I*UE_TWO_PI/Sides;
            const double X=FMath::Cos(Angle),Y=FMath::Sin(Angle);
            const double Ripple=P.Kind>=2?1+.13*FMath::Sin(Angle*3+J*1.9):1.;
            Vertices.Add(Center+(Radial*X+Binormal*(Y*Flat))*Width*Ripple);
            Normals.Add((Radial*X+Binormal*(Y/Flat)).GetSafeNormal());
            if(Initialize && J>0){
                const int32 A=(J-1)*Sides+I,B=(J-1)*Sides+(I+1)%Sides;
                Triangles.Append({A,A+Sides,B,B,A+Sides,B+Sides});
            }
        }
    }
    if(Initialize){
        for(int32 I=1;I<Sides-1;++I){
            const int32 End=Links*Sides;
            Triangles.Append({0,I,I+1,End,End+I+1,End+I});
        }
        Mesh->CreateMeshSection(0,Vertices,Triangles,Normals,{},{},{},false);
    }else Mesh->UpdateMeshSection(0,Vertices,Normals,{},{},{});
}

void AImpactRig::TestSoftPieces()
{
    const FName Bone("lowerarm_l");
    Rebuild();
    const FArenaImpact Event{Bone,Body->GetBoneLocation(Bone),FVector::RightVector,Intensity,449u,LastSequence+1,true};
    if(Intensity!=3.f || !PresentImpact(Event) || PresentImpact(Event) || Hits!=1 || Removed.Num()!=1 || Health!=100 ||
       SoftPieces.Num()!=5)
        UE_LOG(LogTemp,Error,TEXT("LAB always-on dismemberment failed"));
    if(SoftPieces.Num()==5){
        auto* Source=SoftPieces[0].Anchor.Get();
        if(!Source || SoftPieces[0].Kind!=0 || SoftPieces[1].Kind!=1 ||
            SoftPieces[2].Kind!=2 || SoftPieces[3].Kind!=3)
            UE_LOG(LogTemp,Error,TEXT("LAB soft variants failed"));
    }
    ResetSoftPieces();
    const FVector Point(0,0,127);
    ExtraFragments(Point,nullptr,871u,4);
    if(SoftPieces.Num()==4){
        const FVector Start=SoftPieces[0].Position[Links];
        for(int I=0;I<15;++I) AdvanceSoftPieces(1.f/30);
        const FVector End=SoftPieces[0].Position[Links];
        ResetSoftPieces();
        ExtraFragments(Point,nullptr,871u,4);
        for(int I=0;I<60;++I) AdvanceSoftPieces(1.f/120);
        if(End.Equals(Start,1.) || !End.Equals(SoftPieces[0].Position[Links],.001))
            UE_LOG(LogTemp,Error,TEXT("LAB soft fixed-step replay failed"));
        const auto First=TWeakObjectPtr<UProceduralMeshComponent>(SoftMeshes[0]);
        for(int I=0;I<9;++I) ExtraFragments(Point,nullptr,uint32(I+400),7);
        if(SoftPieces.Num()!=SoftLimit || SoftMeshes.Num()!=SoftLimit || First.Get()!=SoftMeshes[0])
            UE_LOG(LogTemp,Error,TEXT("LAB soft cap or reuse failed"));
        for(auto& P:SoftPieces) P.Age=LabSoft::Lifetime-.02f;
        AdvanceSoftPieces(.05f);
        for(int I=0;I<SoftPieces.Num();++I)
            if(SoftPieces[I].Active || SoftMeshes[I]->IsVisible() || SoftMeshes[I]->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)
                UE_LOG(LogTemp,Error,TEXT("LAB soft expiry failed"));
        UE_LOG(LogTemp,Display,TEXT("LAB soft always-on shapes=4 pool=%d travel=%.2f replay=30/120"),SoftMeshes.Num(),(End-Start).Size());
        Rebuild();
        if(First.IsValid() || SoftMeshes.Num() || SoftPieces.Num() || SoftCursor || SoftRemainder!=0)
            UE_LOG(LogTemp,Error,TEXT("LAB soft reset failed"));
    }else UE_LOG(LogTemp,Error,TEXT("LAB soft creation failed"));
    // Repeated waves must refill the entire pool after a reset.
    const int32 PreviousSize=WaveSize;
    for(int32 Pass=0;Pass<2;++Pass){
        SetWaveSize(3);
        Rebuild();
        Blast();
        Wave(.53f);
        AdvanceSoftPieces(.1f);
        UE_LOG(LogTemp,Display,TEXT("LAB soft wave pass=%d extra=%d loose=%d cuts=%d hp=%d"),
            Pass,SoftPieces.Num(),LooseCount(),Removed.Num(),Health);
        if(Health!=0 || !Fallen || Removed.Num()!=5 || LooseCount()!=25 || SoftPieces.Num()!=SoftLimit)
            UE_LOG(LogTemp,Error,TEXT("LAB soft wave parity failed"));
    }
    SetWaveSize(PreviousSize);
    Rebuild();

    // Simulate local and repeated remote notifications above a raised deck.
    auto* Deck=Shape({0,370,82},{940,620,12},{.2f,.24f,.26f},true);
    auto* Sample=GetWorld()->SpawnActor<AImpactRig>();
    Sample->Origin={0,370,88};
    Sample->Models=Models;
    Sample->Model=Model;
    Sample->Rebuild();
    if(!Sample->PresentElimination(6601u) || Sample->PresentElimination(6601u) ||
        Sample->SoftPieces.Num()!=14 || Sample->Health!=100 || Sample->Hits || Sample->Fallen ||
        Sample->SoftBloodHits || !Sample->Stains.IsEmpty())
        UE_LOG(LogTemp,Error,TEXT("LAB arena elimination isolation failed"));
    for(int Frame=0;Frame<90;++Frame) Sample->Advance(1.f/60);
    int32 Supported=0,Marked=0,OnDeck=0;
    for(const auto& Piece:Sample->SoftPieces){
        if(Piece.bBloodMarked) ++Marked;
        for(const auto& Node:Piece.Position)
            if(Node.Z>=88 && Node.Z<=94) ++Supported;
    }
    if(Supported<Links) UE_LOG(LogTemp,Error,TEXT("LAB arena raised support failed"));
    for(const auto& Mark:Sample->Stains){
        if(Mark->GetAttachParent()==Deck && Mark->GetUpVector().Z>.99 &&
           FMath::IsNearlyEqual(Mark->GetComponentLocation().Z,88.12,.1)) ++OnDeck;
    }
    if(!OnDeck || Sample->SoftBloodHits!=Marked || Sample->Stains.Num()!=Marked)
        UE_LOG(LogTemp,Error,TEXT("LAB arena soft landing failed hits=%d marked=%d deck=%d"),Sample->SoftBloodHits,Marked,OnDeck);
    for(int Frame=0;Frame<60;++Frame) Sample->Advance(1.f/60);
    int32 Settled=0;
    for(const auto& Piece:Sample->SoftPieces) if(Piece.bBloodMarked) ++Settled;
    if(Settled<Marked || Sample->SoftBloodHits!=Settled || Sample->Stains.Num()!=Settled)
        UE_LOG(LogTemp,Error,TEXT("LAB arena soft repeated landing failed"));
    UE_LOG(LogTemp,Display,TEXT("LAB arena soft landing hits=%d deck=%d"),Marked,OnDeck);
    if(Sample->PresentElimination(6601u) || Sample->SoftMeshes.Num()!=14)
        UE_LOG(LogTemp,Error,TEXT("LAB repeated snapshot changed elimination"));
    Sample->ExtraFragments({0,370,88},nullptr,6603u,SoftLimit);
    if(Sample->SoftBloodHits!=Settled || Sample->SoftPieces.ContainsByPredicate([](const FSoftPiece& P){return P.bBloodMarked;}))
        UE_LOG(LogTemp,Error,TEXT("LAB arena soft reused slot or spawn contact failed"));
    Sample->Rebuild();
    if(!Sample->PresentElimination(6602u,SoftLimit) || Sample->SoftMeshes.Num()!=SoftLimit ||
        Sample->LooseCount() || Sample->Health!=100 || Sample->SoftBloodHits || !Sample->Stains.IsEmpty())
        UE_LOG(LogTemp,Error,TEXT("LAB arena repeat life failed"));
    Sample->Rebuild();
    if(!Sample->SoftMeshes.IsEmpty() || Sample->bEliminationPresented)
        UE_LOG(LogTemp,Error,TEXT("LAB arena elimination cleanup failed"));
    UE_LOG(LogTemp,Display,TEXT("LAB arena soft supported nodes=%d repeated snapshots and respawn checked"),Supported);
    Sample->Destroy();
    Deck->DestroyComponent();
}
