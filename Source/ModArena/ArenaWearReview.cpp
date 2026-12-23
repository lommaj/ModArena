#include "ArenaMode.h"
#include "ArenaMechanismProof.h"

#if WITH_EDITOR
#include "ArenaCatalog.h"
#include "ArenaOpponent.h"
#include "GoreLab.h"
#include "Saltworks.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"
#include "UObject/Package.h"

// One standalone editor process per arena. Stage an ordinary impact rig apart
// from the live roster so the gear pool cannot replace the item under review.
namespace ArenaWearReview
{
struct FTake
{
    FString Pack,Folder,Labels;
    TWeakObjectPtr<AImpactRig> Subject;
    TWeakObjectPtr<ACameraActor> Camera;
    TWeakObjectPtr<UProceduralMeshComponent> Item;
    int32 Tick=-90;
    bool Salt=false,Relay=false;

    void Stop(const TCHAR* Reason) const
    {
        UE_LOG(LogTemp,Error,TEXT("WEAR failed at %d: %s"),Tick,Reason);
        FPlatformMisc::RequestExit(false);
    }

    bool Stage(AArenaState& S,APlayerController& PC)
    {
        FString Id;
        if(!FParse::Value(FCommandLine::Get(),TEXT("WearTake="),Id) || Id.IsEmpty() || Id.Len()>32) return false;
        for(const TCHAR Ch:Id) if(!FChar::IsDigit(Ch)) return false;
        Folder=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/WearFilm")/Id);
        Pack=ArenaCatalog::Profile(&S);
        Salt=Pack==TEXT("salt");
        Relay=Pack==TEXT("relay");
        const bool CorrectStage=Relay ? S.Layout=="Sunlock" && S.Playlist=="CTF" &&
            FParse::Param(FCommandLine::Get(),TEXT("NoTeamBots")) :
            (Salt?S.Layout=="Saltworks":(Pack=="arena" || Pack=="circuit") && S.Layout=="PumpHouse");
        if(!S.bFromLobby || !S.Alloy || S.GetNetMode()!=NM_Standalone || !FApp::CanEverRender() ||
           !CorrectStage || ArenaCatalog::Rows(Pack).Num()!=(Relay?6:9)) return false;

        auto* Rig=S.GetWorld()->SpawnActor<AImpactRig>();
        auto* Cam=S.GetWorld()->SpawnActor<ACameraActor>();
        if(!Rig || !Cam) return false;
        Subject=Rig;
        Camera=Cam;
        // Sunlock's central Sunwalk deck is 360 cm above the apron.
        Rig->Origin=Relay?FVector(0,0,362):(Salt?Saltworks::Site(0)+FVector(0,0,2):FVector(-1060,0,0));
        Rig->Model=0;
        Rig->Rebuild();
        auto* Body=Rig->Body.Get();
        ArenaOpponent::Dress(Body,0,(Salt || Relay)?1:-1);
        if(!Body || !Body->GetSkeletalMeshAsset() || Body->GetSkeletalMeshAsset()->GetFName()!=TEXT("SK_Rook") ||
           Body->GetMaterialIndex(TEXT("Jacket"))==INDEX_NONE || Body->GetBoneIndex(TEXT("hand_r"))==INDEX_NONE ||
           !Body->IsPlaying()) return false;
        Body->SetForcedLOD(1);
        Body->SetPlayRate(.8f);

        // Keep existing arena illumination and add a soft fill on the near side.
        auto* Fill=NewObject<UPointLightComponent>(Rig);
        Fill->SetMobility(EComponentMobility::Movable);
        Fill->SetWorldLocation(Rig->Origin+FVector(-150,-135,216));
        Fill->SetLightColor(FLinearColor(1,.87f,.72f));
        Fill->SetAttenuationRadius(420);
        Fill->SetIntensity(1450);
        Fill->SetSourceRadius(60);
        Fill->SetCastShadows(false);
        Fill->RegisterComponent();
        auto* Lens=Cam->GetCameraComponent();
        Lens->SetFieldOfView(47.f);
        Lens->bConstrainAspectRatio=false;
        Lens->PostProcessSettings.bOverride_MotionBlurAmount=true;
        Lens->PostProcessSettings.MotionBlurAmount=0;
        // Salt's local spectator normally takes back the view target each tick.
        PC.GetPawn()->SetActorTickEnabled(false);
        PC.bAutoManageActiveCameraTarget=false;
        PC.SetViewTarget(Cam);
        if(auto* HUD=PC.GetHUD()) HUD->bShowHUD=false;
        return true;
    }

