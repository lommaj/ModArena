#if WITH_EDITOR
#include "Core/ArenaGameState.h"
#include "Core/ArenaPlayerState.h"
#include "Core/ArenaRunner.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "ArenaMechanismProof.h"
#include "ArenaReelTextures.h"
#include "ArenaViewModel.h"
#include "Conversion/CircuitPlay.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"
#include "UObject/UnrealType.h"

// Two separate game processes. The host supplies input and the joining peer
// films its own copy of the host. Only the optional launcher pickup stages
// the host on a pad and returns it to its start, before the camera is armed.
namespace ArenaRemoteReel
{
struct FTake
{
    FDelegateHandle Pre,Post;
    FString Dir;
    TUniquePtr<FArchive> Film;
    TWeakObjectPtr<ASceneCapture2D> Camera;
    TWeakObjectPtr<AArenaRunner> Shooter,Other;
    FRotator Aim;
    FVector Eye,Look;
    uint32 Life=0,InitialSequence=0;
    int32 Id=INDEX_NONE,Frame=0,Accepted=0,Goal=0,Health=0;
    float Deadline=0;
    double Start=0.,ReadyAt=0.,Launch=FPlatformTime::Seconds();
    bool Host=false,Reduced=false,Done=false,Voted=false,Selected=false,Pressed=false,Released=false;
    bool Vault=false,Wisp=false,Vortex=false,Collecting=false,Charging=false,PrimeSeen=false,FullSeen=false;
    FVector Home;
    double LastAngle=0.;
    int32 LoadPeak=0,Settled=0;
    int32 Preroll=0;
    TSet<uint32> SeenFlights;
    bool Turning[2]={};
    bool Moving=false,Strafing=false;
    FVector ObserverStart,Stride,PreviousRoot,PreviousTip;
    double StrafeTime=0.;

    bool Circuit() const { return Vault || Wisp; }
    bool Launcher() const { return Circuit() || Vortex; }
    uint8 Slot() const { return Wisp?uint8(CircuitPlay::Wisp):Vault?uint8(CircuitPlay::Vault):Vortex?5:0; }
    FKey SlotKey() const { return Wisp?EKeys::Eight:Vault?EKeys::Three:Vortex?EKeys::Six:EKeys::One; }

    void Stop(const TCHAR* Reason)
    {
        if(Done) return;
        Done=true;
        if(Film){
            if(!Film->Close()) Reason=TEXT("write failure");
            Film.Reset();
        }
        if(!Host && !FCString::Strcmp(Reason,TEXT("complete")) && !Mark(TEXT("done")))
            Reason=TEXT("finish signal");
        UE_LOG(LogTemp,Display,TEXT("REMOTE finish role=%s frames=%d accepted=%d reason=%s"),
            Host?TEXT("host"):TEXT("observer"),Frame,Accepted,Reason);
        FPlatformMisc::RequestExit(false);
    }

    bool Mark(const TCHAR* Name) const
    {
        return FFileHelper::SaveStringToFile(FString::Printf(TEXT("%d %u"),Id,Life),*(Dir/Name));
    }

    bool Seen(const TCHAR* Name) const
    {
        FString Token;
        return FPaths::FileExists(Dir/Name) && FFileHelper::LoadFileToString(Token,*(Dir/Name)) &&
            Token==FString::Printf(TEXT("%d %u"),Id,Life);
    }

    static void Key(APlayerController& PC,FKey K,bool Down)
    {
        PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    }

    // Observe the actual replicated pad bit, without granting inventory,
    // calling the pickup handler or changing any respawn timer.
    void VisitPad(AArenaState& S,AArenaRunner& Hero,UArenaGear& Gear)
    {
        const int32 Pad=Slot()-1;
        const auto* Pool=S.FindComponentByClass<UArenaGearPool>();
        const auto* Bits=FindFProperty<FUInt16Property>(UArenaGearPool::StaticClass(),TEXT("Available"));
        if(!Pool || !Bits) return Stop(TEXT("missing pad state"));
        const bool Live=(Bits->GetPropertyValue_InContainer(Pool)&(1u<<Slot()))!=0;
        const int32 Ammo=Gear.Charges(Slot());
        const FVector At=ArenaGear::Point(S.Layout,Pad,Circuit());
        if(!Collecting){
            if(!Live || Ammo!=0) return Stop(TEXT("launcher pad not fresh"));
            Home=Hero.GetActorLocation();
            Collecting=true;
            Hero.SetActorLocation(At+FVector(0,0,16),false,nullptr,ETeleportType::TeleportPhysics);
            ReadyAt=S.GetWorld()->GetTimeSeconds()+3.;
            return;
        }
        if(Live && !Ammo && S.GetWorld()->GetTimeSeconds()<ReadyAt) return;
        const int32 Max=Vortex?ArenaCatalog::Base[Slot()].MaxCharge:CircuitPlay::Rule(Slot()).MaxCharge;
        if(Live || Ammo!=Max || FVector::Dist(Hero.GetActorLocation(),At)>106.)
            return Stop(TEXT("launcher pad not consumed"));
        UE_LOG(LogTemp,Display,TEXT("REMOTE pickup slot=%d before=0 after=%d pad=%d"),int32(Slot()),Ammo,Pad);
        Hero.SetActorLocation(Home,false,nullptr,ETeleportType::TeleportPhysics);
        Hero.ForceNetUpdate();
        Collecting=false;
        ReadyAt=S.GetWorld()->GetTimeSeconds()+.55;
    }

