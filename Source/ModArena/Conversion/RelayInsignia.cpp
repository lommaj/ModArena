#include "RelayInsignia.h"
#include "RelayMode.h"
#include "../ArenaOpponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "ReferenceSkeleton.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../ArenaTeamBots.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#endif

namespace RelayInsignia
{
namespace
{
const FName Tag(TEXT("Arena.Relay.Yoke"));
const FName Mount(TEXT("spine_05"));
enum ELayer { Base, Team, Inlay, LayerCount };
const FName Slots[LayerCount]={TEXT("Harness"),TEXT("Band"),TEXT("Reflector")};
// Keep the wire order of ARelayRunner::RelayRole. Counts include the two common
// mount panels. Verification checks the actual geometry as well as the tag.
struct FPattern
{
    FName RoleTag;
    int32 Pairs[LayerCount];
};
const FPattern Patterns[]={
    {TEXT("Arena.Relay.Courier"), {4,4,3}},
    {TEXT("Arena.Relay.Warden"),  {3,3,3}},
    {TEXT("Arena.Relay.Mender"),  {6,4,5}},
    {TEXT("Arena.Relay.Anchor"),  {15,14,5}},
    {TEXT("Arena.Relay.Kite"),    {3,4,4}},
    {TEXT("Arena.Relay.Weaver"),  {6,5,5}},
    {TEXT("Arena.Relay.Pyro"),    {3,3,2}},
    {TEXT("Arena.Relay.Spy"),     {2,3,2}},
    {TEXT("Arena.Relay.Engineer"),{4,3,3}}
};
constexpr int32 IndicesPerPair=2*14*6; // Two caps and twelve side quads per side.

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

    void Rail(ELayer Layer,double Near,double Far,double Width,FVector2D From,FVector2D To)
    {
        const FVector2D Axis=(To-From).GetSafeNormal();
        const FVector2D Edge=FVector2D(-Axis.Y,Axis.X)*(Width*.5);
        Panel(Layer,Near,Far,FMath::Min(.34,Width*.16),From-Edge,To-Edge,To+Edge,From+Edge);
    }

    void Mender()
    {
        // Split tuning forks with luminous lozenges on the ends of the tines.
        // The bay between them stays open above the team-colored bridge.
        Panel(Base,7.1,17.6,1.1,{13,-10},{25,-3},{26,4},{13,2});
        Rail(Team,6.7,18.1,3.4,{14,-5.9},{24,0});
        for(int32 I=0;I<2;++I){
            const double X=15.6+9.1*I,H=16.2+5.1*I;
            Rail(Base,8.2,17.9,5.2,{X,-1.4},{X,H});
            Rail(Team,7.8,18.4,3.5,{X,1.2},{X,H-1.4});
            Rail(Inlay,7.4,18.8,1.3,{X,3.2},{X,H-3.2});
            Panel(Base,7.2,18.9,.65,{X,H-3.6},{X+3.3,H},{X,H+3.6},{X-3.3,H});
            Panel(Inlay,6.8,19.3,.36,{X,H-2.5},{X+2.1,H},{X,H+2.5},{X-2.1,H});
        }
        Rail(Inlay,6.3,18.5,1.18,{16,-4.68},{22.7,-.77});
    }

    void Anchor()
    {
        // Heavy segmented drums. A gap above and below the crossbar keeps
        // the silhouette distinct from Warden's solid square shoulders.
        Panel(Base,7.4,16.8,.84,{12,-11},{19.2,-7},{21,-1},{12,1});
        auto At=[](int32 I,double Radius){
            const double Angle=UE_TWO_PI*I/12.;
            return FVector2D(22.+Radius*FMath::Cos(Angle),4.2+Radius*FMath::Sin(Angle));
        };
        for(int32 I=0;I<12;++I){
            auto Segment=[&](ELayer Layer,double Near,double Far,double Inner,double Outer,double Bevel){
                Panel(Layer,Near,Far,Bevel,At(I,Inner),At(I,Outer),At(I+1,Outer),At(I+1,Inner));
            };
            Segment(Base,7.2,18.6,5.5,11.,.78);
            Segment(Team,6.8,19.1,6.4,10.1,.29);
            if(I%3==1) Segment(Inlay,6.5,19.5,7.3,9.2,.22);
        }
        Rail(Base,7.1,19.,4.8,{14.,4.2},{30.,4.2});
        Rail(Team,6.7,19.4,3.2,{15.,4.2},{29.,4.2});
        Rail(Inlay,6.2,19.9,1.3,{17.,4.2},{27.,4.2});
    }

