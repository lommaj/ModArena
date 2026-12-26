#if !UE_BUILD_SHIPPING
#include "SaltRun.h"
#include "SaltGrenades.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"

// Use the normal authority throw and replication paths before the economy proof.
// Each participant is both thrower and observer. Keep this out of shipping ticks.
bool ASaltRunMode::RunThrowProof()
{
    auto Fail=[](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("SESSION grenade proof failed %s"),Why);
        FPlatformMisc::RequestExit(false);
        return false;
    };
    // A separate pair of rounds fits the normal proof timeout and buys
    // both items from the pistol-round balance. Reverse roles on round two.
    if(FParse::Param(FCommandLine::Get(),TEXT("SaltMolotovProof"))){
        const int32 Lane=-ProofPhase/6,Step=-ProofPhase%6;
        if(Players.Num()!=2 || Lane>1) return Fail(TEXT("fire roster"));
        auto* P=CastChecked<ASaltRunner>(Players[Lane].Get());
        auto* Target=CastChecked<ASaltRunner>(Players[1-Lane].Get());
        if(!P->GetController() || !P->Scorecard() || !Target->Scorecard() ||
           P->Scorecard()->Team==Target->Scorecard()->Team) return Fail(TEXT("fire participants"));
        const int32 ThrowerId=P->Scorecard()->GetPlayerId();
        if(Step==0){
            if(Board()->Flow.Phase!="Buy" || !P->CanBuyNow(*Board()) ||
               P->Credits!=800 || P->GrenadeMask || Target->Health!=100) return Fail(TEXT("fire buy"));
            P->BuyMolotov();
            if(P->Credits!=400 || P->GrenadeMask!=8) return Fail(TEXT("fire purchase"));
            P->BuyGrenade(1);
            if(P->Credits!=100 || P->GrenadeMask!=10) return Fail(TEXT("fire smoke purchase"));
            P->SelectedGrenade=P->AvailableGrenade();
            if(P->SelectedGrenade!=1 || P->AvailableGrenade(true)!=3) return Fail(TEXT("fire cycle"));
            AdvanceLifecycle(Board()->Flow.Deadline);
            UE_LOG(LogTemp,Display,TEXT("SALT fire buy lane=%d player=%d credits=%d mask=%d cycle=1,3"),
                Lane,ThrowerId,P->Credits,int32(P->GrenadeMask));
            ProofStart=ProofTime;
            --ProofPhase;
            return false;
        }
        if(Board()->Flow.Phase!="Live" || Target->Health<=0 || P->Health<=0) return Fail(TEXT("fire live"));
        const float Age=ProofTime-ProofStart;
        constexpr float At[]={0.f,1.5f,2.45f,4.55f,5.65f,10.5f};
        if(Age<At[Step]) return false;
        if(Step<=2){
            const FVector From=Lane?FVector(3800,-610,92):FVector(-3800,430,92);
            if(Step==1){
                P->SetActorLocation(From,false,nullptr,ETeleportType::TeleportPhysics);
                Target->SetActorLocation(From+FVector(Lane?-145.:145.,0,0),false,nullptr,ETeleportType::TeleportPhysics);
                P->SelectedGrenade=P->AvailableGrenade(true);
            }else if(Target->Health>=100 || (100-Target->Health)%12!=0){
                return Fail(TEXT("no periodic fire damage"));
            }
            const uint8 Kind=P->AvailableGrenade();
            if(Kind!=(Step==1?3:1)) return Fail(TEXT("fire selection"));
            const FRotator Previous=P->GetControlRotation();
            P->GetController()->SetControlRotation(FRotator(-90.,90.,0.));
            P->ServerThrowGrenade(Kind,Board()->Flow.Serial);
            P->ServerThrowGrenade(Kind,Board()->Flow.Serial);
            P->GetController()->SetControlRotation(Previous);
            if(P->GrenadeMask!=(Step==1?2:0)) return Fail(TEXT("fire consumption"));
            UE_LOG(LogTemp,Display,TEXT("SALT fire lane=%d player=%d kind=%d mask=%d hp=%d"),
                Lane,ThrowerId,int32(Kind),int32(P->GrenadeMask),int32(Target->Health));
        }else{
            int32 Remaining=0;
            for(TActorIterator<ASaltGrenade> It(GetWorld());It;++It) ++Remaining;
            if(Remaining!=(Step==5?0:1)) return Fail(TEXT("fire retirement"));
            UE_LOG(LogTemp,Display,TEXT("SALT fire lane=%d step=%d remaining=%d hp=%d"),
                Lane,Step,Remaining,int32(Target->Health));
            if(Step==5){
                if(!SignalPhase("RosterLost") || !SignalPhase("StartGame")) return Fail(TEXT("fire reset"));
                if(Lane==1){ProofPhase=0;return true;}
            }
        }
        --ProofPhase;
        return false;
    }
    // Every lane starts a fresh pistol round. Spend the actual starting
    // balance on HE, flash and smoke before closing the buy window.
    auto BeginLane=[this,&Fail](){
        if(Board()->Flow.Phase!="Buy" || Players.Num()!=2) return Fail(TEXT("lane buy phase"));
        for(const auto& Player:Players){
            auto* P=Cast<ASaltRunner>(Player.Get());
            if(!P || P->GrenadeMask || P->Credits!=800 || !P->CanBuyNow(*Board()))
                return Fail(TEXT("lane starting equipment"));
            P->BuyGrenade(0);
            P->BuyGrenade(2);
            P->BuyGrenade(1);
            if(P->GrenadeMask!=7 || P->Credits!=0) return Fail(TEXT("lane grenade purchases"));
        }
        AdvanceLifecycle(Board()->Flow.Deadline);
        if(Board()->Flow.Phase!="Live") return Fail(TEXT("live"));
        ProofStart=ProofTime;
        --ProofPhase;
        return true;
    };
    if(ProofPhase==0){
        if(!BeginLane()) return false;
    }
    constexpr uint8 Kinds[]={0,0,2,2,1,1};
    const int32 Attempt=-ProofPhase-1;
    const int32 Lane=Attempt/7,Index=Attempt%7;
    if(Index<UE_ARRAY_COUNT(Kinds)){
        if(ProofTime-ProofStart<1.5f+Index*1.65f) return false;
        auto* P=CastChecked<ASaltRunner>(Players[Index%2].Get());
        auto* Other=CastChecked<ASaltRunner>(Players[1-Index%2].Get());
        if(!P->GetController() || !P->Scorecard()) return Fail(TEXT("missing controller"));
        // The open and bouncing lanes run along the unloading sheds. For
        // cover, place the observer just across the solid shed wall.
        const bool West=Index%2==0;
        const double X=Lane==2?(West?-3450.:3360.):(West?-3800.:3800.);
        const double Y=West?430.:-610.;
        const FVector From(X,Y,92.);
        const FVector To=Lane==2?FVector(West?-3090.:3000.,Y,92.):From+FVector(180,0,0);
        P->SetActorLocation(From,false,nullptr,ETeleportType::TeleportPhysics);
        Other->SetActorLocation(To,false,nullptr,ETeleportType::TeleportPhysics);
        const FRotator Previous=P->GetControlRotation();
        P->GetController()->SetControlRotation(FRotator(Lane==1?-55.:-90.,90.,0.));
        const uint8 Before=P->GrenadeMask,Kind=Kinds[Index];
        if(!(Before & (1<<Kind))) return Fail(TEXT("missing inventory"));
        P->ServerThrowGrenade(Kind,Board()->Flow.Serial);
        P->ServerThrowGrenade(Kind,Board()->Flow.Serial);
        P->GetController()->SetControlRotation(Previous);
        if(P->GrenadeMask!=(Before & ~(1<<Kind))) return Fail(TEXT("consumption"));
        UE_LOG(LogTemp,Display,TEXT("SALT inventory lane=%d player=%d before=%d after=%d"),
            Lane,P->Scorecard()->GetPlayerId(),int32(Before),int32(P->GrenadeMask));
        --ProofPhase;
        return false;
    }
    if(ProofTime-ProofStart<17.8f) return false;
    if(TActorIterator<ASaltGrenade> It(GetWorld()); It) return Fail(TEXT("stale grenade"));
    if(!SignalPhase("RosterLost") || !SignalPhase("StartGame")) return Fail(TEXT("round reset"));
    if(Lane<2){
        BeginLane();
        return false;
    }
    ProofPhase=0;
    return true;
}
#endif

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "../ArenaInstance.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltGrenadeAuthorityTest,"ModArena.Salt.GrenadeAuthority",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FSaltGrenadeAuthorityTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(World);
    ON_SCOPE_EXIT {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    Context.OwningGameInstance=NewObject<UArenaInstance>(GEngine);
    World->SetGameInstance(Context.OwningGameInstance);
    FURL URL;
    URL.AddOption(TEXT("game=/Script/ModArena.SaltRunMode"));
    if(!TestTrue(TEXT("Salt authority"),World->SetGameMode(URL))) return false;
    World->InitializeActorsForPlay(URL);
    auto* Mode=World->GetAuthGameMode<ASaltRunMode>();
    auto* Board=World->GetGameState<ASaltRunState>();
    if(!TestTrue(TEXT("Salt match"),Mode && Board)) return false;
    Mode->Match=Board;
    Mode->ConfigureMatch();
    Board->bFromLobby=true;
    Board->bLobbyOpen=false;
    Board->Flow.Phase=TEXT("Buy");
    Board->Flow.Serial=12;
    ASaltRunner* Team[4]={};
    for(int32 I=0;I<4;++I)
    {
        auto* Player=World->SpawnActor<ASaltRunner>(FVector(0,I*400,2000),FRotator::ZeroRotator);
        auto* Card=World->SpawnActor<AArenaPlayer>();
        if(!TestTrue(TEXT("Arena participants"),Player && Card)) return false;
        Player->SetPlayerState(Card);
        Card->Team=I<2 ? 0 : 1;
        Card->SetPlayerId(500+I);
        Player->bPlayedRound=true;
        Player->Health=100;
        Player->Grace=0;
        Mode->Players.Add(Player);
        Team[I]=Player;
    }
    auto* Shooter=Team[0];
    TestEqual(TEXT("Fresh spawn starts with 0 grenades"),int32(Shooter->GrenadeMask),0);
    Shooter->ServerThrowGrenade(0,12);
    TestEqual(TEXT("Empty grenade throw rejected during buy"),int32(Shooter->GrenadeMask),0);
    Board->Flow.Phase=TEXT("Live");
    ++Board->Flow.Serial;
    Shooter->ServerThrowGrenade(0,13);
    TestEqual(TEXT("Empty grenade throw rejected while live"),int32(Shooter->GrenadeMask),0);
    // Grant full utility pack (HE, Smoke, Flash) to exercise buy-lock, stale-serial, reload-lock, and consumption.
    Board->Flow.Phase=TEXT("Buy");
    Shooter->GrenadeMask=7;
    Shooter->ServerThrowGrenade(0,13);
    TestEqual(TEXT("No throw during buy"),int32(Shooter->GrenadeMask),7);
    Board->Flow.Phase=TEXT("Live");
    ++Board->Flow.Serial;
    Shooter->ServerThrowGrenade(0,13);
    Shooter->ServerThrowGrenade(255,14);
    TestEqual(TEXT("Stale and invalid throws rejected"),int32(Shooter->GrenadeMask),7);
    Shooter->Ammo.ReloadEnd=2.;
    Shooter->ServerThrowGrenade(0,14);
    TestEqual(TEXT("Reload blocks throw"),int32(Shooter->GrenadeMask),7);
    Shooter->Ammo.Cancel();
    Shooter->ServerThrowGrenade(0,14);
    Shooter->ServerThrowGrenade(1,14);
    TestEqual(TEXT("One HE and lockout"),int32(Shooter->GrenadeMask),6);
    World->TimeSeconds+=.6;
    Shooter->ServerThrowGrenade(0,14);
    ASaltGrenade* Projectile=nullptr;
    int32 Active=0;
    for(TActorIterator<ASaltGrenade> It(World);It;++It){Projectile=*It;++Active;}
    if(!TestEqual(TEXT("No HE replay"),Active,1)) return false;
    Projectile->Tick(1.44f);
    const FVector Near=Projectile->GetActorLocation();
    Team[1]->SetActorLocation(Near+FVector(-125,0,0));
    Team[2]->SetActorLocation(Near+FVector(0,125,0));
    Team[3]->SetActorLocation(Near-FVector(0,125,0));
    Team[2]->Armor=25;
    Board->Panel(Near-FVector(0,75,0),FVector(220,10,220),FLinearColor::Gray,0,true);
    Projectile->Tick(.03f);
    TestEqual(TEXT("Friendly protected"),Team[1]->Health,100);
    TestTrue(TEXT("Visible opponent loses armor then health"),Team[2]->Health<100 && Team[2]->Armor==0);
    TestEqual(TEXT("Solid wall protects opponent"),Team[3]->Health,100);
    const auto& Hit=Team[2]->Wounds;
    const FVector Away=(Team[2]->GetActorLocation()-Projectile->GetActorLocation()).GetSafeNormal();
    TestTrue(TEXT("One outward HE reaction on the exposed opponent"),
        Hit.Serial==1 && Hit.Energy==3 && FVector::DotProduct(Hit.Direction,Away)>.99);
    TestTrue(TEXT("Protected or occluded players receive no HE reaction"),
        !Team[0]->Wounds.Serial && !Team[1]->Wounds.Serial && !Team[3]->Wounds.Serial);
    const int32 Remaining=Team[2]->Health;
    Projectile->Tick(.2f);
    TestEqual(TEXT("Payload once"),Team[2]->Health,Remaining);

    // Keep the flash well away from the first blast and its test wall.
    Shooter->SetActorLocation(FVector(0,0,5000));
    Shooter->ServerThrowGrenade(2,14);
    ASaltGrenade* Flash=nullptr;
    for(TActorIterator<ASaltGrenade> It(World);It;++It) if(*It!=Projectile) Flash=*It;
    if(!TestNotNull(TEXT("Flash launched"),Flash)) return false;
    Flash->Tick(1.14f);
    const FVector Site=Flash->GetActorLocation();
    Team[2]->SetActorLocation(Site+FVector(0,200,0));
    Team[2]->SetActorRotation(FRotator(0,-90,0));
    Team[3]->SetActorLocation(Site-FVector(0,200,0));
    Board->Panel(Site-FVector(0,100,0),FVector(220,10,240),FLinearColor::Gray,0,true);
    TestFalse(TEXT("No early flash"),Team[2]->FlashBlinded());
    Flash->Tick(.03f);
    TestTrue(TEXT("An exposed opponent sees the flash"),Team[2]->FlashBlinded());
    TestFalse(TEXT("Solid wall blocks flash"),Team[3]->FlashBlinded());
    TestEqual(TEXT("Flash deals no health damage"),Team[2]->Health,Remaining);
    World->TimeSeconds+=2.;
    TestFalse(TEXT("Blindness clears"),Team[2]->FlashBlinded());
    Shooter->ServerThrowGrenade(1,14);
    ASaltGrenade* Cloud=nullptr;
    for(TActorIterator<ASaltGrenade> It(World);It;++It) if(*It!=Projectile && *It!=Flash) Cloud=*It;
    if(!TestNotNull(TEXT("Smoke launched"),Cloud)) return false;
    Cloud->Tick(1.46f);
    World->TimeSeconds+=1.;
    Cloud->SetActorLocation(Site+FVector(0,100,-55));
    Shooter->GrenadeMask=4;
    Shooter->ServerThrowGrenade(2,14);
    ASaltGrenade* SecondFlash=nullptr;
    for(TActorIterator<ASaltGrenade> It(World);It;++It)
        if(*It!=Projectile && *It!=Flash && *It!=Cloud) SecondFlash=*It;
    if(!TestNotNull(TEXT("Flash behind smoke launched"),SecondFlash)) return false;
    SecondFlash->Tick(1.17f);
    TestTrue(TEXT("Flash landed in the same lane"),SecondFlash->GetActorLocation().Equals(Site,40.));
    TestFalse(TEXT("Smoke shields the exposed player"),Team[2]->FlashBlinded());
    TestTrue(TEXT("No repeat HE, flash or smoke damage reactions"),Hit.Serial==1 && !Team[3]->Wounds.Serial);
    return true;
}