    void FireCircuit(APlayerController& PC,AArenaRunner& Hero,UArenaGear& Gear)
    {
        if(Hero.LastAccepted!=Deadline){
            const auto Cue=Gear.LoadCue();
            const int32 Ammo=Gear.Charges(Slot());
            const int32 Cells=Wisp?(Charging?3:6):(Charging?5:1);
            const int32 Spent=Wisp?(Charging?8:6):(Charging?4:1);
            if(!Pressed || Released || Charging!=(Accepted==1) || !Cue.Released ||
               Cue.Grenades!=(Wisp && Charging) || Cue.Count!=Cells || Ammo!=CircuitPlay::Rule(Slot()).MaxCharge-Spent)
                return Stop(TEXT("wrong Circuit release"));
            Deadline=Hero.LastAccepted;
            ++Accepted;
            UE_LOG(LogTemp,Display,TEXT("REMOTE accepted n=%d id=%d life=%u slot=%d deadline=%.6f alt=%d cells=%d ammo=%d"),
                Accepted,Id,Life,int32(Slot()),Deadline,int32(Charging),int32(Cue.Count),Ammo);
            Key(PC,Charging?EKeys::RightMouseButton:EKeys::LeftMouseButton,false);
            UE_LOG(LogTemp,Display,TEXT("REMOTE input %s up"),Charging?TEXT("RMB"):TEXT("LMB"));
            Released=Charging;
            Pressed=false;
        }else if(!Pressed && !Released && (Accepted==0?Seen(TEXT("fire")):
                 Hero.GetWorld()->GetTimeSeconds()>Deadline+.35 && Seen(TEXT("charge")))){
            Charging=Accepted==1;
            Key(PC,Charging?EKeys::RightMouseButton:EKeys::LeftMouseButton,true);
            Pressed=true;
            UE_LOG(LogTemp,Display,TEXT("REMOTE input %s down"),Charging?TEXT("RMB"):TEXT("LMB"));
        }
    }

    bool Wall(UWorld& W,AArenaRunner& Hero,AArenaRunner& Guest)
    {
        const FVector Origin=Hero.Eyes->GetComponentLocation();
        // Leave ample clearance on both sides of the host for the observer.
        double Best=0.;
        int32 Walls=0,Choices=0;
        FHitResult SelectedHit;
        const auto* State=W.GetGameState<AArenaState>();
        FCollisionQueryParams Q(SCENE_QUERY_STAT(RemoteWall),false,&Hero);
        for(int32 I=0;I<48;++I){
            const FRotator R(-3.,I*7.5,0.);
            const FVector D=R.Vector();
            FHitResult Hit;
            // Foundry builds its solid wall panels on AArenaState with
            // BlockAllDynamic. Never accept arbitrary dynamic props or pawns.
            if(!W.LineTraceSingleByChannel(Hit,Origin,Origin+D*4000.,ECC_Visibility,Q) ||
               Hit.Distance<500.f || !Hit.GetComponent() ||
               (Hit.GetActor()!=State && Hit.GetComponent()->GetCollisionObjectType()!=ECC_WorldStatic) ||
               FMath::Abs(Hit.ImpactNormal.Z)>.5 || FVector::DotProduct(D,Hit.ImpactNormal)>-.65 ||
               FVector::DotProduct(D,(Guest.GetActorLocation()-Origin).GetSafeNormal())>.65) continue;
            ++Walls;
            int32 ClearSides=0;
            for(double Angle:{-66.,66.,-78.,78.}){
                const FVector Side=Origin+D*25.+D.RotateAngleAxis(Angle,FVector::UpVector)*240.;
                if(W.LineTraceTestByChannel(Origin,Side,ECC_Visibility,Q) ||
                   W.LineTraceTestByChannel(Side,Origin+D*95.-FVector::UpVector*32.,ECC_Visibility,Q)) continue;
                ++ClearSides;
            }
            if(!ClearSides) continue;
            ++Choices;
            const double Score=FMath::Min(1500.,double(Hit.Distance))+ClearSides*350.;
            if(Score>Best){Best=Score;Aim=R;SelectedHit=Hit;}
        }
        UE_LOG(LogTemp,Display,TEXT("REMOTE wall walls=%d choices=%d component=%s range=%.2f"),
            Walls,Choices,*GetNameSafe(SelectedHit.GetComponent()),SelectedHit.Distance);
        return Best>0.;
    }

