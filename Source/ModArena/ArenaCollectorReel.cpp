#if WITH_EDITOR
#include "Core/ArenaGameMode.h"
#include "Core/ArenaGameState.h"
#include "Core/ArenaPlayerState.h"
#include "Core/ArenaRunner.h"
#include "ArenaActionPath.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "ArenaReelTextures.h"
#include "Conversion/CircuitPlay.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"
#include "UObject/UnrealType.h"

// Three observer shots of existing world components. Only the player is
// staged. The gear pool, death handler and respawn clock own all transitions.
// In Circuit an eliminated runner drops an Enforcer regardless of selection.
// The third shot is reacquisition from the replenished pad, not from the body.
namespace ArenaCollectorReel
{
constexpr int32 Width=1280,Height=720,Shown=100,Shot=120,Lead=120;
constexpr float Fov=48.f;
const FVector Park(-1970,-1390,92),FatalSpot(-1550,0,92);

struct FTake
{
    FDelegateHandle Pre,Post;
    FString Dir,Held;
    TUniquePtr<FArchive> Film;
    TWeakObjectPtr<ASceneCapture2D> Camera;
    TWeakObjectPtr<AArenaRunner> Hero;
    TWeakObjectPtr<UStaticMeshComponent> PadStock,PadAction,DropStock,DropAction;
    FVector Pad,Drop,Eye,Look;
    int32 Key=3,Frame=0,Warm=0,SelectTicks=0,Deaths=0,Watch=0;
    uint32 Life=0;
    int32 BeforeHealth=0;
    uint8 BeforePowers=0;
    double Launch=FPlatformTime::Seconds(),TakenAt=0.,DiedAt=0.;
    bool Done=false,Respawned=false,Ready=false;
    uint8 Slot() const { return uint8(Key-1); }
    int32 Stage() const { return Frame/Shot; }
    int32 N() const { return Frame%Shot; }
    bool Dropped() const { return Stage()==1; }
    const TCHAR* Label() const { return Dropped()?TEXT("drop"):Stage()?TEXT("refill"):TEXT("pad"); }

    void Stop(const TCHAR* Reason)
    {
        if(Done) return;
        Done=true;
        if(Film){
            if(!Film->Close()) Reason=TEXT("write failure");
            Film.Reset();
        }
        UE_LOG(LogTemp,Display,TEXT("COLLECTOR_REEL finish frames=%d reason=%s"),Frame,Reason);
        FPlatformMisc::RequestExit(false);
    }

    static void Move(AArenaRunner& P,const FVector& At)
    {
        P.GetCharacterMovement()->StopMovementImmediately();
        P.SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
    }

    void Begin(AArenaState& S,AArenaRunner& P,UArenaGear& Gear)
    {
        if(P.Health<=0 || !P.Eyes || Gear.Charges(Slot()) || Gear.IsDualWielding() ||
           !S.DroppedEnforcers.IsEmpty()) return Stop(TEXT("initial inventory or drops"));
        Film.Reset(IFileManager::Get().CreateFileWriter(*(Dir/TEXT("collector.bgra")),FILEWRITE_NoReplaceExisting));
        if(!Film) return Stop(TEXT("output"));
        Hero=&P;
        Deaths=P.Scorecard()->Deaths;
        Life=Gear.InventoryLife();
        Pad=ArenaGear::Point(S.Layout,Slot()-1,true);
        Move(P,Pad+FVector(0,-190,16));
        UE_LOG(LogTemp,Display,TEXT("COLLECTOR_REEL start key=%d map=%s life=%u width=1280 height=720 fps=60 staged=1 atlasOrder=BaseColor,Normal,ORM,Emissive"),Key,*S.Layout,Life);
    }

