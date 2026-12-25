#include "RelayWard.h"
#include "RelayMode.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace RelayWard
{
static const FName ShieldTag(TEXT("Arena.Relay.Shield")),HasteTag(TEXT("Arena.Relay.Haste"));

// Short, closed faceted strokes. Flat, separate normals on the bevels make
// the inner facets catch the map lights even when emission is reduced.
struct FStrokes
{
    TArray<FVector> Points,Normals;
    TArray<int32> Faces;

    void Quad(FVector A,FVector B,FVector C,FVector D,const FVector& Inside)
    {
        const int32 I=Points.Num();
        Points.Append({A,B,C,D});
        const FVector N=((B-A)^(C-A)).GetSafeNormal();
        const bool Reverse=(N|(A-Inside))>0;
        Normals.AddUninitialized(4);
        for(int32 J=0;J<4;++J) Normals[I+J]=Reverse?N:-N;
        if(Reverse) Faces.Append({I,I+2,I+1,I,I+3,I+2});
        else Faces.Append({I,I+1,I+2,I,I+2,I+3});
    }

    void Stroke(const FVector& A,const FVector& B,const FVector& Out,double WidthA,double WidthB)
    {
        const FVector Side=((B-A)^Out).GetSafeNormal();
        const FVector Mid=(A+B)*.5;
        const FVector U=Out*.78;
        const FVector A0=A+U,A1=A+Side*WidthA,A2=A-U,A3=A-Side*WidthA;
        const FVector B0=B+U,B1=B+Side*WidthB,B2=B-U,B3=B-Side*WidthB;
        Quad(A0,A1,A2,A3,Mid);
        Quad(B0,B1,B2,B3,Mid);
        Quad(A0,B0,B1,A1,Mid);
        Quad(A1,B1,B2,A2,Mid);
        Quad(A2,B2,B3,A3,Mid);
        Quad(A3,B3,B0,A0,Mid);
    }
};

static void Pattern(bool Shield,FStrokes& Main,FStrokes& Detail)
{
    // +X is the direction the character faces. Stay inside the 34 cm
    // capsule radius, leaving the head, jersey and hand model unobstructed.
    const int32 Count=Shield?8:6;
    for(int32 I=0;I<Count;++I){
        const double Angle=UE_TWO_PI*I/Count;
        const FVector Out(FMath::Cos(Angle),FMath::Sin(Angle),0);
        const FVector Along=FVector::UpVector^Out;
        const FVector Base=Out*(Shield?28.:25.);
        auto P=[&](double X,double Z){return Base+Along*X+FVector(0,0,Z);};
        for(double Side:{-1.,1.}){
            if(Shield){
                // An open honeycomb with inset forks, not an opaque belt.
                Main.Stroke(P(0,7),P(6.9*Side,3.6),Out,1.25,1.45);
                Main.Stroke(P(6.9*Side,3.6),P(6.9*Side,-3.6),Out,1.45,1.35);
                Main.Stroke(P(6.9*Side,-3.6),P(0,-7),Out,1.35,.82);
                Detail.Stroke(P(3.7*Side,-.8),P(0,-3.3),Out,.42,1.1);
            }else{
                // Two tapered feathers sweeping up around the lower legs.
                Main.Stroke(P(9.4*Side,-4.7),P(0,2.7),Out,.45,2.05);
                Detail.Stroke(P(6.5*Side,3.2),P(0,8.2),Out,.32,1.18);
            }
        }
    }
}

static UProceduralMeshComponent* Create(ARelayRunner& Runner,UMaterialInterface* Alloy,bool Shield)
{
    FStrokes Main,Detail;
    Pattern(Shield,Main,Detail);
    auto* Component=NewObject<UProceduralMeshComponent>(&Runner,NAME_None,RF_Transient);
    Component->ComponentTags.Add(Shield?ShieldTag:HasteTag);
    Component->SetupAttachment(Runner.GetRootComponent());
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Component->SetGenerateOverlapEvents(false);
    Component->SetCanEverAffectNavigation(false);
    Component->SetCastShadow(false);
    Component->SetVisibleInRayTracing(false);
    Component->SetAffectDynamicIndirectLighting(false);
    Component->SetOwnerNoSee(true);
    Component->SetVisibility(false);
    const FLinearColor Color=Shield?FLinearColor(1.f,.53f,.095f):FLinearColor(.06f,1.f,.62f);
    for(int32 I=0;I<2;++I){
        const auto& Mesh=I?Detail:Main;
        Component->CreateMeshSection(I,Mesh.Points,Mesh.Faces,Mesh.Normals,{},{},{},false);
        auto* Paint=UMaterialInstanceDynamic::Create(Alloy,Component);
        Paint->SetVectorParameterValue(TEXT("Tint"),I?FMath::Lerp(Color,FLinearColor::White,.48f):Color);
        Paint->SetScalarParameterValue(TEXT("Metal"),.32f);
        Paint->SetScalarParameterValue(TEXT("Rough"),.31f);
        Paint->SetScalarParameterValue(TEXT("Glow"),I?1.25f:.8f);
        Component->SetMaterial(I,Paint);
    }
    Component->RegisterComponent();
    return Component;
}

struct FBand
{
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    float Age=0;

    void Clear()
    {
        if(auto* Part=Mesh.Get()) Part->DestroyComponent();
        Mesh.Reset();
        Age=0;
    }

    void Show(ARelayRunner& Runner,UMaterialInterface* Alloy,float Dt,bool Shield,float Remaining,float Impact,bool Quiet)
    {
        if(Remaining<=0){Clear();return;}
        if(!Mesh.IsValid()){
            Mesh=Create(Runner,Alloy,Shield);
            Age=0;
        }
        Age+=Dt;
        auto* Part=Mesh.Get();
        const float Rise=Quiet?1.f:FMath::SmoothStep(0.f,.18f,Age);
        const float Fade=Quiet?1.f:FMath::SmoothStep(0.f,.38f,Remaining);
        const float Strength=Rise*Fade;
        const float Wave=Shield || Quiet?0.f:FMath::Sin(Age*6.1f);
        const float Size=Quiet?.90f:.89f+.11f*Strength+.07f*Impact;
        const float Yaw=Quiet || !Shield?0.f:(1.f-Rise)*12.f+Impact*8.f;
        const float Z=Shield?5.f:-47.f+Wave*2.5f;
        Part->SetRelativeTransform(FTransform(FRotator(0,Yaw,0),FVector(0,0,Z),FVector(Size)));
        const float Glow=Quiet?.19f:.16f+.72f*Strength+1.65f*Impact;
        if(auto* Main=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)))
            Main->SetScalarParameterValue(TEXT("Glow"),Glow);
        if(Part->IsMeshSectionVisible(1)==Quiet) Part->SetMeshSectionVisible(1,!Quiet);
        if(!Part->IsVisible()) Part->SetVisibility(true);
    }
};
}