    void Direct(UWorld* W,ELevelTick,float)
    {
        if(Done || !W || W->WorldType!=EWorldType::Game ||
           (W->GetNetMode()!=NM_ListenServer && W->GetNetMode()!=NM_Client)) return;
        Host=W->GetNetMode()==NM_ListenServer;
        if(Host && Released && Seen(TEXT("done"))) return Stop(TEXT("complete"));
        if(FPlatformTime::Seconds()-Launch>120.) return Stop(TEXT("timeout"));
        auto* S=W->GetGameState<AArenaState>();
        auto* PC=W->GetFirstPlayerController();
        auto* Me=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        if(!S || !S->Ready || !Me || !Me->Scorecard() || !Me->IsLocallyControlled()) return;
        if(!Host) Me->bReduced=Reduced;
        AArenaRunner* Peer=nullptr;
        for(const auto& Card:S->PlayerArray)
            if(Card && Card!=Me->Scorecard()) Peer=Cast<AArenaRunner>(Card->GetPawn());
        if(!Peer || !Peer->Scorecard() || Peer->IsLocallyControlled() || S->PlayerArray.Num()!=2) return;
        if(S->bLobbyOpen){
            if(!Voted && (!Host || Peer->Scorecard()->bLobbyReady)){
                Me->FrontAction(0,1);
                Voted=true;
            }
            return;
        }
        if(!S->bFromLobby || !S->bHumansOnly || S->Warmup>0 || Me->bMenu || Me->bFrontFocus ||
           !S->Playlist.Len()) return;
        if((Launcher() || Moving) && !Host && Camera.IsValid()){
            if(PC->GetViewTarget()!=Camera.Get()) return Stop(TEXT("lost side camera"));
        }else if(PC->GetViewTarget()!=Me) return;
        if(S->Playlist!="DM" && S->Playlist!="INSTAGIB" && S->Playlist!="INSTAFREEZE")
            return Stop(TEXT("wrong match"));
        if(Moving && (Launcher() || S->Layout!="Foundry" || ArenaCatalog::IsCircuit(S)))
            return Stop(TEXT("wrong moving match"));
        if(Launcher() && (S->Playlist!="DM" || S->Layout!="Foundry" || ArenaCatalog::IsCircuit(S)!=Circuit()))
            return Stop(TEXT("wrong launcher match"));
        auto* Hero=Host?Me:Peer;
        auto* Guest=Host?Peer:Me;
        auto* Gear=Hero->FindComponentByClass<UArenaGear>();
        if(!Gear || !Hero->Eyes || !Hero->Wounds.Life) return;
        if(Id==INDEX_NONE){
            if(Hero->Health<=0 || Guest->Health<=0 || Hero->Frozen || Guest->Frozen) return;
            // The pad mask first becomes live in GearPool's component tick
            // after warmup. Let that tick complete before testing its bit.
            if(Launcher() && Host && ReadyAt==0.){ ReadyAt=W->GetTimeSeconds()+.1; return; }
            if(Launcher() && Host && W->GetTimeSeconds()<ReadyAt) return;
            Id=Hero->Scorecard()->GetPlayerId();
            Life=Hero->Wounds.Life;
            if(!Host && !Seen(TEXT("aim"))){ Id=INDEX_NONE; return; }
            Shooter=Hero; Other=Guest; Health=Guest->Health;
            Goal=Circuit()?2:S->Playlist=="DM"?3:1;
            Deadline=Hero->LastAccepted;
            ReadyAt=W->GetTimeSeconds()+.55;
            InitialSequence=Gear->ShotSequence();
            UE_LOG(LogTemp,Display,TEXT("REMOTE ready role=%s mode=%s id=%d life=%u guest=%d"),
                Host?TEXT("host"):TEXT("observer"),*S->Playlist,Id,Life,Guest->Scorecard()->GetPlayerId());
            if(Host){
                if(!Wall(*W,*Hero,*Guest)) return Stop(TEXT("no safe wall"));
                if(Launcher()) return VisitPad(*S,*Hero,*Gear);
                PC->SetControlRotation(Aim);
                Key(*PC,EKeys::One,true);
                return;
            }
        }
        if(Hero!=Shooter.Get() || Guest!=Other.Get() || Hero->Scorecard()->GetPlayerId()!=Id ||
           Hero->Wounds.Life!=Life || Hero->Health<=0 || Guest->Health<Health || Guest->Frozen ||
           Hero->Frozen || S->Winner>=0) return Stop(TEXT("life or target changed"));
        if(!Host) return;
        if(Collecting){
            VisitPad(*S,*Hero,*Gear);
            if(!Done && !Collecting){
                Key(*PC,SlotKey(),true);
                UE_LOG(LogTemp,Display,TEXT("REMOTE input %s down"),*SlotKey().ToString());
            }
            return;
        }
        PC->SetControlRotation(Aim);
        if(!Selected){
            Key(*PC,SlotKey(),false);
            if(Launcher()) UE_LOG(LogTemp,Display,TEXT("REMOTE input %s up"),*SlotKey().ToString());
            Selected=true;
        }
        if(W->GetTimeSeconds()<ReadyAt) return;
        if(Gear->ConfirmedSlot()!=Slot() || Gear->DisplaySlot()!=Slot()) return Stop(TEXT("slot"));
        if(ReadyAt>0.){
            ReadyAt=0.;
            if(!Mark(TEXT("aim"))) return Stop(TEXT("aim signal"));
            UE_LOG(LogTemp,Display,TEXT("REMOTE aim id=%d life=%u yaw=%.3f pitch=%.3f"),Id,Life,Aim.Yaw,Aim.Pitch);
        }
        if(Circuit()) return FireCircuit(*PC,*Hero,*Gear);
        if(Hero->LastAccepted!=Deadline){
            if(!Pressed || Released) return Stop(TEXT("unexpected shot"));
            Deadline=Hero->LastAccepted;
            ++Accepted;
            if(Moving){
                const double Speed=Hero->GetVelocity()|Stride;
                const double Offset=(Hero->GetActorLocation()-Home)|Stride;
                UE_LOG(LogTemp,Display,TEXT("REMOTE strafe n=%d speed=%.3f offset=%.3f"),Accepted,Speed,Offset);
                if(Speed<50. || Offset<25.) return Stop(TEXT("shot without strafe"));
                // Release after the first shot. For Pulse the player carries
                // momentum through the rest of the burst under normal drag.
                if(Accepted==1){
                    Key(*PC,EKeys::A,false);
                    UE_LOG(LogTemp,Display,TEXT("REMOTE input A up"));
                }
            }
            if(Vortex){
                const int32 Ammo=Gear->Charges(Slot());
                if(Ammo!=ArenaCatalog::Base[Slot()].MaxCharge-Accepted) return Stop(TEXT("wrong Vortex debit"));
                UE_LOG(LogTemp,Display,TEXT("REMOTE accepted n=%d id=%d life=%u slot=%d deadline=%.6f alt=0 ammo=%d"),
                    Accepted,Id,Life,int32(Slot()),Deadline,Ammo);
            }else UE_LOG(LogTemp,Display,TEXT("REMOTE accepted n=%d id=%d life=%u slot=0 deadline=%.6f"),Accepted,Id,Life,Deadline);
        }
        if(!Pressed && Seen(TEXT("fire"))){
            if(Moving){
                if(!Strafing){
                    Home=Hero->GetActorLocation();
                    Stride=-FRotator(0.,Aim.Yaw,0.).RotateVector(FVector::RightVector);
                    StrafeTime=W->GetTimeSeconds();
                    Strafing=true;
                    Key(*PC,EKeys::A,true);
                    UE_LOG(LogTemp,Display,TEXT("REMOTE input A down"));
                    return;
                }
                if(W->GetTimeSeconds()-StrafeTime>.5) return Stop(TEXT("strafe blocked"));
                if(((Hero->GetActorLocation()-Home)|Stride)<25. || (Hero->GetVelocity()|Stride)<300.) return;
            }
            Key(*PC,EKeys::LeftMouseButton,true);
            Pressed=true;
            UE_LOG(LogTemp,Display,TEXT("REMOTE input LMB down"));
        }else if(Pressed && !Released && Accepted==Goal){
            Key(*PC,EKeys::LeftMouseButton,false);
            Released=true;
            UE_LOG(LogTemp,Display,TEXT("REMOTE input LMB up"));
        }
    }

