#include "RelayInsignia.h"
#include "RelayMode.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"
#include "ReferenceSkeleton.h"

namespace RelayInsignia
{
namespace
{
const FName Tag(TEXT("Arena.Relay.Yoke"));
const FName Warden(TEXT("Arena.Relay.Warden"));
const FName Courier(TEXT("Arena.Relay.Courier"));
const FName Mount(TEXT("spine_05"));
enum ELayer { Base, Team, Inlay, LayerCount };
const FName Slots[LayerCount]={TEXT("Harness"),TEXT("Band"),TEXT("Reflector")};

// Closed, chamfered panels in reference-pose centimetres. Duplicating the
// corners at each face keeps the seam highlights sharp under moving lights.
struct FSurface
{
    TArray<FVector> Points,Normals;
    TArray<int32> Indices;

    void Face(const FVector& Inside,const FVector& A,const FVector& B,const FVector& C,const FVector& D)
    {
        FVector N=((B-A)^(C-A)).GetSafeNormal();
        const bool Flip=(N|(A-Inside))>0;
        if(!Flip) N=-N;
        const int32 I=Points.Num();
        Points.Append({A,B,C,D});
        Normals.Append({N,N,N,N});
        if(Flip) Indices.Append({I,I+2,I+1,I,I+3,I+2});
        else Indices.Append({I,I+1,I+2,I,I+2,I+3});
    }
};

struct FYoke
{
    FVector Across,Up,Back;
    FSurface Layers[LayerCount];

    bool Bind(const USkeletalMesh& Asset)
    {
        const FReferenceSkeleton& Ref=Asset.GetRefSkeleton();
        const int32 Spine=Ref.FindBoneIndex(Mount);
        const int32 L=Ref.FindBoneIndex(TEXT("upperarm_l")),R=Ref.FindBoneIndex(TEXT("upperarm_r"));
        if(Spine==INDEX_NONE || L==INDEX_NONE || R==INDEX_NONE) return false;
        const FTransform Bone=Ref.GetBoneAbsoluteTransform(Spine);
        const FVector Left=(Ref.GetBoneAbsoluteTransform(L).GetLocation()-
            Ref.GetBoneAbsoluteTransform(R).GetLocation()).GetSafeNormal2D();
        Across=Bone.InverseTransformVectorNoScale(Left);
        Up=Bone.InverseTransformVectorNoScale(FVector::UpVector);
        Back=Across^Up;
        return Back.IsNormalized();
    }

    // Mirrored convex quadrilaterals with a bevel on each exposed rim.
    void Panel(ELayer Layer,double Near,double Far,double Bevel,
               FVector2D A,FVector2D B,FVector2D C,FVector2D D)
    {
        FSurface& Surface=Layers[Layer];
        for(double Side:{-1.,1.}){
            auto At=[&](FVector2D P){return Across*(Side*P.X)+Up*P.Y;};
            const FVector Corners[]={At(A),At(B),At(C),At(D)};
            const FVector Mid=(Corners[0]+Corners[1]+Corners[2]+Corners[3])*.25;
            const FVector Inside=Mid+Back*((Near+Far)*.5);
            FVector Rings[4][4];
            for(int I=0;I<4;++I){
                const FVector Rim=FMath::Lerp(Corners[I],Mid,.12);
                Rings[0][I]=Rim+Back*Near;
                Rings[1][I]=Corners[I]+Back*(Near+Bevel);
                Rings[2][I]=Corners[I]+Back*(Far-Bevel);
                Rings[3][I]=Rim+Back*Far;
            }
            for(int End:{0,3}) Surface.Face(Inside,Rings[End][0],Rings[End][1],Rings[End][2],Rings[End][3]);
            for(int K=0;K<3;++K){
                for(int I=0;I<4;++I){
                    const int J=(I+1)%4;
                    Surface.Face(Inside,Rings[K][I],Rings[K][J],Rings[K+1][J],Rings[K+1][I]);
                }
            }
        }
    }