    void Observer(UWorld& World,AArenaRunner& P)
    {
        if(IFileManager::Get().FileSize(*(Dir/TEXT("player.png")))<=0) return Stop(TEXT("player readback"));
        Move(P,Park);
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Cam=World.SpawnActor<ASceneCapture2D>(FVector::ZeroVector,FRotator::ZeroRotator,Params);
        if(!Cam) return Stop(TEXT("observer spawn"));
        auto* Lens=Cam->GetCaptureComponent2D();
        auto* Target=NewObject<UTextureRenderTarget2D>(Cam);
        Target->RenderTargetFormat=RTF_RGBA8_SRGB;
        Target->ClearColor=FLinearColor::Black;
        Target->InitAutoFormat(Width,Height);
        Target->UpdateResourceImmediate(true);
        Lens->TextureTarget=Target;
        Lens->bCaptureEveryFrame=false;
        Lens->bCaptureOnMovement=false;
        Lens->bAlwaysPersistRenderingState=true;
        Lens->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
        Lens->FOVAngle=Fov;
        Lens->PostProcessSettings=P.Eyes->PostProcessSettings;
        Lens->PostProcessBlendWeight=P.Eyes->PostProcessBlendWeight;
        Camera=Cam;
    }

    // Inspect the remote-facing assembly on the real third-person hand.
    // A view with no owner sees this stock, not the camera-only copy.
    void SelectAndDrop(UWorld& World,AArenaState& S,APlayerController& PC,AArenaRunner& P,UArenaGear& Gear)
    {
        if(SelectTicks<2){
            const FKey Input=Key==3?EKeys::Three:Key==4?EKeys::Four:EKeys::Eight;
            const bool Down=SelectTicks==0;
            PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Input,
                Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        }
        if(++SelectTicks<32) return;
        auto* Mode=World.GetAuthGameMode<AArenaMode>();
        const auto& Item=ArenaCatalog::Circuit[Slot()];
        const auto* Mount=Gear.HeldFor(uint8(Item.Form));
        if(!Mode || P.Health<=0 || P.IsHidden() || !P.GetMesh()->IsVisible() || !Mount ||
           Mount->GetAttachParent()!=P.GetMesh() || !Mount->IsVisible() ||
           Gear.DisplaySlot()!=Slot() || Gear.ConfirmedSlot()!=Slot() || Gear.InventoryLife()!=Life ||
           Gear.Charges(Slot())!=Item.MaxCharge || !S.DroppedEnforcers.IsEmpty())
            return Stop(TEXT("not equipped before death"));
        FString Action;
        for(const USceneComponent* Child:Mount->GetAttachChildren()){
            const auto* Mesh=Cast<UStaticMeshComponent>(Child);
            if(!Mesh || !Mesh->GetStaticMesh() || !Mesh->IsRegistered() || !Mesh->IsVisible() ||
               Mesh->bHiddenInGame || !Mesh->bOwnerNoSee || Mesh->bOnlyOwnerSee) continue;
            if(Mesh->ComponentHasTag(TEXT("ArenaCollector")) &&
               Mesh->GetStaticMesh()->GetOutermost()->GetName()==Item.Collector)
                Held=Mesh->GetStaticMesh()->GetName();
            if(Mesh->ComponentHasTag(TEXT("ArenaMechanism"))) Action=Mesh->GetStaticMesh()->GetOutermost()->GetName();
        }
        if(Held.IsEmpty() || Action!=ArenaActionPath(Held)) return Stop(TEXT("held assembly"));
        Move(P,FatalSpot);
        Mode->HurtPlayer(&P,1000,nullptr);
        if(P.Health>0 || P.Scorecard()->Deaths!=Deaths+1 || Gear.InventoryLife()!=Life+1 ||
           Gear.Charges(Slot()) || S.DroppedEnforcers.Num()!=1) return Stop(TEXT("death or inventory reset"));
        Drop=FVector(S.DroppedEnforcers[0]);
        if(!Drop.Equals(FatalSpot-FVector(0,0,70),1.)) return Stop(TEXT("wrong drop site"));
        DiedAt=World.GetTimeSeconds();
    }