    // Sample the drawn stock material and the actual child rotation. The
    // charge and release state replicates independently of action audio.
    bool CheckVault(const UArenaGear& Gear,const UStaticMeshComponent& Action,const FLinearColor& Signal)
    {
        const auto Load=Gear.LoadCue();
        const auto& Pose=Action.GetRelativeTransform();
        const FVector Pivot(0,0,-1.62),Up=Pose.GetRotation().GetAxisZ();
        const double Angle=FMath::RadiansToDegrees(FMath::Atan2(-Up.Y,Up.Z));
        UE_LOG(LogTemp,Display,TEXT("REMOTE vault f=%d count=%d release=%d collar=%.4f"),
            Frame,int32(Load.Count),int32(Load.Released),Angle);
        if(Load.Grenades || !Signal.Equals(FLinearColor(float(Load.Count),0,0),.001f) ||
           !Pose.GetRotation().GetAxisX().Equals(FVector::ForwardVector,.001) ||
           !Pose.TransformPosition(Pivot).Equals(Pivot,.01) || !Pose.GetScale3D().Equals(FVector::OneVector,.001) ||
           Accepted<0 || Accepted>(Reduced?0:Charging?2:1) || Angle<LastAngle-.02 || Angle>60.*Accepted+.02 ||
           (Frame<30 && (Accepted || Load.Count))) return false;
        LastAngle=Angle;
        const int32 Step=Charging?1:0;
        if(Angle>60.*Step+1. && Angle<60.*(Step+1)-1.) Turning[Step]=true;
        if(Load.Released){
            if(Load.Count!=(Charging?5:1) || (Charging && LoadPeak!=4)) return false;
            if(Charging) FullSeen=true;
            else PrimeSeen=true;
        }else if(Load.Count){
            if(!Charging || FullSeen || Load.Count<LoadPeak || Load.Count>LoadPeak+1 || Load.Count>4) return false;
            LoadPeak=Load.Count;
        }
        // A full-effects index settles one sector farther round the bore.
        // Reduced observers retain the load display but never animate.
        const bool Rest=Reduced || (Accepted==Step+1 && Turning[Step] && FMath::Abs(Angle-60.*Accepted)<.02);
        Settled=(Charging?FullSeen:PrimeSeen) && !Load.Count && Rest?Settled+1:0;
        return true;
    }

    bool CheckWisp(const UArenaGear& Gear,const UStaticMeshComponent& Action,const FLinearColor& Signal)
    {
        const auto Load=Gear.LoadCue();
        const auto& Pose=Action.GetRelativeTransform();
        const FVector Pivot(0,0,-.59),Up=Pose.GetRotation().GetAxisZ();
        const double Angle=FMath::RadiansToDegrees(FMath::Atan2(-Up.Y,Up.Z));
        LastAngle+=FMath::FindDeltaAngleDegrees(LastAngle,Angle);
        UE_LOG(LogTemp,Display,TEXT("REMOTE wisp f=%d count=%d release=%d grenades=%d drum=%.4f"),
            Frame,int32(Load.Count),int32(Load.Released),int32(Load.Grenades),LastAngle);
        if(!Signal.Equals(FLinearColor(float(Load.Count),0,0),.001f) ||
           !Pose.GetRotation().GetAxisX().Equals(FVector::ForwardVector,.001) ||
           !Pose.TransformPosition(Pivot).Equals(Pivot,.01) || !Pose.GetScale3D().Equals(FVector::OneVector,.001) ||
           (Frame<30 && (Load.Count || Accepted))) return false;
        if(Load.Released){
            if(Load.Count!=(Charging?3:6) || Load.Grenades!=Charging) return false;
            if(Charging) FullSeen=true;
            else PrimeSeen=true;
        }
        const bool Rest=Reduced || (Accepted==(Charging?2:1) && FMath::Abs(LastAngle-(Charging?420.:360.))<.02);
        Settled=(Charging?FullSeen:PrimeSeen) && !Load.Count && Rest?Settled+1:0;
        return true;
    }

    bool CheckVortex(const UStaticMeshComponent& Action)
    {
        const auto& Pose=Action.GetRelativeTransform();
        const FVector Pivot(0,0,-4.8),Up=Pose.GetRotation().GetAxisZ();
        const double Angle=LastAngle+FMath::FindDeltaAngleDegrees(LastAngle,FMath::RadiansToDegrees(FMath::Atan2(-Up.Y,Up.Z)));
        UE_LOG(LogTemp,Display,TEXT("REMOTE vortex f=%d drum=%.4f"),Frame,Angle);
        if(!Pose.GetRotation().GetAxisX().Equals(FVector::ForwardVector,.001) ||
           !Pose.TransformPosition(Pivot).Equals(Pivot,.01) || !Pose.GetScale3D().Equals(FVector::OneVector,.001) ||
           Accepted<0 || Accepted>(Reduced?0:Goal) || Angle<LastAngle-.02 || Angle>60.*Accepted+.02 ||
           (Frame<30 && Accepted)) return false;
        LastAngle=Angle;
        const bool Rest=Reduced || (Accepted==Goal && FMath::Abs(Angle-60.*Goal)<.02);
        Settled=SeenFlights.Num()==Goal && Rest?Settled+1:0;
        return true;
    }

