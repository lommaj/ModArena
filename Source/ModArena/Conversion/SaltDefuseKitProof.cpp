#include "SaltRun.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "SaltShop.h"
#include "../ArenaTeamBots.h"
#include "../Saltworks.h"
#include "../UI/ArenaBuildLabel.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

// A real viewport is essential. The pouch is private to the local defender
// and deliberately absent from spectator and scene-capture cameras.
class FSaltDefuseKitSession final : public IAutomationLatentCommand
{
    using E=ESaltCorePhase;
    FAutomationTestBase& Test;
    TWeakObjectPtr<UWorld> Scene;
    TWeakObjectPtr<ASaltRunner> Carrier;
    int32 Wait=0,Beat=-1,Resolved=-1;
    bool PlantSeen=false;
    TOptional<FTransform> FirstPose;
    int32 LastProgress=0;

    bool Fail(const TCHAR* Why){
        Test.AddError(FString::Printf(TEXT("KIT_FILM beat=%d %s"),Beat,Why));
        return true;
    }
    static void Place(ASaltRunner* P,FVector Where){
        P->GetCharacterMovement()->StopMovementImmediately();
        P->GetCharacterMovement()->SetComponentTickEnabled(false);
        P->SetActorLocation(Where,false,nullptr,ETeleportType::TeleportPhysics);
        P->Grace=0;
    }
public:
    FSaltDefuseKitSession(FAutomationTestBase& T,UWorld* W):Test(T),Scene(W){}
    bool Update() override
    {
        auto* World=Scene.Get();
        auto* Mode=World?World->GetAuthGameMode<ASaltRunMode>():nullptr;
        auto* State=World?World->GetGameState<ASaltRunState>():nullptr;
        auto* PC=World?World->GetFirstPlayerController():nullptr;
        auto* P=PC?Cast<ASaltRunner>(PC->GetPawn()):nullptr;
        if(!Mode || !Mode->bDefusalRules || !State || State->Layout!="Saltworks" || !P ||
           !P->Scorecard() || !PC->GetHUD() || !FApp::CanEverRender() || GUsingNullRHI)
            return Fail(TEXT("expected rendered Saltworks defender"));
        if(FScreenshotRequest::IsScreenshotRequested()) return Fail(TEXT("pending capture"));
        const auto& Net=State->DefusalNet;
        const FVector Site=Saltworks::Site(0);
        const auto Key=[&](bool Down){
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
                P->Bindings.Key(EKeys::E),Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
            UE_LOG(LogTemp,Display,TEXT("KIT_FILM input=%s beat=%d"),Down?TEXT("down"):TEXT("up"),Beat);
        };
        UStaticMeshComponent* Bag=nullptr;
        for(auto* Part:TInlineComponentArray<UStaticMeshComponent*>(P)){
            if(!Part->GetStaticMesh() || Part->GetStaticMesh()->GetName()!=TEXT("SM_Salt_DefuseKit")) continue;
            if(Bag) return Fail(TEXT("duplicate kit"));
            Bag=Part;
        }
        if(Beat<0){
            if(++Wait>600) return Fail(TEXT("lobby or plant timeout"));
            if(State->Warmup>0 || !State->Ready || State->Flow.Phase.IsNone()) return false;
            if(Bag) return Fail(TEXT("early pouch"));
            if(!Carrier.IsValid()){
                if(State->Flow.Phase!="Lobby" || State->bLobbyOpen || Mode->Players.Num()!=1)
                    return Fail(TEXT("expected one player in lobby"));
                P->Scorecard()->Team=1-State->Attacking;
                auto* Bot=World->SpawnActor<AArenaTeamController>();
                if(!Bot || !Bot->Prepare(13001,State->Attacking,TEXT("Planter"))) return Fail(TEXT("attacker seat"));
                FActorSpawnParameters Params;
                Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                auto* Attacker=World->SpawnActor<ASaltRunner>(Saltworks::Start(State->Attacking,1),FRotator::ZeroRotator,Params);
                if(!Attacker) return Fail(TEXT("attacker pawn"));
                Bot->Possess(Attacker);
                Attacker->Slot=1;
                Carrier=Attacker;
                Mode->Players.Add(Attacker);
                Mode->RosterChanged();
                if(State->Flow.Phase!="Buy" || !P->CanBuyNow(*State) || P->bHasDefuseKit ||
                   P->Credits!=SaltShop::StartingCash) return Fail(TEXT("defender buy window"));
                P->BuyDefuseKit();
                if(!P->bHasDefuseKit || P->Credits!=SaltShop::StartingCash-SaltShop::DefuseKitCost)
                    return Fail(TEXT("purchase"));
                Mode->AdvanceLifecycle(State->Flow.Deadline);
                if(State->Flow.Phase!="Live" || !Attacker->Scorecard() || !Net.bEnabled ||
                   Net.CarrierId!=Attacker->Scorecard()->GetPlayerId() || !P->bPlayedRound)
                    return Fail(TEXT("assignment"));
                P->DismissBuyMenu(*PC);
                P->bMenu=false;
                PC->GetHUD()->bShowHUD=true;
                PC->SetViewTarget(P);
                Place(Attacker,Site+FVector(0,0,92));
                Place(P,Site+FVector(-100,0,92));
                PC->SetControlRotation((Site+FVector(0,-6,3)-P->GetPawnViewLocation()).Rotation());
                UE_LOG(LogTemp,Display,TEXT("KIT_FILM build=%s owner=%d credits=%d"),
                    *ArenaBuildLabel::Full(),P->Scorecard()->GetPlayerId(),P->Credits);
                return false;
            }
            // A bot in the site plants through the normal authority tick.
            if(Net.Phase==uint8(E::Planting) && Net.ProgressPct>25) PlantSeen=true;
            if(Net.Phase!=uint8(E::Planted)) return false;
            if(!PlantSeen || Net.PlantedSite!=0 || FVector::Dist2D(Net.CoreLocation,Site)>2.)
                return Fail(TEXT("plant"));
            Place(Carrier.Get(),Saltworks::Start(State->Attacking,1));
            Beat=0;
            return false;
        }
        if(!Carrier.IsValid() || Carrier->Health<=0 || P->Health<=0 || PC->GetViewTarget()!=P ||
           !PC->GetHUD()->bShowHUD || P->bMenu || P->bBuyMenuOpen || !P->bHasDefuseKit ||
           P->Scorecard()->Team==State->Attacking) return Fail(TEXT("defender camera or roster"));
        // Settle for half a second before the first numbered exposure.
        const int32 T=Beat-30;
        if(T==24 || T==96) Key(true);
        if(T==72 || T==404) Key(false);
        const bool Holding=Net.Phase==uint8(E::Defusing);
        const bool Done=Net.Phase==uint8(E::Defused);
        if(!Done && (State->Flow.Phase!="Live" || (!Holding && Net.Phase!=uint8(E::Planted))))
            return Fail(TEXT("unexpected round state"));
        if((T<24 || (T>=78 && T<96)) && (Bag || Holding || Net.ProgressPct!=0 || Net.DefuserId!=INDEX_NONE))
            return Fail(TEXT("idle or interrupted hold"));
        if((T>=30 && T<72) || (T>=102 && T<394)){
            if(!Holding || Net.DefuserId!=P->Scorecard()->GetPlayerId() || !P->bHoldingInteract ||
               Net.ProgressPct<LastProgress || !Bag || !Bag->IsRegistered() || !Bag->IsVisible() ||
               !Bag->bOnlyOwnerSee || Bag->IsCollisionEnabled() || !Bag->GetMaterial(0) ||
               Bag->GetMaterial(0)->GetName()!=TEXT("MI_Salt_DefuseKit"))
                return Fail(TEXT("missing private PBR kit or active input"));
            LastProgress=Net.ProgressPct;
            if(!FirstPose.IsSet()) FirstPose=Bag->GetComponentTransform();
            if(!FirstPose.GetValue().Equals(Bag->GetComponentTransform(),.01))
                return Fail(TEXT("pouch moved between holds"));
            if(T==60 || T==132 || T==246 || T==384){
                const int32 Elapsed=T-(T<72?24:96);
                if(FMath::Abs(Net.ProgressPct-Elapsed/3)>3) return Fail(TEXT("five-second kit cadence"));
                FVector2D Screen;
                const FVector Center=Bag->GetComponentTransform().TransformPosition(Bag->GetStaticMesh()->GetBoundingBox().GetCenter());
                if(!PC->ProjectWorldLocationToScreen(Center,Screen) || Screen.X<80 || Screen.X>740 ||
                   Screen.Y<110 || Screen.Y>560 || !Bag->WasRecentlyRendered(.12f))
                    return Fail(TEXT("kit outside playable camera"));
                UE_LOG(LogTemp,Display,TEXT("KIT_FILM pouch=%d x=%.1f y=%.1f progress=%d"),
                    T/2,Screen.X,Screen.Y,Net.ProgressPct);
            }
        }
        if(T==84) LastProgress=0;
        if(Done && Resolved<0){
            if(T<395 || T>402 || Net.Outcome!=uint8(ESaltDefusalOutcome::DefendersDefused) ||
               Net.DefuserId!=P->Scorecard()->GetPlayerId() ||
               P->Credits!=SaltShop::StartingCash-SaltShop::DefuseKitCost+SaltShop::DefuseBonus+SaltShop::ObjectiveWinBonus)
                return Fail(TEXT("defuse time, credit or reward"));
            Resolved=T;
        }
        if(T>=405 && (!Done || Bag || P->bHoldingInteract)) return Fail(TEXT("cleanup"));
        if(T>=0 && T<432 && T%2==0){
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
                FPaths::ProjectSavedDir()/FString::Printf(TEXT("Kit%04d.png"),T/2)),false,false);
        }
        if(T==432){
            UE_LOG(LogTemp,Display,TEXT("KIT_FILM PASS interrupted=1 resolved=%d credits=%d cleanup=1 frames=216"),Resolved,P->Credits);
            return true;
        }
        ++Beat;
        return false;
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltDefuseKitFilmTest,"ModArena.QA.StrikeDefuseKit",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSaltDefuseKitFilmTest::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("StrikeDefuseKit"))){
        AddInfo(TEXT("Requires Tools/TestSaltDefuseKit.ps1"));
        return true;
    }
    for(const auto& C:GEngine->GetWorldContexts()){
        if(C.WorldType==EWorldType::Game && C.World() && C.World()->GetNetMode()==NM_Standalone){
            ADD_LATENT_AUTOMATION_COMMAND(FSaltDefuseKitSession(*this,C.World()));
            return true;
        }
    }
    AddError(TEXT("Requires standalone Saltworks"));
    return false;
}
#endif