    void Direct(UWorld* W,ELevelTick,float)
    {
        Ready=false;
        if(Done || !W || W->WorldType!=EWorldType::Game || W->GetNetMode()!=NM_Standalone) return;
        if(FPlatformTime::Seconds()-Launch>180.) return Stop(TEXT("timeout"));
        auto* S=W->GetGameState<AArenaState>();
        auto* PC=W->GetFirstPlayerController();
        auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        if(!S || !S->Ready || !P || !P->IsLocallyControlled() || !P->Scorecard() ||
           S->Warmup>0 || S->bLobbyOpen || P->bMenu || P->bFrontFocus){
            if(Film) Stop(TEXT("match interrupted"));
            return;
        }
        auto* Gear=P->FindComponentByClass<UArenaGear>();
        if(!Gear || !S->bFromLobby || S->FreeRun || S->Winner>=0 || S->BotSlots ||
           S->Playlist!="DM" || S->Layout!="PumpHouse" || !ArenaCatalog::IsCircuit(S))
            return Stop(TEXT("expected solo Circuit DM PumpHouse BotSlots=0"));
        if(!Film) return Begin(*S,*P,*Gear);
        if(P!=Hero.Get()) return Stop(TEXT("pawn changed"));
        if(Watch<Lead) PC->SetControlRotation((Pad-P->Eyes->GetComponentLocation()).Rotation());
        else if(!Camera.IsValid() && !Frame && !Warm) return Observer(*W,*P);
        if(Dropped() && !DiedAt) return SelectAndDrop(*W,*S,*PC,*P,*Gear);
        if(DiedAt && !Respawned){
            if(P->Health<=0) return;
            if(Gear->InventoryLife()!=Life+2 || Gear->IsDualWielding() || Gear->Charges(Slot()) ||
               S->DroppedEnforcers.Num()!=1) return Stop(TEXT("respawn inventory"));
            Respawned=true;
            Move(*P,Park);
        }
        if(P->Health<=0 || Gear->InventoryLife()!=Life+(Respawned?2u:0u) ||
           P->Scorecard()->Deaths!=Deaths+int32(Respawned)) return Stop(TEXT("unexpected life"));
        // Let the real corpse fade. No timer edits, skipped world ticks or hidden actors.
        if(Dropped() && W->GetTimeSeconds()-DiedAt<6.5) return;
        if(N()==Shown) Move(*P,Dropped()?Drop+FVector(0,0,70):Pad+FVector(0,0,16));
        Ready=true;
    }