    // Pulse has a free-moving 9 x .24 cm gold glint, not a beam across
    // the muzzle. Sample the real registered component independently of
    // PULSE_DRAW's path, including a glint already outside the side crop.
    void RecordGlint(AArenaState& State) const
    {
        for(const auto* Part:TInlineComponentArray<UStaticMeshComponent*>(&State)){
            if(!Part->IsRegistered() || !Part->IsVisible() || Part->bHiddenInGame || Part->bOnlyOwnerSee ||
               Part->GetStaticMesh()!=State.Block.Get() || Part->IsCollisionEnabled()) continue;
            const FVector Size=Part->GetComponentScale()*100.;
            if(Size.X<=0. || Size.X>9.01 || FMath::Abs(Size.Y-Size.X*(.24/9.))>.0001 ||
               FMath::Abs(Size.Z-.44*Size.Y)>.0001) continue;
            auto* Paint=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
            if(!Paint || !Paint->K2_GetVectorParameterValue(TEXT("Tint")).Equals(FLinearColor(1.f,.74f,.28f),.001f)) continue;
            const FVector At=Part->GetComponentLocation(),Axis=Part->GetForwardVector();
            UE_LOG(LogTemp,Display,TEXT("REMOTE glint engine=%llu at=%.5f,%.5f,%.5f dir=%.8f,%.8f,%.8f length=%.4f"),
                uint64(GFrameCounter),At.X,At.Y,At.Z,Axis.X,Axis.Y,Axis.Z,Size.X);
        }
    }

