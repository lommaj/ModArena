#include "ArenaActionPath.h"
#include "ArenaMode.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaCatalog.h"
#include "ArenaMechanism.h"
#include "ArenaMechanismProof.h"
#include "ArenaViewModel.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "UnrealClient.h"

namespace ArenaArmory
{
using ArenaCatalog::EForm;
static TArray<const ArenaCatalog::FRow*> Models()
{
    TArray<const ArenaCatalog::FRow*> Rows;
    auto Add=[&](const ArenaCatalog::FRow& Row){
        // The Mender and Injector share a motion profile but mount different
        // geometry. Exercise both, without repeating the shared Relay guns.
        if(!Rows.ContainsByPredicate([&](const auto* Item){
            return Item->Form==Row.Form && FCString::Strcmp(Item->Collector,Row.Collector)==0;
        })) Rows.Add(&Row);
    };
    for(const TCHAR* Mode:{TEXT("arena"),TEXT("circuit"),TEXT("relay"),TEXT("salt"),TEXT("beam"),TEXT("instafreeze"),TEXT("freeze"),TEXT("surge")})
        for(const auto& Entry:ArenaCatalog::Rows(Mode)) Add(Entry);
    for(const auto& Entry:ArenaCatalog::RelaySidearms()) Add(Entry);
    return Rows;
}

// Use the real player rig, private lighting, first-person projection and
// motion code. The fixture injects only the cosmetic local shot cue.
class FTake final : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    TWeakObjectPtr<AArenaRunner> Runner;
    FString Folder;
    TArray<const ArenaCatalog::FRow*> Rows=Models();
    int32 Cut=0,Frame=-21;
    bool Moved=false;
    const bool RailReview=FParse::Param(FCommandLine::Get(),TEXT("RailgunReview"));
    // Capture the current view for every distinct rig, including
    // weapons outside the curated film. This is not a live fire test.
    const bool ReferenceViews=FParse::Param(FCommandLine::Get(),TEXT("ArmoryReferenceViews"));
    const int32 ClipLength=RailReview?90:36;
    // Retain the existing Prism and Lance clip indices, then show Glacier.
    const TArray<EForm> Film=RailReview?TArray<EForm>{EForm::Prism,EForm::Sleeve,EForm::Beam}:TArray<EForm>{EForm::Bloom,EForm::Nova,EForm::Spark,EForm::Wave,EForm::Tide,
        EForm::Flux,EForm::ImpactHammer,EForm::Arc,EForm::Translocator,EForm::Wisp};
    bool Fail(const TCHAR* Why){
        Test.AddError(FString::Printf(TEXT("Armory %s frame=%d %s"),Rows[Cut]->Action,Frame,Why));
        return true;
    }
public:
    FTake(FAutomationTestBase& T,AArenaRunner& P,const FString& Dir):Test(T),Runner(&P),Folder(Dir){
        if(RailReview) Rows.RemoveAll([this](const auto* Row){return !Film.Contains(Row->Form);});
    }
    ~FTake() override{ArenaView::Review={};}
    bool Update() override
    {
        auto* P=Runner.Get();
        auto* S=P?P->GetWorld()->GetGameState<AArenaState>():nullptr;
        auto* PC=P?Cast<APlayerController>(P->GetController()):nullptr;
        if(!S || !PC || !PC->PlayerCameraManager || !S->Ready || !P->Eyes) return Fail(TEXT("camera unavailable"));
        if(!Cut && Frame==-21){
            if(PC->GetHUD()) PC->GetHUD()->bShowHUD=false;
            P->SetActorTickEnabled(false);
            P->GetCharacterMovement()->SetComponentTickEnabled(false);
            P->GetCharacterMovement()->MovementMode=MOVE_Walking;
            P->GetCharacterMovement()->Velocity=FVector::ZeroVector;
            PC->SetControlRotation(FRotator::ZeroRotator);
            P->SetActorLocation({-1850.,0.,92.},false,nullptr,ETeleportType::TeleportPhysics);
            P->Eyes->SetRelativeLocation({0,0,66});
            P->Eyes->SetFieldOfView(106);
            P->bCleanView=P->bReduced=false;
            P->EffectsPreset=1;
            P->Confirm=P->NextPulse=P->Hurt=0;
        }
        const auto& Item=*Rows[Cut];
        const int32 Clip=Film.IndexOfByKey(Item.Form);
        ArenaView::Review={P,&Item,false};
        P->bStableView=Frame<0;
        const double Period=ArenaView::FMechanism::Profile(Item.Form).Period;
        const int32 Since=RailReview?Frame-(Frame>=60?60:14):Frame-6;
        if(RailReview){
            P->LocalPulsePeriod=Item.DelayMS*.001f;
            P->NextPulse=Since<0?0.f:FMath::Max(0.f,P->LocalPulsePeriod-float(Since)/30.f);
        }
        const int32 Time=Since<0?-1:Period<.24 && Since<22?Since%8:Since;
        P->Flash=Time<0?0.f:FMath::Max(0.f,.085f-float(Time)/30.f);
        P->UpdateViewModel(S,1.f/30);
        PC->PlayerCameraManager->UpdateCamera(1.f/30);
        if(Frame>=0){
            TInlineComponentArray<UStaticMeshComponent*> Components(P);
            int32 Count=0,Arms=0;
            for(auto* Part:Components){
                if(Part->ComponentHasTag(TEXT("ArenaLanceArm"))){
                    if(!Part->IsRegistered() || !Part->IsVisible() || Part->bHiddenInGame || !Part->IsAttachedTo(P->Eyes) ||
                       !Part->bOnlyOwnerSee || Part->bOwnerNoSee || !Part->GetStaticMesh() ||
                       Part->GetStaticMesh()->GetOutermost()->GetName()!=ArenaView::LanceArmPath ||
                       !Part->GetRelativeTransform().Equals(FTransform::Identity,.001) ||
                       Part->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson || Part->IsCollisionEnabled())
                        return Fail(TEXT("Lance arm must be a private non-colliding view component"));
                    ++Arms;
                }
                if(!Part->ComponentHasTag(TEXT("ArenaMechanism")) || !Part->IsAttachedTo(P->Eyes)) continue;
                if(!ArenaMechanismProof::Complete(Part->GetAttachParent()) || !Part->IsVisible() ||
                   !Part->bOnlyOwnerSee || Part->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
                   Part->GetStaticMesh()->GetName()!=FPaths::GetCleanFilename(Item.Collector)+TEXT("_Action"))
                    return Fail(TEXT("incomplete private weapon"));
                if(!Part->GetRelativeTransform().Equals(FTransform::Identity,.001)) Moved=true;
                ++Count;
            }
            if(Count!=1) return Fail(TEXT("stale or missing motion assembly"));
            if(Arms!=(Item.Form==EForm::Sleeve?1:0)) return Fail(TEXT("stale or missing Lance arm"));
            if(ReferenceViews){
                if(Frame==2)
                    FScreenshotRequest::RequestScreenshot(Folder/(FPaths::GetCleanFilename(Item.Collector)+TEXT(".png")),false,false);
            }else if(Clip!=INDEX_NONE)
                FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Cycle%03d.png"),Clip*ClipLength+Frame),false,false);
        }
        if(++Frame==(ReferenceViews || Clip==INDEX_NONE?19:ClipLength)){
            if(!Moved) return Fail(TEXT("no visible cycle after the shot"));
            Frame=-14;
            Moved=false;
            if(++Cut==Rows.Num()){
                Test.TestEqual(TEXT("All selected mechanisms cycled on the player rig"),Cut,RailReview?Film.Num():int32(EForm::Count)+1);
                return true;
            }
        }
        return false;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmoryMotionTest,"ModArena.Gear.MechanicalActions",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArmoryMotionTest::RunTest(const FString&)
{
    const auto Models=ArenaArmory::Models();
    TSet<ArenaCatalog::EForm> Profiles;
    for(const auto* Row:Models) Profiles.Add(Row->Form);
    TestEqual(TEXT("Distinct motion profiles"),Profiles.Num(),int32(ArenaCatalog::EForm::Count));
    TestEqual(TEXT("Separate injector assembly"),Models.Num(),Profiles.Num()+1);
    for(const auto* Row:Models){
        ArenaView::FMechanism Drive;
        Drive.Tune=ArenaView::FMechanism::Profile(Row->Form);
        const FString Path=ArenaActionPath(FPaths::GetCleanFilename(Row->Collector));
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
        if(!TestNotNull(*Path,Mesh)) continue;
        TestTrue(Row->Action,Mesh->GetNumSections(0)>0 && Drive.Tune.Stroke>0 && Drive.Tune.Period>0);
        for(int32 Hz:{30,60,144}){
            auto* Part=NewObject<UStaticMeshComponent>();
            Drive.Bind(nullptr,Row->Form);
            Drive.Part=Part;
            Drive.Fire();
            bool Moved=false;
            float Peak=0;
            double Travel=0.;
            for(int32 I=0;I<=Hz;++I){
                Peak=FMath::Max(Peak,Drive.Advance(1.f/Hz));
                const auto& Pose=Part->GetRelativeTransform();
                Moved|=!Pose.Equals(FTransform::Identity,.001);
                if(Row->Form==ArenaCatalog::EForm::Sleeve){
                    const double Slide=-Pose.GetTranslation().X;
                    if(Slide<-.001 || !Pose.Equals(FTransform(FVector(-Slide,0,0)),.001))
                        AddError(TEXT("Lance jaws must slide back along the barrel"));
                    Travel=FMath::Max(Travel,Slide);
                }
                if(Drive.Tune.Axis>=1 && Drive.Tune.Axis<=3)
                {
                    const double Error=(Pose.TransformPosition(Drive.Tune.Pivot)-Drive.Tune.Pivot).Size();
                    if(Error>.001) AddError(FString::Printf(TEXT("%s %d Hz at %d axle drift %.6f cm"),Row->Action,Hz,I,Error));
                }
                else TestTrue(TEXT("Bounded stroke"),Pose.GetTranslation().Size()<=Drive.Tune.Stroke+.001);
            }
            if(Row->Form==ArenaCatalog::EForm::Sleeve)
                TestTrue(TEXT("Lance jaw travel matches the A2 clearance study"),FMath::IsNearlyEqual(Travel,1.4,.001));
            TestTrue(Row->Action,Moved && Peak>.15f && !Drive.Active && (Drive.Tune.Axis>=1 && Drive.Tune.Axis<=3 ||
                Part->GetRelativeTransform().Equals(FTransform::Identity)));
            Drive.Fire();
            Drive.Advance(.016f,0,false);
            TestTrue(TEXT("Reduced motion cancels the stroke"),Part->GetRelativeTransform().Equals(FTransform::Identity));
        }
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmoryFilmTest,"ModArena.Gear.ArmoryFilm",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArmoryFilmTest::RunTest(const FString&)
{
    FString Dir;
    if(!FParse::Value(FCommandLine::Get(),TEXT("ArmoryFilm="),Dir)) return true;
    UWorld* World=nullptr;
    for(const auto& C:GEngine->GetWorldContexts())
        if(C.World() && C.World()->IsGameWorld() && C.World()->GetNetMode()==NM_Standalone) World=C.World();
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* S=World?World->GetGameState<AArenaState>():nullptr;
    if(!P || !S || !S->FreeRun || S->Layout!="PumpHouse" || !FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))){
        AddError(TEXT("Expected offline Pump House practice"));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(ArenaArmory::FTake(*this,*P,Dir));
    return true;
}
#endif
