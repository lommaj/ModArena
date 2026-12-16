#include "ArenaMode.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaPortrait.h"
#include "ArenaRookFace.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "ProceduralMeshComponent.h"
#include "RHI.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

namespace RookDistance
{
constexpr int32 Width=512,Height=768;
using FImage=TArray<FColor>;

static bool Read(USceneCaptureComponent2D& Lens,FImage& Pixels)
{
    Lens.CaptureScene();
    auto* Target=Lens.TextureTarget->GameThread_GetRenderTargetResource();
    return Target && Target->ReadPixels(Pixels) && Pixels.Num()==Width*Height;
}

struct FContourResult
{
    int32 Face=0,Stray=0,Depth=0,DepthOutside=0,Overlap=0;
};

// Test the rendered location of this specific section. The idle pose and
// camera framing can change independently of the nominal head pivot.
static bool FacePixels(USceneCaptureComponent2D& Lens,UProceduralMeshComponent& Head,int32 Case,FContourResult& Result)
{
    const auto* Section=Head.GetProcMeshSection(ArenaRookFace::Section);
    const double Focal=.5*Width/FMath::Tan(FMath::DegreesToRadians(.5*Lens.FOVAngle));
    int32 Left=Width,Right=0,Top=Height,Bottom=0;
    for(uint32 I:Section->ProcIndexBuffer){
        if(I>=uint32(Section->ProcVertexBuffer.Num())) return false;
        const FVector World=Head.GetComponentTransform().TransformPosition(Section->ProcVertexBuffer[I].Position);
        const FVector P=Lens.GetComponentTransform().InverseTransformPosition(World);
        if(P.X<=0) return false;
        const int32 X=FMath::RoundToInt(Width*.5+Focal*P.Y/P.X);
        const int32 Y=FMath::RoundToInt(Height*.5-Focal*P.Z/P.X);
        Left=FMath::Min(Left,X-8); Right=FMath::Max(Right,X+8);
        Top=FMath::Min(Top,Y-8); Bottom=FMath::Max(Bottom,Y+8);
    }
    // Warm up after the previous long-distance shot, then require repeatable
    // signals on both sides of A/B/A/B. Restore the section even if a read fails.
    FImage Warm,Visible,Hidden,Again,HiddenAgain;
    if(!Read(Lens,Warm) || !Read(Lens,Visible)) return false;
    Head.SetMeshSectionVisible(ArenaRookFace::Section,false);
    const bool ReadHidden=Read(Lens,Hidden);
    Head.SetMeshSectionVisible(ArenaRookFace::Section,true);
    if(!ReadHidden || !Read(Lens,Again)) return false;
    Head.SetMeshSectionVisible(ArenaRookFace::Section,false);
    const bool Repeated=Read(Lens,HiddenAgain);
    Head.SetMeshSectionVisible(ArenaRookFace::Section,true);
    if(!Repeated) return false;
    // Final color can change beyond a surface through screen-space effects.
    // The packed device depth bypasses that shading. Compare its RGB bytes
    // for equality only, never as a normalized distance or a color value.
    FImage DepthOn,DepthOff;
    const auto Source=Lens.CaptureSource;
    Lens.CaptureSource=SCS_DeviceDepth;
    const bool On=Read(Lens,DepthOn);
    Head.SetMeshSectionVisible(ArenaRookFace::Section,false);
    const bool Off=Read(Lens,DepthOff);
    Head.SetMeshSectionVisible(ArenaRookFace::Section,true);
    Lens.CaptureSource=Source;
    if(!On || !Off) return false;
    auto Delta=[](FColor A,FColor B){
        return FMath::Max3(FMath::Abs(A.R-B.R),FMath::Abs(A.G-B.G),FMath::Abs(A.B-B.B));
    };
    int32 Changed=0,Unstable=0,Initial=0,Peak=0;
    for(int32 I=0;I<Visible.Num();++I){
        const int32 X=I%Width,Y=I/Width;
        const bool Inside=X>=Left && X<=Right && Y>=Top && Y<=Bottom;
        const bool Moved=Delta(DepthOn[I],DepthOff[I])!=0;
        if(Moved){
            if(Inside) ++Result.Depth; else ++Result.DepthOutside;
        }
        const int32 Diff=Delta(Visible[I],Hidden[I]);
        if(Inside){
            Peak=FMath::Max(Peak,Diff);
            if(Delta(Warm[I],Visible[I])>=9) ++Initial;
            if(Diff>=9) ++Changed;
        }
        if(Delta(Visible[I],Again[I])>3 || Delta(Hidden[I],HiddenAgain[I])>3){
            if(Inside) ++Unstable;
            continue;
        }
        if(Diff<9 || Delta(Again[I],Hidden[I])<9 || Delta(Again[I],HiddenAgain[I])<9) continue;
        if(Inside){
            ++Result.Face;
            if(Moved) ++Result.Overlap;
        }else ++Result.Stray;
    }
    UE_LOG(LogTemp,Display,TEXT("ROOK_CONTOUR case=%d triangles=%d bounds=%d,%d,%d,%d warm=%d changed=%d unstable=%d peak=%d face=%d stray=%d depth=%d depthOutside=%d overlap=%d"),
        Case,Section->ProcIndexBuffer.Num()/3,Left,Top,Right,Bottom,Initial,Changed,Unstable,Peak,
        Result.Face,Result.Stray,Result.Depth,Result.DepthOutside,Result.Overlap);
    return true;
}

// Paired red and blue samples at the same camera and idle pose. Use only the
// chest band, avoiding sky, hair and skin. Require actual red-to-blue flips.
static bool Chest(USceneCaptureComponent2D& Lens,FVector Center,int32 CM,TArray<int8>& Red,
                  int32& Good,int32& Opposite,int32& Paired)
{
    Lens.SetWorldLocation(Center+FVector(CM,0,0));
    FImage Shot;
    if(!Read(Lens,Shot)) return false;
    const double Scale=.5*Width/(CM*FMath::Tan(FMath::DegreesToRadians(.5*Lens.FOVAngle)));
    const int32 Half=FMath::RoundToInt(34*Scale);
    const int32 Top=Height/2-FMath::RoundToInt(55*Scale);
    const int32 Bottom=Height/2-FMath::RoundToInt(9*Scale);
    const int32 Count=2*Half*(Bottom-Top);
    const bool Blue=!Red.IsEmpty();
    if(Count<300 || Top<0 || Half>=Width/2 || (Blue && Red.Num()!=Count)) return false;
    int32 I=0;
    for(int32 Y=Top;Y<Bottom;++Y) for(int32 X=Width/2-Half;X<Width/2+Half;++X,++I){
        const auto C=Shot[Y*Width+X];
        const int8 Hue=C.R-C.B>=24 && C.R-C.G>=10?1:C.B-C.R>=24 && C.B-C.G>=8?-1:0;
        if(Hue==(Blue?-1:1)) ++Good;
        else if(Hue) ++Opposite;
        if(!Blue) Red.Add(Hue);
        else if(Red[I]==1 && Hue==-1) ++Paired;
    }
    return Good*10>=Count && Good>2*Opposite && (!Blue || Paired*16>=Count);
}

class FRun final : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    TWeakObjectPtr<AArenaRunner> Player;
    TWeakObjectPtr<UArenaPortraitCache> Cache;
    TWeakObjectPtr<USceneCaptureComponent2D> Camera;
    TArray<int8> Red[2];
    int32 Case=0,Wait=0,Failures=0;
    bool Fail(const TCHAR* Why)
    {
        Test.AddError(FString::Printf(TEXT("Rook distance case %d: %s"),Case,Why));
        return true;
    }
public:
    FRun(FAutomationTestBase& In,AArenaRunner& P):Test(In),Player(&P){}
    ~FRun() override
    {
        if(auto* Stage=Cache.Get()) Stage->DestroyComponent();
        if(auto* P=Player.Get()) AArenaRunner::ApplyGraphics(P->bCompetitive);
    }
    bool Update() override
    {
        auto* P=Player.Get();
        if(!P || !P->GetWorld()) return Fail(TEXT("lost player"));
        const int32 Style=(Case/2)%4,Team=Case%2;
        const bool Competitive=Case>=8;
        if(!Wait){
            if(Case%8==0) AArenaRunner::ApplyGraphics(Competitive);
            if(Case==0){
                // Own a separate instance so ordinary HUD page cleanup cannot
                // release the test fixture between latent command updates.
                Cache=NewObject<UArenaPortraitCache>(P,NAME_None,RF_Transient);
                Cache->RegisterComponent();
            }
            if(!Cache.IsValid()) return Fail(TEXT("lost stage"));
            auto* Texture=Cache->Render(Style,Team,42.f,true);
            if(!Texture) return Fail(TEXT("portrait fallback"));
            if(!Case){
                for(TObjectIterator<USceneCaptureComponent2D> It;It;++It)
                    if(It->GetWorld()==P->GetWorld() && It->TextureTarget.Get()==Texture) Camera=*It;
            }
            if(!Camera.IsValid() || Camera->TextureTarget.Get()!=Texture ||
               Texture->GetSurfaceWidth()!=Width || Texture->GetSurfaceHeight()!=Height)
                return Fail(TEXT("missing portrait capture or wrong size"));
            Wait=24;
            return false;
        }
        if(--Wait) return false;
        auto Value=[](const TCHAR* Name){
            auto* Var=IConsoleManager::Get().FindConsoleVariable(Name);
            return Var?Var->GetInt():-1;
        };
        const int32 GI=Value(TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"));
        const int32 Reflections=Value(TEXT("r.Lumen.Reflections.DownsampleFactor"));
        const int32 Shadows=Value(TEXT("r.ShadowQuality"));
        const bool Low=GI==32 && Reflections==2 && Shadows==2;
        if(GI<=0 || Reflections<=0 || Shadows<0 || Low!=Competitive) return Fail(TEXT("graphics preset"));
        auto* Lens=Camera.Get();
        if(!Cache.IsValid() || !Lens || !Lens->TextureTarget || Lens->ShowOnlyComponents.Num()!=5)
            return Fail(TEXT("incomplete portrait roster"));
        USkeletalMeshComponent* Body=nullptr;
        UProceduralMeshComponent* Head=nullptr;
        for(const auto& Item:Lens->ShowOnlyComponents){
            if(auto* Mesh=Cast<USkeletalMeshComponent>(Item.Get())) Body=Mesh;
            if(auto* Part=Cast<UProceduralMeshComponent>(Item.Get());Part && Part->GetAttachSocketName()==TEXT("head")) Head=Part;
        }
        if(!Body || !Body->GetSkeletalMeshAsset() || Body->GetSkeletalMeshAsset()->GetName()!=TEXT("SK_Rook") ||
           !Head || Head->GetAttachParent()!=Body || !Head->IsVisible() || Head->GetNumSections()!=3 ||
           !Head->IsMeshSectionVisible(ArenaRookFace::Section)) return Fail(TEXT("Rook or head fallback"));
        auto* Section=Head->GetProcMeshSection(ArenaRookFace::Section);
        const int32 Skin=Body->GetMaterialIndex(TEXT("Skin"));
        if(Skin==INDEX_NONE || !Body->GetMaterial(Skin) || Body->GetMaterial(Skin)!=Head->GetMaterial(ArenaRookFace::Section) ||
           !Section || Section->ProcIndexBuffer.Num()<1500) return Fail(TEXT("missing contour or skin"));
        FContourResult Result;
        if(!FacePixels(*Lens,*Head,Case,Result)) return Fail(TEXT("contour projection or render-target readback"));
        const int32 Face=Result.Face;
        if(Face<40 || Face>20000 || Face<9*Result.Stray){
            ++Failures;
            UE_LOG(LogTemp,Warning,TEXT("ROOK_CONTOUR case=%d insufficient or excessive local signal face=%d stray=%d"),Case,Face,Result.Stray);
        }
        if(Result.Depth<40 || Result.DepthOutside>32 || Result.Overlap<20){
            ++Failures;
            UE_LOG(LogTemp,Warning,TEXT("ROOK_CONTOUR case=%d depth isolation failed depth=%d outside=%d overlap=%d"),
                Case,Result.Depth,Result.DepthOutside,Result.Overlap);
        }
        if(!Cache->Render(Style,Team,0.f,false)) return Fail(TEXT("full body fallback"));
        const FVector Center=Body->GetComponentLocation()+FVector(0,0,92);
        Lens->MaxViewDistanceOverride=3000;
        Lens->FOVAngle=36;
        for(int32 Range=0;Range<2;++Range){
            const int32 CM=Range?2100:700;
            if(!Team) Red[Range].Reset();
            int32 Good=0,Opposite=0,Paired=0;
            const bool Pass=Chest(*Lens,Center,CM,Red[Range],Good,Opposite,Paired);
            UE_LOG(LogTemp,Display,TEXT("ROOK_DISTANCE style=%d team=%d competitive=%d cm=%d face=%d chest=%d good=%d opposite=%d paired=%d gi=%d reflections=%d shadows=%d pass=%d"),
                Style,Team,int32(Competitive),CM,Face,Red[Range].Num(),Good,Opposite,Paired,GI,Reflections,Shadows,int32(Pass));
            if(!Pass) ++Failures;
        }
        Lens->FOVAngle=20;
        Lens->MaxViewDistanceOverride=700;
        if(++Case<16) return false;
        if(Failures) return Fail(TEXT("failed measurements. Inspect ROOK_CONTOUR and ROOK_DISTANCE rows"));
        return true;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaRookDistance,"ModArena.Cast.RookDistance",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FArenaRookDistance::RunTest(const FString&)
{
    const TCHAR* Cmd=FCommandLine::Get();
    if(!FParse::Param(Cmd,TEXT("RookDistance"))){
        AddInfo(TEXT("Rendered fixture only. Use Tools/TestRookDistance.ps1"));
        return true;
    }
    UWorld* World=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts())
        if(Context.WorldType==EWorldType::Game && Context.World() && Context.World()->GetNetMode()==NM_Standalone)
            World=Context.World();
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* State=World?World->GetGameState<AArenaState>():nullptr;
    if(GUsingNullRHI || !FParse::Param(Cmd,TEXT("RenderOffscreen")) || !P || !State || !State->FreeRun ||
       !State->bFromLobby || State->Layout!=TEXT("PumpHouse")){
        AddError(TEXT("Expected isolated rendered Pump House practice"));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(RookDistance::FRun(*this,*P));
    return true;
}
#endif
