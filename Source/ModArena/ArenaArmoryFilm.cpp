#include "ArenaActionPath.h"
#include "ArenaMode.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaCadence.h"
#include "Conversion/CircuitPlay.h"
#include "Conversion/RelayMode.h"
#include "Conversion/SaltShop.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "ArenaIntervals.h"
#include "ArenaMechanism.h"
#include "ArenaMechanismProof.h"
#include "ArenaViewModel.h"
#include "ArenaReelTextures.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UnrealClient.h"

namespace ArenaArmory
{
using ArenaCatalog::EForm;
static TArray<const ArenaCatalog::FRow*> Models()
{
    TArray<const ArenaCatalog::FRow*> Rows;
    auto Add=[&](const ArenaCatalog::FRow& Row){
        // The Mender and Injector share a form but have distinct assemblies.
        // Exercise both, without repeating the shared Relay guns.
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
    const FString LightMode;
    // GearClearance's Spillway sample points, turned back toward the open channel.
    const FVector Site=LightMode==TEXT("Sun")?FVector(0,768,90):FVector(360,1324.5,90);
    const FRotator Facing{0,-90,0};
    const int32 FirstFrame=LightMode.IsEmpty()?-21:-90;
    TArray<const ArenaCatalog::FRow*> Rows=Models();
    int32 Cut=0,Frame=FirstFrame;
    double StreamingStart=0.;
    bool Moved=false;
    const bool RailReview=FParse::Param(FCommandLine::Get(),TEXT("RailgunReview"));
    const bool SpecialistReview=!RailReview && FParse::Param(FCommandLine::Get(),TEXT("SpecialistReview"));
    // Capture the current view for every distinct rig, including
    // weapons outside the curated film. This is not a live fire test.
    const bool ReferenceViews=FParse::Param(FCommandLine::Get(),TEXT("ArmoryReferenceViews"));
    const int32 ClipLength=RailReview?90:SpecialistReview?60:36;
    // Retain the existing Prism and Lance clip indices, then show Glacier.
    const TArray<EForm> Film=SpecialistReview?TArray<EForm>{EForm::Frost,EForm::Surge,EForm::Weaver,EForm::Incendiary,EForm::Tranquilizer}:
        RailReview?TArray<EForm>{EForm::Prism,EForm::Sleeve,EForm::Beam}:TArray<EForm>{EForm::Bloom,EForm::Nova,EForm::Spark,EForm::Wave,EForm::Tide,
        EForm::Flux,EForm::ImpactHammer,EForm::Arc,EForm::Translocator,EForm::Wisp};
    bool Fail(const TCHAR* Why){
        Test.AddError(FString::Printf(TEXT("Armory %s frame=%d %s"),Rows[Cut]->Action,Frame,Why));
        return true;
    }
public:
    FTake(FAutomationTestBase& T,AArenaRunner& P,const FString& Dir,const FString& Light):
        Test(T),Runner(&P),Folder(Dir),LightMode(Light){
        if(RailReview || SpecialistReview) Rows.RemoveAll([this](const auto* Row){return !Film.Contains(Row->Form);});
    }
    ~FTake() override{ArenaView::Review={};}
    bool Update() override
    {
        auto* P=Runner.Get();
        auto* S=P?P->GetWorld()->GetGameState<AArenaState>():nullptr;
        auto* PC=P?Cast<APlayerController>(P->GetController()):nullptr;
        if(!S || !PC || !PC->PlayerCameraManager || !S->Ready || !P->Eyes) return Fail(TEXT("camera unavailable"));
        if(!Cut && Frame==FirstFrame){
            if(PC->GetHUD()) PC->GetHUD()->bShowHUD=false;
            P->SetActorTickEnabled(false);
            P->GetCharacterMovement()->SetComponentTickEnabled(false);
            P->GetCharacterMovement()->MovementMode=MOVE_Walking;
            P->GetCharacterMovement()->Velocity=FVector::ZeroVector;
            if(LightMode.IsEmpty()){
                PC->SetControlRotation(FRotator::ZeroRotator);
                P->SetActorLocation({-1850.,0.,92.},false,nullptr,ETeleportType::TeleportPhysics);
            }else{
                P->SetActorLocationAndRotation(Site,Facing,false,nullptr,ETeleportType::TeleportPhysics);
                PC->SetControlRotation(Facing);
            }
            P->Eyes->SetRelativeLocation({0,0,66});
            P->Eyes->SetFieldOfView(106);
            P->bCleanView=P->bReduced=false;
            P->EffectsPreset=1;
            P->Confirm=P->NextPulse=P->Hurt=0;
        }
        const auto& Item=*Rows[Cut];
        const int32 Clip=Film.IndexOfByKey(Item.Form);
        ArenaView::Review={P,&Item,false};
        const bool Injector=ReferenceViews && ArenaView::IsInjector(Item.Collector);
        ArenaView::Review.SampleTreatment=Injector && Frame>=7;
        P->bStableView=Frame<0;
        const double Period=ArenaView::FMechanism::Profile(Item.Form).Period;
        const int32 Since=RailReview?Frame-(Frame>=60?60:14):SpecialistReview?Frame-(Frame>=39?39:12):Frame-6;
        if(RailReview || (SpecialistReview && Item.Form==EForm::Frost)){
            P->LocalPulsePeriod=Item.DelayMS*.001f;
            P->NextPulse=Since<0?0.f:FMath::Max(0.f,P->LocalPulsePeriod-float(Since)/30.f);
        }
        const int32 Time=Since<0?-1:Period<.24 && Since<22?Since%8:Since;
        P->Flash=Time<0?0.f:FMath::Max(0.f,.085f-float(Time)/30.f);
        // The reference rig has no Relay player clock. Drive the actual
        // rotor through a metered ramp and release it during the same cut.
        if(Item.Form==EForm::Weaver)
            ArenaView::Review.LoadCount=Frame>0 && Frame<14?uint8(FMath::Min(Frame,8)):0;
        if(Item.Form==EForm::Surge && ReferenceViews)
            ArenaView::Review.LoadCount=Frame>=0 && Frame<9?3:1;
        if(SpecialistReview && !ReferenceViews){
            if(Item.Form==EForm::Surge) ArenaView::Review.LoadCount=Frame>=24 && Frame<53?3:1;
            if(Item.Form==EForm::Weaver) ArenaView::Review.LoadCount=Frame>0 && Frame<43?uint8(FMath::Min(Frame/2,8)):0;
        }
        if(Item.Form==EForm::Wisp) ArenaView::Review.LoadCount=Since<0?0:(RailReview && Frame>=60?2:1);
        P->UpdateViewModel(S,1.f/30);
        PC->PlayerCameraManager->UpdateCamera(1.f/30);
        if(ReferenceViews && Frame==-3){
            // Observe the player's streaming path without overriding it for captures.
            TInlineComponentArray<UStaticMeshComponent*> Parts(P);
            int32 Maps=0,Missing=0,Smallest=MAX_int32;
            for(auto* Part:Parts){
                if(!Part->ComponentHasTag(TEXT("ArenaCollector")) || !Part->IsAttachedTo(P->Eyes)) continue;
                for(auto* Material:Part->GetMaterials()){
                    if(!Material) continue;
                    TArray<UTexture*> Used;
                    Material->GetUsedTextures(Used);
                    for(auto* Texture:Used){
                        auto* Map=Cast<UTexture2D>(Texture);
                        if(!Map || !Map->GetPathName().StartsWith(TEXT("/Game/Pickups/Armory/Atelier/"))) continue;
                        ++Maps;
                        const int32 Mips=Map->GetNumResidentMips();
                        const int32 Width=Mips?Map->GetSizeX() >> FMath::Max(0,Map->GetNumMips()-Mips):0;
                        Smallest=FMath::Min(Smallest,Width);
                        if(Width<FMath::Min(2048,Map->GetSizeX()) || !Width) ++Missing;
                    }
                }
            }
            if(!StreamingStart) StreamingStart=FPlatformTime::Seconds();
            if(Missing && FPlatformTime::Seconds()-StreamingStart<5.) return false;
            UE_LOG(LogTemp,Display,TEXT("ARMORY_TEXTURES item=%s maps=%d minWidth=%d incomplete=%d"),
                Item.Collector,Maps,Maps?Smallest:0,Missing);
            StreamingStart=0.;
            if(Missing) return Fail(TEXT("first-person textures still low resolution"));
            TInlineComponentArray<UPoseableMeshComponent*> Hands(P);
            int32 VisibleHands=0,Bound=0;
            for(auto* Hand:Hands){
                if(!Hand->IsAttachedTo(P->Eyes) || !Hand->IsVisible() || Hand->bHiddenInGame ||
                    !(Hand->ComponentHasTag(TEXT("ArenaGrip")) || Hand->ComponentHasTag(TEXT("ArenaSupportGrip")) ||
                      Hand->ComponentHasTag(TEXT("ArenaPrimeHand")))) continue;
                ++VisibleHands;
                const bool Tactical=Item.Form==EForm::Spark || Item.Form==EForm::Wave || Item.Form==EForm::SaltPrism ||
                    Item.Form==EForm::Fold || Item.Form==EForm::Skip || Item.Form==EForm::Chime || Item.Form==EForm::Reach ||
                    Item.Form==EForm::M4A1S || Item.Form==EForm::Veil || Item.Form==EForm::Deagle || Item.Form==EForm::Knot;
                const bool Left=Hand->ComponentHasTag(TEXT("ArenaSupportGrip")) || Hand->ComponentHasTag(TEXT("ArenaPrimeHand")) ||
                    Hand->ComponentHasTag(TEXT("ArenaDuetOffhand"));
                if(!ArenaView::MatchesCharacterGrip(Hand,Left)) return Fail(TEXT("grip and outfit differ"));
                for(const FName Slot:Hand->GetMaterialSlotNames()){
                    // Both character sections were verified above. Only the
                    // seven independent kit materials use the Field/Tactical set.
                    if(Slot==TEXT("Outfit") || Slot==TEXT("Hand")) continue;
                    auto* Surface=Hand->GetMaterial(Hand->GetMaterialIndex(Slot));
                    if(auto* MID=Cast<UMaterialInstanceDynamic>(Surface)) Surface=MID->Parent;
                    const FString Target=FString::Printf(TEXT("/Game/Rigs/Grip/Surface158/MI_Grip158_%s_%s"),
                        Tactical?TEXT("Tactical"):TEXT("Field"),*Slot.ToString());
                    if(!Surface || Surface->GetOutermost()->GetName()!=Target)
                        return Fail(TEXT("wrong field or tactical grip material"));
                    ++Bound;
                }
            }
            UE_LOG(LogTemp,Display,TEXT("ARMORY_GRIP item=%s hands=%d bound=%d"),Item.Collector,VisibleHands,Bound);
            if(Bound!=VisibleHands*7 || (VisibleHands==0)!=(Item.Form==EForm::Sleeve))
                return Fail(TEXT("incomplete visible glove material overrides"));
        }
        if((ReferenceViews && Frame==-2 && (Item.Form==EForm::Chime || Item.Form==EForm::Veil ||
           Item.Form==EForm::Warden || Item.Form==EForm::Kite || Injector)) ||
           (ReferenceViews && Item.Form==EForm::Weaver && (Frame==-2 || Frame==4 || Frame==9 || Frame==16)) ||
           (ReferenceViews && Item.Form==EForm::Surge && (Frame==-2 || Frame==4 || Frame==9)) ||
           (Injector && Frame==13)){
            // Wait only for the utility display used in this editor capture.
            TInlineComponentArray<UStaticMeshComponent*> Shells(P);
            int32 Found=0;
            for(auto* Stock:Shells){
                if(!Stock->ComponentHasTag(TEXT("ArenaCollector")) || !Stock->bOnlyOwnerSee ||
                   !Stock->IsVisible() || !Stock->IsAttachedTo(P->Eyes)) continue;
                const int32 Slot=Stock->GetMaterialIndex(TEXT("Ion"));
                auto* Panel=Slot!=INDEX_NONE?Cast<UMaterialInstanceDynamic>(Stock->GetMaterial(Slot)):nullptr;
                if(!Panel) return Fail(TEXT("Utility tile missing on the camera rig"));
                Panel->EnsureIsComplete();
                const auto Value=Panel->K2_GetVectorParameterValue(TEXT("Signal"));
                UE_LOG(LogTemp,Display,TEXT("UTILITY_TILE %s %s"),Item.Collector,*Value.ToString());
                const auto Expected=Item.Form==EForm::Weaver?FLinearColor(Frame==9?8.f:Frame==4?4.f:0.f,0,0,1):
                    Item.Form==EForm::Surge?FLinearColor(Frame==4?3.f:1.f,0,0,1):
                    Item.Form==EForm::Kite?FLinearColor(0,0,0,1):
                    Item.Form==EForm::Warden?FLinearColor(3,0,0,1):
                    ArenaView::Review.SampleTreatment?FLinearColor(0,1,.5f,1):FLinearColor::Red;
                if(!Value.Equals(Expected)) return Fail(TEXT("Incorrect utility symbol"));
                ++Found;
            }
            if(Found!=1) return Fail(TEXT("Expected a single utility tile"));
        }
        if(Frame>=0){
            TInlineComponentArray<UStaticMeshComponent*> Components(P);
            int32 Count=0,Arms=0;
            for(auto* Part:Components){
                if(Part->ComponentHasTag(TEXT("ArenaLanceArm"))){
                    if(!Part->IsRegistered() || !Part->IsVisible() || Part->bHiddenInGame || !Part->IsAttachedTo(P->Eyes) ||
                       !Part->bOnlyOwnerSee || Part->bOwnerNoSee || !Part->GetStaticMesh() ||
                       !ArenaView::MatchesCharacter(Part) ||
                       !Part->GetRelativeTransform().Equals(FTransform::Identity,.001) ||
                       Part->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson || Part->IsCollisionEnabled())
                        return Fail(TEXT("Lance arm must be a private non-colliding view component"));
                    if(ReferenceViews && Frame==0){
                        const int32 Width=ArenaReelTextures::ArmResident(*Part);
                        UE_LOG(LogTemp,Display,TEXT("ROSTER_ARM mesh=%s width=%d"),*Part->GetStaticMesh()->GetName(),Width);
                        if(Width<2048) return Fail(TEXT("Missing or undersized roster arm maps"));
                    }
                    ++Arms;
                }
                if(!Part->ComponentHasTag(TEXT("ArenaMechanism")) || !Part->IsAttachedTo(P->Eyes)) continue;
                if(!ArenaMechanismProof::Complete(Part->GetAttachParent()) || !Part->IsVisible() ||
                   !Part->bOnlyOwnerSee || Part->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
                   Part->GetStaticMesh()->GetName()!=FPaths::GetCleanFilename(Item.Collector)+
                        (Part->ComponentHasTag(TEXT("ArenaDial"))?TEXT("_Needle"):
                         Part->ComponentHasTag(TEXT("ArenaMenderLower"))?TEXT("_Lower"):
                         Part->ComponentHasTag(TEXT("ArenaSwiftRight"))?TEXT("_Right"):TEXT("_Action")))
                    return Fail(TEXT("incomplete private weapon"));
                const auto Rest=Part->ComponentHasTag(TEXT("ArenaRightFork"))?
                    ArenaView::FMechanism::ArcPose(ArenaView::FMechanism::Right,0.):FTransform::Identity;
                if(!Part->GetRelativeTransform().Equals(Rest,.001)) Moved=true;
                ++Count;
            }
            if(Count!=ArenaActionCount(Item.Collector)) return Fail(TEXT("stale or missing motion assembly"));
            if(Arms!=(Item.Form==EForm::Sleeve?1:0)) return Fail(TEXT("stale or missing Lance arm"));
            if(ReferenceViews){
                if(!LightMode.IsEmpty() && (Frame==2 || (Injector && Frame==13))){
                    const auto& View=PC->PlayerCameraManager->GetCameraCacheView();
                    if(PC->GetViewTarget()!=P || !View.bUseFirstPersonParameters ||
                       !View.Location.Equals(Site+FVector(0,0,66),.2) || !View.Rotation.Equals(Facing,.1) ||
                       !FMath::IsNearlyEqual(View.FOV,106.f,.1f)) return Fail(TEXT("Spillway camera drift"));
                    const auto* Sun=S->FindComponentByClass<UDirectionalLightComponent>();
                    if(!Sun || !Sun->IsVisible() || !Sun->CastShadows || Sun->Intensity<=0)
                        return Fail(TEXT("Spillway sunlight unavailable"));
                    const FCollisionQueryParams Params(SCENE_QUERY_STAT(ArmoryLight),false,P);
                    auto Distance=[&](const FVector& Direction){
                        FHitResult Hit;
                        return P->GetWorld()->LineTraceSingleByChannel(Hit,View.Location,View.Location+Direction*2000.,ECC_Visibility,Params)
                            ?double(Hit.Distance):2000.;
                    };
                    const FVector Forward=View.Rotation.Vector();
                    const double Front=Distance(Forward),Back=Distance(-Forward);
                    const bool Clear=!P->GetWorld()->LineTraceTestByChannel(View.Location,
                        View.Location-Sun->GetForwardVector()*2000.,ECC_Visibility,Params);
                    UE_LOG(LogTemp,Display,TEXT("ARMORY_LIGHT item=%s frame=%d light=%s eye=%s sunClear=%d frontCm=%.1f backCm=%.1f"),
                        Item.Collector,Frame,*LightMode,*View.Location.ToString(),int32(Clear),Front,Back);
                    if(Front<1000. || FMath::Abs(Back-36.)>1.) return Fail(TEXT("Spillway channel view obstructed or misplaced"));
                    if(Clear!=(LightMode==TEXT("Sun"))) return Fail(TEXT("unexpected Spillway sun occlusion"));
                }
                if(Frame==2)
                    FScreenshotRequest::RequestScreenshot(Folder/(FPaths::GetCleanFilename(Item.Collector)+TEXT(".png")),false,false);
                if(Injector && Frame==13){
                    const FString Details=Folder/TEXT("Details");
                    if(!IFileManager::Get().MakeDirectory(*Details,true)) return Fail(TEXT("Cannot save treatment proof"));
                    FScreenshotRequest::RequestScreenshot(Details/TEXT("Treatment.png"),false,false);
                }
            }else if(Clip!=INDEX_NONE)
                FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Cycle%03d.png"),Clip*ClipLength+Frame),false,false);
        }
        if(++Frame==(ReferenceViews || Clip==INDEX_NONE?19:ClipLength)){
            if(!Moved) return Fail(TEXT("no visible cycle after the shot"));
            Frame=LightMode.IsEmpty()?-14:-30;
            Moved=false;
            if(++Cut==Rows.Num()){
                Test.TestEqual(TEXT("All selected mechanisms cycled on the player rig"),Cut,RailReview || SpecialistReview?Film.Num():int32(EForm::Count)+1);
                return true;
            }
        }
        return false;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaMenderFeedTest,"ModArena.Gear.MenderFeeds",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaMenderFeedTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Feed world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Owner=World->SpawnActor<AActor>();
    if(!TestNotNull(TEXT("Feed owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    auto* Shell=NewObject<UStaticMeshComponent>(Owner);
    Shell->SetupAttachment(Root);
    Shell->ComponentTags.Add(TEXT("ArenaCollector"));
    Shell->SetOnlyOwnerSee(true);
    Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Shell->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,ArenaMenderStock));
    Shell->RegisterComponent();
    ArenaView::FMechanism Drive;
    if(!TestNotNull(TEXT("Mender upper tab"),Drive.Mount(Root,Shell,true,false))) return false;
    if(!TestTrue(TEXT("Complete Mender camera assembly"),ArenaMechanismProof::Complete(Root))) return false;
    const auto Rest=[](const UStaticMeshComponent* Part){return Part->GetRelativeTransform().Equals(FTransform::Identity,.001);};
    for(int32 Hz:{20,30,60,144}){
        Drive.Bind(Root,ArenaCatalog::EForm::Mender);
        if(!TestTrue(TEXT("Two independent feeds"),Drive.Part.IsValid() && Drive.SecondFeed.IsValid() &&
            Drive.Part!=Drive.SecondFeed && FMath::IsNearlyEqual(Drive.Tune.Period,.105))) return false;
        for(int32 Shot=0;Shot<4;++Shot){
            auto* Moving=(Shot&1)?Drive.SecondFeed.Get():Drive.Part.Get();
            auto* Fixed=(Shot&1)?Drive.Part.Get():Drive.SecondFeed.Get();
            Drive.Fire(.115f,true,Shot>=2);
            double Peak=0.;
            for(int32 Frame=0;Frame<FMath::CeilToInt(.115*Hz);++Frame){
                const float Signal=Drive.Advance(1.f/Hz);
                const auto Pose=Moving->GetRelativeTransform();
                const double Slide=-Pose.GetTranslation().X;
                TestTrue(TEXT("Only the selected tab slides"),Rest(Fixed) && Slide>=-.001 && Slide<=3.301 &&
                    Pose.Equals(FTransform(FVector(-Slide,0.,0.)),.001));
                Peak=FMath::Max(Peak,Slide);
                TestTrue(TEXT("Paused sample keeps the tab and signal"),
                    Drive.Advance(0.f)==Signal && Moving->GetRelativeTransform().Equals(Pose,.001) && Rest(Fixed));
            }
            TestTrue(TEXT("Tab seats before next shot"),Peak>3. && Rest(Moving) && !Drive.Active);
        }
    }
    Drive.Fire();
    Drive.Advance(.032f);
    Drive.Advance(.072f);
    TestTrue(TEXT("Still cycling at 104 ms"),Drive.Active);
    Drive.Advance(.001f);
    TestTrue(TEXT("Seated at 105 ms"),!Drive.Active && Rest(Drive.Part.Get()));
    Drive.Fire();
    Drive.Advance(.032f);
    Drive.Fire();
    Drive.Advance(.032f);
    TestTrue(TEXT("Early retrigger seats the previous tab"),Rest(Drive.SecondFeed.Get()) && !Rest(Drive.Part.Get()));
    Drive.Advance(0.f,0.,false);
    TestTrue(TEXT("Disabling motion seats both"),Rest(Drive.SecondFeed.Get()) && Rest(Drive.Part.Get()) && !Drive.Active);
    Drive.Advance(0.f,.8);
    TestTrue(TEXT("Reload operates both feeds"),Drive.Part->GetRelativeLocation().X< -3. &&
        Drive.SecondFeed->GetRelativeLocation().X< -3.);
    Drive.Advance(0.f,1.);
    TestTrue(TEXT("Reload seats both"),Rest(Drive.SecondFeed.Get()) && Rest(Drive.Part.Get()));
    Drive.SecondFeed->ComponentTags.Remove(TEXT("ArenaMenderLower"));
    TestFalse(TEXT("Two upper tabs cannot stand in for both feeds"),ArenaMechanismProof::Complete(Root));
    Drive.Remove(Root);
    TestTrue(TEXT("Both tabs removed"),!Drive.Part.IsValid() && !Drive.SecondFeed.IsValid());
    Shell->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,ArenaSwiftStock));
    if(!TestNotNull(TEXT("Swift left tab"),Drive.Mount(Root,Shell,true,false))) return false;
    Drive.Bind(Root,ArenaCatalog::EForm::Courier);
    if(!TestTrue(TEXT("Both Swift ports"),ArenaMechanismProof::Complete(Root) &&
        Drive.Part.IsValid() && Drive.SecondFeed.IsValid())) return false;
    for(bool RightSide:{true,true,false,false,true}){
        Drive.SelectSwiftFeed(RightSide);
        Drive.Fire(.095f);
        Drive.Advance(.035f);
        TestTrue(TEXT("Only accepted Swift side moved"),Rest(Drive.Part.Get())==RightSide &&
            Rest(Drive.SecondFeed.Get())!=RightSide);
    }
    Drive.Advance(.01f,0.,false);
    TestTrue(TEXT("Both ports seat when motion stops"),Rest(Drive.Part.Get()) && Rest(Drive.SecondFeed.Get()));
    return !HasAnyErrors();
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
                if(Drive.Weaver)
                    Drive.SpinDemand=I<Hz*.6f?FMath::Min(1.f,float(I)/(Hz*Relay::SpinSeconds)):0.f;
                Peak=FMath::Max(Peak,Drive.Advance(1.f/Hz));
                const auto& Pose=Part->GetRelativeTransform();
                Moved|=!Pose.Equals(FTransform::Identity,.001);
                if(Row->Form==ArenaCatalog::EForm::Sleeve){
                    const double Slide=-Pose.GetTranslation().X;
                    if(Slide<-.001 || !Pose.Equals(FTransform(FVector(-Slide,0,0)),.001))
                        AddError(TEXT("Lance jaws must slide back along the barrel"));
                    Travel=FMath::Max(Travel,Slide);
                }
                if((Drive.Tune.Axis>=1 && Drive.Tune.Axis<=3) || Drive.Tune.Axis==6 || Drive.Tune.Axis==7)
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
            if(Row->Form==ArenaCatalog::EForm::Skip){
                const float Interval=Row->DelayMS*.001f;
                TestTrue(TEXT("Skip still uses its 85 ms interval"),FMath::IsNearlyEqual(Interval,.085f));
                for(int32 Rate:{20,24,30,60,144}){
                    const float Dt=1.f/Rate;
                    for(int32 Cycle=0;Cycle<4;++Cycle){
                        Drive.Fire(Interval);
                        double Furthest=0.;
                        for(int32 N=0;N<FMath::CeilToInt(Interval*Rate);++N){
                            Drive.Advance(Dt);
                            Furthest=FMath::Max(Furthest,-Part->GetRelativeLocation().X);
                        }
                        TestTrue(TEXT("Skip tab travels then seats before the next press"),
                            Furthest>1.7 && Furthest<=2.301 && Part->GetRelativeTransform().Equals(FTransform::Identity,.001));
                    }
                }
            }
            if(Row->Form==ArenaCatalog::EForm::Chime){
                Drive.Advance(0.f,.8);
                const auto Open=Part->GetRelativeTransform();
                TestTrue(TEXT("Chime reload raises the lid clear of the sightline"),
                    Open.GetRotation().Equals(FQuat(FVector::ForwardVector,FMath::DegreesToRadians(-37.)),.001) &&
                    Open.TransformPosition(Drive.Tune.Pivot).Equals(Drive.Tune.Pivot,.001));
                Drive.Advance(0.f,1.);
                TestTrue(TEXT("Chime closes after rack"),Part->GetRelativeTransform().Equals(FTransform::Identity));
            }
            if(Row->Form==ArenaCatalog::EForm::Knot){
                // Strike twice at the earliest Salt repeat. No snap to neutral on the next input.
                for(int32 Strike=0;Strike<2;++Strike){
                    Drive.Fire();
                    Drive.Advance(.055f);
                    TestTrue(TEXT("Knot cord trails the hand"),Part->GetRelativeRotation().Pitch<-10.);
                    Drive.Advance(.11f);
                    TestTrue(TEXT("Knot cord swings back"),Part->GetRelativeRotation().Pitch>3.);
                    Drive.Advance(.075f);
                    TestTrue(TEXT("Knot settles before repeat"),!Drive.Active && Part->GetRelativeTransform().Equals(FTransform::Identity));
                }
            }
            Drive.Fire();
            Drive.Advance(.016f,0,false);
            TestTrue(TEXT("Reduced motion cancels the stroke"),Part->GetRelativeTransform().Equals(FTransform::Identity));
        }
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaWeaverMotorTest,"ModArena.Gear.WeaverMotor",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FArenaWeaverMotorTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<ARelayState>();
    auto* P=World->SpawnActor<ARelayRunner>();
    auto* Card=World->SpawnActor<AArenaPlayer>();
    if(!State || !P || !Card) return false;
    World->SetGameState(State);
    State->GameModeClass=ARelayMode::StaticClass();
    State->Playlist=TEXT("CTF");
    State->Ready=State->bFromLobby=true;
    State->bLobbyOpen=false;
    State->Winner=-1;
    State->Warmup=0;
    World->TimeSeconds=5.;
    Card->Team=0;
    Card->SetPlayerId(24);
    P->SetPlayerState(Card);
    State->AddPlayerState(Card);
    P->RelayRole=Relay::Weaver;
    P->RelayWeaponSlot=0;
    P->ResetKit();
    auto* Gear=P->FindComponentByClass<UArenaGear>();
    auto* Pool=State->FindComponentByClass<UArenaGearPool>();
    if(!Gear || !Pool) return false;
    auto* Root=NewObject<USceneComponent>(P);
    Root->RegisterComponent();
    auto* Shell=NewObject<UStaticMeshComponent>(P);
    Shell->SetupAttachment(Root);
    Shell->ComponentTags.Add(TEXT("ArenaCollector"));
    Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Shell->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Pickups/Armory/SM_Weaver158")));
    Shell->RegisterComponent();
    ArenaView::FMechanism Drive;
    if(!Drive.Mount(Root,Shell,false,true)) return false;
    Drive.Bind(Root,ArenaCatalog::EForm::Weaver);
    if(!TestTrue(TEXT("Held Weaver motor"),Drive.Weaver && Drive.Emitter.IsValid() &&
        Drive.Part.IsValid() && Drive.Tune.Pivot.Equals(FVector(0,0,-.59),.001))) return false;
    auto Sample=[&](float Dt,int32 Count,bool Animate=true){
        Drive.SpinDemand=Gear->WeaverDrive();
        Drive.Advance(Dt,0.,Animate);
        const auto Pose=Drive.Part->GetRelativeTransform();
        const auto Signal=Drive.Emitter->K2_GetVectorParameterValue(TEXT("Signal"));
        return Pose.TransformPosition(Drive.Tune.Pivot).Equals(Drive.Tune.Pivot,.001) &&
            Signal.Equals(FLinearColor(float(Count),0,0));
    };
    TestTrue(TEXT("Idle sector count"),Sample(0,0) && !Drive.Active);
    P->ServerHandling(true,false);
    for(int32 I=0;I<8;++I){
        World->TimeSeconds=5.+Relay::SpinSeconds*(I+.5)/8.;
        TestTrue(TEXT("No sector ahead of spin"),Sample(.06f,I) && !P->CanPredictShot(false));
    }
    World->TimeSeconds=5.5;
    TestTrue(TEXT("Full spin"),Sample(.05f,8) && P->CanPredictShot(false) && Drive.RotorSpeed==1.);
    const double Angle=Drive.RotorAngle;
    Drive.Fire(.075f);
    TestTrue(TEXT("A round cannot reset the moving wheel"),Sample(0.f,8) && Drive.RotorAngle==Angle);
    P->ServerHandling(false,false);
    TestTrue(TEXT("Input clears before the drum coasts to rest"),Sample(.1f,0) && Drive.RotorAngle!=Angle &&
        Drive.RotorSpeed>0. && Drive.RotorSpeed<1.);
    TestTrue(TEXT("Coast complete"),Sample(.3f,0) && !Drive.Active);
    if(!TestTrue(TEXT("Alternate bypasses spin"),P->SpendRound(true))) return false;
    Pool->PresentAction(P->GetActorLocation(),24,Relay::Weaver,true);
    TestTrue(TEXT("Accepted counter pulse"),Sample(.055f,8) && Drive.Active && P->SpinFraction()==0.f);
    TestTrue(TEXT("Comfort mode parks the rotor only"),Sample(.04f,8,false) &&
        Drive.Part->GetRelativeTransform().Equals(FTransform::Identity,.001));
    World->TimeSeconds+=.15;
    TestTrue(TEXT("Alternate pulse expired"),Sample(.01f,0) && !Drive.Active);
    P->RelayWeaponSlot=1;
    Pool->PresentAction(P->GetActorLocation(),24,Relay::Weaver,true);
    P->RelayWeaponSlot=0;
    TestTrue(TEXT("Stale shot after switch discarded"),Sample(.01f,0));
    P->ServerReloadKit();
    TestTrue(TEXT("Reload leaves no false indication"),P->ReloadEnd>0.f && Sample(.025f,0));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaUtilityDisplayTest,"ModArena.Gear.UtilityDisplay",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaUtilityDisplayTest::RunTest(const FString&)
{
    for(const int32 Kit:{SaltShop::Chime,SaltShop::Veil}){
        const FString Denied=Kit==SaltShop::Chime?SaltShop::NoPatient:SaltShop::RecallBlocked;
        const FString Other=Kit==SaltShop::Chime?SaltShop::RecallBlocked:SaltShop::NoPatient;
        TestTrue(TEXT("Refusal is temporary"),SaltShop::UtilityTile(Kit,false,Denied,1.)==FLinearColor::Blue &&
            SaltShop::UtilityTile(Kit,false,Denied,0.)==FLinearColor::Red);
        TestTrue(TEXT("Other kit and shop messages leave charge available"),
            SaltShop::UtilityTile(Kit,false,Other,1.)==FLinearColor::Red &&
            SaltShop::UtilityTile(Kit,false,TEXT("Shop closed"),1.)==FLinearColor::Red);
        TestTrue(TEXT("Confirmed spend wins over older rejection"),
            SaltShop::UtilityTile(Kit,true,Denied,1.)==FLinearColor::Green);
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaMinigunCycleTest,"ModArena.Gear.MinigunCycle",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaMinigunCycleTest::RunTest(const FString&)
{
    // An off-axis marker distinguishes a forward turn from the next
    // identical tube. Check the mounted transform, not just its clock.
    const FVector Tip(62.,0.,-1.), Marker=Tip+FVector(0.,3.587,0.);
    for(bool Alt:{false,true}) for(bool Fast:{false,true}){
        const float Period=CircuitPlay::Rule(CircuitPlay::Minigun,Alt).DelayMS*.001f*(Fast?.74f:1.f);
        const double Target=FMath::Min(520.,25./Period);
        for(int32 Hz:{20,24,30,60,144}){
            const float Dt=1.f/Hz;
            ArenaView::FMechanism Drive;
            Drive.Bind(nullptr,ArenaCatalog::EForm::Minigun);
            auto* Rotor=NewObject<UStaticMeshComponent>();
            Drive.Part=Rotor;
            float Wait=0.f;
            bool Forward=true;
            double Total=0.;
            for(int32 I=0;I<2*Hz;++I){
                auto Before=Rotor->GetRelativeTransform();
                Wait-=Dt;
                if(Wait<=0.f){
                    Wait=ArenaCadence::Restart(Period,Wait,Dt,I!=0);
                    Drive.Fire(Period,true,Alt);
                    Drive.Advance(0.f);
                    Forward&=Before.Equals(Rotor->GetRelativeTransform(),.001);
                }
                Drive.Advance(Dt);
                auto After=Rotor->GetRelativeTransform();
                const FVector A=Before.TransformPosition(Marker)-Tip;
                const FVector B=After.TransformPosition(Marker)-Tip;
                const double Delta=FMath::RadiansToDegrees(FMath::Atan2(
                    FVector::CrossProduct(A,B).X,FVector::DotProduct(A,B)));
                Forward&=Delta>0. && Delta<30. && After.TransformPosition(Tip).Equals(Tip,.001);
                Total+=Delta;
            }
            // Triangle under the startup ramp, followed by constant velocity.
            const double Reference=Target*(2.-.5*Target/2850.);
            TestTrue(*FString::Printf(TEXT("Minigun forward, %d Hz alt=%d Haste=%d"),Hz,int32(Alt),int32(Fast)),
                Forward && FMath::IsNearlyEqual(Total,Reference,.01));
            auto Coast=Drive.Drum;
            const double Halt=FMath::Fmod(Total+Target*(Coast.Hold+Target/3200.),360.);
            for(int32 I=0;I<Hz;++I) Coast.Step(Dt);
            TestTrue(TEXT("Release conserves phase until stopped"),Coast.Speed==0. &&
                FMath::IsNearlyEqual(Coast.Angle,Halt,.01));
            Drive.Advance(float(Drive.Drum.Hold+.05));
            TestTrue(TEXT("Coast decelerates without snapping"),Drive.Drum.Speed>0. && Drive.Drum.Speed<Target);
            const auto Pose=Rotor->GetRelativeTransform();
            Drive.Fire(Period,true,Alt);
            Drive.Advance(0.f);
            TestTrue(TEXT("Interrupt preserves moving phase"),Pose.Equals(Rotor->GetRelativeTransform(),.001));
            Drive.Advance(.1f);
            TestTrue(TEXT("Retrigger reaches speed"),FMath::IsNearlyEqual(Drive.Drum.Speed,Target,.001));
            Drive.Advance(.05f,0.,false);
            TestTrue(TEXT("No residual spin in reduced motion"),!Drive.Active && Drive.Drum.Speed==0. &&
                Rotor->GetRelativeTransform().Equals(FTransform::Identity,.001));
        }
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFluxCycleTest,"ModArena.Gear.FluxCycle",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaFluxCycleTest::RunTest(const FString&)
{
    const FVector Hub(20.,0.,-3.84), Rim=Hub+FVector(8,0,0);
    for(int32 Hz:{20,24,30,60,144}){
        ArenaView::FMechanism Drive;
        Drive.Bind(nullptr,ArenaCatalog::EForm::Flux);
        auto* Wheel=NewObject<UStaticMeshComponent>();
        Drive.Part=Wheel;
        const float Dt=1.f/Hz;
        if(!TestTrue(TEXT("Flux wheel stroke and duration"),Drive.Tune.Axis==2 &&
            Drive.Tune.Stroke==120. && FMath::IsNearlyEqual(Drive.Tune.Period,.34))) return false;
        // Integrate the rendered rim direction. A 360-degree endpoint alone
        // cannot distinguish a full turn from no motion or a reversal.
        for(bool Heavy:{false,true,true,false}){
            Drive.Fire(0.f,true,Heavy);
            double Total=0.;
            bool Valid=true;
            for(int32 I=0;I<Hz;++I){
                const FVector Before=Wheel->GetRelativeTransform().TransformPosition(Rim)-Hub;
                Drive.Advance(Dt);
                const auto Pose=Wheel->GetRelativeTransform();
                const FVector After=Pose.TransformPosition(Rim)-Hub;
                const double Step=FMath::RadiansToDegrees(FMath::Atan2(
                    FVector::CrossProduct(Before,After).Y,FVector::DotProduct(Before,After)));
                Valid&=Step>=-.001 && Step<60. && Pose.TransformPosition(Hub).Equals(Hub,.001) &&
                    FMath::Abs(After.Y)<.001 && FMath::Abs(After.Size()-8.)<.001;
                Total+=Step;
                Drive.Advance(0.f);
                Valid&=Pose.Equals(Wheel->GetRelativeTransform(),.001);
            }
            TestTrue(*FString::Printf(TEXT("Flux forward stroke at %d Hz, heavy=%d"),Hz,int32(Heavy)),
                Valid && !Drive.Active && FMath::IsNearlyEqual(Total,Heavy?360.:120.,.01));
        }
        for(float Period:{.36f,.36f*.74f}){
            float Wait=0.f;
            bool Valid=true;
            for(int32 I=0;I<3*Hz;++I){
                const auto Before=Wheel->GetRelativeTransform();
                Wait-=Dt;
                if(Wait<=0.f){
                    Wait=ArenaCadence::Restart(Period,Wait,Dt,I!=0);
                    Drive.Fire(Period);
                    Drive.Advance(0.f);
                    Valid&=Before.Equals(Wheel->GetRelativeTransform(),.001);
                }
                Drive.Advance(Dt);
                const FVector A=Before.TransformPosition(Rim)-Hub;
                const FVector B=Wheel->GetRelativeTransform().TransformPosition(Rim)-Hub;
                Valid&=FVector::CrossProduct(A,B).Y>=-.001 && FVector::DotProduct(A,B)>32.;
            }
            TestTrue(TEXT("Stock and Haste repeats preserve direction"),Valid);
        }
        for(bool Heavy:{false,true}){
            Drive.Fire(0.f,true,Heavy);
            // Interrupt at a faster-than-stock cadence, including mixed inputs.
            for(int32 I=0;I<Hz/5;++I) Drive.Advance(Dt);
            const auto Before=Wheel->GetRelativeTransform();
            Drive.Fire(0.f,true,!Heavy);
            Drive.Advance(0.f);
            TestTrue(TEXT("Interrupt preserves the actual rim angle"),Before.Equals(Wheel->GetRelativeTransform(),.001));
            Drive.Advance(Dt);
            TestTrue(TEXT("New turn moves forward"),!Before.Equals(Wheel->GetRelativeTransform(),.001));
            Drive.Advance(Dt,0.,false);
            TestTrue(TEXT("Reduced motion stops the wheel"),!Drive.Active &&
                Wheel->GetRelativeTransform().Equals(FTransform::Identity,.001));
        }
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaForkTest,"ModArena.Gear.ForkCycle",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaForkTest::RunTest(const FString&)
{
    using FDrive=ArenaView::FMechanism;
    for(int32 Hz:{20,24,30,60,144}){
        for(int32 PeriodMs:{50,37}){
            FDrive Drive;
            Drive.Bind(nullptr,ArenaCatalog::EForm::Arc);
            TestEqual(TEXT("Arc uses the split fork"),Drive.Tune.Axis,5);
            auto* LeftPart=NewObject<UStaticMeshComponent>();
            auto* RightPart=NewObject<UStaticMeshComponent>();
            auto* Pointer=NewObject<UStaticMeshComponent>();
            Drive.Part=LeftPart;
            Drive.RightFork=RightPart;
            Drive.Dial=Pointer;
            int32 NextMs=0;
            for(int32 I=0;I<Hz;++I){
                const double Time=double(I)/Hz;
                if(I*1000>=NextMs*Hz){
                    if(!(Hz==20 && I==3)) Drive.Fire();
                    NextMs+=PeriodMs;
                }
                const float Load=Drive.Advance(1.f/Hz);
                if(Time>.12 && Load<.999f) AddError(TEXT("Held channel lost fork pressure"));
                const auto& A=LeftPart->GetRelativeTransform();
                const auto& B=RightPart->GetRelativeTransform();
                const auto& N=Pointer->GetRelativeTransform();
                const FVector Hub(25.,-3.55,-1.41),Tip(54.5,-3.55,-1.41),Pin(-6.1,0.,-1.62);
                const auto L=A.TransformPosition(Tip), R=B.TransformPosition(Tip);
                TestTrue(TEXT("Both vertical pivots and meter axle stay fixed"),
                    A.TransformPosition(Hub).Equals(Hub,.001) &&
                    B.TransformPosition(Hub).Equals(FVector(25.,3.55,-1.41),.001) &&
                    N.TransformPosition(Pin).Equals(Pin,.001));
                TestTrue(TEXT("Paired tips keep beam centered"),
                    ((L+R)*.5).Equals(FVector(54.5,0.,-1.41),.05) && L.Y<0. && R.Y>0.);
                if(Load>.999f) TestTrue(TEXT("Full spread and pointer sweep"),
                    FMath::Abs(R.Y-5.09391)<.001 && FMath::Abs(FMath::RadiansToDegrees(N.GetRotation().GetAngle())-64.)<.001);
            }
            for(int32 I=0;I<Hz/2;++I) Drive.Advance(1.f/Hz);
            TestTrue(TEXT("Release returns both forks and dial to rest"),!Drive.Active &&
                LeftPart->GetRelativeTransform().Equals(FTransform::Identity) &&
                RightPart->GetRelativeTransform().Equals(FDrive::ArcPose(FDrive::Right,0.)) &&
                Pointer->GetRelativeTransform().Equals(FTransform::Identity));
            Drive.Fire();
            Drive.Advance(.1f);
            Drive.Advance(.016f,0.,false);
            TestTrue(TEXT("Reduced effects cancel even during sustained fire"),!Drive.Active && Drive.ArcLoad==0.);
            Drive.Fire(.05f,false);
            Drive.Advance(1.f/Hz);
            TestTrue(TEXT("Reduced remote Arc keeps its meter without movement"),Drive.ArcSignal>.5f &&
                !Drive.Active && LeftPart->GetRelativeTransform().Equals(FTransform::Identity));
            Drive.Advance(.16f);
            TestEqual(TEXT("Remote meter returns to idle"),Drive.ArcSignal,0.f);
        }
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaPulseCycleTest,"ModArena.Gear.PulseCycle",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaPulseCycleTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Pulse cycle world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<AArenaRunner>();
    auto* Shooter=World->SpawnActor<AArenaRunner>(FVector(600,0,200),FRotator::ZeroRotator);
    auto* Local=World->SpawnActor<AArenaPlayer>();
    auto* Other=World->SpawnActor<AArenaPlayer>();
    auto* Pool=State?State->FindComponentByClass<UArenaGearPool>():nullptr;
    auto* Gear=Shooter?Shooter->FindComponentByClass<UArenaGear>():nullptr;
    if(!TestTrue(TEXT("Remote Pulse fixture"),Pool && PC && Viewer && Gear && Local && Other && State->Alloy)) return false;
    World->SetGameState(State);
    State->bFromLobby=State->Ready=true;
    State->Playlist=TEXT("DM");
    PC->Possess(Viewer);
    Local->SetPlayerId(1);
    Viewer->SetPlayerState(Local);
    Viewer->Volume=0.f;
    Viewer->bStableView=Viewer->bReduced=false;
    Viewer->EffectsPreset=1;
    Other->SetPlayerId(2);
    Shooter->SetPlayerState(Other);
    State->AddPlayerState(Other);
    Shooter->Health=100;
    Gear->UpdatePresentation(Shooter,State,.1f);
    auto& Drive=Gear->HeldAction;
    if(!TestTrue(TEXT("Held Pulse slide and meter"),Drive.Part.IsValid() && Drive.Emitter.IsValid() &&
        Drive.Tune.MatchCadence)) return false;
    auto Level=[&]{return Drive.Emitter->K2_GetVectorParameterValue(TEXT("Signal")).R;};
    auto Seated=[&]{return !Drive.Active && Drive.Part->GetRelativeTransform().Equals(FTransform::Identity) &&
        FMath::IsNearlyEqual(Level(),2.1f,.001f);};
    TestTrue(TEXT("Held meter idles immediately on bind"),Seated());
    // The cue identifies the committed slot even when the simulated proxy
    // has a different current selection. Check alternate and primary separately.
    State->Rules.IntervalsMS.SetNumZeroed(ArenaIntervals::Count);
    State->Rules.IntervalsMS[0]=80;
    State->Rules.IntervalsMS[1]=410;
    Shooter->HasteTime=10.f;
    for(bool Alt:{false,true}){
        Pool->PresentAction(Shooter->GetActorLocation(),2,0,Alt);
        TestTrue(TEXT("Observed Pulse interval includes Haste"),FMath::IsNearlyEqual(Gear->RemoteShotPeriod(),
            (Alt?.410f:.080f)*.74f,.00001f));
        Gear->UpdatePresentation(Shooter,State,1.f/24.f);
        TestTrue(TEXT("Observed peak"),FMath::IsNearlyEqual(Level(),6.f,.001f));
        Viewer->bStableView=true;
        const uint32 Seen=Gear->ShotSequence();
        Pool->PresentAction(Shooter->GetActorLocation(),2,0,Alt);
        TestTrue(TEXT("Stable view cancels the cycle"),Seated() && Seen==Gear->ShotSequence());
        Viewer->bStableView=false;
    }
    for(float Delay:{.100f,.074f,.670f,.0592f}){
        Drive.Fire(Delay);
        const float Reach=.30f*FMath::Min(Delay,.105f);
        Drive.Advance(Reach);
        TestTrue(TEXT("Pulse reaches 2.2 cm travel"),Drive.Part->GetRelativeLocation().Equals(FVector(-2.2,0,0),.001));
        Drive.Advance(Delay-Reach);
        TestTrue(TEXT("Pulse seats before retrigger"),Seated());
        for(bool Watched:{false,true}) for(int32 Hz:{24,30,60,144}){
            const float Dt=1.f/Hz;
            float Wait=0.f, Previous=0.f;
            int32 Shots=0;
            bool Valid=true;
            for(int32 Frame=0;Frame<3*Hz;++Frame){
                Wait-=Dt;
                const bool Fire=Wait<=0.f;
                if(Fire){
                    Wait=ArenaCadence::Restart(Delay,Wait,Dt,Frame!=0);
                    Drive.Fire(Watched?Delay:FMath::Min(Delay,Wait));
                    ++Shots;
                }
                const float Pulse=Drive.Advance(Dt);
                const double Travel=-Drive.Part->GetRelativeLocation().X;
                Valid&=Travel>=-.001 && Travel<=2.201 && FMath::IsNearlyEqual(Level(),2.1f+3.9f*Pulse,.001f);
                Valid&=Fire?(Pulse==1.f && Travel>.1):(Pulse<=Previous);
                Previous=Pulse;
            }
            Drive.Advance(Delay);
            TestTrue(*FString::Printf(TEXT("Pulse sustained at %d Hz / %.1f ms watched=%d"),Hz,1000.f*Delay,int32(Watched)),
                Valid && Shots>=4 && Seated());
        }
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmoryFilmTest,"ModArena.Gear.ArmoryFilm",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArmoryFilmTest::RunTest(const FString&)
{
    FString Dir,LightMode;
    const bool Lighting=FParse::Value(FCommandLine::Get(),TEXT("ArmoryLight="),LightMode);
    if(!FParse::Value(FCommandLine::Get(),TEXT("ArmoryFilm="),Dir) && !Lighting) return true;
    if(Lighting && (Dir.IsEmpty() || (LightMode!=TEXT("Sun") && LightMode!=TEXT("Shade")) ||
        !FParse::Param(FCommandLine::Get(),TEXT("ArmoryReferenceViews")) ||
        FParse::Param(FCommandLine::Get(),TEXT("RailgunReview")) ||
        FParse::Param(FCommandLine::Get(),TEXT("SpecialistReview")))){
        AddError(TEXT("ArmoryLight requires Sun or Shade, ArmoryFilm output and all ArmoryReferenceViews"));
        return false;
    }
    UWorld* World=nullptr;
    for(const auto& C:GEngine->GetWorldContexts())
        if(C.World() && C.World()->IsGameWorld() && C.World()->GetNetMode()==NM_Standalone) World=C.World();
    auto* PC=World?World->GetFirstPlayerController():nullptr;
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* S=World?World->GetGameState<AArenaState>():nullptr;
    if(!P || !S || !S->FreeRun || S->Layout!=(Lighting?TEXT("Spillway"):TEXT("PumpHouse")) ||
       !FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))){
        AddError(Lighting?TEXT("Expected offline Spillway practice"):TEXT("Expected offline Pump House practice"));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(ArenaArmory::FTake(*this,*P,Dir,LightMode));
    return true;
}
#endif