struct FRelayWard
{
    RelayWard::FBand Plates,Feathers;
    float BarrierEnd=0,Impact=0;
    uint8 Previous=0;
};

namespace RelayWard
{
static void Present(ARelayRunner& Runner,const AArenaState* State,float Dt,bool Watched,bool Quiet)
{
    const auto* Card=Runner.Scorecard();
    const auto* Rig=Runner.GetMesh();
    const bool Eligible=!Watched && !Runner.bFeigning && State && State->bFromLobby && State->Ready && !State->bLobbyOpen &&
        (State->Playlist=="CTF" || State->AttackDefendGame()) && State->Winner<0 && State->Warmup<=0 && State->Alloy &&
        IsValid(Card) && !Card->IsOnlyASpectator() && (Card->Team==0 || Card->Team==1) &&
        (!Runner.IsLocallyControlled() || Card->IsABot()) && Runner.Health>0 && !Runner.Frozen &&
        !Runner.bHiddenForFall && !Runner.IsHidden() && !Runner.IsActorBeingDestroyed() &&
        IsValid(Rig) && Rig->GetSkeletalMeshAsset() && Rig->IsVisible() && !Rig->IsSimulatingPhysics();
    const float Shield=Eligible && Runner.Barrier?Runner.BarrierUntil-State->Elapsed:0.f;
    const float Haste=Eligible?Runner.HasteUntil-State->Elapsed:0.f;
    if(Shield<=0 && Haste<=0){
        if(Runner.WardView){
            Runner.WardView->Plates.Clear();
            Runner.WardView->Feathers.Clear();
            Runner.WardView.Reset();
        }
        return;
    }
    if(!Runner.WardView) Runner.WardView=MakeShared<FRelayWard>();
    auto& View=*Runner.WardView;
    // A partial absorption retains the same server expiration. Ignore a
    // refresh, a class change, a first replication or an expired barrier.
    if(Quiet || Shield<=0 || View.BarrierEnd!=Runner.BarrierUntil) View.Impact=0;
    else if(View.Previous>Runner.Barrier) View.Impact=1;
    else View.Impact=FMath::Max(0.f,View.Impact-Dt/.21f);
    View.Previous=Shield>0?Runner.Barrier:0;
    View.BarrierEnd=Shield>0?Runner.BarrierUntil:0;
    View.Plates.Show(Runner,State->Alloy,Dt,true,Shield,View.Impact,Quiet);
    View.Feathers.Show(Runner,State->Alloy,Dt,false,Haste,0,Quiet);
}

void Update(ARelayRunner& Runner,const AArenaState* State,float Dt)
{
    if(Runner.GetNetMode()==NM_DedicatedServer || (!Runner.WardView && !Runner.Barrier &&
        (!State || Runner.HasteUntil<=State->Elapsed))) return;
    const auto* PC=Runner.GetWorld()->GetFirstPlayerController();
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const bool Quiet=Viewer && (Viewer->bReduced || Viewer->EffectsPreset==0 || Viewer->bStableView);
    Present(Runner,State,Dt,!PC || PC->GetViewTarget()==&Runner,Quiet);
}

#if WITH_EDITOR
bool Verify(const ARelayRunner& Runner,bool Shield,bool Haste)
{
    int32 Plates=0,Feathers=0;
    TInlineComponentArray<UProceduralMeshComponent*> Parts(&Runner);
    for(const auto* Part:Parts){
        if(!Part->IsRegistered()) continue;
        if(Part->ComponentHasTag(ShieldTag)) ++Plates;
        else if(Part->ComponentHasTag(HasteTag)) ++Feathers;
        else continue;
        if(Part->GetAttachParent()!=Runner.GetRootComponent() || !Part->IsVisible() || !Part->bOwnerNoSee ||
           Part->GetIsReplicated() || Part->CastShadow || Part->bVisibleInRayTracing ||
           Part->bAffectDynamicIndirectLighting || Part->GetGenerateOverlapEvents() || Part->CanEverAffectNavigation() ||
           Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Part->GetNumSections()!=2 ||
           !Part->IsMeshSectionVisible(0) || !Part->GetMaterial(0) || !Part->GetMaterial(1)) return false;
    }
    return Plates==int32(Shield) && Feathers==int32(Haste) && Runner.WardView.IsValid()==(Shield || Haste);
}
#endif
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "RelayWardProof.inl"
#endif