    UStaticMeshComponent* Collector(const ArenaCatalog::FRow& Row) const
    {
        auto* Core=Item.Get();
        auto* Rig=Subject.Get();
        if(!Core || !Rig || !Core->IsRegistered() || !Core->IsVisible() || !ArenaMechanismProof::Complete(Core) ||
           Core->GetAttachParent()!=Rig->Body.Get() || Core->GetAttachSocketName()!=TEXT("hand_r") ||
           !Core->ComponentHasTag(FName(*(FString(TEXT("ArenaForm."))+Row.Action))) ||
           Core->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || !Row.Collector) return nullptr;
        UStaticMeshComponent* Match=nullptr;
        TInlineComponentArray<UStaticMeshComponent*> Parts(Rig);
        for(auto* Part:Parts){
            if(!Part->ComponentHasTag(TEXT("ArenaCollector"))) continue;
            if(Match || !Part->IsRegistered() || !Part->IsVisible() || !Part->IsAttachedTo(Core) ||
               !Part->GetStaticMesh() || Part->GetStaticMesh()->GetOutermost()->GetName()!=Row.Collector ||
               Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return nullptr;
            Match=Part;
        }
        return Match;
    }

    void Record(AArenaState& S,float Dt)
    {
        auto* PC=S.GetWorld()->GetFirstPlayerController();
        if(!PC || !PC->GetPawn() || !FMath::IsNearlyEqual(Dt,1.f/60.f,.00001f))
            return Stop(TEXT("expected local player and 60 Hz clock"));
        if(Tick==-90 && !Stage(S,*PC)) return Stop(TEXT("missing map, clothed Rook or idle clip"));
        if(!Subject.IsValid() || !Camera.IsValid() || PC->GetViewTarget()!=Camera.Get())
            return Stop(TEXT("lost subject or camera"));

        const auto Rows=ArenaCatalog::Rows(Pack);
        const int32 Hold=Relay?72:60;
        const int32 Duration=Rows.Num()*Hold;
        if(Tick>=Duration){
            if(Tick++==Duration+3){
                DestroyArenaCore(Item.Get());
                if(!FFileHelper::SaveStringToFile(Labels,*(Folder/(Pack+TEXT(".txt"))),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
                    return Stop(TEXT("cannot save selection list"));
                FPlatformMisc::RequestExit(false);
            }
            return;
        }
        const int32 Index=FMath::Max(0,Tick)/Hold;
        const auto& Row=Rows[Index];
        if(Tick==-75 || (Tick>0 && Tick%Hold==0)){
            if(Item.IsValid()) DestroyArenaCore(Item.Get());
            const bool ByKit=Salt || Relay;
            Item=AttachArenaCore(&S,Subject->Body.Get(),ByKit?0:uint8(Index),ByKit?Index:0);
            if(!Collector(Row)) return Stop(Row.Action);
            Labels+=FString(Row.Label)+TEXT("\n");
        }
        auto* Body=Subject->Body.Get();
        if(!Body || !Body->IsPlaying()) return Stop(TEXT("lost idle pose"));
        const FVector Head=Body->GetBoneLocation(TEXT("head"));
        const FVector Hand=Body->GetBoneLocation(TEXT("hand_r"));
        const FVector Right=(Body->GetBoneLocation(TEXT("upperarm_r"))-Body->GetBoneLocation(TEXT("upperarm_l"))).GetSafeNormal2D();
        const FVector Forward=FVector::CrossProduct(Right,FVector::UpVector);
        const double T=double(FMath::Max(0,Tick))/Duration;
        const double Angle=FMath::DegreesToRadians(31.+37.*T);
        const double Close=FMath::SmoothStep(0.,.16,T)*(1.-FMath::SmoothStep(.86,1.,T));
        // A fixed palm extension prevents a camera jump on every change of mesh bounds.
        const FVector Focus=Hand+(Hand-Body->GetBoneLocation(TEXT("lowerarm_r"))).GetSafeNormal()*22.;
        const FVector Aim=FMath::Lerp(Head,Focus,.51+.36*Close);
        const FVector Eye=Aim+(Forward*FMath::Cos(Angle)+Right*FMath::Sin(Angle))*(340.-166.*Close)+FVector(0,0,12);
        Camera->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
        if(Tick>=0 && Tick%2==0){
            auto* Mesh=Collector(Row);
            if(!Mesh || Mesh->Bounds.SphereRadius<=0 || Mesh->Bounds.Origin.ContainsNaN() ||
               S.GetWorld()->LineTraceTestByChannel(Eye,Mesh->Bounds.Origin,ECC_Visibility,
                   FCollisionQueryParams(NAME_None,false,Subject.Get()))) return Stop(Row.Action);
            const int32 Frame=(Salt?270:0)+Tick/2;
            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),Frame),false,false);
        }
        ++Tick;
    }
};

void Check(AArenaState& S,float Dt)
{
    static FTake Take;
    Take.Record(S,Dt);
}
}
#endif