    bool Assembly(AArenaState& S,bool Show)
    {
        auto& SavedStock=Dropped()?DropStock:PadStock;
        auto& SavedAction=Dropped()?DropAction:PadAction;
        const FString Path=ArenaCatalog::Circuit[Dropped()?uint8(CircuitPlay::Duet):Slot()].Collector;
        const FString ActionPath=ArenaActionPath(FPaths::GetCleanFilename(Path));
        UStaticMeshComponent *Stock=nullptr,*Action=nullptr;
        TInlineComponentArray<UStaticMeshComponent*> Parts(&S);
        for(auto* Part:Parts){
            if(!Part->IsRegistered() || !Part->GetStaticMesh()) continue;
            const auto* Package=Part->GetStaticMesh()->GetOutermost();
            if(Package->GetFName()==FName(*Path)){
                if(Stock) return false;
                Stock=Part;
            }else if(Package->GetFName()==FName(*ActionPath)){
                if(Action) return false;
                Action=Part;
            }
        }
        if(!Stock || !Action || !Action->ComponentHasTag(TEXT("ArenaMechanism")) ||
           (SavedStock.IsValid() && (SavedStock.Get()!=Stock || SavedAction.Get()!=Action))) return false;
        for(auto* Part:{Stock,Action})
            if(Part->IsVisible()!=Show || Part->bHiddenInGame || Part->IsCollisionEnabled() ||
               Part->bOnlyOwnerSee || Part->bOwnerNoSee ||
               Part->FirstPersonPrimitiveType==EFirstPersonPrimitiveType::FirstPerson) return false;
        const auto* Root=Dropped()?static_cast<USceneComponent*>(Stock):Stock->GetAttachParent();
        if(!Root || Root->IsVisible()!=Show || Action->GetAttachParent()!=Root ||
           (!Dropped() && !Stock->ComponentHasTag(TEXT("ArenaCollector"))) ||
           !Stock->GetComponentTransform().Equals(Action->GetComponentTransform(),.001)) return false;
        if(Show){
            const FVector At=Root->GetComponentLocation();
            const FVector Anchor=Dropped()?Drop+FVector(0,0,28):Pad;
            if(FVector::Dist(At,Anchor)>6.1 || FVector::Dist2D(At,Anchor)>.01) return false;
            if(!Dropped()){
                // Center the physical mesh, not its shifted grip origin. The
                // rotating pad tilts its local Z axis off vertical during bob.
                const FVector Center=Stock->GetComponentTransform().TransformPosition(Stock->GetStaticMesh()->GetBoundingBox().GetCenter());
                const FVector Local=Root->GetComponentTransform().InverseTransformPosition(Center);
                const double Drift=FVector::Dist2D(Center,Pad);
                if((!Watch || Watch==Lead) && !Warm && !N())
                    UE_LOG(LogTemp,Display,TEXT("COLLECTOR_REEL center stage=%s player=%d offsetX=%.4f localX=%.4f localY=%.4f drift=%.4f"),
                        Label(),int32(!Watch),Stock->GetRelativeLocation().X,Local.X,Local.Y,Drift);
                const bool Vault=Slot()==CircuitPlay::Vault;
                if(FMath::Abs(Local.X)>.01 || FMath::Abs(Local.Y)>.01 ||
                   (!Vault && FMath::Abs(Local.Z)>.01) || Drift>(Vault?2.5:.03)) return false;
            }
        }
        SavedStock=Stock;
        SavedAction=Action;
        return true;
    }