    void Capture(UWorld* W,ELevelTick,float Dt)
    {
        auto* Pawn=Shooter.Get();
        auto* Guest=Other.Get();
        if(Done || Host || !W || !Pawn || W!=Pawn->GetWorld() || W->GetTimeSeconds()<ReadyAt) return;
        auto* S=W->GetGameState<AArenaState>();
        auto* G=Pawn->FindComponentByClass<UArenaGear>();
        if(!S || W->GetNetMode()!=NM_Client || !G || !Guest || !Guest->Eyes || !Guest->IsLocallyControlled() ||
           Guest->bReduced!=Reduced || !Pawn->Scorecard() || Pawn->Scorecard()->GetPlayerId()!=Id ||
           Pawn->IsLocallyControlled() || Pawn->Wounds.Life!=Life || S->Warmup>0 || S->bLobbyOpen ||
           S->Winner>=0 || Guest->Frozen || Guest->Health<Health || Pawn->Frozen || Pawn->Health<=0)
            return Stop(TEXT("invalid remote state"));
        auto& World=*W;
        auto& Hero=*Pawn;
        const auto& Gear=*G;
        const auto& Item=ArenaCatalog::View(S,Slot(),ArenaCatalog::Kit(Pawn));
        constexpr int32 Width=1280,Height=720;
        if(!Camera.IsValid() && !Frame){
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto* NewCam=W->SpawnActor<ASceneCapture2D>(FVector::ZeroVector,FRotator::ZeroRotator,Params);
            if(!NewCam) return Stop(TEXT("camera spawn"));
            auto* CaptureLens=NewCam->GetCaptureComponent2D();
            auto* Target=NewObject<UTextureRenderTarget2D>(NewCam);
            Target->RenderTargetFormat=RTF_RGBA8_SRGB;
            Target->ClearColor=FLinearColor::Black;
            Target->InitAutoFormat(Width,Height);
            Target->UpdateResourceImmediate(true);
            CaptureLens->TextureTarget=Target;
            CaptureLens->bCaptureEveryFrame=false;
            CaptureLens->bCaptureOnMovement=false;
            CaptureLens->bAlwaysPersistRenderingState=true;
            CaptureLens->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
            Camera=NewCam;
            Film.Reset(IFileManager::Get().CreateFileWriter(*(Dir/TEXT("observer.bgra"))));
            if(!Film) return Stop(TEXT("output"));
            Start=W->GetTimeSeconds();
        }
        auto* Cam=Camera.Get();
        auto* Lens=Cam?Cam->GetCaptureComponent2D():nullptr;
        const auto* Rig=Hero.GetMesh();
        const auto* Mount=Gear.HeldFor(uint8(Item.Form));
        auto Visible=[](const UPrimitiveComponent* Part){
            return IsValid(Part) && Part->IsRegistered() && Part->IsVisible() &&
                !Part->bOnlyOwnerSee && Part->bOwnerNoSee &&
                Part->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson;
        };
        if(!Lens || Lens->GetViewOwner() || Hero.IsHidden() ||
            !Visible(Rig) || !Rig->GetSkeletalMeshAsset() || Rig->GetBoneIndex(TEXT("head"))==INDEX_NONE ||
            !Visible(Mount) || Mount->GetAttachParent()!=Rig || Gear.ConfirmedSlot()!=Slot() ||
            !ArenaMechanismProof::Complete(Mount)) return Stop(TEXT("missing shooter assembly"));
        const auto Socket=Mount->GetAttachSocketName();
        if(Socket!=TEXT("hand_r") && Socket!=TEXT("lowerarm_r")) return Stop(TEXT("missing shooter grip"));
        const UStaticMeshComponent *Stock=nullptr,*Action=nullptr;
        for(const USceneComponent* Child:Mount->GetAttachChildren()){
            const auto* Mesh=Cast<UStaticMeshComponent>(Child);
            if(!Mesh) continue;
            if(Mesh->ComponentHasTag(TEXT("ArenaCollector"))) Stock=Mesh;
            if(Mesh->ComponentHasTag(TEXT("ArenaMechanism"))) Action=Mesh;
        }
        if(!Visible(Stock) || !Visible(Action) || !Stock->DoesSocketExist(TEXT("Muzzle")) ||
           Stock->GetStaticMesh()->GetOutermost()->GetName()!=Item.Collector)
            return Stop(TEXT("incorrect shooter stock or action"));
        const int32 Ion=Stock->GetMaterialIndex(TEXT("Ion"));
        auto* Meter=Ion==INDEX_NONE?nullptr:Cast<UMaterialInstanceDynamic>(Stock->GetMaterial(Ion));
        if(!Meter) return Stop(TEXT("missing shooter signal"));
        const FLinearColor Signal=Meter->K2_GetVectorParameterValue(TEXT("Signal"));
        const FVector Stroke=Action->GetRelativeLocation();
        const FVector Head=Rig->GetBoneLocation(TEXT("head"));
        const FVector Grip=Rig->GetBoneLocation(Socket);
        const FVector Tip=Item.Form==ArenaCatalog::EForm::Sleeve?
            Action->GetComponentTransform().TransformPosition(Moving?
                Stock->GetSocketTransform(TEXT("Muzzle"),RTS_Component).GetLocation():ArenaView::Muzzle(Item.Form)):
            Stock->GetSocketLocation(TEXT("Muzzle"));
        const FVector Center=Stock->Bounds.Origin;
        // Vortex has a rocket jet but no separate translucent flash card.
        if(Vortex && Gear.RemoteFlashSection()!=INDEX_NONE) return Stop(TEXT("unexpected Vortex flash"));
        if(Moving && Item.Form!=ArenaCatalog::EForm::Pulse && Gear.RemoteFlashSection()!=INDEX_NONE)
            return Stop(TEXT("unexpected rail flash"));
        if(Item.Form==ArenaCatalog::EForm::Pulse || (Circuit() && Preroll>=30)){
            // Remaining time is decremented after the section is shown.
            // Probe the rendered card itself, even on a long frame.
            const int32 Section=Gear.RemoteFlashSection();
            if(Section<0 || Section>=Mount->GetNumSections()) return Stop(TEXT("no flash section"));
            const auto* Flash=const_cast<UProceduralMeshComponent*>(Mount)->GetProcMeshSection(Section);
            if(!Flash || Flash->ProcVertexBuffer.Num()!=12) return Stop(TEXT("no flash geometry"));
            const auto& Space=Mount->GetComponentTransform();
            const FVector Axis=Space.GetUnitAxis(EAxis::X);
            FVector Avg=FVector::ZeroVector;
            double Near=1.e6,Far=-1.e6;
            for(const auto& V:Flash->ProcVertexBuffer){
                const FVector Delta=Space.TransformPosition(V.Position)-Tip;
                const double Along=Delta|Axis;
                Avg+=Delta-Axis*Along;
                Near=FMath::Min(Near,Along);
                Far=FMath::Max(Far,Along);
            }
            UE_LOG(LogTemp,Display,TEXT("REMOTE flash f=%d visible=%d radial=%.4f near=%.4f far=%.4f"),
                Frame,int32(Flash->bSectionVisible),Avg.Size()/12.,Near,Far);
        }
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(RemoteCamera),false,&Hero);
        Lens->FOVAngle=48.f;
        const double Focal=Width*.5/FMath::Tan(FMath::DegreesToRadians(24.));
        auto Pixel=[&](const FVector& P){
            const FVector D=(Look-Eye).Rotation().UnrotateVector(P-Eye);
            return FVector2D(640,360)+FVector2D(D.Y,-D.Z)*(Focal/FMath::Max(1.,D.X));
        };
        double Span=0.;
        auto Clear=[&](){
            Span=(Pixel(Tip)-Pixel(Grip)).Size();
            if(!FMath::IsFinite(Span) || Span<170.) return false;
            for(const FVector& P:{Head,Grip,Tip,Center,Action->Bounds.Origin}){
                const FVector2D UV=Pixel(P);
                if(UV.X<48 || UV.X>Width-48 || UV.Y<64 || UV.Y>Height-64 ||
                   World.LineTraceTestByChannel(Eye,P,ECC_Visibility,Query)) return false;
            }
            return true;
        };
        if(!Frame && !Preroll){
            // Leave space beyond the socket for the first travelling samples.
            Look=Launcher()?FMath::Lerp(Head,Tip,.80):FMath::Lerp(Head,Center,.6)-FVector::UpVector*4.;
            const FVector Forward=Hero.GetActorForwardVector().GetSafeNormal2D();
            auto Select=[&](){
                if(Moving){
                    ObserverStart=Guest->GetActorLocation();
                    Stride=Forward.RotateAngleAxis(-90.,FVector::UpVector);
                    Home=Rig->GetComponentLocation();
                    // Frame the full strafe once. The camera never follows the shooter.
                    Look=(Head+Tip)*.5+Stride*65.;
                    for(double Angle:{-74.,-82.,-66.}){
                        Eye=Look+Forward.RotateAngleAxis(Angle,FVector::UpVector)*320.+FVector::UpVector*23.;
                        if(Clear()) return true;
                    }
                    return false;
                }
                for(double Angle:{-66.,66.,-78.,78.,-53.,53.})
                    for(double Range:{216.,184.,255.}){
                        const double Side=Launcher()?(Angle==-66.?86.:Angle==66.?-86.:-Angle):Angle;
                        Eye=Look+Forward.RotateAngleAxis(Side,FVector::UpVector)*Range+FVector::UpVector*(Launcher()?12.:24.);
                        if(Clear()) return true;
                    }
                return false;
            };
            if(!Select()) return Stop(TEXT("no clear camera"));
            Cam->SetActorLocationAndRotation(Eye,(Look-Eye).Rotation());
            Lens->PostProcessSettings=Guest->Eyes->PostProcessSettings;
            Lens->PostProcessBlendWeight=Guest->Eyes->PostProcessBlendWeight;
            // FLaunchFrame queries the first local player, not the render target.
            if(Launcher() || Moving) W->GetFirstPlayerController()->SetViewTarget(Cam);
        }
        const auto& PP=Lens->PostProcessSettings;
        if(!Clear() || (PP.bOverride_AutoExposureMethod && PP.AutoExposureMethod==EAutoExposureMethod::AEM_Manual))
            return Stop(TEXT("framing or exposure"));
        ArenaReelTextures::StreamingView(W,Eye,Width,Lens->FOVAngle);
        if(Launcher()){
            const FString IdSuffix=Stock->GetStaticMesh()->GetName().RightChop(3);
            const int32 BodyWidth=ArenaReelTextures::Resident(*Stock,IdSuffix);
            const int32 RotorWidth=ArenaReelTextures::Resident(*Action,IdSuffix);
            if(Preroll<30){
                if(!Preroll) UE_LOG(LogTemp,Display,TEXT("REMOTE cold body=%d rotor=%d"),BodyWidth,RotorWidth);
                ++Preroll;
                Lens->CaptureScene();
                return;
            }
            UE_LOG(LogTemp,Display,TEXT("REMOTE atlas f=%d body=%d rotor=%d"),Frame,BodyWidth,RotorWidth);
            if(!BodyWidth || !RotorWidth) return Stop(TEXT("incomplete remote atlas"));
            if(!Frame) Start=W->GetTimeSeconds();
        }
        UTextureRenderTarget2D* RT=Lens->TextureTarget;
        if(!RT) return Stop(TEXT("target"));
        if(Moving){
            const FVector Root=Rig->GetComponentLocation();
            const FVector2D Face=Pixel(Head);
            const double HeadPx=(Pixel(Tip)-Face).Size();
            const double Depth=(Tip-Eye)|(Look-Eye).GetSafeNormal();
            if(!Guest->GetActorLocation().Equals(ObserverStart,1.) || !Lens->GetComponentLocation().Equals(Eye,.01) ||
               !Lens->GetForwardVector().Equals((Look-Eye).GetSafeNormal(),.001) ||
               Rig->IsBoneHidden(Rig->GetBoneIndex(TEXT("head"))) || HeadPx<160. || Depth<=0. ||
               Rig->bHiddenInGame || Stock->bHiddenInGame || Action->bHiddenInGame || Mount->bHiddenInGame)
                return Stop(TEXT("moving camera or obscured shooter"));
            // Use the visible (network smoothed) skeleton, not capsule velocity.
            UE_LOG(LogTemp,Display,TEXT("REMOTE motion f=%d engine=%llu offset=%.4f step=%.4f tipStep=%.4f depth=%.4f headPx=%.3f"),
                Frame,uint64(GFrameCounter),(Root-Home)|Stride,Frame?((Root-PreviousRoot)|Stride):0.,
                Frame?FVector::Dist(Tip,PreviousTip):0.,Depth,HeadPx);
            PreviousRoot=Root;
            PreviousTip=Tip;
            if(Item.Form==ArenaCatalog::EForm::Pulse && Frame>=30) RecordGlint(*S);
        }
        if(Launcher()){
            auto* Viewer=W->GetFirstPlayerController();
            if(!Viewer || Viewer->GetViewTarget()!=Cam) return Stop(TEXT("missing launch observer"));
            FVector ViewEye;
            FRotator Facing;
            Viewer->GetPlayerViewPoint(ViewEye,Facing);
            if(!ViewEye.Equals(Eye,.1) || !Facing.Vector().Equals((Look-Eye).GetSafeNormal(),.001) ||
               S->RemoteOrbs.Num()!=S->OrbPositions.Num()) return Stop(TEXT("launch observer mismatch"));
            // Sample after all proxy updates, immediately before CaptureScene.
            // The replicated center is simulation data, not the rendered shell.
            for(int32 I=0;I<S->OrbPositions.Num();++I){
                const auto& Orb=S->OrbPositions[I];
                if(SeenFlights.Contains(Orb.Id)) continue;
                // A split droplet is a contact effect, never a new barrel exit.
                if(Vault && Orb.Kind==Slot() && (Orb.StyleFlags&2) && Orb.LaunchPlayer==INDEX_NONE) continue;
                const auto* Core=S->RemoteOrbs[I].Get();
                const bool Alt=(Orb.StyleFlags&1)!=0;
                if(Orb.Kind!=Slot() || Orb.LaunchPlayer!=Id || Orb.Field || Orb.StyleFlags>1 || (Alt && Vortex) ||
                   !IsValid(Core) || Core->GetOwner()!=S || !Core->GetStaticMesh() ||
                   (!Vault && Core->GetStaticMesh()->GetName()!=(Alt?TEXT("SM_Proj_Grenade"):TEXT("SM_Proj_Rocket"))))
                    return Stop(TEXT("wrong launcher proxy"));
                const UProceduralMeshComponent* Trim=nullptr;
                for(const USceneComponent* Child:Core->GetAttachChildren())
                    if(Child && Child->ComponentHasTag(TEXT("ArenaProjectileChassis"))) Trim=Cast<UProceduralMeshComponent>(Child);
                if(!IsValid(Trim) || Trim->ComponentHasTag(TEXT("ArenaLaunchProxy"))!=Vault)
                    return Stop(TEXT("wrong projectile chassis"));
                // Vault's actual shell is the procedural component. Its carrier
                // sphere stays hidden and does not supply the visible scale.
                const UPrimitiveComponent* Shell=Core;
                if(Vault) Shell=Trim;
                const FVector At=Shell->GetComponentLocation(),Size=Shell->GetComponentScale();
                const FVector2D UV=Pixel(At);
                auto Drawn=[](const UPrimitiveComponent* C){
                    return IsValid(C) && C->IsRegistered() && C->IsVisible() && !C->bHiddenInGame && !C->bOnlyOwnerSee;
                };
                const bool Lit=(Vault?!Core->IsVisible() && Core->IsRegistered():Drawn(Core)) &&
                    Drawn(Trim) && Trim->GetNumSections()>0 && Trim->IsMeshSectionVisible(0) &&
                    Trim->GetComponentScale().Equals(Size,.001) && Trim->GetComponentLocation().Equals(Core->GetComponentLocation(),.01) &&
                    UV.X>=0 && UV.X<Width && UV.Y>=0 && UV.Y<Height && !World.LineTraceTestByChannel(Eye,At,ECC_Visibility,Query);
                const double GapPx=(UV-Pixel(Tip)).Size(),HeadPx=(UV-Pixel(Head)).Size();
                const double Depth=(At-Eye)|Facing.Vector();
                // Minimum projected transverse diameter of the modeled central
                // lobe or the 12.4 cm Vortex jet. This is not a pixel count.
                const double Diameter=(Vault?12.8*(Alt?1.35:1.):12.4)*Size.X*Focal/FMath::Max(1.,Depth);
                if(!Wisp) UE_LOG(LogTemp,Display,TEXT("REMOTE projection f=%d id=%u gapPx=%.4f headPx=%.4f diameterPx=%.4f"),
                    Frame,uint32(Orb.Id),GapPx,HeadPx,Diameter);
                UE_LOG(LogTemp,Display,TEXT("REMOTE proxy f=%d id=%u owner=%d alt=%d at=%.5f,%.5f,%.5f scale=%.6f visible=%d gap=%.4f engine=%llu object=%u"),
                    Frame,uint32(Orb.Id),Orb.LaunchPlayer,int32(Alt),At.X,At.Y,At.Z,Size.X,int32(Lit),FVector::Dist(At,Tip),uint64(GFrameCounter),Core->GetUniqueID());
                if(!Lit || !Size.Equals(FVector(.10),.001) || FVector::Dist(At,Tip)>4.)
                    return Stop(TEXT("launch proxy off muzzle or hidden"));
                if(!Wisp && (GapPx>36. || HeadPx<160. || Diameter<3. || Depth<=0.))
                    return Stop(TEXT("launch projection"));
                SeenFlights.Add(Orb.Id);
            }
        }
        Lens->CaptureScene();
        TArray<FColor> Pixels;
        auto* Resource=RT->GameThread_GetRenderTargetResource();
        if(!Resource || !Resource->ReadPixels(Pixels) || Pixels.Num()!=Width*Height)
            return Stop(TEXT("readback"));
        Film->Serialize(Pixels.GetData(),Pixels.Num()*sizeof(FColor));
        if(Film->IsError()) return Stop(TEXT("output full"));
        const FVector2D TipPx=Pixel(Tip),GripPx=Pixel(Grip);
        Accepted=int32(Gear.ShotSequence()-InitialSequence);
        if(Vault && (Item.Form!=ArenaCatalog::EForm::Vault || !CheckVault(Gear,*Action,Signal)))
            return Stop(TEXT("invalid Vault meter or index"));
        if(Wisp && (Item.Form!=ArenaCatalog::EForm::Wisp || !CheckWisp(Gear,*Action,Signal)))
            return Stop(TEXT("invalid Wisp meter or drum"));
        if(Vortex && (Item.Form!=ArenaCatalog::EForm::Vortex || !CheckVortex(*Action)))
            return Stop(TEXT("invalid Vortex drum"));
        UE_LOG(LogTemp,Display,TEXT("REMOTE frame f=%d t=%.6f dt=%.6f id=%d life=%u mesh=%s action=%s socket=%s stroke=%.5f,%.5f,%.5f signal=%.5f,%.5f,%.5f eye=%.6f,%.6f,%.6f look=%.6f,%.6f,%.6f fov=48 span=%.3f tip=%.6f,%.6f,%.6f tipPx=%.3f,%.3f gripPx=%.3f,%.3f seq=%u flash=%.5f reduced=%d clear=1 field=1 engine=%llu"),
            Frame,W->GetTimeSeconds()-Start,Dt,Id,Life,*Stock->GetStaticMesh()->GetName(),
            *Action->GetStaticMesh()->GetName(),*Socket.ToString(),Stroke.X,Stroke.Y,Stroke.Z,
            Signal.R,Signal.G,Signal.B,Eye.X,Eye.Y,Eye.Z,Look.X,Look.Y,Look.Z,Span,
            Tip.X,Tip.Y,Tip.Z,TipPx.X,TipPx.Y,GripPx.X,GripPx.Y,uint32(Accepted),Gear.RemoteFlashTime(),int32(Reduced),uint64(GFrameCounter));
        if(++Frame==30 && !Mark(TEXT("fire"))) return Stop(TEXT("trigger signal"));
        if(Vortex){
            if(Settled>=15 && Frame>=120) return Stop(TEXT("complete"));
            if(Frame>=480) Stop(TEXT("missing Vortex recovery"));
            return;
        }
        if(Circuit()){
            if(!Charging && Settled>=6){
                if(!Mark(TEXT("charge"))) return Stop(TEXT("charge signal"));
                Charging=true;
                Settled=0;
            }
            if(Charging && Settled>=15 && Frame>=120)
                return Stop(SeenFlights.Num()!=(Wisp?9:2)?TEXT("missing Circuit proxies"):TEXT("complete"));
            if(Frame>=480) Stop(TEXT("missing Circuit recovery"));
            return;
        }
        if(Frame==120) Stop(Accepted==(Reduced?0:Goal)?TEXT("complete"):TEXT("remote count"));
    }
};

static FDelayedAutoRegisterHelper Register(EDelayedRegisterRunPhase::EndOfEngineInit,[]{
    const TCHAR* Args=FCommandLine::Get();
    if(!FParse::Param(Args,TEXT("RemoteReel")) || !FParse::Param(Args,TEXT("game"))) return;
    static FTake Take;
    if(!FParse::Value(Args,TEXT("RemoteDir="),Take.Dir) || !FPaths::DirectoryExists(Take.Dir))
        return Take.Stop(TEXT("missing directory"));
    Take.Reduced=FParse::Param(Args,TEXT("RemoteReduced"));
    Take.Vault=FParse::Param(Args,TEXT("RemoteVault"));
    Take.Wisp=FParse::Param(Args,TEXT("RemoteWisp"));
    Take.Vortex=FParse::Param(Args,TEXT("RemoteVortex"));
    Take.Moving=FParse::Param(Args,TEXT("RemoteMoving"));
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