    void Build(bool bWarden)
    {
        // Leave the back crest (±9.9 cm) and both upper-arm patches exposed.
        Panel(Base,5.2,15.6,1.1,{10.8,-14},{15.8,-14},{17.6,5},{11.5,6});
        Panel(Team,15.4,16.4,.23,{11.5,-12},{14.8,-12},{16.2,3},{12.2,4});
        if(bWarden){
            // Bastion's squared shoulders and double uprights. The raised rim
            // repeats on both faces so the role reads as the runner turns.
            Panel(Base,7.3,18.6,1.4,{13,-9},{27,-5},{30,12},{14,12});
            Panel(Base,6.4,19.3,.81,{13.4,9},{30.6,9},{30.6,14.6},{13.4,14.6});
            Panel(Team,6.9,19.1,.39,{16,-6},{25,-3},{27.1,8.4},{16,8.4});
            Panel(Team,6.,19.7,.3,{14.5,10.1},{29.6,10.1},{29.6,13.5},{14.5,13.5});
            for(double X:{18.,22.5}){
                Panel(Inlay,6.46,19.62,.25,{X,-1.3},{X+2.3,-1.3},{X+2.3,6.7},{X,6.7});
            }
            Panel(Inlay,5.7,20.,.25,{16.5,11.2},{27.5,11.2},{27.5,12.4},{16.5,12.4});
        }else{
            // Swift's swept vanes taper away from the mount. The slots between
            // them keep the courier outline light even against a dark wall.
            for(int I=0;I<3;++I){
                const double Z=2.-5.8*I,X=36.-3.8*I,Y=20.-6.9*I;
                const double Depth=12.8+1.9*I;
                Panel(Base,Depth-3.1,Depth+3.1,.69,{13,Z},{X-4,Y-6},{X,Y},{13,Z+5.2});
                Panel(Team,Depth-3.48,Depth+3.48,.26,{14.6,Z+1.8},{X-4.6,Y-5.1},{X-2.3,Y-1.9},{14.6,Z+4.6});
                Panel(Inlay,Depth-3.82,Depth+3.82,.19,{16,Z+3.1},{X-6.5,Y-5.2},{X-5.8,Y-3.6},{16,Z+4.1});
            }
        }
    }
};

static UProceduralMeshComponent* Find(const USkeletalMeshComponent& Mesh)
{
    for(USceneComponent* Child:Mesh.GetAttachChildren()){
        if(IsValid(Child) && Child->ComponentHasTag(Tag)) return Cast<UProceduralMeshComponent>(Child);
    }
    return nullptr;
}

static bool Eligible(const ARelayRunner& Runner,const USkeletalMeshComponent& Mesh)
{
    const auto* Card=Runner.Scorecard();
    if(!IsValid(Card) || (Card->Team!=0 && Card->Team!=1) || Card->IsOnlyASpectator() ||
       (Runner.IsLocallyControlled() && !Card->IsABot()) || Runner.Health<=0 || Runner.IsActorBeingDestroyed() ||
       Mesh.IsSimulatingPhysics() || !Mesh.GetSkeletalMeshAsset()) return false;
    const auto* State=Runner.GetWorld()->GetGameState<AArenaState>();
    return State && State->bFromLobby && State->Ready && !State->bLobbyOpen && State->Winner<0;
}

static bool Watching(const ARelayRunner& Runner)
{
    for(auto It=Runner.GetWorld()->GetPlayerControllerIterator();It;++It){
        const auto* PC=It->Get();
        if(PC && PC->IsLocalController() && PC->GetViewTarget()==&Runner) return true;
    }
    return false;
}

static UMaterialInterface* Finish(const USkeletalMeshComponent& Mesh,int32 Layer)
{
    const int32 Index=Mesh.GetMaterialIndex(Slots[Layer]);
    return Index!=INDEX_NONE?Mesh.GetMaterial(Index):nullptr;
}
}

void Update(ARelayRunner& Runner)
{
    if(Runner.GetNetMode()==NM_DedicatedServer) return;
    auto* Mesh=Runner.GetMesh();
    if(!IsValid(Mesh)) return;
    auto* Part=Find(*Mesh);
    if(!Eligible(Runner,*Mesh)){
        if(Part) Part->DestroyComponent();
        return;
    }
    const FName Role=Runner.bWarden?Warden:Courier;
    const bool Visible=!Watching(Runner);
    auto* Color=Finish(*Mesh,Team);
    if(Part && (!Color || !Part->ComponentHasTag(Role))){
        Part->DestroyComponent();
        Part=nullptr;
    }
    if(!Color) return;
    if(Part){
        // Dressing can change the team material without changing the role.
        if(Part->GetMaterial(Team)!=Color) Part->SetMaterial(Team,Color);
        if(Part->IsVisible()!=Visible) Part->SetVisibility(Visible);
        return;
    }
    UMaterialInterface* Materials[]={Finish(*Mesh,Base),Color,Finish(*Mesh,Inlay)};
    if(!Materials[Base] || !Materials[Inlay]) return;
    FYoke Yoke;
    if(!Yoke.Bind(*Mesh->GetSkeletalMeshAsset())) return;
    Yoke.Build(Runner.bWarden);
    // Actor ownership handles disconnects, travel and destruction. No global cache.
    Part=NewObject<UProceduralMeshComponent>(&Runner,NAME_None,RF_Transient);
    Part->ComponentTags.Add(Tag);
    Part->ComponentTags.Add(Role);
    Part->SetupAttachment(Mesh,Mount);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCastShadow(false);
    Part->SetVisibleInRayTracing(false);
    Part->SetAffectDynamicIndirectLighting(false);
    Part->SetOwnerNoSee(true);
    Part->SetVisibility(Visible);
    const auto& Channels=Mesh->LightingChannels;
    Part->SetLightingChannels(Channels.bChannel0,Channels.bChannel1,Channels.bChannel2);
    for(int32 I=0;I<LayerCount;++I){
        const auto& Data=Yoke.Layers[I];
        Part->CreateMeshSection(I,Data.Points,Data.Indices,Data.Normals,{},{},{},false);
        Part->SetMaterial(I,Materials[I]);
    }
    Part->RegisterComponent();
}

bool Verify(const ARelayRunner& Runner,bool bExpectVisible)
{
    const auto* Mesh=Runner.GetMesh();
    if(!IsValid(Mesh)) return false;
    auto* Part=Find(*Mesh);
    if(Runner.GetNetMode()==NM_DedicatedServer || !Eligible(Runner,*Mesh)) return !bExpectVisible && !Part;
    if(!Part || Part->GetOwner()!=&Runner || !Part->IsRegistered() || Part->GetIsReplicated() ||
       !Part->bOwnerNoSee || Part->IsVisible()!=bExpectVisible || Watching(Runner)==bExpectVisible ||
       !Part->ComponentHasTag(Runner.bWarden?Warden:Courier) || Part->GetAttachSocketName()!=Mount ||
       Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Part->GetGenerateOverlapEvents() ||
       Part->CanEverAffectNavigation() || Part->GetNumSections()!=LayerCount) return false;
    int Count=0;
    for(USceneComponent* Child:Mesh->GetAttachChildren())
        if(IsValid(Child) && Child->ComponentHasTag(Tag)) ++Count;
    if(Count!=1) return false;
    for(int32 I=0;I<LayerCount;++I){
        const auto* Section=Part->GetProcMeshSection(I);
        if(!Section || Section->bEnableCollision || Section->ProcIndexBuffer.IsEmpty() ||
           !Part->GetMaterial(I) || Part->GetMaterial(I)!=Finish(*Mesh,I)) return false;
    }
    // Each mirrored, beveled panel contributes two caps and twelve side
    // quads per side. The courier has one extra pair of outer panels.
    const int32 ExpectedPairs=Runner.bWarden?3:4;
    return Part->GetProcMeshSection(Base)->ProcIndexBuffer.Num()==ExpectedPairs*2*14*6;
}
}