    // No capture actor exists in this interval. Read the live player camera
    // and its ordinary texture demand without adding a second streaming view.
    void PlayerView(UWorld& World,AArenaRunner& P,UStaticMeshComponent& Stock,UStaticMeshComponent& Action,
                    int32 BodyWidth,int32 ActionWidth,const FString& BodyMaps,const FString& ActionMaps)
    {
        auto* PC=Cast<APlayerController>(P.GetController());
        if(Camera.IsValid() || !PC || PC->GetViewTarget()!=&P || !PC->PlayerCameraManager)
            return Stop(TEXT("not first person"));
        FVector From;
        FRotator Facing;
        PC->GetPlayerViewPoint(From,Facing);
        const FVector ToPad=Pad-From;
        const double Angle=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Facing.Vector()|ToPad.GetSafeNormal(),-1.,1.)));
        const double Range=FVector::Dist(P.GetActorLocation(),Pad);
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(CollectorPlayer),false,&P);
        int32 X=0,Y=0;
        PC->GetViewportSize(X,Y);
        bool Clear=true,OnScreen=true;
        double Age=0.;
        for(auto* Part:{&Stock,&Action}){
            const FVector At=Part->Bounds.Origin;
            if(World.LineTraceTestByChannel(From,At,ECC_Visibility,Query)) Clear=false;
            FVector2D Pixel;
            if(!PC->ProjectWorldLocationToScreen(At,Pixel) || Pixel.X<X*.2 || Pixel.X>X*.8 ||
               Pixel.Y<Y*.15 || Pixel.Y>Y*.85) OnScreen=false;
            Age=FMath::Max(Age,double(World.GetTimeSeconds()-Part->GetLastRenderTimeOnScreen()));
        }
        const bool Visible=Clear && OnScreen && X==Width && Y==Height && Age<.1 &&
            Range>=185. && Range<=220. && ToPad.Size()>=185. && ToPad.Size()<=220. && Angle<2.;
        UE_LOG(LogTemp,Display,TEXT("COLLECTOR_REEL player n=%d visible=%d clear=%d projected=%d age=%.4f range=%.2f distance=%.2f angle=%.3f fov=%.2f stock=%d action=%d stockMaps=%s actionMaps=%s engine=%llu"),
            Watch,int32(Visible),int32(Clear),int32(OnScreen),Age,Range,ToPad.Size(),Angle,
            PC->PlayerCameraManager->GetFOVAngle(),BodyWidth,ActionWidth,*BodyMaps,*ActionMaps,uint64(GFrameCounter));
        if(Watch>=Lead-30 && !Visible) return Stop(TEXT("player did not see pad"));
        if(Watch==Lead-15) FScreenshotRequest::RequestScreenshot(Dir/TEXT("player.png"),false,false);
        ++Watch;
    }

    // Orbit the rotating pickup in its local frame. Fit both meshes including
    // their moving collar/slide and any stock offset relative to the pad.
    bool Compose(UWorld& World,const UStaticMeshComponent& Stock,const UStaticMeshComponent& Action)
    {
        const FTransform& Pose=Stock.GetComponentTransform();
        FBox Bounds=Stock.GetStaticMesh()->GetBoundingBox();
        Bounds+=Action.GetStaticMesh()->GetBoundingBox();
        Look=Pose.TransformPosition(Bounds.GetCenter());
        const double T=double(N())/(Shown-1);
        const double Side=Stage()==2?1.:-1.;
        const FVector Out=Pose.TransformVectorNoScale(FVector(Side*(T-.5)*.85,Side,.14)).GetSafeNormal();
        const FRotator View=(-Out).Rotation();
        const double Tan=FMath::Tan(FMath::DegreesToRadians(double(Fov)*.5));
        double Distance=0.;
        for(int32 I=0;I<8;++I){
            const FVector Corner((I&1)?Bounds.Max.X:Bounds.Min.X,(I&2)?Bounds.Max.Y:Bounds.Min.Y,(I&4)?Bounds.Max.Z:Bounds.Min.Z);
            const FVector V=View.UnrotateVector(Pose.TransformPosition(Corner)-Look);
            const double Half=FMath::Max(FMath::Abs(V.Y),FMath::Abs(V.Z)*Width/Height);
            Distance=FMath::Max(Distance,Half/(Tan*.83)-V.X);
        }
        if(!FMath::IsFinite(Distance) || Distance<20.) return false;
        Eye=Look+Out*Distance;
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(CollectorCamera),false);
        for(const FVector& At:{Look,Stock.Bounds.Origin,Action.Bounds.Origin})
            if(World.LineTraceTestByChannel(Eye,At,ECC_Visibility,Query)) return false;
        Camera->SetActorLocationAndRotation(Eye,View);
        return true;
    }

    void Capture(UWorld* W,ELevelTick,float Dt)
    {
        auto* P=Hero.Get();
        if(Done || !Ready || !P || !W || W!=P->GetWorld()) return;
        auto* S=W->GetGameState<AArenaState>();
        auto* Gear=P->FindComponentByClass<UArenaGear>();
        if(!S || !Gear ||
           P->Health<=0 || S->IsHidden() || !FMath::IsNearlyEqual(Dt,1.f/60.f,.0001f))
            return Stop(TEXT("capture state or timestep"));
        const auto* Pool=S->FindComponentByClass<UArenaGearPool>();
        const auto* Bits=FindFProperty<FUInt16Property>(UArenaGearPool::StaticClass(),TEXT("Available"));
        if(!Pool || !Bits) return Stop(TEXT("no gear pool"));
        if(!Dropped() && N()>=Shown-1){
            const auto* Powers=FindFProperty<FByteProperty>(UArenaGearPool::StaticClass(),TEXT("PowerupMask"));
            if(!Powers) return Stop(TEXT("missing power-up mask"));
            const uint8 Mask=Powers->GetPropertyValue_InContainer(Pool);
            if(N()==Shown-1){
                BeforeHealth=P->Health;
                BeforePowers=Mask;
                if(Slot()==CircuitPlay::Wisp && !(Mask & (1<<2))) return Stop(TEXT("Mega Health unavailable before Wisp"));
            }else if(Mask!=BeforePowers || P->Health!=BeforeHealth){
                return Stop(TEXT("weapon also granted power or health"));
            }else if(N()==Shot-1){
                UE_LOG(LogTemp,Display,TEXT("COLLECTOR_REEL isolated stage=%s hp=%d powers=%d"),Label(),BeforeHealth,int32(Mask));
            }
        }
        const bool Live=(Bits->GetPropertyValue_InContainer(Pool)&(1u<<Slot()))!=0;
        const bool Show=N()<Shown;
        if(Stage()==2 && N()==0 && Warm==0 && !Live) return;
        const bool ExpectDrop=Dropped() && Show;
        const bool Dual=Stage()==2 || (Dropped() && !Show);
        const int32 Ammo=Gear->Charges(Slot());
        if(Live!=(!Dropped() && Show) || S->DroppedEnforcers.Num()!=int32(ExpectDrop) ||
           (ExpectDrop && !FVector(S->DroppedEnforcers[0]).Equals(Drop,.01)) ||
           Gear->IsDualWielding()!=Dual || Ammo!=((Dropped() || Show)?0:ArenaCatalog::Circuit[Slot()].MaxCharge)){
            UE_LOG(LogTemp,Display,TEXT("COLLECTOR_REEL state f=%d pad=%d drops=%d ammo=%d dual=%d"),
                Frame,int32(Live),S->DroppedEnforcers.Num(),Ammo,int32(Gear->IsDualWielding()));
            return Stop(TEXT("pickup state"));
        }
        if(!Assembly(*S,Show)) return Stop(TEXT("collector assembly or visibility"));
        auto* Stock=Dropped()?DropStock.Get():PadStock.Get();
        auto* Action=Dropped()?DropAction.Get():PadAction.Get();
        const FString Name=Stock->GetStaticMesh()->GetName();
        const FString Id=Name.RightChop(3);
        FString BodyMaps,ActionMaps;
        const int32 BodyWidth=ArenaReelTextures::Resident(*Stock,Id,&BodyMaps);
        const int32 ActionWidth=ArenaReelTextures::Resident(*Action,Id,&ActionMaps);
        const int32 MinWidth=FMath::Min(BodyWidth,ActionWidth);
        if(Watch<Lead) return PlayerView(*W,*P,*Stock,*Action,BodyWidth,ActionWidth,BodyMaps,ActionMaps);
        auto* Lens=Camera.IsValid()?Camera->GetCaptureComponent2D():nullptr;
        if(!Lens || !Lens->TextureTarget || Lens->GetViewOwner()) return Stop(TEXT("observer camera"));
        if(Show && !Compose(*W,*Stock,*Action)) return Stop(TEXT("camera blocked"));
        if((N()==0 && (Warm==0 || Warm==30)) || N()==Shown-1)
            UE_LOG(LogTemp,Display,TEXT("COLLECTOR_REEL atlas stage=%s n=%d warm=%d stock=%d action=%d stockMaps=%s actionMaps=%s"),
                Label(),N(),Warm,BodyWidth,ActionWidth,*BodyMaps,*ActionMaps);
        ArenaReelTextures::StreamingView(W,Eye,Width,Fov);
        if(!N() && !Warm){
            Lens->bCameraCutThisFrame=true;
            if(Dropped()){
                UE_LOG(LogTemp,Display,TEXT("COLLECTOR_REEL death held=%s drop=%s same=%d deaths=%d life=%u respawn=%u"),
                    *Held,*Name,int32(Held==Name),P->Scorecard()->Deaths-Deaths,Life,Gear->InventoryLife());
            }
            if(Stage()==2){
                const double Wait=W->GetTimeSeconds()-TakenAt;
                UE_LOG(LogTemp,Display,TEXT("COLLECTOR_REEL refill slot=%d elapsed=%.4f"),int32(Slot()),Wait);
                if(Wait<11.98) return Stop(TEXT("premature refill"));
            }
        }
        if(Warm<30){
            ++Warm;
            Lens->CaptureScene();
            return;
        }
        if(!MinWidth) return Stop(TEXT("missing atlas or residency"));
        if(N()==Shown){
            const uint8 Grant=Dropped()?uint8(CircuitPlay::Duet):Slot();
            if(FVector::Dist(P->GetActorLocation(),Dropped()?Drop:Pad)>106.) return Stop(TEXT("grant range"));
            if(!Stage()) TakenAt=W->GetTimeSeconds();
            UE_LOG(LogTemp,Display,TEXT("COLLECTOR_REEL got stage=%s slot=%d ammo=%d dual=%d hidden=1 life=%u"),
                Label(),int32(Grant),Gear->Charges(Grant),int32(Gear->IsDualWielding()),Gear->InventoryLife());
            Move(*P,Park);
        }
        Lens->CaptureScene();
        TArray<FColor> Pixels;
        auto* Resource=Lens->TextureTarget->GameThread_GetRenderTargetResource();
        if(!Resource || !Resource->ReadPixels(Pixels) || Pixels.Num()!=Width*Height)
            return Stop(TEXT("readback"));
        Film->Serialize(Pixels.GetData(),Pixels.Num()*sizeof(FColor));
        if(Film->IsError()) return Stop(TEXT("output full"));
        UE_LOG(LogTemp,Display,TEXT("COLLECTOR_REEL frame f=%d stage=%s n=%d visible=%d mesh=%s action=%s maps=4 minWidth=%d clear=1 yaw=%.4f eye=%.3f,%.3f,%.3f look=%.3f,%.3f,%.3f fov=48 t=%.6f dt=%.6f engine=%llu"),
            Frame,Label(),N(),int32(Show),*Name,*Action->GetStaticMesh()->GetName(),MinWidth,
            Stock->GetComponentRotation().Yaw,Eye.X,Eye.Y,Eye.Z,Look.X,Look.Y,Look.Z,
            W->GetTimeSeconds(),Dt,uint64(GFrameCounter));
        if(++Frame==Shot*3) return Stop(TEXT("complete"));
        if(!N()) Warm=0;
    }
};