    void Kite()
    {
        // A single tall folded sail and a split trailing pennant. Narrow
        // diagonal battens pick out the ridge against either team color.
        Panel(Base,9.2,16.6,1.1,{13,-6},{35,7},{29,24},{14,6});
        Panel(Team,8.7,17.1,.42,{14.3,-3.9},{23.5,5.8},{28.8,21.6},{15.3,5.5});
        Panel(Team,8.2,17.6,.42,{23.8,1.6},{33.6,7.7},{29.6,20.7},{24.4,6.7});
        Rail(Inlay,7.8,18.,1.25,{15,-3.5},{24.2,5.8});
        Rail(Inlay,7.7,18.1,1.25,{24.1,5.1},{29.1,20.8});
        Panel(Base,11.2,16.9,.72,{14,-8.6},{24,-13},{22.2,-4.6},{13,-1});
        Rail(Team,10.6,17.4,4.8,{15.5,-5.3},{22.1,-8.6});
        Rail(Inlay,10.2,17.8,1.3,{16.8,-6.},{21.5,-8.3});
        Rail(Inlay,8.,17.9,1.25,{26.2,6.3},{32.4,8.2});
    }

    void Weaver()
    {
        // Open shuttle frame, three matching comb teeth, two threads passing
        // on opposite sides of the middle stay. Preserve the four windows.
        for(double X:{14.5,29.}){
            Rail(Base,8.8,16.2,4.2,{X,-7.7},{X,16.});
            Rail(Team,8.4,16.6,2.2,{X,-4.3},{X,12.6});
        }
        for(double Z:{-6.7,15.}){
            Rail(Base,7.4,17.8,4.7,{11.5,Z},{32.,Z});
            Rail(Team,7.,18.2,2.76,{12.6,Z},{30.9,Z});
        }
        Rail(Base,11.7,14.2,2.1,{14.7,4.1},{29.,4.1});
        Rail(Inlay,9.6,11.8,1.65,{15.,-5.8},{28.5,14.2});
        Rail(Inlay,14.,16.1,1.65,{28.5,-5.8},{15.,14.2});
        for(int32 I=0;I<3;++I){
            const double X=17.7+4.*I;
            Rail(Inlay,6.7,18.6,1.76,{X,13.9},{X,I==1?20.3:18.7});
        }
    }

    void Pyro()
    {
        // Twin angled fuel-tank cylinders flanking the spine with glowing pilot tips.
        for(double X:{16.0,24.5}){
            Panel(Base,7.5,18.2,1.1,{X-2.8,-9.0},{X+2.8,-9.0},{X+2.8,14.5},{X-2.8,14.5});
            Panel(Team,7.1,18.6,0.38,{X-2.0,-7.0},{X+2.0,-7.0},{X+2.0,12.5},{X-2.0,12.5});
            Panel(Inlay,6.8,19.0,0.28,{X-1.2,11.0},{X+1.2,11.0},{X+1.2,15.2},{X-1.2,15.2});
        }
    }

    void Spy()
    {
        // Sleek swept cloak-collar chevron fin — compact stealth silhouette.
        Panel(Base,7.4,16.6,0.9,{13.5,-6.0},{31.0,2.0},{27.5,11.5},{13.5,3.5});
        Rail(Team,7.0,17.0,3.2,{15.0,-3.5},{28.5,4.2});
        Rail(Team,7.0,17.0,2.4,{15.0,1.5},{26.0,9.0});
        Rail(Inlay,6.6,17.4,1.2,{16.5,-1.0},{27.5,6.8});
        Rail(Inlay,6.6,17.4,1.2,{16.5,3.5},{24.5,9.5});
    }