// Rendered standalone Saltworks. Stage the carrier and the defender, then
// observe the normal death-drop, pickup, planting, throw and payload paths.
#include "../ArenaTeamBots.h"
#include "../Saltworks.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

class FSaltEquipmentSession final : public IAutomationLatentCommand
{
    using E=ESaltCorePhase;
    FAutomationTestBase& Test;
    TWeakObjectPtr<UWorld> Scene;
    TWeakObjectPtr<ASaltRunner> Guard;
    TWeakObjectPtr<ACameraActor> Camera;
    TWeakObjectPtr<ASaltGrenade> Throw;
    FVector First=FVector::ZeroVector,Burst=FVector::ZeroVector;
    FQuat Spin=FQuat::Identity;
    int32 Frame=-1,Wait=0,Armed=0,BurstFrame=-1;
    const bool Reduced=FParse::Param(FCommandLine::Get(),TEXT("StrikeEquipmentReduced"));
    const bool Film=FParse::Param(FCommandLine::Get(),TEXT("StrikeEquipmentFilm"));
    bool Fail(const TCHAR* Why){
        Test.AddError(FString::Printf(TEXT("Strike equipment frame=%d %s"),Frame,Why));
        return true;
    }
public:
    FSaltEquipmentSession(FAutomationTestBase& T,UWorld* W):Test(T),Scene(W){}
    bool Update() override
    {
        auto* World=Scene.Get();
        auto* Mode=World?World->GetAuthGameMode<ASaltRunMode>():nullptr;
        auto* State=World?World->GetGameState<ASaltRunState>():nullptr;
        auto* PC=World?World->GetFirstPlayerController():nullptr;
        auto* P=PC?Cast<ASaltRunner>(PC->GetPawn()):nullptr;
        if(!Mode || !State || !P || !PC->GetHUD() || !P->Scorecard() || GUsingNullRHI ||
           !FApp::CanEverRender() || !Mode->bDefusalRules || State->Layout!="Saltworks")
            return Fail(TEXT("expected rendered Saltworks defusal"));
        if(FScreenshotRequest::IsScreenshotRequested()) return Fail(TEXT("pending image"));
        const FVector Deck=Saltworks::Site(0)+FVector(0,0,105);
        const FVector Lane(905,-2350,92);
        auto Move=[](ASaltRunner* Who,FVector Where){
            Who->GetCharacterMovement()->StopMovementImmediately();
            Who->GetCharacterMovement()->SetComponentTickEnabled(false);
            Who->SetActorLocation(Where,false,nullptr,ETeleportType::TeleportPhysics);
            Who->Grace=0;
        };
        // ASaltRunner::Tick restores the owner's camera every frame.
        // Park only that pawn during the exterior stills. The mode, camera,
        // target, objective and projectile ticks continue independently.
        auto Aim=[&](FVector Eye,FVector At,float Lens){
            P->SetActorTickEnabled(false);
            Camera->GetCameraComponent()->SetFieldOfView(Lens);
            Camera->SetActorLocationAndRotation(Eye,(At-Eye).Rotation());
            PC->SetViewTarget(Camera.Get());
        };
        auto Key=[&](FKey K,bool Down){
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),P->Bindings.Key(K),
                Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        auto FilmFrame=[&](){
            return Film && Frame%2==0 && ((Frame>=244 && Frame<=300) ||
                (Frame>=330 && Frame<=464) || (Frame>=490 && Frame<=640) ||
                (Frame>=870 && Frame<=944));
        };
        auto Shot=[&](const TCHAR* Label){
            UE_LOG(LogTemp,Display,TEXT("STRIKE_EQUIP capture=%s frame=%d"),Label,Frame);
            if(FilmFrame()) return; // Use this exact film frame for the named check.
            FScreenshotRequest::RequestScreenshot(
                FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("%s.png"),Label)),false,false);
        };
        auto Art=[](AActor* Actor,const TCHAR* Name){
            UStaticMeshComponent* Found=nullptr;
            for(auto* Part:TInlineComponentArray<UStaticMeshComponent*>(Actor)){
                if(!Part->GetStaticMesh() || Part->GetStaticMesh()->GetOutermost()->GetName()!=Name) continue;
                if(Found) return static_cast<UStaticMeshComponent*>(nullptr);
                Found=Part;
            }
            return Found;
        };
        if(Frame<0){
            if(++Wait>360) return Fail(TEXT("Lobby timeout"));
            if(State->Warmup>0 || !State->Ready || State->Flow.Phase.IsNone()) return false;
            // With -NoTeamBots the real lifecycle waits in Lobby until both
            // sides are occupied. Do not wait for a purchase window yet.
            if(State->Flow.Phase!="Lobby" || !State->bFromLobby || State->bLobbyOpen ||
               Mode->Players.Num()!=1 || State->Attacking!=P->Scorecard()->Team ||
               P->Credits!=800 || P->GrenadeMask) return Fail(TEXT("fresh single attacker"));
            auto Spawn=[&](int32 Id,int32 Side,int32 Seat){
                auto* C=World->SpawnActor<AArenaTeamController>();
                if(!C || !C->Prepare(Id,Side,TEXT("Equipment"))) return static_cast<ASaltRunner*>(nullptr);
                FActorSpawnParameters Params;
                Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                auto* Pawn=World->SpawnActor<ASaltRunner>(Saltworks::Start(Side,Seat/2),FRotator::ZeroRotator,Params);
                if(Pawn){
                    C->Possess(Pawn);
                    Pawn->Slot=Seat;
                }
                return Pawn;
            };
            auto* Carrier=Spawn(13001,State->Attacking,2);
            Guard=Spawn(13002,1-State->Attacking,1);
            if(!Carrier || !Carrier->Scorecard() || !Guard.IsValid() || !Guard->Scorecard())
                return Fail(TEXT("participants"));
            Mode->Players.Insert(Carrier,0);
            Mode->Players.Add(Guard.Get());
            Mode->RosterChanged();
            if(State->Flow.Phase!="Buy" || Mode->Players.Num()!=3 ||
               State->Attacking!=P->Scorecard()->Team || P->Credits!=800 || P->GrenadeMask ||
               !P->CanBuyNow(*State)) return Fail(TEXT("three-seat Buy window"));
            P->BuyGrenade(2);
            P->BuyGrenade(1);
            if(P->Credits!=300 || P->GrenadeMask!=6) return Fail(TEXT("flash and smoke purchase"));
            Mode->AdvanceLifecycle(State->Flow.Deadline);
            if(State->Flow.Phase!="Live" || State->DefusalNet.CarrierId!=Carrier->Scorecard()->GetPlayerId() ||
               !P->bPlayedRound || !Guard->bPlayedRound) return Fail(TEXT("carrier assignment"));
            P->DismissBuyMenu(*PC);
            P->bReduced=P->bStableView=P->bMenu=false;
            P->EffectsPreset=1;
            PC->GetHUD()->bShowHUD=false;
            PC->bAutoManageActiveCameraTarget=false;
            Camera=World->SpawnActor<ACameraActor>();
            if(!Camera.IsValid()) return Fail(TEXT("observer"));
            auto* Lens=Camera->GetCameraComponent();
            Lens->bConstrainAspectRatio=false;
            Lens->PostProcessSettings.bOverride_MotionBlurAmount=true;
            Lens->PostProcessSettings.MotionBlurAmount=0;
            Aim(Deck+FVector(-40,-35,40),Deck+FVector(0,0,5),45.f);
            State->Panel(Deck-FVector(0,0,8),{176,176,16},FLinearColor(.23f,.31f,.35f),0,true);
            Move(P,Deck+FVector(-265,0,-13));
            Move(Guard.Get(),{1350,-1980,92});
            // Let the defender actually settle onto the lane. A frozen
            // character movement tick can retain the spawn's airborne pose.
            Guard->GetCharacterMovement()->SetComponentTickEnabled(true);
            Guard->GetController()->SetControlRotation(FRotator(-23,-60,0));
            // Invoke the real death inventory cleanup, without generating a
            // ragdoll that could cover the object during its close-up.
            Move(Carrier,Deck+FVector(0,0,92));
            Carrier->Health=0;
            Mode->ResetModeEffects(Carrier,false);
            Move(Carrier,Saltworks::Start(State->Attacking,1));
            if(State->DefusalNet.Phase!=uint8(E::Dropped)) return Fail(TEXT("elevated drop"));
            Frame=0;
            return false;
        }
        ++Frame;
        if(FilmFrame()){
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
                FPaths::ProjectSavedDir()/FString::Printf(TEXT("Equip%04d.png"),Frame)),false,false);
        }
        auto& Net=State->DefusalNet;
        if(!Guard.IsValid() || !Camera.IsValid() || !Net.bEnabled || State->Flow.Phase!="Live" || P->Health<=0)
            return Fail(TEXT("lost live scene"));
        auto* Body=Art(State,TEXT("/Game/Pickups/Armory/SM_SaltC4158"));
        if(!Body || Body->IsCollisionEnabled()) return Fail(TEXT("core mesh"));
        if(Frame==1){
            // Equal texture residency for the first drop and later plant.
            UStaticMesh* Mesh=Body->GetStaticMesh();
            if(!Mesh) return Fail(TEXT("core mesh asset"));
            Mesh->WaitForPendingInitOrStreaming();
            for(const FStaticMaterial& Slot:Mesh->GetStaticMaterials()){
                if(!Slot.MaterialInterface) continue;
                Slot.MaterialInterface->EnsureIsComplete();
                TArray<UTexture*> Textures;
                Slot.MaterialInterface->GetUsedTextures(Textures);
                for(auto* Tex:Textures){
                    if(auto* Texture=Cast<UTexture2D>(Tex)){
                        Texture->SetForceMipLevelsToBeResident(30.f);
                        Texture->WaitForStreaming();
                    }
                }
            }
        }
        if(Frame==20 || (Frame>=244 && Frame<=300)){
            const bool ArmedNow=Frame>20;
            if(Net.Phase!=uint8(ArmedNow?E::Planted:E::Dropped) || !Body->IsVisible() ||
               !Body->WasRecentlyRendered(.12f) || !Body->GetComponentLocation().Equals(Deck,.25) ||
               PC->GetViewTarget()!=Camera.Get()) return Fail(TEXT("grounded marker"));
            const int32 Slot=Body->GetMaterialIndex(TEXT("Ion"));
            auto* MID=Slot<0?nullptr:Cast<UMaterialInstanceDynamic>(Body->GetMaterial(Slot));
            if(!MID) return Fail(TEXT("missing core signal"));
            const auto Signal=MID->K2_GetVectorParameterValue(TEXT("Signal"));
            if(!ArmedNow){
                if(Signal.R>.25f || Signal.B<.15f) return Fail(TEXT("dropped lamp"));
                Shot(TEXT("Dropped"));
            }else{
                if(Net.PlantedSite!=0 || Signal.G>.02f || Signal.B>.02f || Signal.R<1.2f)
                    return Fail(TEXT("armed lamp"));
                const int32 Phase=Signal.R>2.f?2:1;
                if(!(Armed&Phase)){
                    Armed|=Phase;
                    Shot(Phase==2?TEXT("Pulse"):TEXT("Armed"));
                }
            }
        }
        if(Frame==25) Move(P,Deck+FVector(0,0,92));
        if(Frame==30){
            if(Net.Phase!=uint8(E::Carried) || Net.CarrierId!=P->Scorecard()->GetPlayerId() || Body->IsVisible())
                return Fail(TEXT("pickup"));
            P->SetActorTickEnabled(true);
            PC->SetViewTarget(P);
        }
        if(Frame==34) Key(EKeys::E,true);
        if(Frame==100 && (Net.Phase!=uint8(E::Planting) || Net.ProgressPct<20 || Body->IsVisible()))
            return Fail(TEXT("plant progress"));
        if(Frame==231){
            Key(EKeys::E,false);
            if(Net.Phase!=uint8(E::Planted) || P->Credits!=300+SaltShop::PlantBonus)
                return Fail(TEXT("plant completion"));
            Move(P,Lane);
        }
        if(Frame==232){
            P->SetActorTickEnabled(false);
            PC->SetViewTarget(Camera.Get());
        }
        if(Frame==301){
            if(Armed!=3) return Fail(TEXT("missing marker pulse"));
            // The planted core uses a static marker in reduced FX. Finish
            // verifying both normal marker states before varying throws.
            P->bReduced=Reduced;
            UE_LOG(LogTemp,Display,TEXT("STRIKE_EQUIP elevated=105 recovered=1 planted=0 pulse=both"));
        }

        if(Frame<310) return false;
        const bool Flash=Frame<470;
        const int32 Beat=Frame-(Flash?310:470);
        const TCHAR* Mesh=Flash?TEXT("/Game/Pickups/Armory/SM_SaltFlash158"):TEXT("/Game/Pickups/Armory/SM_SaltSmoke158");
        if(Beat==0){
            if(Throw.IsValid() || Guard->FlashBlinded()) return Fail(TEXT("stale grenade or blindness"));
            P->SetActorTickEnabled(true);
            PC->SetViewTarget(P);
            P->SelectedGrenade=Flash?2:1;
            BurstFrame=-1;
        }
        if(Beat<=11) PC->SetControlRotation(FRotator(-35,0,0));
        if(Beat==10 || Beat==11) Key(EKeys::C,Beat==10);
        if(Beat==15){
            int32 Count=0;
            for(TActorIterator<ASaltGrenade> It(World);It;++It){ Throw=*It; ++Count; }
            if(Count!=1 || !Throw.IsValid() || P->GrenadeMask!=(Flash?2:0) || !P->ThrowingGrenade())
                return Fail(TEXT("one accepted throw"));
            Aim({1300,-2560,120},{1300,-2350,68},60.f);
        }
        if(Beat>15 && PC->GetViewTarget()!=Camera.Get()) return Fail(TEXT("lost observer"));
        if(Beat==25) Shot(Flash?TEXT("FlashLane"):TEXT("SmokeLane"));
        if(Beat==43 || Beat==53){
            auto* Shell=Throw.IsValid()?Art(Throw.Get(),Mesh):nullptr;
            FVector2D Pixel;
            if(!Shell || !Shell->IsVisible() || !Shell->WasRecentlyRendered(.12f) || Shell->IsCollisionEnabled() ||
               !PC->ProjectWorldLocationToScreen(Shell->GetComponentLocation(),Pixel) ||
               Pixel.X<75 || Pixel.X>=1205 || Pixel.Y<75 || Pixel.Y>=645 ||
               FVector::Dist(Shell->GetComponentLocation(),Throw->GetActorLocation())>16.)
                return Fail(TEXT("airborne body or coverage"));
            if(Beat==43){
                First=Shell->GetComponentLocation();
                Spin=Shell->GetComponentQuat();
            }else if(FVector::Dist(First,Shell->GetComponentLocation())<45. ||
                     Spin.AngularDistance(Shell->GetComponentQuat())<.55)
                return Fail(TEXT("body travel or tumble"));
            const TCHAR* Name=Flash?(Beat==43?TEXT("FlashA"):TEXT("FlashB")):
                (Beat==43?TEXT("SmokeA"):TEXT("SmokeB"));
            UE_LOG(LogTemp,Display,TEXT("STRIKE_AIR body=%s x=%d y=%d"),Name,
                FMath::RoundToInt32(Pixel.X),FMath::RoundToInt32(Pixel.Y));
            Shot(Name);
        }
        if(Beat==56) Aim({1510,-2710,190},{1550,-2350,82},70.f);
        if(Beat==69){
            if(!Guard->GetCharacterMovement()->IsMovingOnGround()) return Fail(TEXT("defender airborne"));
            if(!Throw.IsValid()) return Fail(TEXT("early payload"));
            int32 Prewarmed=0;
            for(auto* Part:TInlineComponentArray<UStaticMeshComponent*>(Throw.Get())){
                if(!Part->IsVisible() || !Part->GetStaticMesh() || Part->GetStaticMesh()->GetName()!=TEXT("Plane")) continue;
                auto* MID=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
                if(!Flash || !MID || MID->K2_GetScalarParameterValue(TEXT("OpacityScale"))!=0.f ||
                   MID->K2_GetScalarParameterValue(TEXT("Glow"))!=0.f)
                    return Fail(TEXT("premature plume"));
                for(const auto& Child:Part->GetAttachChildren())
                    if(auto* Light=Cast<UPointLightComponent>(Child); Light && Light->IsVisible())
                        return Fail(TEXT("premature flash light"));
                ++Prewarmed;
            }
            if(Prewarmed!=(Flash?1:0)) return Fail(TEXT("flash proxy count"));
            Shot(Flash?TEXT("FlashBefore"):TEXT("SmokeBefore"));
        }
        if(Beat>=70 && BurstFrame<0){
            if(!Throw.IsValid() || Beat>(Flash?86:104)) return Fail(TEXT("burst missing"));
            if(auto* Shell=Art(Throw.Get(),Mesh);!Shell || !Shell->IsVisible()){
                BurstFrame=Beat;
                Burst=Throw->GetActorLocation();
                if(Beat<(Flash?78:96)) return Fail(TEXT("early burst"));
            }
        }
        if(BurstFrame<0) return false;
        const int32 Age=Beat-BurstFrame;
        auto Haze=[&](){
            const FVector At=Burst+FVector(0,0,90);
            return ASaltGrenade::Obscures(World,At-FVector(0,300,0),At+FVector(0,300,0));
        };
        if(Age==(Flash?3:36)){
            if(!Throw.IsValid()) return Fail(TEXT("lost payload"));
            int32 Visible=0;
            for(auto* Part:TInlineComponentArray<UStaticMeshComponent*>(Throw.Get())){
                if(Part->IsVisible() && Part->WasRecentlyRendered(.12f) && Part->GetStaticMesh() &&
                   Part->GetStaticMesh()->GetName()==TEXT("Plane")) ++Visible;
            }
            if((Flash && (Visible!=1 || !Guard->FlashBlinded() || Haze())) ||
               (!Flash && (Visible<6 || !Haze() || Guard->FlashBlinded()))) return Fail(TEXT("visible payload and gameplay"));
            FVector2D Pixel;
            if(!PC->ProjectWorldLocationToScreen(Burst+FVector(0,0,Flash?26.:90.),Pixel) ||
               Pixel.X<100 || Pixel.X>=1180 || Pixel.Y<100 || Pixel.Y>=620) return Fail(TEXT("burst off screen"));
            UE_LOG(LogTemp,Display,TEXT("STRIKE_PAYLOAD kind=%s visible=%d x=%d y=%d burst=%d"),
                Flash?TEXT("Flash"):TEXT("Smoke"),Visible,FMath::RoundToInt32(Pixel.X),
                FMath::RoundToInt32(Pixel.Y),BurstFrame);
            if(Flash){
                int32 Lights=0;
                for(auto* Light:TInlineComponentArray<UPointLightComponent*>(Throw.Get()))
                    if(Light->IsVisible() && Light->Intensity>0.f) ++Lights;
                if(P->bReduced!=Reduced || Lights!=(Reduced?0:1)) return Fail(TEXT("flash lighting preset"));
                UE_LOG(LogTemp,Display,TEXT("STRIKE_FLASH reduced=%d lights=%d"),Reduced?1:0,Lights);
            }
            Shot(Flash?TEXT("FlashBurst"):TEXT("SmokeBloom"));
        }
        if(Flash && Age==15){
            if(!Throw.IsValid()) return Fail(TEXT("lost flash before presentation check"));
            for(auto* Part:TInlineComponentArray<UStaticMeshComponent*>(Throw.Get()))
                if(Part->IsVisible()) return Fail(TEXT("lingering flash plume"));
            for(auto* Light:TInlineComponentArray<UPointLightComponent*>(Throw.Get()))
                if(Light->IsVisible()) return Fail(TEXT("lingering flash light"));
        }
        if(Age==(Flash?74:376)){
            if(Throw.IsValid() || Haze() || Guard->FlashBlinded()) return Fail(TEXT("payload did not clear"));
            Shot(Flash?TEXT("FlashClear"):TEXT("SmokeClear"));
        }
        if(Flash || Age<380) return false;
        if(P->GrenadeMask || P->ThrowingGrenade() || Net.Phase!=uint8(E::Planted)) return Fail(TEXT("final inventory or core"));
        UE_LOG(LogTemp,Display,TEXT("STRIKE_EQUIP flash=expired smoke=expired inventory=0"));
        return true;
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltEquipmentFilmTest,"ModArena.QA.StrikeEquipment",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSaltEquipmentFilmTest::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("StrikeEquipment"))){
        AddInfo(TEXT("Requires Tools/TestSaltEquipment.ps1"));
        return true;
    }
    for(const auto& C:GEngine->GetWorldContexts()){
        if(C.WorldType==EWorldType::Game && C.World() && C.World()->GetNetMode()==NM_Standalone){
            ADD_LATENT_AUTOMATION_COMMAND(FSaltEquipmentSession(*this,C.World()));
            return true;
        }
    }
    AddError(TEXT("Requires standalone Saltworks"));
    return false;
}
#endif