static FDelayedAutoRegisterHelper Register(EDelayedRegisterRunPhase::EndOfEngineInit,[]{
    const TCHAR* Args=FCommandLine::Get();
    if(!FParse::Param(Args,TEXT("CollectorReel")) || !FParse::Param(Args,TEXT("game"))) return;
    static FTake Take;
    FParse::Value(Args,TEXT("CollectorKey="),Take.Key);
    if(Take.Key!=3 && Take.Key!=4 && Take.Key!=8) return Take.Stop(TEXT("expected Vault, Chorus or Wisp key"));
    if(!FParse::Value(Args,TEXT("CollectorDir="),Take.Dir) || !FPaths::DirectoryExists(Take.Dir))
        return Take.Stop(TEXT("missing directory"));
    Take.Pre=FWorldDelegates::OnWorldPreActorTick.AddRaw(&Take,&FTake::Direct);
    Take.Post=FWorldDelegates::OnWorldPostActorTick.AddRaw(&Take,&FTake::Capture);
    FCoreDelegates::OnEnginePreExit.AddLambda([]{
        FWorldDelegates::OnWorldPreActorTick.Remove(Take.Pre);
        FWorldDelegates::OnWorldPostActorTick.Remove(Take.Post);
        Take.Film.Reset();
    });
});
}
#endif