    void Engineer()
    {
        // Open U-shaped jaw yoke like a spanner/wrench head with crossbar struts.
        Rail(Base,7.6,18.0,4.2,{15.0,-8.0},{15.0,13.5});
        Rail(Base,7.6,18.0,4.2,{27.5,-8.0},{27.5,13.5});
        Rail(Base,7.2,18.4,4.0,{14.0,-6.5},{28.5,-6.5});
        Rail(Team,7.2,18.4,2.4,{15.0,-4.0},{15.0,12.0});
        Rail(Team,7.2,18.4,2.4,{27.5,-4.0},{27.5,12.0});
        Rail(Inlay,6.8,18.8,1.5,{15.0,4.5},{27.5,4.5});
        Panel(Inlay,6.6,19.1,0.3,{17.5,11.0},{25.0,11.0},{25.0,16.0},{17.5,16.0});
        Panel(Inlay,6.6,19.1,0.3,{19.0,-10.5},{23.5,-10.5},{23.5,-6.5},{19.0,-6.5});
    }

    void Build(uint8 Role)
    {
        // Leave the back crest (±9.9 cm) and both upper-arm patches exposed.
        Panel(Base,5.2,15.6,1.1,{10.8,-14},{15.8,-14},{17.6,5},{11.5,6});
        Panel(Team,15.4,16.4,.23,{11.5,-12},{14.8,-12},{16.2,3},{12.2,4});
        switch(Role){
        case 2: Mender(); return;
        case 3: Anchor(); return;
        case 4: Kite(); return;
        case 5: Weaver(); return;
        case 6: Pyro(); return;
        case 7: Spy(); return;
        case 8: Engineer(); return;
        default: break;
        }
        if(Role==1){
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

// Standalone AI controllers are local too. Only hide the local human's outfit.
static bool ThirdPerson(const ARelayRunner& Runner)
{
    const auto* Card=Runner.Scorecard();
    return IsValid(Card) && (!Runner.IsLocallyControlled() || Card->IsABot());
}

struct FOutfit
{
    int32 Side;
    uint8 Role;
};

static FOutfit Outfit(const ARelayRunner& Runner)
{
    if(Runner.RelayRole==Relay::Spy && (Runner.DisguiseTeam==0 || Runner.DisguiseTeam==1) &&
       Runner.DisguiseRole<UE_ARRAY_COUNT(Patterns))
        return {Runner.DisguiseTeam,Runner.DisguiseRole};
    return {Runner.Scorecard()->Team,Runner.RelayRole};
}

static bool Eligible(const ARelayRunner& Runner,const USkeletalMeshComponent& Mesh)
{
    const auto* Card=Runner.Scorecard();
    if(Runner.RelayRole>=UE_ARRAY_COUNT(Patterns) || !ThirdPerson(Runner) ||
       (Card->Team!=0 && Card->Team!=1) || Card->IsOnlyASpectator() ||
       Runner.Health<=0 || Runner.IsActorBeingDestroyed() ||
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
    if(Index!=INDEX_NONE) return Mesh.GetMaterial(Index);
    // Trooper has one UV-mapped body material. The procedural role panels
    // need their own untextured finishes, independent of that body atlas.
    if(!Mesh.GetSkeletalMeshAsset() || Mesh.GetSkeletalMeshAsset()->GetFName()!=TEXT("SK_Q3F_Trooper")) return nullptr;
    static const TCHAR* const Paths[LayerCount]={
        TEXT("/Game/Rigs/Rook/M_Rook_Harness"),TEXT("/Game/Rigs/Rook/M_Rook_Band"),TEXT("/Game/Rigs/Rook/M_Rook_Reflector")
    };
    static TWeakObjectPtr<UMaterialInterface> Shared[LayerCount];
    if(!Shared[Layer].IsValid()) Shared[Layer]=LoadObject<UMaterialInterface>(nullptr,Paths[Layer]);
    return Shared[Layer].Get();
}

static FLinearColor BandTint(int32 Side)
{
    // Same webbing colors and signal strength as ArenaOpponent::Dress.
    return Side==0?FLinearColor(1.f,.034f,.012f):FLinearColor(.018f,.32f,1.f);
}

static bool MatchBand(const UProceduralMeshComponent& Part,const USkeletalMeshComponent& Mesh,
                      UMaterialInterface* Color,int32 Side)
{
    if(!Color) return false;
    if(Mesh.GetMaterialIndex(Slots[Team])!=INDEX_NONE) return Part.GetMaterial(Team)==Color;
    auto* Band=Cast<UMaterialInstanceDynamic>(Part.GetMaterial(Team));
    return Band && Band->GetOuter()==&Part && Band->Parent==Color &&
        Band->K2_GetVectorParameterValue(TEXT("Tint")).Equals(BandTint(Side));
}

static void DressBand(UProceduralMeshComponent& Part,const USkeletalMeshComponent& Mesh,
                      UMaterialInterface* Color,int32 Side)
{
    if(Mesh.GetMaterialIndex(Slots[Team])!=INDEX_NONE){
        if(Part.GetMaterial(Team)!=Color) Part.SetMaterial(Team,Color);
        return;
    }
    const FName SideTag=Side==0?TEXT("Arena.Relay.Red"):TEXT("Arena.Relay.Blue");
    auto* Band=Cast<UMaterialInstanceDynamic>(Part.GetMaterial(Team));
    if(!Band || Band->GetOuter()!=&Part || Band->Parent!=Color){
        Band=UMaterialInstanceDynamic::Create(Color,&Part);
        if(!Band) return;
        Part.SetMaterial(Team,Band);
    }else if(Part.ComponentHasTag(SideTag)) return;
    Part.ComponentTags.Remove(Side==0?TEXT("Arena.Relay.Blue"):TEXT("Arena.Relay.Red"));
    Part.ComponentTags.AddUnique(SideTag);
    Band->SetVectorParameterValue(TEXT("Tint"),BandTint(Side));
    Band->SetVectorParameterValue(TEXT("Signal"),BandTint(Side)*.29f);
}
}

void Update(ARelayRunner& Runner)
{
    if(Runner.GetNetMode()==NM_DedicatedServer) return;
    auto* Mesh=Runner.GetMesh();
    if(!IsValid(Mesh)) return;
    if(ThirdPerson(Runner) && !Mesh->IsSimulatingPhysics()){
        const int32 Side=Outfit(Runner).Side;
        if(Runner.VisualDisguiseTeam!=Side){
            const int32 Style=Runner.DressedStyle>=0?Runner.DressedStyle:Runner.Scorecard()->GetPlayerId();
            ArenaOpponent::Dress(Mesh,Style,Side);
            Runner.VisualDisguiseTeam=Side;
        }
    }
    auto* Part=Find(*Mesh);
    if(!Eligible(Runner,*Mesh)){
        if(Part) Part->DestroyComponent();
        return;
    }
    const auto Shown=Outfit(Runner);
    const FName Role=Patterns[Shown.Role].RoleTag;
    const bool Visible=!Watching(Runner);
    auto* Color=Finish(*Mesh,Team);
    if(Part && (!Color || !Part->ComponentHasTag(Role))){
        Part->DestroyComponent();
        Part=nullptr;
    }
    if(!Color) return;
    if(Part){
        // Dressing can change the team material without changing the role.
        DressBand(*Part,*Mesh,Color,Shown.Side);
        if(Part->IsVisible()!=Visible) Part->SetVisibility(Visible);
        return;
    }
    UMaterialInterface* Materials[]={Finish(*Mesh,Base),Color,Finish(*Mesh,Inlay)};
    if(!Materials[Base] || !Materials[Inlay]) return;
    FYoke Yoke;
    if(!Yoke.Bind(*Mesh->GetSkeletalMeshAsset())) return;
    Yoke.Build(Shown.Role);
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
        if(I==Team) DressBand(*Part,*Mesh,Color,Shown.Side);
        else Part->SetMaterial(I,Materials[I]);
    }
    Part->RegisterComponent();
}

bool Verify(const ARelayRunner& Runner,bool bExpectVisible)
{
    const auto* Mesh=Runner.GetMesh();
    if(!IsValid(Mesh)) return false;
    auto* Part=Find(*Mesh);
    if(Runner.GetNetMode()==NM_DedicatedServer || !Eligible(Runner,*Mesh)) return !bExpectVisible && !Part;
    const auto Shown=Outfit(Runner);
    if(Runner.VisualDisguiseTeam!=Shown.Side) return false;
    if(!Part || Part->GetOwner()!=&Runner || !Part->IsRegistered() || Part->GetIsReplicated() ||
       !Part->bOwnerNoSee || Part->IsVisible()!=bExpectVisible || Watching(Runner)==bExpectVisible ||
       !Part->ComponentHasTag(Patterns[Shown.Role].RoleTag) || Part->GetAttachSocketName()!=Mount ||
       Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Part->GetGenerateOverlapEvents() ||
       Part->CanEverAffectNavigation() || Part->GetNumSections()!=LayerCount) return false;
    int Count=0;
    for(USceneComponent* Child:Mesh->GetAttachChildren())
        if(IsValid(Child) && Child->ComponentHasTag(Tag)) ++Count;
    if(Count!=1) return false;
    for(int32 I=0;I<LayerCount;++I){
        const auto* Section=Part->GetProcMeshSection(I);
        if(!Section || Section->bEnableCollision ||
           Section->ProcIndexBuffer.Num()!=Patterns[Shown.Role].Pairs[I]*IndicesPerPair ||
           !Part->GetMaterial(I)) return false;
        auto* Expected=Finish(*Mesh,I);
        if(I==Team?!MatchBand(*Part,*Mesh,Expected,Shown.Side):Part->GetMaterial(I)!=Expected) return false;
    }
    return true;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayDisguiseTest,"ModArena.Cast.RelayDisguise",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FRelayDisguiseTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT {World->DestroyWorld(false);};
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<ARelayState>();
    auto* Bot=World->SpawnActor<AArenaTeamController>();
    auto* Spy=World->SpawnActor<ARelayRunner>();
    auto* Card=World->SpawnActor<AArenaPlayer>();
    if(!State || !Bot || !Spy || !Card) return false;
    State->GameModeClass=ARelayMode::StaticClass();
    State->Layout=TEXT("2Fort");
    State->Playlist=TEXT("CTF");
    State->bFromLobby=State->Ready=true;
    Bot->Possess(Spy);
    Card->SetIsABot(true);
    Card->Team=0;
    Spy->SetPlayerState(Card);
    Spy->RelayRole=Relay::Spy;
    if(!TestTrue(TEXT("Locally controlled bot"),Spy->IsLocallyControlled())) return false;
    auto Check=[&](const TCHAR* Step,int32 Side,uint8 Role){
        Update(*Spy);
        auto* Mesh=Spy->GetMesh();
        auto* Part=Find(*Mesh);
        auto* Body=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
        const FLinearColor Tint=Side==0?FLinearColor(1.f,.36f,.26f):FLinearColor(.26f,.68f,1.f);
        TestTrue(Step,Verify(*Spy,true) && Part && Part->ComponentHasTag(Patterns[Role].RoleTag) &&
            MatchBand(*Part,*Mesh,Finish(*Mesh,Team),Side) && Body &&
            Body->K2_GetVectorParameterValue(TEXT("TeamTint")).Equals(Tint) &&
            Spy->RelayRole==Relay::Spy && Card->Team==0);
    };
    Check(TEXT("Red spy"),0,Relay::Spy);
    Spy->DisguiseTeam=1;
    Spy->DisguiseRole=Relay::Courier;
    Check(TEXT("Blue courier with role zero"),1,Relay::Courier);
    Spy->DisguiseRole=Relay::Anchor;
    Check(TEXT("New role on the same team"),1,Relay::Anchor);
    Spy->DisguiseTeam=-1;
    Spy->DisguiseRole=255;
    Check(TEXT("Red spy restored"),0,Relay::Spy);
    Card->SetIsABot(false);
    Update(*Spy);
    TestTrue(TEXT("Local human has no yoke"),Verify(*Spy,false));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayTrooperTest,"ModArena.Cast.RelayTrooper",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FRelayTrooperTest::RunTest(const FString&)
{
    auto* Asset=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Rigs/Roster/SK_Q3F_Trooper"));
    if(!TestNotNull(TEXT("Relay Trooper"),Asset)) return false;
    FYoke Yoke;
    if(!TestTrue(TEXT("Trooper mount and shoulders"),Yoke.Bind(*Asset))) return false;
    auto* Mesh=NewObject<USkeletalMeshComponent>();
    Mesh->SetSkeletalMesh(Asset);
    auto* Body=Mesh->GetMaterial(0);
    auto* Part=NewObject<UProceduralMeshComponent>();
    for(int32 Layer=0;Layer<LayerCount;++Layer){
        auto* Material=Finish(*Mesh,Layer);
        if(!TestNotNull(Slots[Layer].ToString(),Material)) return false;
        TestTrue(TEXT("Insignia independent of body atlas"),Material!=Body);
    }
    auto* Color=Finish(*Mesh,Team);
    DressBand(*Part,*Mesh,Color,0);
    TestTrue(TEXT("Red band"),MatchBand(*Part,*Mesh,Color,0));
    auto* Band=Part->GetMaterial(Team);
    DressBand(*Part,*Mesh,Color,1);
    TestTrue(TEXT("Blue band"),MatchBand(*Part,*Mesh,Color,1));
    TestFalse(TEXT("No stale red tint"),MatchBand(*Part,*Mesh,Color,0));
    TestTrue(TEXT("Reuses band instance"),Part->GetMaterial(Team)==Band);
    TestTrue(TEXT("Body material preserved"),Mesh->GetMaterial(0)==Body);
    return true;
}

// A one-centimetre rear projection in the mount frame. The two halves are
// mirrored, so one shoulder suffices for the color-independent comparison.
static void ProjectTriangle(TSet<FIntPoint>& Mask,const FVector& A,const FVector& B,const FVector& C)
{
    if(A.X<0 || FMath::Abs(((B-A)^(C-A)).Y)<1.e-6) return;
    const int32 Left=FMath::FloorToInt(FMath::Min3(A.X,B.X,C.X));
    const int32 Right=FMath::CeilToInt(FMath::Max3(A.X,B.X,C.X));
    const int32 Bottom=FMath::FloorToInt(FMath::Min3(A.Z,B.Z,C.Z));
    const int32 Top=FMath::CeilToInt(FMath::Max3(A.Z,B.Z,C.Z));
    for(int32 X=Left;X<Right;++X){
        for(int32 Z=Bottom;Z<Top;++Z){
            const FVector P(X+.5,0,Z+.5);
            const double U=((B-A)^(P-A)).Y,V=((C-B)^(P-B)).Y,W=((A-C)^(P-C)).Y;
            if(FMath::Min3(U,V,W)>=-1.e-6 || FMath::Max3(U,V,W)<=1.e-6) Mask.Add(FIntPoint(X,Z));
        }
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRelayInsigniaTest,"ModArena.Cast.RelayInsignia",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FRelayInsigniaTest::RunTest(const FString&)
{
    TSet<FIntPoint> Masks[UE_ARRAY_COUNT(Patterns)];
    for(uint8 Index=0;Index<UE_ARRAY_COUNT(Patterns);++Index){
        FYoke Yoke;
        Yoke.Across=FVector::ForwardVector;
        Yoke.Back=-FVector::RightVector;
        Yoke.Up=FVector::UpVector;
        Yoke.Build(Index);
        const auto& Pattern=Patterns[Index];
        const FString Label=Pattern.RoleTag.ToString();
        for(int32 Layer=0;Layer<LayerCount;++Layer){
            const auto& Surface=Yoke.Layers[Layer];
            if(!TestEqual(Label+TEXT(" panel indices"),Surface.Indices.Num(),Pattern.Pairs[Layer]*IndicesPerPair))
                return false;
            for(const FVector& Point:Surface.Points){
                if(Point.ContainsNaN() || FMath::Abs(Point.X)<10. || FMath::Abs(Point.X)>37. ||
                   Point.Y> -5. || Point.Y< -21. || Point.Z< -15. || Point.Z>26.){
                    AddError(Label+TEXT(" exceeds shoulder envelope or covers back crest"));
                    return false;
                }
            }
            for(int32 I=0;I<Surface.Indices.Num();I+=3){
                const int32 First=Surface.Indices[I];
                const FVector& A=Surface.Points[First];
                const FVector& B=Surface.Points[Surface.Indices[I+1]];
                const FVector& C=Surface.Points[Surface.Indices[I+2]];
                if(!Surface.Normals[First].IsNormalized() || (((B-A)^(C-A))|Surface.Normals[First])>=-1.e-6){
                    AddError(Label+TEXT(" has a degenerate or reversed triangle"));
                    return false;
                }
                ProjectTriangle(Masks[Index],A,B,C);
            }
        }
        TestTrue(Label+TEXT(" visible shoulder area"),Masks[Index].Num()>170);
        for(uint8 Other=0;Other<Index;++Other){
            int32 Shared=0;
            for(const auto& Pixel:Masks[Index]) if(Masks[Other].Contains(Pixel)) ++Shared;
            const int32 Combined=Masks[Index].Num()+Masks[Other].Num()-Shared;
            TestTrue(Label+TEXT(" distinct from ")+Patterns[Other].RoleTag.ToString(),
                     Pattern.RoleTag!=Patterns[Other].RoleTag && Shared*100<Combined*85);
        }
    }
    return true;
}
#endif
}
