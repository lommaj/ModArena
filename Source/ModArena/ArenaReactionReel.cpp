#include "ArenaMode.h"

#if WITH_EDITOR
#include "ArenaAnimInstance.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "GameFramework/HUD.h"
#include "RawIndexBuffer.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "StaticMeshResources.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "ArenaCatalog.h"
#include "ArenaAim.h"
#include "ArenaReelTextures.h"
#include "ArenaTeamBots.h"
#include "ArenaViewModel.h"
#include "ArenaGear.h"
#include "Conversion/CircuitPlay.h"
#include "Conversion/RelayMode.h"
#include "Conversion/SaltRun.h"
#include "Conversion/SaltShop.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GoreLab.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "ArenaVortexGripProof.inl"

// Review fixture for ordinary matches in every mode. The director only aims,
// pulls the trigger and, outside ice modes, cycles weapon keys and tops up health.
// Bots, damage, wounds, reactions, deaths and remains all run unmodified.
// Two synchronized streams: the player's first-person view and a side camera
// that follows whichever opponent is currently being shot.
namespace ArenaReactionReel
{
struct FReel;
static FReel* ActiveReel=nullptr;
static FReel* LaunchAudit=nullptr;

struct FReel
{
    static constexpr int32 Width=1280,Height=720;
    FDelegateHandle Tick,KnifeTick;
    FString Folder;
    int32 Frame=0,MaxFrames=2700,Warm=0;
    int32 CaptureFrame=INDEX_NONE;
    FArchive* Side=nullptr;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> WispLaunches;
    struct FLaunchSample {
        TWeakObjectPtr<UStaticMeshComponent> Core;
        TWeakObjectPtr<const USceneComponent> Visible;
        uint8 Form;
        bool Right;
    };
    TArray<FLaunchSample> Launches;
    TWeakObjectPtr<const USceneComponent> ChorusBolt;
    int32 BoltFrame=INDEX_NONE;
    uint32 BoltId=0;
    FVector BoltStart=FVector::ZeroVector;
    FDelegateHandle LaunchTick;
    static bool VisibleSwiftNail(const USceneComponent& Core,const USceneComponent& Shell)
    {
        if(!Shell.ComponentHasTag(TEXT("ArenaLaunchProxy")) || Shell.bHiddenInGame ||
           Shell.GetAttachParent()!=&Core) return false;
        // GetProcMeshSection exposes only a mutable accessor. Read the actual
        // attached geometry, including both the steel tip and the light tail.
        for(USceneComponent* Child:Core.GetAttachChildren()){
            if(Child!=&Shell) continue;
            auto* Nail=Cast<UProceduralMeshComponent>(Child);
            if(!Nail || Nail->bOwnerNoSee || Nail->GetNumSections()!=2) return false;
            for(int32 I=0;I<2;++I){
                const auto* Part=Nail->GetProcMeshSection(I);
                if(!Part || !Part->bSectionVisible || !Nail->GetMaterial(I) ||
                   Part->ProcVertexBuffer.IsEmpty() || Part->ProcIndexBuffer.IsEmpty() ||
                   !FMath::IsNearlyEqual(Part->SectionLocalBox.Min.X,I==0?-12.:-24.,.001) ||
                   !FMath::IsNearlyEqual(Part->SectionLocalBox.Max.X,I==0?22.:-10.,.001)) return false;
            }
            return true;
        }
        return false;
    }
    void CheckLaunches(UWorld* World,ELevelTick,float)
    {
        if(Launches.IsEmpty() || !World || !World->IsGameWorld() ||
           (Camera.IsValid() && Camera->GetWorld()!=World)) return;
        const auto* PC=World->GetFirstPlayerController();
        const auto* Hero=PC?Cast<AArenaRunner>(PC->GetViewTarget()):nullptr;
        for(const FLaunchSample& Sample:Launches){
            const auto* Shell=Sample.Visible.Get();
            const auto* Core=Sample.Core.Get();
            const auto* Body=Hero?Hero->FiringCollector(Sample.Form):nullptr;
            if(!Body || !Shell || !Core ||
               !PC->PlayerCameraManager || !Shell->IsVisible() || !Shell->IsRegistered()){
                UE_LOG(LogTemp,Warning,TEXT("REEL barrel unavailable f=%d form=%d"),CaptureFrame,int32(Sample.Form));
                continue;
            }
            const auto& View=PC->PlayerCameraManager->GetCameraCacheView();
            // Older stocks use the flash anchor, covered by ModArena.Gear.AllMuzzles.
            const bool Authored=Body->DoesSocketExist(TEXT("Muzzle"));
            FVector Socket=Authored?Body->GetSocketLocation(TEXT("Muzzle")):
                Body->GetComponentTransform().TransformPosition(ArenaView::Muzzle(ArenaCatalog::EForm(Sample.Form)));
            // The rim socket is six centimetres in front of the axle.
            // A detached disc must start at the hub of the seated disc.
            if(Sample.Form==uint8(ArenaCatalog::EForm::Translocator))
                Socket-=Body->GetComponentTransform().TransformVector(FVector(6.,0.,0.));
            uint32 SwiftSequence=0;
            if(Sample.Form==uint8(ArenaCatalog::EForm::Courier)){
                const auto* Gear=Hero->FindComponentByClass<UArenaGear>();
                if(!Gear || Gear->LastSwiftRight()!=Sample.Right){
                    UE_LOG(LogTemp,Warning,TEXT("REEL barrel unavailable f=%d Swift flash mismatch"),CaptureFrame);
                    continue;
                }
                SwiftSequence=Gear->SwiftSequence();
                Socket+=Body->GetComponentTransform().TransformVector(FVector(0,Gear->LastSwiftRight()?2.055:-2.055,0));
            }
            const FVector Tip=View.TransformWorldToFirstPerson(Socket,false);
            const FVector Point=Shell->GetComponentLocation();
            const double Focal=.5*Width/FMath::Tan(FMath::DegreesToRadians(.5*View.FOV));
            auto Project=[&](const FVector& At){
                const FVector V=View.Rotation.UnrotateVector(At-View.Location);
                return FVector2D(V.Y,-V.Z)*(Focal/FMath::Max(1.,V.X));
            };
            const double Depth=(Point-View.Location)|View.Rotation.Vector();
            if(ChorusSurface() && Sample.Form==uint8(ArenaCatalog::EForm::Chorus)){
                ChorusBolt=Sample.Visible;
                BoltId=Core->GetUniqueID();
                BoltFrame=CaptureFrame;
                BoltStart=Point;
            }
            if(Swift && Sample.Form==uint8(ArenaCatalog::EForm::Courier)){
                if(!VisibleSwiftNail(*Core,*Shell)){
                    UE_LOG(LogTemp,Warning,TEXT("REEL barrel unavailable f=%d Swift geometry"),CaptureFrame);
                    continue;
                }
                const auto XY=Project(Point);
                UE_LOG(LogTemp,Display,TEXT("REEL nail f=%d engine=%llu id=%u carrier=%s proxy=SteelGlow port=%d seq=%u tip=%.4f,%.4f,%.4f xy=%.3f,%.3f"),
                    CaptureFrame,uint64(GFrameCounter),Core->GetUniqueID(),*GetNameSafe(Core->GetStaticMesh()),
                    int32(Sample.Right),SwiftSequence,Point.X,Point.Y,Point.Z,XY.X,XY.Y);
            }
            UE_LOG(LogTemp,Display,TEXT("REEL barrel f=%d mesh=%s id=%u gapCm=%.4f gapPx=%.3f depth=%.3f focal=%.2f scale=%.6f engine=%llu socket=%d"),
                CaptureFrame,*GetNameSafe(Body->GetStaticMesh()),Core->GetUniqueID(),FVector::Dist(Point,Tip),
                (Project(Point)-Project(Tip)).Size(),Depth,Focal,Shell->GetComponentScale().X,uint64(GFrameCounter),int32(Authored));
        }
        Launches.Reset();
    }
    TWeakObjectPtr<ASceneCapture2D> Camera;
    TWeakObjectPtr<UTextureRenderTarget2D> Target;
    // Current subject: a pawn opponent or a snapshot rig opponent.
    TWeakObjectPtr<AArenaRunner> Runner;
    int32 RigIndex=INDEX_NONE;
    TWeakObjectPtr<USkeletalMeshComponent> Watch;
    TWeakObjectPtr<AImpactRig> SubjectRig;
    int32 SubjectLife=-1;
    uint16 SeenSerial=0;
    int32 SeenHealth=100;
    double DeadAt=-1.,LostSince=-1.,ChoseAt=0.,NextKey=6.,NextZone=0.,LastFire=0.;
    int32 Zone=0,Key=0,Hits=0,Deaths=0,Subjects=0,Teleports=0;
    uint32 ArmedLife=MAX_uint32;
    int32 FocusKey=0,Accepted=0,Stray=0;
    FString SurfaceArena;
    bool RailSurface=false;
    bool RailCycle=false;
    bool OwnerOptics=false;
    int32 OwnerShot=INDEX_NONE;
    int32 SurfaceRound=INDEX_NONE;
    TWeakObjectPtr<APlayerController> FocusController;
    TWeakObjectPtr<AArenaRunner> FocusOwner;
    static constexpr int32 FluxKey=4;
    bool Circuit=false,RightHeld=false;
    int32 ReleasedFrame=INDEX_NONE;
    bool Hammer() const { return Circuit && FocusKey==CircuitPlay::ImpactHammer+1; }
    bool Beacon() const { return Circuit && FocusKey==CircuitPlay::Translocator+1; }
    bool BeaconSurface() const { return Beacon() && !SurfaceArena.IsEmpty(); }
    TWeakObjectPtr<UStaticMeshComponent> BeaconCore;
    TWeakObjectPtr<const USceneComponent> BeaconPivot;
    TWeakObjectPtr<const UStaticMeshComponent> FlyingDisc;
    FQuat PreviousDisc=FQuat::Identity;
    int32 BeaconFirst=INDEX_NONE;
    bool Close() const { return Hammer() || (!Circuit && !RelaySurface() && FocusKey==FluxKey); }
    bool Anchor=false,Swift=false,SupportHeld=false;
    FString Service;
    bool ServiceRun() const { return !Service.IsEmpty(); }
    bool ServiceTool() const { return ServiceRun() && Service!="RailPistol"; }
    bool RelaySurface() const { return Anchor || Swift || ServiceRun(); }
    uint8 RelayJob() const { return ServiceRun()?(Service=="Injector"?Relay::Mender:Relay::Engineer):Swift?Relay::Courier:Relay::Anchor; }
    int32 ServiceKit() const { return !ServiceTool()?Relay::Engineer:Relay::Count+(Service=="Injector"?4:1); }
    TWeakObjectPtr<ARelayRunner> ServiceTarget;
    int32 ServiceHP=0,ServiceArmor=0,ServiceAmmo=0,ServiceRays=0,ServiceReplies=0;
    int32 ServiceMotion=0,ServiceLight=0,ServiceFlashes=0,ServiceDraw=0;
    bool ServiceShield=false;
    FVector ServiceOrigin=FVector::ZeroVector;
    FRotator AnchorAim=FRotator::ZeroRotator;
    TWeakObjectPtr<UStaticMeshComponent> AnchorShell;
    int32 AnchorStart=INDEX_NONE,AnchorCount=0;
    bool FluxSurface() const { return !Circuit && !RelaySurface() && FocusKey==FluxKey && !SurfaceArena.IsEmpty(); }
    bool HammerSurface() const { return Hammer() && !SurfaceArena.IsEmpty(); }
    bool ContactSurface() const { return FluxSurface() || HammerSurface(); }
    int32 Reach() const { return Hammer()?CircuitPlay::Rule(CircuitPlay::ImpactHammer,AltHold).Range:ArenaCatalog::Base[FluxKey-1].BotRange; }
    enum class EDisc : uint8 { Ready, Launch, Airborne, Deployed, Recall, Returned, Recovered };
    EDisc Disc=EDisc::Ready;
    uint32 DiscId=0,DiscLife=0;
    int32 DiscFrame=INDEX_NONE;
    FVector BeforeWarp=FVector::ZeroVector;
    FRotator LaunchAim=FRotator::ZeroRotator;
    int32 SwingFrame=INDEX_NONE,SwingHP=0,Contacts=0;
    double SwingRange=0.,NextApproach=0.;
    bool Knife=false,SelectingKnife=false,KnifeHUDWasOn=false;
    TWeakObjectPtr<AHUD> KnifeHUD;
    int32 KnifeSide=0;
    FVector KnifeAxis=FVector::ZeroVector;
    int32 KnifeWarm=0,KnifeLast=INDEX_NONE,KnifeSamples=0,KnifeCycles=0,KnifeTraces=0;
    double KnifeRest=0.,KnifePeak=0.,KnifeAngle=0.,KnifeReverse=0.;
    bool Sustained=false;
    bool AltHold=false,TightInput=false;
    bool RocketHold() const { return AltHold && FocusKey==CircuitPlay::Wisp+1; }
    bool RotaryHold() const { return AltHold && FocusKey==CircuitPlay::Minigun+1; }
    int32 DrumSamples=0;
    bool BioHold() const { return AltHold && FocusKey==CircuitPlay::Vault+1; }
    bool VaultSurface() const { return Circuit && BioHold() && !SurfaceArena.IsEmpty(); }
    bool WispSurface() const { return Circuit && RocketHold() && !SurfaceArena.IsEmpty(); }
    int32 VaultHits=0,VaultLoss=0,VaultWatched=0;
    int32 BeforeAmmo=0,LastAlt=INDEX_NONE,LastCells=0,Beams=0,PreviousCells=INDEX_NONE;
    uint32 AltLife=0;
    bool Held=false,Done=false,Snap=true;
    FVector CamAt=FVector::ZeroVector;
    double StandingHips=0.;

    // An ice round may reset before the next tick. Only FreezeRunner knows the
    // real attacker. A beam can also strike someone behind the camera subject.
    void OnFreeze(AArenaRunner* Victim,AArenaRunner* Source) const
    {
        if(Done || CaptureFrame==INDEX_NONE || !Camera.IsValid() || !IsValid(Victim) || !Victim->Frozen ||
           Victim->Health>0 || Victim->GetWorld()!=Camera->GetWorld()) return;
        auto* World=Victim->GetWorld();
        const auto* State=World->GetGameState<AArenaState>();
        const auto* PC=World->GetFirstPlayerController();
        const auto* Hero=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        const auto* Me=Hero?Hero->Scorecard():nullptr;
        const auto* Other=Victim->Scorecard();
        if(!State || !State->FreezeGame() || !Me || !Other || Victim==Hero ||
           Me->IsOnlyASpectator() || Other->IsOnlyASpectator() ||
           !FMath::IsWithinInclusive(Me->Team,0,1) || Other->Team!=1-Me->Team) return;
        const auto* Attacker=IsValid(Source)?Source->Scorecard():nullptr;
        const bool Watched=Runner.Get()==Victim && SubjectLife==int32(Victim->Wounds.Life);
        UE_LOG(LogTemp,Display,TEXT("REEL freeze f=%d mine=%d watched=%d shooter=%d victim=%d round=%d"),
            CaptureFrame,int32(Source==Hero && Attacker==Me),int32(Watched),
            Attacker?Attacker->GetPlayerId():INDEX_NONE,Other->GetPlayerId(),State->RoundNumber);
    }

    static FName ZoneBone(int32 Zone,int32 Subjects)
    {
        static const FName Bones[]={"calf_r","spine_03","upperarm_l","thigh_l","spine_02","lowerarm_r","calf_l","head"};
        return Bones[(Zone+Subjects)%UE_ARRAY_COUNT(Bones)];
    }

    // Sample the previous completed input tick, including the real first-
    // person material. An accepted volley alone cannot prove a lit display.
    bool LoadDisplay(const AArenaRunner& Hero,const UArenaGear& Gear)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Hero);
        for(auto* Part:Parts){
            if(!IsValid(Part) || !Part->bOnlyOwnerSee || !Part->IsRegistered() || !Part->IsVisible() ||
               Part->bHiddenInGame || !Part->ComponentHasTag(TEXT("ArenaCollector")) ||
               !Part->GetStaticMesh() || Part->GetStaticMesh()->GetName()!=(RocketHold()?TEXT("SM_Wisp158"):TEXT("SM_Vault158"))) continue;
            const int32 Ion=Part->GetMaterialIndex(TEXT("Ion"));
            auto* Meter=Ion==INDEX_NONE?nullptr:Cast<UMaterialInstanceDynamic>(Part->GetMaterial(Ion));
            // This pre-actor tick sees last frame's material, but the clock
            // already belongs to this frame. At 60 Hz a 180 ms release
            // occupies exactly 11 rendered frames including the launch.
            const int32 Charge=RocketHold()?Hero.CircuitTrigger.LoadedCount:Hero.CircuitTrigger.BioChargeCount;
            const int32 Cells=LastAlt>=0 && Frame-LastAlt<=11?LastCells:Charge;
            const auto Signal=Meter?Meter->K2_GetVectorParameterValue(TEXT("Signal")):FLinearColor::Transparent;
            if(!Meter || !Signal.Equals(FLinearColor(float(Cells),0,0)) ||
               (LastAlt>=0 && Frame==LastAlt+1 && (Gear.LoadCue().Count!=Cells ||
                    !Gear.LoadCue().Released || Gear.LoadCue().Grenades!=(RocketHold() && Accepted==3))) ||
               (Charge && (Cells!=Charge || Gear.LoadCue().Count!=Charge || !Held || RightHeld==RocketHold()))){
                UE_LOG(LogTemp,Warning,TEXT("REEL meter mismatch f=%d expected=%d charging=%d actual=%.2f,%.2f,%.2f"),
                    Frame,Cells,Charge,Signal.R,Signal.G,Signal.B);
                return false;
            }
            if(Cells!=PreviousCells || (LastAlt!=INDEX_NONE && Frame==LastAlt+1)){
                UE_LOG(LogTemp,Display,TEXT("REEL cells f=%d life=%u charging=%d red=%d"),Frame,ArmedLife,Charge,Cells);
                PreviousCells=Cells;
            }
            return true;
        }
        return false;
    }

    // Inspect the actual private mesh after the prior tick. Logging its
    // oriented side vector avoids guessing motion from successive shots.
    bool ReadDrum(const AArenaRunner& Hero)
    {
        if(Frame>210) return true;
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Hero);
        UStaticMeshComponent* Rotor=nullptr;
        for(auto* Part:Parts){
            if(!IsValid(Part) || !Part->bOnlyOwnerSee || !Part->IsRegistered() || !Part->IsVisible() ||
               Part->bHiddenInGame || !Part->ComponentHasTag(TEXT("ArenaMechanism"))) continue;
            if(Rotor || !Part->GetStaticMesh() || Part->GetStaticMesh()->GetName()!=TEXT("SM_Minigun158_Action") ||
               !Part->IsAttachedTo(Hero.Eyes) || Part->IsCollisionEnabled()) return false;
            Rotor=Part;
        }
        if(!Rotor) return false;
        const auto& Pose=Rotor->GetRelativeTransform();
        const FVector Tip(62.,0.,-1.);
        const FVector SideAxis=Pose.TransformVectorNoScale(FVector::RightVector);
        if(Pose.ContainsNaN() || !Pose.TransformPosition(Tip).Equals(Tip,.001) ||
           !Pose.GetScale3D().Equals(FVector::OneVector,.001) ||
           !Pose.TransformVectorNoScale(FVector::ForwardVector).Equals(FVector::ForwardVector,.001)) return false;
        const double Phase=FMath::RadiansToDegrees(FMath::Atan2(SideAxis.Z,SideAxis.Y));
        UE_LOG(LogTemp,Display,TEXT("REEL drum f=%d life=%u milliDeg=%d"),
            Frame,AltLife,int32(FMath::RoundToInt(Phase*1000.)));
        ++DrumSamples;
        return true;
    }

    bool PairedHold() const { return AltHold && FocusKey==CircuitPlay::Duet+1; }
    bool DuetSurface() const { return Circuit && FocusKey==CircuitPlay::Duet+1 && !SurfaceArena.IsEmpty(); }
    bool ChorusSurface() const { return Circuit && FocusKey==CircuitPlay::Chorus+1 && !SurfaceArena.IsEmpty(); }
    bool MinigunSurface() const { return Circuit && FocusKey==CircuitPlay::Minigun+1 && !SurfaceArena.IsEmpty(); }
    bool RotarySurface() const { return ChorusSurface() || MinigunSurface(); }
    bool Walking=false,Collected=false,Strafing=false,Leap=false;
    int32 PairSamples=0,LastPairPose=INDEX_NONE;
    FVector DropAt=FVector::ZeroVector;
    TWeakObjectPtr<UStaticMeshComponent> DropBody,DropSlide;

    // Inspect the private camera hierarchy on the tick after acceptance.
    // Both complete assemblies must have the correct handedness and only
    // one flash card set can be expanded at a time.
    bool PairPose(const AArenaRunner& Hero,bool Solo=false,bool Rest=false)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Hero);
        int32 Sides=0,Flashes=0;
        double Slide[2]={};
        for(auto* Stock:Parts){
            if(!IsValid(Stock) || !Stock->bOnlyOwnerSee || !Stock->IsVisible() || Stock->bHiddenInGame ||
               !Stock->ComponentHasTag(TEXT("ArenaCollector"))) continue;
            auto* Body=Cast<UProceduralMeshComponent>(Stock->GetAttachParent());
            if(!Stock->IsRegistered() || !Stock->GetStaticMesh() ||
               Stock->GetStaticMesh()->GetName()!=TEXT("SM_Duet158") || !Body ||
               !Body->IsVisible() || !Body->bOnlyOwnerSee || Body->GetAttachParent()!=Hero.Eyes ||
               Stock->IsCollisionEnabled()) return false;
            const bool Left=Body->GetRelativeLocation().Y<0.;
            const int32 Bit=Left?2:1;
            if((Sides&Bit) || Left!=(Body->GetRelativeScale3D().Y<0.)) return false;
            Sides|=Bit;
            int32 Actions=0,Hands=0,Cores=0;
            for(USceneComponent* Child:Body->GetAttachChildren()){
                auto* Mesh=Cast<UPrimitiveComponent>(Child);
                if(!Mesh || !Mesh->IsRegistered() || !Mesh->IsVisible() || Mesh->bHiddenInGame || !Mesh->bOnlyOwnerSee) continue;
                if(auto* Gun=Cast<UStaticMeshComponent>(Mesh); Gun && Gun->ComponentHasTag(TEXT("ArenaMechanism"))){
                    if(!Gun->GetStaticMesh() || Gun->GetStaticMesh()->GetName()!=TEXT("SM_Duet158_Action") ||
                       Gun->IsCollisionEnabled()) return false;
                    ++Actions;
                    Slide[int32(Left)]=-Gun->GetRelativeLocation().X;
                    if(!Gun->GetRelativeTransform().Equals(FTransform(FVector(-Slide[int32(Left)],0.,0.)),.001)) return false;
                }
                if(Mesh->ComponentHasTag(TEXT("ArenaGrip"))){
                    auto* Hand=Cast<UPoseableMeshComponent>(Mesh);
                    if(!ArenaView::MatchesCharacterGrip(Hand,Left) || Hand->GetComponentScale().Y<=0.) return false;
                    UE_LOG(LogTemp,Display,TEXT("REEL duetArm f=%d left=%d mesh=%s"),
                        Frame,int32(Left),*Hand->GetSkinnedAsset()->GetName());
                    ++Hands;
                }
                if(auto* Core=Cast<UProceduralMeshComponent>(Mesh); Core && Core->GetNumSections()){
                    if(Core->GetNumSections()!=1 || !Core->GetRelativeLocation().Equals(FVector(23.5,0,1.61),.01))
                        return false;
                    ++Cores;
                    if(!Core->GetRelativeScale3D().IsNearlyZero()) Flashes|=Bit;
                }
            }
            if(Actions!=1 || Hands!=1 || Cores!=1) return false;
        }
        if(Solo) return Sides==1 && !Flashes;
        if(Sides!=3) return false;
        if(Rest) return !Flashes && FMath::Abs(Slide[0])<.01 && FMath::Abs(Slide[1])<.01;
        const int32 FireSide=(Accepted-1)%2;
        UE_LOG(LogTemp,Display,TEXT("REEL pairPose f=%d life=%u flash=%d rightUm=%d leftUm=%d"),
            Frame,AltLife,Flashes,int32(FMath::RoundToInt(Slide[0]*10000.)),int32(FMath::RoundToInt(Slide[1]*10000.)));
        // The paired alternate fires every 4 or 5 frames. The opposite slide
        // is still returning on the next shot. It must not flash again.
        const int32 Gap=Frame-LastPairPose;
        if(Accepted>5 && Gap!=4 && Gap!=5) return false;
        const auto Travel=[](int32 Ticks,double Duration){
            const double Age=Ticks/(60.*Duration);
            return 3.*(FMath::SmoothStep(0.,.27,Age)-FMath::SmoothStep(.34,1.,Age));
        };
        // Each hand fires every second shot. The slide has 95% of its own
        // period to return, capped at 180 ms for the single presses.
        constexpr double Rapid=.125*.55*2.*.95;
        const double Opening=Travel(1,Accepted<=4?.18:Rapid);
        const double Recovery=Accepted<=5?0.:Travel(Gap+1,Rapid);
        LastPairPose=Frame;
        ++PairSamples;
        return Flashes==(1<<FireSide) && FMath::Abs(Slide[FireSide]-Opening)<.001 &&
            FMath::Abs(Slide[1-FireSide]-Recovery)<.001;
    }

    bool ReadPair(AArenaRunner& Hero,const UArenaGear& Gear,APlayerController& PC)
    {
        auto* State=Hero.GetWorld()->GetGameState<AArenaState>();
        if(!State || !State->HasAuthority() || Hero.HasteTime>0.f) return false;
        if(Frame==30){
            if(!State->DroppedEnforcers.IsEmpty() || Gear.IsDualWielding() || !PairPose(Hero,true)) return false;
            // Seed one ordinary dropped-item entry, not a death or a direct
            // inventory grant. The player walks into the live pickup radius.
            // A drop along the firing line usually goes to a rushing bot.
            // Choose a walkable approach away from the current fight. Every
            // other player still competes through the normal pickup rules.
            auto* Mode=Hero.GetWorld()->GetAuthGameMode<AArenaMode>();
            if(!Mode) return false;
            const FVector Origin=Hero.GetActorLocation();
            const FVector Forward=PC.GetControlRotation().Vector().GetSafeNormal2D();
            FCollisionQueryParams Params(SCENE_QUERY_STAT(DuetApproach),false,&Hero);
            double Best=0.;
            for(int32 Angle:{120,-120,150,-150,180,90,-90,60,-60,30,-30,0}){
                const FVector End=Origin+Forward.RotateAngleAxis(Angle,FVector::UpVector)*145.;
                if(Hero.GetWorld()->SweepTestByChannel(Origin,End,FQuat::Identity,ECC_Pawn,
                    FCollisionShape::MakeCapsule(34.f,56.f),Params)) continue;
                if(!Hero.GetWorld()->LineTraceTestByChannel(End,End-FVector(0,0,125.),ECC_Visibility,Params)) continue;
                double Margin=600.;
                for(AArenaRunner* Other:Mode->Players){
                    if(!IsValid(Other) || Other==&Hero) continue;
                    const FVector Point=Other->GetActorLocation();
                    Margin=FMath::Min(Margin,FMath::PointDistToSegment(End,Point,Point+.5*Other->GetVelocity()));
                }
                if(Margin>Best){
                    DropAt=End-FVector(0,0,70.);
                    Best=Margin;
                }
            }
            if(Best<=106.) return false;
            State->DroppedEnforcers.Add(DropAt);
            State->ForceNetUpdate();
            UE_LOG(LogTemp,Display,TEXT("REEL pairDrop f=30 life=%u phase=seed"),AltLife);
        }
        if(Frame>=30 && Frame<50)
            PC.SetControlRotation((DropAt-Hero.GetActorLocation()).Rotation());
        if(Frame==50){
            UE_LOG(LogTemp,Display,TEXT("REEL pickupProbe drops=%d dual=%d range=%.1f"),
                State->DroppedEnforcers.Num(),int32(Gear.IsDualWielding()),FVector::Dist(Hero.GetActorLocation(),DropAt));
            if(State->DroppedEnforcers.Num()!=1 || Gear.IsDualWielding() || !PairPose(Hero,true)) return false;
            TInlineComponentArray<UStaticMeshComponent*> Parts(State);
            for(auto* Stock:Parts){
                if(!IsValid(Stock) || !Stock->GetStaticMesh() || !Stock->IsVisible() ||
                   Stock->GetStaticMesh()->GetName()!=TEXT("SM_Duet158") ||
                   FVector::Dist(Stock->GetComponentLocation(),DropAt)>36.) continue;
                if(DropBody.IsValid() || Stock->IsCollisionEnabled()) return false;
                DropBody=Stock;
                for(USceneComponent* Child:Stock->GetAttachChildren()){
                    auto* Slide=Cast<UStaticMeshComponent>(Child);
                    if(!Slide || !Slide->GetStaticMesh() || !Slide->IsVisible() ||
                       Slide->GetStaticMesh()->GetName()!=TEXT("SM_Duet158_Action")) continue;
                    if(DropSlide.IsValid() || Slide->IsCollisionEnabled()) return false;
                    DropSlide=Slide;
                }
            }
            UE_LOG(LogTemp,Display,TEXT("REEL pickupMesh body=%d slide=%d"),int32(DropBody.IsValid()),int32(DropSlide.IsValid()));
            if(!DropBody.IsValid() || !DropSlide.IsValid() || FVector::Dist(Hero.GetActorLocation(),DropAt)<=106.) return false;
            Walking=true;
            Press(PC,EKeys::W,true);
            UE_LOG(LogTemp,Display,TEXT("REEL pairDrop f=50 life=%u phase=walk"),AltLife);
        }
        if(Walking){
            if(Frame>50 && !PC.IsInputKeyDown(EKeys::W)) return false;
            if(Gear.IsDualWielding()){
                Walking=false;
                Press(PC,EKeys::W,false);
                if(!State->DroppedEnforcers.IsEmpty() || !DropBody.IsValid() || DropBody->IsVisible() ||
                   !DropSlide.IsValid() || DropSlide->IsVisible() || Gear.Inventory.Charge[CircuitPlay::Duet]!=20)
                    return false;
                Collected=true;
                UE_LOG(LogTemp,Display,TEXT("REEL pairDrop f=%d life=%u phase=collected"),Frame,AltLife);
            }else PC.SetControlRotation((DropAt-Hero.GetActorLocation()).Rotation());
        }
        if(Frame>=96 && (!Collected || !Gear.IsDualWielding() || !Gear.HeldDuetLeft())) return false;
        if(Frame==110 || Frame==295){
            if(!PairPose(Hero,false,true)) return false;
            UE_LOG(LogTemp,Display,TEXT("REEL pairDrop f=%d life=%u phase=rest"),Frame,AltLife);
        }
        return LastAlt!=Frame-1 || PairPose(Hero);
    }

    bool AltInput(AArenaRunner& Hero,const UArenaGear& Gear,APlayerController& PC)
    {
        if(Frame<30) return false;
        if(Frame==30) AltLife=ArmedLife;
        if(!AltLife || AltLife!=ArmedLife || PC.IsInputKeyDown(EKeys::LeftMouseButton)!=(Held && !RightHeld) ||
           PC.IsInputKeyDown(EKeys::RightMouseButton)!=((Held && RightHeld) || TightInput) ||
           (RotaryHold() && !ReadDrum(Hero)) ||
           ((BioHold() || RocketHold()) && !LoadDisplay(Hero,Gear))){++Stray;return false;}
        BeforeAmmo=Gear.Charges(FocusKey-1);
        if(HammerSurface()) return Frame>=60 && Frame<200;
        if(RotarySurface()) return Frame>=45 && Frame<189;
        if(PairedHold()){
            if(!ReadPair(Hero,Gear,PC)){
                UE_LOG(LogTemp,Display,TEXT("REEL duetRejected f=%d walking=%d collected=%d sample=%d"),
                    Frame,int32(Walking),int32(Collected),PairSamples);
                ++Stray;
                return false;
            }
            return (Frame>=114 && Frame<158 && (Frame-114)%14<2) || (Frame>=180 && Frame<269);
        }
        if(RocketHold()){
            // Load all six, release a two-rocket cluster after a secondary
            // tap, then press secondary alone for the three grenades.
            const bool Tight=Frame>=210 && Frame<216;
            if(TightInput!=Tight){
                TightInput=Tight;
                Press(PC,EKeys::RightMouseButton,Tight);
                UE_LOG(LogTemp,Display,TEXT("REEL rocketKey f=%d life=%u lmb=1 rmb=%d"),Frame,ArmedLife,int32(Tight));
            }
            return (!Accepted && Frame<174) || (Frame>=195 && Frame<225) || (Frame>=282 && Frame<287);
        }
        // Hold through one automatic 5-cell launch then release a 3-cell
        // volley manually. The beam gets one uninterrupted 2.4 s hold.
        return BioHold()?(!Accepted && Frame<125) || (Accepted==1 && Frame>=180 && Frame<230):Frame<174;
    }

    void OnBeam(const AArenaRunner* Hero,int32 Segments,float Distance)
    {
        if(!AltHold || BioHold() || RocketHold() || Done || Hero!=FocusOwner.Get()) return;
        if(LastAlt!=CaptureFrame || Beams+1!=Accepted || Distance<1.f){++Stray;return;}
        ++Beams;
        UE_LOG(LogTemp,Display,TEXT("REEL beam f=%d life=%u segments=%d lengthMm=%d"),
            CaptureFrame,AltLife,Segments,int32(FMath::RoundToInt(10.*Distance)));
    }

    void ReleaseFocus()
    {
        if(SupportHeld){
            if(auto* PC=FocusController.Get()) Press(*PC,EKeys::E,false);
            SupportHeld=false;
        }
        if(Leap){
            if(auto* PC=FocusController.Get()) Press(*PC,EKeys::SpaceBar,false);
            Leap=false;
        }
        if(Strafing){
            if(auto* PC=FocusController.Get()) Press(*PC,EKeys::D,false);
            Strafing=false;
        }
        if(Walking){
            if(auto* PC=FocusController.Get()) Press(*PC,EKeys::W,false);
            Walking=false;
        }
        if(TightInput){
            if(auto* PC=FocusController.Get()) Press(*PC,EKeys::RightMouseButton,false);
            TightInput=false;
        }
        if(SelectingKnife){
            if(auto* PC=FocusController.Get()) Press(*PC,EKeys::Three,false);
            SelectingKnife=false;
        }
        if((!FocusKey && !Knife) || !Held) return;
        if(auto* PC=FocusController.Get()) Press(*PC,RightHeld?EKeys::RightMouseButton:EKeys::LeftMouseButton,false);
        RightHeld=false;
        Held=false;
    }

    // Observe server acceptance, including misses. A watched wound can come
    // from a bot or an earlier projectile and cannot establish who fired.
    void OnShot(AArenaRunner* Source,bool Heavy,int32 VolleySlot=INDEX_NONE,int32 Count=0)
    {
        if((!FocusKey && !Knife) || Done || !Camera.IsValid() || Source->GetWorld()!=Camera->GetWorld()) return;
        const auto* PC=Source->GetWorld()->GetFirstPlayerController();
        if(!PC || PC->GetPawn()!=Source) return;
        if(RelaySurface()){
            // Relay kits live on the class pawn, outside arena inventory.
            const auto* Soldier=Cast<ARelayRunner>(Source);
            const int32 Kit=ArenaCatalog::Kit(Source);
            const bool Valid=Soldier && Source==FocusOwner.Get() && Soldier->Wounds.Life==ArmedLife &&
                Kit==(ServiceRun()?ServiceKit():int32(RelayJob())) && Soldier->RelayRole==RelayJob() &&
                Soldier->RelayWeaponSlot==uint8(ServiceTool()) && Held && RightHeld==Heavy &&
                PC->IsInputKeyDown(EKeys::LeftMouseButton)!=Heavy && PC->IsInputKeyDown(EKeys::RightMouseButton)==Heavy &&
                (ServiceRun()?(!Heavy && Accepted<2 && CaptureFrame==(Accepted?144:60)):
                Swift?((Heavy?CaptureFrame>=144 && CaptureFrame<180:CaptureFrame>=60 && CaptureFrame<105) &&
                    Soldier->Loaded()==35-Accepted && Soldier->Spare()==144):
                    (Accepted<2 && Heavy==(Accepted==1) && CaptureFrame==(Heavy?144:60) &&
                    Soldier->Loaded()==3-Accepted && Soldier->Spare()==24));
            ++Accepted;
            if(!Valid) ++Stray;
            UE_LOG(LogTemp,Display,TEXT("REEL shot f=%d key=%d slot=%d display=%d life=%u held=%d heavy=%d valid=%d"),
                CaptureFrame,FocusKey,Kit,Soldier?int32(Soldier->RelayRole):-1,ArmedLife,int32(Held),int32(Heavy),int32(Valid));
            return;
        }
        if(Knife){
            const auto* Salt=Cast<ASaltRunner>(Source);
            if(!Salt || Salt!=FocusOwner.Get() || PC!=FocusController.Get() || !Held || Heavy ||
               !PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->IsInputKeyDown(EKeys::RightMouseButton) ||
               CaptureFrame<0 || CaptureFrame>=MaxFrames || CaptureFrame!=SwingFrame || CaptureFrame==KnifeLast ||
               !KnifeReady(*Salt) || !Runner.IsValid() || Runner->Health<=0 ||
               !FMath::IsNearlyEqual(Salt->BladeStartedAt,Source->GetWorld()->GetTimeSeconds(),.001)){
                ++Stray;
                return;
            }
            KnifeLast=CaptureFrame;
            SwingHP=Runner->Health;
            ++Accepted;
            UE_LOG(LogTemp,Display,TEXT("REEL knifeShot f=%d life=%u mouse=1 heavy=0 before=%d"),KnifeLast,ArmedLife,SwingHP);
            return;
        }
        const auto* Gear=Source->FindComponentByClass<UArenaGear>();
        const int32 Slot=Gear?Gear->ConfirmedSlot():INDEX_NONE;
        const int32 Display=Gear?Gear->DisplaySlot():INDEX_NONE;
        const auto* State=Source->GetWorld()->GetGameState<AArenaState>();
        const bool Volley=Circuit && FocusKey==CircuitPlay::Wisp+1;
        const bool Release=(BioHold() || RocketHold()) && !Held && ReleasedFrame==CaptureFrame;
        const bool Trigger=RocketHold() && Accepted==2?Held && VolleySlot==INDEX_NONE && Count==0:
            BioHold()?(Held || Release) && VolleySlot==Slot && Count==(Release?3:5):
            Volley?(Held || ReleasedFrame==CaptureFrame) && VolleySlot==Slot &&
            Count>=1 && Count<=CircuitPlay::FTriggerState::MaxRocketLoad : Held && VolleySlot==INDEX_NONE;
        // BeamGame converts primary fire to a heavy shot in ServerPulse.
        // Still require an actual left press and reject alternate input.
        const bool Expected=RailSurface?State && State->BeamGame() && Heavy && !RightHeld:
            PairedHold()?Heavy==(Accepted>=4):Beacon()?(Disc==EDisc::Ready && !Heavy) || (Disc==EDisc::Deployed && Heavy):Heavy==(AltHold && (!RocketHold() || Accepted>0));
        const int32 Ammo=AltHold && Gear?Gear->Charges(FocusKey-1):0;
        const bool Physical=PairedHold()?Gear && Collected && Gear->IsDualWielding() && ArmedLife==AltLife &&
            PC->IsInputKeyDown(EKeys::LeftMouseButton)==!Heavy && PC->IsInputKeyDown(EKeys::RightMouseButton)==Heavy &&
            Ammo==-1 && BeforeAmmo==-1:RocketHold()?ArmedLife==AltLife && Accepted<3 && !TightInput &&
            PC->IsInputKeyDown(EKeys::RightMouseButton)==(Accepted==2) &&
            PC->IsInputKeyDown(EKeys::LeftMouseButton)==(Accepted==0) &&
            BeforeAmmo-Ammo==(Accepted?2:6) && !Source->CircuitTrigger.LoadedCount &&
            (Accepted==2 || (Gear && Count==(Accepted?2:6) && Gear->LoadCue().Count==Count &&
                !Gear->LoadCue().Grenades && Gear->LoadCue().Released)):
            HammerSurface() && AltHold?ArmedLife==AltLife && BeforeAmmo==-1 && Ammo==-1 &&
            PC->IsInputKeyDown(EKeys::RightMouseButton) && !PC->IsInputKeyDown(EKeys::LeftMouseButton):
            BeaconSurface()?PC && PC->IsInputKeyDown(EKeys::RightMouseButton)==Heavy &&
                PC->IsInputKeyDown(EKeys::LeftMouseButton)!=Heavy:
            !AltHold || (ArmedLife==AltLife && PC->IsInputKeyDown(EKeys::RightMouseButton)==Held &&
            !PC->IsInputKeyDown(EKeys::LeftMouseButton) && BeforeAmmo-Ammo==(BioHold()?(Count+1)/2:1) &&
            (!BioHold() || (Gear && Gear->LoadCue().Count==Count && !Source->CircuitTrigger.BioChargeCount)));
        const bool Valid=Gear && FocusOwner.Get()==Source && FocusController.Get()==PC &&
            // Both loaded Wisp volleys have already issued Feedback. The
            // grenade's ordinary ServerPulse callback precedes Feedback.
            (SurfaceArena.IsEmpty() || (WispSurface()?(Accepted==2?Physical:Source->Cue==(Heavy?5:4)):
                (BeaconSurface() || PairedHold() || ((RotarySurface() || HammerSurface()) && AltHold))?Physical:
                VaultSurface()?Source->Cue==5:
                PC && PC->IsInputKeyDown(EKeys::LeftMouseButton) && !PC->IsInputKeyDown(EKeys::RightMouseButton))) &&
            CaptureFrame>=0 && CaptureFrame<MaxFrames && Trigger && Expected && Physical && Heavy==(RailSurface || RightHeld || Release) &&
            Gear->InventoryLife()==ArmedLife && Slot==FocusKey-1 && Slot==Display && State &&
            ArenaCatalog::IsCircuit(State)==Circuit && Gear->Inventory.Selected==Slot && Gear->Local.Life==ArmedLife;
        if(Valid && Beacon()){
            Disc=Heavy?EDisc::Recall:EDisc::Launch;
            DiscFrame=CaptureFrame;
            BeforeWarp=Source->GetActorLocation();
        }
        // Both melee sweeps resolve synchronously after this callback.
        if(Valid && Close()){
            SwingFrame=INDEX_NONE;
            if(const auto* Mode=Source->GetWorld()->GetAuthGameMode<AArenaMode>()){
                if(auto* Mesh=LiveMesh(*Mode)){
                    SwingHP=Runner.IsValid()?Runner->Health:RigStats(*Mode,RigIndex)->HP;
                    SwingRange=FVector::Dist(Source->GetActorLocation(),FluxCenter(*Mesh));
                    SwingFrame=CaptureFrame;
                }
            }
        }
        ++Accepted;
        if(!Valid) ++Stray;
        if((OwnerOptics || DuetSurface() || RotarySurface()) && Valid) OwnerShot=CaptureFrame;
        UE_LOG(LogTemp,Display,TEXT("REEL shot f=%d key=%d slot=%d display=%d life=%u held=%d heavy=%d valid=%d"),
            CaptureFrame,FocusKey,Slot,Display,Gear?Gear->InventoryLife():0u,int32(Held),int32(Heavy),int32(Valid));
        if(Valid && Circuit){
            const auto& Row=ArenaCatalog::View(State,Slot,ArenaCatalog::Kit(Source));
            UE_LOG(LogTemp,Display,TEXT("REEL circuit f=%d weapon=%s action=%s volley=%d"),
                CaptureFrame,Row.Label,Row.Action,Count);
            if(AltHold){
                LastAlt=CaptureFrame;
                LastCells=RocketHold() && !Count?CircuitPlay::Rule(CircuitPlay::Wisp,true).Count:Count;
                UE_LOG(LogTemp,Display,TEXT("REEL alternate f=%d life=%u rmb=%d ammo=%d remaining=%d"),
                    CaptureFrame,ArmedLife,int32(PC->IsInputKeyDown(EKeys::RightMouseButton)),BeforeAmmo,Ammo);
            }
        }
    }

    // Match ArenaCorePlay::Around. Eye-to-mesh telemetry includes the
    // vertical distance to the subject's feet.
    FVector FluxCenter(const USkeletalMeshComponent& Mesh) const
    {
        return Runner.IsValid()?Runner->GetActorLocation():Mesh.GetComponentLocation()+FVector(0,0,95);
    }

    void OnFlux(const AArenaMode& Mode,AArenaRunner* Source,AActor* Victim,int32 Value)
    {
        if(!Close() || Done || Source!=FocusOwner.Get() || !Victim ||
           CaptureFrame<0 || SwingFrame!=CaptureFrame || SwingRange>Reach()) return;
        int32 After=SwingHP;
        if(const auto* P=Runner.Get()){
            if(P!=Victim || int32(P->Wounds.Life)!=SubjectLife) return;
            After=P->Health;
        }else{
            const auto* S=RigStats(Mode,RigIndex);
            if(!S || SubjectRig.Get()!=Victim || S->Life!=SubjectLife) return;
            After=S->HP;
        }
        if(After>=SwingHP) return;
        ++Contacts;
        SwingFrame=INDEX_NONE;
        UE_LOG(LogTemp,Display,TEXT("REEL %sContact f=%d life=%u subject=%d target=%s rangeMm=%d base=%d before=%d after=%d"),
            Hammer()?TEXT("hammer"):TEXT("flux"),
            CaptureFrame,ArmedLife,Subjects,*Victim->GetName(),int32(FMath::RoundToInt(SwingRange*10.)),Value,SwingHP,FMath::Max(0,After));
    }

    // Called at the actual launch and successful SetActorLocation. The
    // dispatch alone also fires on failed recall and cannot prove a warp.
    void OnBeacon(AArenaRunner* Source,bool Teleport,uint32 Id)
    {
        if(!Beacon() || Done || !Source || Source!=FocusOwner.Get()) return;
        if(!Id || DiscFrame!=CaptureFrame || Disc!=(Teleport?EDisc::Recall:EDisc::Launch) ||
           (Teleport && (DiscLife!=ArmedLife || DiscId!=Id))){++Stray;return;}
        DiscLife=ArmedLife;
        DiscId=Id;
        Disc=Teleport?EDisc::Returned:EDisc::Airborne;
        const double Travel=FVector::Dist(BeforeWarp,Source->GetActorLocation());
        if(BeaconSurface() && Teleport){
            const FVector After=Source->GetActorLocation();
            UE_LOG(LogTemp,Display,TEXT("REEL discWarp f=%d engine=%llu id=%u from=%.4f,%.4f,%.4f to=%.4f,%.4f,%.4f"),
                CaptureFrame,uint64(GFrameCounter),Id,BeforeWarp.X,BeforeWarp.Y,BeforeWarp.Z,After.X,After.Y,After.Z);
        }
        if(Teleport && Travel<50.) ++Stray;
        UE_LOG(LogTemp,Display,TEXT("REEL beacon f=%d life=%u id=%u phase=%s travelMm=%d"),
            CaptureFrame,DiscLife,DiscId,Teleport?TEXT("teleport"):TEXT("launch"),int32(FMath::RoundToInt(Travel*10.)));
    }

    // Sample both the actual owner state and the registered first-person
    // assembly. A cleared orb alone does not establish a restored cradle.
    bool DiscView(AArenaRunner& Hero,const AArenaState& State,bool Deployed) const
    {
        if(!Hero.Scorecard() || State.HasDeployedBeacon(Hero.Scorecard()->GetPlayerId())!=Deployed) return false;
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Hero);
        const USceneComponent *Stock=nullptr,*Action=nullptr;
        for(const auto* Part:Parts){
            if(!IsValid(Part) || !Part->bOnlyOwnerSee || !Part->IsRegistered() ||
               !Part->GetStaticMesh() || Part->bHiddenInGame) continue;
            if(Part->ComponentHasTag(TEXT("ArenaCollector")) &&
               Part->GetStaticMesh()->GetName()==TEXT("SM_Translocator158")){
                if(Stock || !Part->IsVisible()) return false;
                Stock=Part;
            }
            if(Part->ComponentHasTag(TEXT("ArenaMechanism")) &&
               Part->GetStaticMesh()->GetName()==TEXT("SM_Translocator158_Action")){
                if(Action || Part->IsVisible()==Deployed) return false;
                Action=Part;
            }
        }
        return Stock && Action && Stock->GetAttachParent() && Stock->GetAttachParent()->IsVisible() &&
            Stock->GetAttachParent()==Action->GetAttachParent();
    }

    bool DiscInput(AArenaRunner& Hero,const AArenaState& State,APlayerController& PC)
    {
        if(Disc==EDisc::Ready && Frame<(BeaconSurface()?45:30)) return false;
        if(Disc==EDisc::Ready && (!BeaconSurface() || Frame==45)){
            if(!DiscView(Hero,State,false)) return false;
            // Aim at a clear patch of nearby floor off the opponent's
            // approach lane. A direct pawn hit consumes the flying disc.
            LaunchAim=FRotator(-34.,PC.GetControlRotation().Yaw-48.,0.);
        }
        if(Disc!=EDisc::Recovered) PC.SetControlRotation(LaunchAim);
        if(Disc==EDisc::Ready) return !BeaconSurface() || Frame>=60;
        if(ArmedLife!=DiscLife){++Stray;return false;}
        if(Disc==EDisc::Airborne && DiscView(Hero,State,true)){
            Disc=EDisc::Deployed;
            UE_LOG(LogTemp,Display,TEXT("REEL beacon f=%d life=%u id=%u phase=deployed"),Frame,DiscLife,DiscId);
        }
        if(Disc==EDisc::Deployed){
            if(!DiscView(Hero,State,true)){
                UE_LOG(LogTemp,Warning,TEXT("REEL lost beacon f=%d id=%u stillDeployed=%d"),
                    Frame,DiscId,int32(Hero.Scorecard() && State.HasDeployedBeacon(Hero.Scorecard()->GetPlayerId())));
                ++Stray;
                return false;
            }
            return Frame-DiscFrame>=84;
        }
        if(Disc==EDisc::Returned && Frame-DiscFrame>=30 && DiscView(Hero,State,false)){
            Disc=EDisc::Recovered;
            UE_LOG(LogTemp,Display,TEXT("REEL beacon f=%d life=%u id=%u phase=recovered"),Frame,DiscLife,DiscId);
        }
        return false;
    }

    void Stop(const TCHAR* Why)
    {
        if(Done) return;
        Done=true;
        const TCHAR* Failure=FCString::Strcmp(Why,TEXT("complete"))?Why:nullptr;
        ReleaseFocus();
        if(Knife){
            if(auto* HUD=KnifeHUD.Get()) HUD->bShowHUD=KnifeHUDWasOn;
            UE_LOG(LogTemp,Display,TEXT("REEL knifeEnd samples=%d swings=%d contacts=%d cycles=%d traces=%d stray=%d"),
                KnifeSamples,Accepted,Contacts,KnifeCycles,KnifeTraces,Stray);
            if(Frame==MaxFrames && (Stray || KnifeTraces || KnifeSamples!=MaxFrames || !Accepted ||
                !Contacts || KnifeSide!=MaxFrames || KnifeCycles!=Accepted || Teleports!=1 || Subjects!=1))
                Why=TEXT("incomplete knife take");
        }
        if(Close()){
            UE_LOG(LogTemp,Display,TEXT("REEL %sEnd contacts=%d"),Hammer()?TEXT("hammer"):TEXT("flux"),Contacts);
            if(!Contacts) Why=Hammer()?TEXT("missing watched Hammer contact"):TEXT("missing watched Flux contact");
        }
        if(AltHold && (PairedHold()?Accepted!=26 || PairSamples!=26 || !Collected || Beams!=0:
            HammerSurface()?Accepted!=7 || Beams!=0:
            RocketHold()?Accepted!=3 || PreviousCells!=0:
            RotaryHold()?Accepted!=44 || DrumSamples!=181 || Beams!=0:
            BioHold()?Accepted!=2 || PreviousCells!=0:Beams!=Accepted || Beams<30))
            Why=TEXT("incomplete alternate hold");
        if(Beacon() && (Disc!=EDisc::Recovered || Accepted!=2)) Why=TEXT("incomplete beacon cycle");
        if(Anchor && (Accepted!=2 || AnchorCount!=2 || AnchorShell.IsValid())) Why=TEXT("incomplete Anchor cycle");
        if(Circuit && FocusKey==CircuitPlay::Vault+1)
            UE_LOG(LogTemp,Display,TEXT("REEL bioEnd hits=%d hp=%d watched=%d"),VaultHits,VaultLoss,VaultWatched);
        if(FocusKey){
            UE_LOG(LogTemp,Display,TEXT("REEL focusEnd key=%d accepted=%d stray=%d"),FocusKey,Accepted,Stray);
            if(!Accepted || Stray) Why=TEXT("invalid focused fire");
        }
        UE_LOG(LogTemp,Display,TEXT("REEL finish frames=%d hits=%d deaths=%d subjects=%d teleports=%d reason=%s"),
            Frame,Hits,Deaths,Subjects,Teleports,Failure?Failure:Why);
        if(Side){Side->Close();delete Side;Side=nullptr;}
        FPlatformMisc::RequestExit(false);
    }

    bool Prepare(UWorld& World)
    {
        if(!FParse::Value(FCommandLine::Get(),TEXT("ReactionReel="),Folder) || FPaths::IsRelative(Folder)) return false;
        int32 Seconds=45;
        FParse::Value(FCommandLine::Get(),TEXT("ReelSeconds="),Seconds);
        FParse::Value(FCommandLine::Get(),TEXT("ReelWeaponKey="),FocusKey);
        FParse::Value(FCommandLine::Get(),TEXT("ReelSurface="),SurfaceArena);
        if(FParse::Value(FCommandLine::Get(),TEXT("ReelService="),Service)){
            if((Service!="Wrench" && Service!="Injector" && Service!="RailPistol") || SurfaceArena.IsEmpty() ||
               !FParse::Param(FCommandLine::Get(),TEXT("NoTeamBots")) || (FocusKey && FocusKey!=RelayJob()+1)) return false;
            FocusKey=RelayJob()+1;
        }
        if(!SurfaceArena.IsEmpty()){
            const auto* Board=World.GetGameState<AArenaState>();
            const bool RelayMap=Board && Board->Playlist=="CTF" && ArenaCatalog::Profile(Board)=="relay" &&
                (SurfaceArena=="Sunlock" || SurfaceArena=="Cableworks");
            if(ServiceRun() && !RelayMap) return false;
            Anchor=RelayMap && FocusKey==Relay::Anchor+1;
            Swift=RelayMap && FocusKey==Relay::Courier+1;
            if(!Board || Board->Layout!=SurfaceArena || Board->FreeRun || Seconds!=5 ||
               (!RelaySurface() && SurfaceArena!=TEXT("Spillway") && SurfaceArena!=TEXT("PumpHouse")) ||
               FocusKey<1 || (FocusKey>9 && ((FocusKey!=CircuitPlay::Minigun+1 && FocusKey!=CircuitPlay::ImpactHammer+1 && FocusKey!=CircuitPlay::Translocator+1) ||
               !ArenaCatalog::IsCircuit(Board))) ||
               World.GetNetMode()!=NM_Standalone) return false;
        }
        AltHold=FParse::Param(FCommandLine::Get(),TEXT("ReelAlternateHold"));
        if(FocusKey<0 || FocusKey>ArenaCatalog::MaxSlots || (AltHold && !FocusKey)) return false;
        Knife=FParse::Param(FCommandLine::Get(),TEXT("ReelKnife"));
        if(Knife){
            const auto* Board=World.GetGameState<ASaltRunState>();
            if(!Board || !Board->bFromLobby || Board->Playlist!="SALTRUN" || World.GetNetMode()!=NM_Standalone ||
               Seconds!=5 || FocusKey || AltHold || FParse::Param(FCommandLine::Get(),TEXT("ReelSustain"))) return false;
        }
        Sustained=FocusKey && FParse::Param(FCommandLine::Get(),TEXT("ReelSustain"));
        if(FocusKey){
            const auto* State=World.GetGameState<AArenaState>();
            if(!State || !State->bFromLobby) return false;
            const FString Pack=ArenaCatalog::Profile(State);
            RailSurface=!SurfaceArena.IsEmpty() && FocusKey==1 && State->BeamGame() &&
                ((State->Playlist=="INSTAGIB" && Pack=="beam") ||
                 (State->Playlist=="INSTAFREEZE" && Pack=="instafreeze"));
            if(!RailSurface && !RelaySurface() && State->Playlist!="DM") return false;
            if(RelaySurface() && (Sustained || AltHold || ArenaAim::Mode(State)!=ArenaAim::EMode::Alternate ||
               !FParse::Param(FCommandLine::Get(),ServiceRun()?TEXT("ServiceGripStudy"):Swift?TEXT("SwiftGripStudy"):TEXT("AnchorGripStudy")) ||
               !FParse::Param(FCommandLine::Get(),TEXT("LaunchProof")) ||
               !FParse::Param(FCommandLine::Get(),TEXT("PulseProof")))) return false;
            Circuit=ArenaCatalog::IsCircuit(State);
            if(BeaconSurface() && (Sustained || AltHold || State->BotSlots!=1 ||
               ArenaAim::Mode(State)!=ArenaAim::EMode::Alternate || !State->Rules.IntervalsMS.IsEmpty() ||
               !FParse::Param(FCommandLine::Get(),TEXT("TranslocatorGripStudy")) ||
               !FParse::Param(FCommandLine::Get(),TEXT("PulseProof")))) return false;
            if(HammerSurface() && (State->BotSlots!=1 || ArenaAim::Mode(State)!=ArenaAim::EMode::Alternate || !State->Rules.IntervalsMS.IsEmpty() ||
               !FParse::Param(FCommandLine::Get(),TEXT("PulseProof")) ||
               !FParse::Param(FCommandLine::Get(),TEXT("HammerGripStudy")))) return false;
            if(FluxSurface() && (ArenaAim::Mode(State)!=ArenaAim::EMode::Zoom || !State->Rules.IntervalsMS.IsEmpty() ||
               !FParse::Param(FCommandLine::Get(),TEXT("PulseProof")) ||
               !FParse::Param(FCommandLine::Get(),TEXT("FluxGripStudy")))) return false;
            if(!SurfaceArena.IsEmpty() && !RelaySurface() && (Circuit?(!VaultSurface() && !WispSurface() && !BeaconSurface() &&
               !((DuetSurface() || RotarySurface() || HammerSurface()) && (Sustained!=AltHold))):!Sustained)) return false;
            if(RotarySurface() && (!FParse::Param(FCommandLine::Get(),MinigunSurface()?TEXT("MinigunGripStudy"):TEXT("ChorusGripStudy")) ||
               !FParse::Param(FCommandLine::Get(),TEXT("PulseProof")) || !State->Rules.IntervalsMS.IsEmpty())) return false;
            if(AltHold && (Sustained || !Circuit || (!PairedHold() && !RocketHold() && !RotaryHold() && !HammerSurface() && FocusKey!=CircuitPlay::Vault+1 && FocusKey!=CircuitPlay::Chorus+1)))
                return false;
            const auto Rows=ArenaCatalog::Rows(Pack);
            if((!Circuit && !RailSurface && !RelaySurface() && Pack!=TEXT("arena")) || FocusKey>Rows.Num()) return false;
            const auto& Row=Rows[FocusKey-1];
            UE_LOG(LogTemp,Display,TEXT("REEL focus key=%d weapon=%s sustain=%d"),
                FocusKey,ServiceRun()?*Service.ToUpper():Row.Label,int32(Sustained));
        }
        RailCycle=FParse::Param(FCommandLine::Get(),TEXT("ReelRailCycle"));
        if(RailCycle && !RailSurface) return false;
        OwnerOptics=FParse::Param(FCommandLine::Get(),TEXT("ReelOwnerOptics"));
        if(OwnerOptics && (SurfaceArena.IsEmpty() || !Sustained || Circuit || FocusKey!=1 ||
           RailSurface!=RailCycle || (RailSurface && World.GetGameState<AArenaState>()->Playlist!="INSTAFREEZE") ||
           !FParse::Param(FCommandLine::Get(),TEXT("PulseProof")))) return false;
        // A 2v2 freeze round can finish on the second volley. A cycle is one
        // uninterrupted draw, discharge and recovery in the same player's life.
        MaxFrames=RailCycle?100:FMath::Clamp(Seconds,5,240)*60;
        IFileManager::Get().MakeDirectory(*(Folder/TEXT("fp")),true);
        Side=IFileManager::Get().CreateFileWriter(*(Folder/TEXT("side.bgra")));
        if(!Side) return false;
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Cam=World.SpawnActor<ASceneCapture2D>(FVector::ZeroVector,FRotator::ZeroRotator,Params);
        if(!Cam) return false;
        auto* Lens=Cam->GetCaptureComponent2D();
        auto* RT=NewObject<UTextureRenderTarget2D>(Cam);
        RT->RenderTargetFormat=RTF_RGBA8_SRGB;
        RT->ClearColor=FLinearColor::Black;
        RT->InitAutoFormat(Width,Height);
        RT->UpdateResourceImmediate(true);
        Lens->TextureTarget=RT;
        Lens->bCaptureEveryFrame=false;
        Lens->bCaptureOnMovement=false;
        Lens->bAlwaysPersistRenderingState=true;
        Lens->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
        Lens->FOVAngle=58.f;
        // Scene captures have no eye adaptation history. Fix the exposure.
        float Bias=1.6f;
        FParse::Value(FCommandLine::Get(),TEXT("ReelExposure="),Bias);
        auto& PP=Lens->PostProcessSettings;
        PP.bOverride_AutoExposureMethod=true;
        PP.AutoExposureMethod=EAutoExposureMethod::AEM_Manual;
        PP.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
        PP.AutoExposureApplyPhysicalCameraExposure=false;
        PP.bOverride_AutoExposureBias=true;
        PP.AutoExposureBias=Bias;
        Lens->PostProcessBlendWeight=1.f;
        Camera=Cam;
        Target=RT;
        return true;
    }

    // Snapshot rigs keep their own life counters. Read the authoritative row
    // for health and the replicated wound marker of the same opponent.
    static const AArenaMode::FBot* RigStats(const AArenaMode& Mode,int32 Index)
    {
        return Mode.Stats.IsValidIndex(Index)?&Mode.Stats[Index]:nullptr;
    }

    USkeletalMeshComponent* LiveMesh(const AArenaMode& Mode) const
    {
        if(auto* P=Runner.Get()) return P->Health>0 && int32(P->Wounds.Life)==SubjectLife?P->GetMesh():nullptr;
        if(Mode.Bots.IsValidIndex(RigIndex)){
            auto* Rig=Mode.Bots[RigIndex].Get();
            const auto* S=RigStats(Mode,RigIndex);
            if(Rig && Rig==SubjectRig.Get() && S && S->HP>0 && S->Life==SubjectLife && !Rig->Fallen) return Rig->Body.Get();
        }
        return nullptr;
    }

    bool Visible(UWorld& World,AArenaRunner& Hero,USkeletalMeshComponent& Mesh) const
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ReelSight),false,&Hero);
        FHitResult Hit;
        const FVector From=Hero.Eyes->GetComponentLocation();
        const FVector To=Mesh.GetBoneLocation("spine_02");
        if(!World.LineTraceSingleByChannel(Hit,From,To,ECC_Visibility,Query)) return true;
        return Hit.GetActor()==Mesh.GetOwner() || Hit.GetComponent()==&Mesh;
    }

    bool Enemy(const AArenaState& State,const AArenaRunner& Hero,const AArenaRunner& Other) const
    {
        if(&Other==&Hero || Other.Health<=0 || Other.Frozen || !Other.Scorecard() || !Hero.Scorecard()) return false;
        return !State.TeamGame() || Other.Scorecard()->Team!=Hero.Scorecard()->Team;
    }

    // Test the actual shadow-casting Saltworks key. Ignore the two players,
    // not cover. This is a line-of-sight check, not a brightness measurement.
    static bool KnifeSun(UWorld& World,const AArenaState& State,const AArenaRunner& Hero,
                         const AArenaRunner& Other,FVector Stand)
    {
        const auto* Sun=State.FindComponentByClass<UDirectionalLightComponent>();
        if(!Sun || !Sun->CastShadows || Sun->Intensity<=0.f) return false;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ReelSun),false,&Hero);
        Query.AddIgnoredActor(&Other);
        for(FVector P:{Stand,Other.GetActorLocation(),(Stand+Other.GetActorLocation())*.5}){
            P.Z+=30.;
            if(World.LineTraceTestByChannel(P,P-Sun->GetForwardVector()*5000.,ECC_Visibility,Query)) return false;
        }
        return true;
    }

    // Choose the nearest opponent in sight. Snapshot rigs and pawns are both
    // eligible, so standalone, team and conversion modes all get covered.
    bool Choose(UWorld& World,AArenaMode& Mode,AArenaState& State,AArenaRunner& Hero,bool RequireSight)
    {
        const FVector Eye=Hero.Eyes->GetComponentLocation();
        double Best=TNumericLimits<double>::Max();
        AArenaRunner* BestRunner=nullptr;
        int32 BestRig=INDEX_NONE;
        for(AArenaRunner* P:Mode.Players){
            if(!P || !Enemy(State,Hero,*P) || !P->GetMesh()) continue;
            if(Knife && (P->ProtectedNow() || !KnifeSun(World,State,Hero,*P,P->GetActorLocation()))) continue;
            const double D=FVector::DistSquared(Eye,P->GetActorLocation());
            if(D<Best && (!RequireSight || Visible(World,Hero,*P->GetMesh()))){Best=D;BestRunner=P;BestRig=INDEX_NONE;}
        }
        for(int32 I=0;!Knife && I<Mode.Bots.Num();++I){
            AImpactRig* Rig=Mode.Bots[I].Get();
            const auto* S=RigStats(Mode,I);
            if(!Rig || !Rig->Body || Rig->Fallen || !S || S->HP<=0 || !Rig->Body->IsVisible()) continue;
            const double D=FVector::DistSquared(Eye,Rig->Body->GetComponentLocation());
            if(D<Best && (!RequireSight || Visible(World,Hero,*Rig->Body))){Best=D;BestRunner=nullptr;BestRig=I;}
        }
        if(!BestRunner && BestRig==INDEX_NONE) return false;
        Runner=BestRunner;
        RigIndex=BestRig;
        Watch=BestRunner?BestRunner->GetMesh():Mode.Bots[BestRig]->Body.Get();
        SubjectRig=BestRunner?nullptr:Mode.Bots[BestRig].Get();
        SeenSerial=BestRunner?BestRunner->Wounds.Serial:RigStats(Mode,BestRig)->Wounds.Serial;
        SeenHealth=BestRunner?BestRunner->Health:RigStats(Mode,BestRig)->HP;
        SubjectLife=BestRunner?int32(BestRunner->Wounds.Life):RigStats(Mode,BestRig)->Life;
        DeadAt=-1.;
        LostSince=-1.;
        ChoseAt=World.GetTimeSeconds();
        Snap=true;
        ++Subjects;
        if(auto* M=Watch.Get()) StandingHips=M->GetBoneLocation("pelvis").Z-M->GetComponentLocation().Z;
        UE_LOG(LogTemp,Display,TEXT("REEL subject f=%d kind=%s name=%s dist=%.0f"),Frame,BestRunner?TEXT("pawn"):TEXT("rig"),
            BestRunner?*BestRunner->GetName():*FString::Printf(TEXT("Rig%d"),BestRig),FMath::Sqrt(Best));
        return true;
    }

    // Put the reviewing player within ordinary engagement range of some
    // opponent when nobody has been in sight for a while. Only the observer
    // moves. Opponents keep their own navigation and combat state.
    void Approach(UWorld& World,AArenaMode& Mode,AArenaState& State,AArenaRunner& Hero)
    {
        if(!SurfaceArena.IsEmpty()) return;
        if(Beacon()) return; // Never reposition the player in a teleport proof.
        if(!LiveMesh(Mode) && !Choose(World,Mode,State,Hero,false)) return;
        auto* Mesh=Watch.Get();
        if(!Mesh) return;
        const FVector Center=Mesh->GetComponentLocation()+FVector(0,0,90);
        const double KnifeRanges[]={78.,74.,82.,86.};
        const double NearRanges[]={155.,175.,135.,190.};
        const double FarRanges[]={900.,1300.,650.,1700.};
        // A single pre-roll start, facing the incoming runner. Never
        // reposition either participant after capture has begun.
        const double Arrival=Knife?Runner->GetVelocity().Rotation().Yaw:0.;
        for(double Range:(Knife?KnifeRanges:(Close()?NearRanges:FarRanges))){
            for(int32 A=0;A<12;++A){
                const double Yaw=Knife?Arrival+(A%2?-1.:1.)*((A+1)/2)*30.:A*30.+Frame%30;
                const FVector Spot=Center+FRotator(0,Yaw,0).Vector()*Range;
                FHitResult Floor;
                FCollisionQueryParams Query(SCENE_QUERY_STAT(ReelFloor),false,&Hero);
                if(!World.LineTraceSingleByChannel(Floor,Spot+FVector(0,0,150),Spot-FVector(0,0,600),ECC_Visibility,Query)) continue;
                FVector Stand=Floor.ImpactPoint+FVector(0,0,Hero.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+4.);
                FRotator Face=(Center-Stand).Rotation();
                Face.Pitch=0;
                if(!World.FindTeleportSpot(&Hero,Stand,Face) || FVector::Dist2D(Stand,Floor.ImpactPoint)>40.) continue;
                if(Knife && (FVector::Dist(Stand,Runner->GetActorLocation())>88. ||
                    !KnifeSun(World,State,Hero,*Runner.Get(),Stand))) continue;
                if((Close() || Knife) && FVector::Dist(Stand,FluxCenter(*Mesh))>200.) continue;
                FHitResult Sight;
                if(World.LineTraceSingleByChannel(Sight,Stand+FVector(0,0,60),Mesh->GetBoneLocation("spine_02"),ECC_Visibility,Query) &&
                   Sight.GetActor()!=Mesh->GetOwner()) continue;
                if(!Hero.SetActorLocation(Stand,false,nullptr,ETeleportType::TeleportPhysics) && Knife) continue;
                Hero.GetCharacterMovement()->StopMovementImmediately();
                Hero.GetController()->SetControlRotation((Mesh->GetBoneLocation("spine_02")-Stand-FVector(0,0,60)).Rotation());
                ++Teleports;
                UE_LOG(LogTemp,Display,TEXT("REEL approach f=%d range=%.0f"),Frame,Range);
                Snap=true;
                return;
            }
        }
    }

    void Press(APlayerController& PC,FKey K,bool Down)
    {
        PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    }

    void Sample(const AArenaMode& Mode,const AArenaState& State,AArenaRunner& Hero,double Now)
    {
        if(!Runner.IsValid() && !RigStats(Mode,RigIndex)) return;
        auto* Mesh=Watch.Get();
        const auto* Gear=Hero.FindComponentByClass<UArenaGear>();
        const int32 Slot=Gear?Gear->ConfirmedSlot():0;
        const auto& Row=ArenaCatalog::View(&State,Slot,ArenaCatalog::Kit(&Hero));
        const int32 HP=Runner.IsValid()?Runner->Health:RigStats(Mode,RigIndex)?RigStats(Mode,RigIndex)->HP:0;
        const FArenaWounds* W=Runner.IsValid()?&Runner->Wounds:RigStats(Mode,RigIndex)?&RigStats(Mode,RigIndex)->Wounds:nullptr;
        if(W && W->Serial!=SeenSerial){
            SeenSerial=W->Serial;
            ++Hits;
            const FArenaRecoilSample* Last=W->Recent.IsEmpty()?nullptr:&W->Recent.Last();
            UE_LOG(LogTemp,Display,TEXT("REEL hit f=%d weapon=%s dmg=%d hp=%d region=%d energy=%d shatter=%d strength=%d support=%d style=%d missing=%d"),
                Frame,Row.Label,SeenHealth-HP,HP,int32(W->Region),int32(W->Energy),int32(W->bShatter),
                Last?int32(Last->Strength):-1,Last?int32(Last->Support):-1,Last?int32(Last->Style):-1,int32(W->Missing));
        }
        if(!State.FreezeGame() && HP<=0 && SeenHealth>0){
            UE_LOG(LogTemp,Display,TEXT("REEL kill f=%d weapon=%s"),Frame,Row.Label);
            SeenHealth=0;
        }
        SeenHealth=HP;
        if(!Mesh) return;
        const auto* Anim=Cast<UArenaLocomotionAnimInstance>(Mesh->GetAnimInstance());
        const double Hips=Mesh->GetBoneLocation("pelvis").Z-Mesh->GetComponentLocation().Z;
        const double Speed=Runner.IsValid()?Runner->GetVelocity().Size2D():
            (Mode.Guides.IsValidIndex(RigIndex) && Mode.Guides[RigIndex]?Mode.Guides[RigIndex]->GetVelocity().Size2D():Mesh->GetComponentVelocity().Size2D());
        const double Range=FVector::Dist(Hero.Eyes->GetComponentLocation(),Mesh->GetComponentLocation());
        if(Anim && !Mesh->IsSimulatingPhysics()){
            const auto& R=Anim->GetReaction();
            const auto& I=Anim->GetLocomotionProxy().Injury;
            UE_LOG(LogTemp,Display,TEXT("REEL pose f=%d hp=%d range=%.0f speed=%.0f weapon=%s fire=%d active=%d full=%d torso=%.1f shoulder=%.1f/%.1f hip=%.1f/%.1f knee=%.2f brace=%.2f step=%.2f collapse=%.2f stumble=%.2f travel=%.1f guard=%.2f/%.2f limp=%.2f arm=%.2f hipsDz=%.1f"),
                Frame,HP,Range,Speed,Row.Label,int32(Held),int32(R.Active()),int32(R.bFullBody),R.Torso.Angle.Size(),
                R.Shoulder[0].Angle.Size(),R.Shoulder[1].Angle.Size(),R.Hip[0].Angle.Size(),R.Hip[1].Angle.Size(),
                R.Knee,R.Brace,R.Step,R.Collapse,R.Stumble,R.TravelCm(),R.Guard[0],R.Guard[1],I.Leg,I.Arm,Hips-StandingHips);
        }else{
            UE_LOG(LogTemp,Display,TEXT("REEL body f=%d range=%.0f weapon=%s fire=%d sim=%d pelvisZ=%.1f speed=%.0f deadFor=%.3f"),
                Frame,Range,Row.Label,int32(Held),int32(Mesh->IsSimulatingPhysics()),Hips,
                Mesh->GetPhysicsLinearVelocity("pelvis").Size(),DeadAt>=0.?Now-DeadAt:-1.);
        }
    }

    void Frame3rd(UWorld& World,AArenaRunner& Hero,float Dt)
    {
        auto* Cam=Camera.Get();
        auto* Mesh=Watch.Get();
        if(!Cam) return;
        if(Mesh && Knife){
            // Frame both players, avoiding the old victim-only pan. Stay on
            // the blade side as they move. Pull in and widen near a wall.
            const FVector A=Hero.GetMesh()->GetBoneLocation("pelvis");
            const FVector B=Mesh->GetBoneLocation("pelvis");
            const FVector Mid=(A+B)*.5+FVector(0.,0.,10.);
            FVector Across=FVector::CrossProduct(FVector::UpVector,(B-A).GetSafeNormal2D());
            if(Across.IsNearlyZero()) Across=FVector::RightVector;
            if(!Snap && FVector::DotProduct(KnifeAxis,Across)<0.) Across=-Across;
            if(!Snap) Across=FMath::Lerp(KnifeAxis,Across,1.-FMath::Exp(-8.*Dt)).GetSafeNormal2D();
            FCollisionQueryParams Query(SCENE_QUERY_STAT(ReelPair),false,&Hero);
            Query.AddIgnoredActor(Mesh->GetOwner());
            Query.AddIgnoredActor(Runner.Get());
            const double WidthCm=FMath::Max(404.,FVector::Dist2D(A,B)+175.);
            const double Desired=WidthCm*.91;
            double Best=0.;
            FVector Next=Across;
            for(double Turn:{0.,24.,-24.,48.,-48.,180.}){
                const FVector Axis=Across.RotateAngleAxis(Turn,FVector::UpVector);
                const FVector To=Mid+Axis*Desired+FVector(0.,0.,46.);
                FHitResult Wall;
                const double Clear=World.LineTraceSingleByChannel(Wall,Mid,To,ECC_Visibility,Query)
                    ?FMath::Max(0.,double(Wall.Distance)-28.):Desired;
                if(Clear>Best){ Next=Axis; Best=Clear; }
                if(Best>=Desired*.78) break;
            }
            if(Best<100.) return Stop(TEXT("knife blocked side camera"));
            KnifeAxis=Next;
            const FVector Goal=Mid+KnifeAxis*Best+FVector(0.,0.,46.*Best/Desired);
            CamAt=Snap?Goal:FMath::Lerp(CamAt,Goal,1.-FMath::Exp(-13.*Dt));
            if(World.LineTraceTestByChannel(Mid,CamAt,ECC_Visibility,Query)) CamAt=Goal;
            Cam->SetActorLocationAndRotation(CamAt,(Mid-CamAt).Rotation());
            Cam->GetCaptureComponent2D()->FOVAngle=float(FMath::RadiansToDegrees(
                2.*FMath::Atan2(WidthCm*.5,FMath::Max(100.,FVector::Dist(CamAt,Mid)))));
            Snap=false;
        }else if(Mesh){
            const FVector Pelvis=Mesh->GetBoneLocation("pelvis");
            FVector Shot=(Pelvis-Hero.Eyes->GetComponentLocation()).GetSafeNormal2D();
            if(Shot.IsNearlyZero()) Shot=FVector::ForwardVector;
            const FVector Across=FVector::CrossProduct(FVector::UpVector,Shot);
            FVector Goal=FVector::ZeroVector;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(ReelCamera),false,Mesh->GetOwner());
            Query.AddIgnoredActor(&Hero);
            for(double Sign:{1.,-1.}){
                for(double Range:{380.,280.,200.}){
                    const FVector Try=Pelvis+Across*(Sign*Range)-Shot*(Range*.35)+FVector(0,0,55);
                    if(!World.LineTraceTestByChannel(Pelvis+FVector(0,0,40),Try,ECC_Visibility,Query)){Goal=Try;break;}
                }
                if(!Goal.IsZero()) break;
            }
            if(Goal.IsZero()) Goal=Pelvis-Shot*260.+FVector(0,0,90);
            CamAt=Snap?Goal:FMath::Lerp(CamAt,Goal,1.f-FMath::Exp(-5.f*Dt));
            Snap=false;
            Cam->SetActorLocationAndRotation(CamAt,(Pelvis+FVector(0,0,15)-CamAt).Rotation());
        }
        auto* Lens=Cam->GetCaptureComponent2D();
        auto* RT=Target.Get();
        if(!Lens || !RT || !Side) return;
        Lens->CaptureScene();
        TArray<FColor> Pixels;
        auto* Resource=RT->GameThread_GetRenderTargetResource();
        if(!Resource || !Resource->ReadPixels(Pixels) || Pixels.Num()!=Width*Height) return Stop(TEXT("side readback"));
        Side->Serialize(Pixels.GetData(),Pixels.Num()*sizeof(FColor));
    }

    FLinearColor KnifeTint=FLinearColor::Black;
    bool KnifeReady(const ASaltRunner& Hero) const
    {
        return Hero.Wounds.Life==ArmedLife && Hero.ActiveSlot==2 && Hero.Kit==SaltShop::Knot &&
            Hero.Ammo.Kit==Hero.Kit && !Hero.Ammo.Loaded && !Hero.Ammo.Reserve && !Hero.Ammo.Reloading() &&
            !Hero.bReduced && !Hero.bStableView && Hero.EffectsPreset>0 && Hero.Flash==0.f;
    }

    // Pre-actor tick sees the pose that just rendered, including the last PNG.
    // Read the mounted components, not the animation function or its input.
    bool ReadKnife(const ASaltRunner& Hero)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Hero);
        int32 Stocks=0,Hands=0,Cords=0,Fills=0;
        double X=0.,Degrees=0.;
        for(auto* Stock:Parts){
            if(!IsValid(Stock) || !Stock->bOnlyOwnerSee || !Stock->IsVisible() || Stock->bHiddenInGame ||
               !Stock->ComponentHasTag(TEXT("ArenaCollector"))) continue;
            auto* Body=Cast<UProceduralMeshComponent>(Stock->GetAttachParent());
            if(!Stock->IsRegistered() || !Stock->GetStaticMesh() ||
               Stock->GetStaticMesh()->GetName()!=TEXT("SM_Knot158") || Stock->IsCollisionEnabled() ||
               !Body || !Body->IsRegistered() || !Body->IsVisible() || Body->bHiddenInGame || !Body->bOnlyOwnerSee ||
               Body->GetAttachParent()!=Hero.Eyes || Body->GetNumSections() || Body->GetRelativeTransform().ContainsNaN()) return false;
            ++Stocks;
            X=Body->GetRelativeLocation().X;
            TArray<USceneComponent*> Children;
            Body->GetChildrenComponents(true,Children);
            for(auto* Child:Children){
                if(!IsValid(Child) || !Child->IsRegistered() || !Child->IsVisible() || Child->bHiddenInGame) continue;
                if(auto* Light=Cast<UPointLightComponent>(Child); Light && Light->Intensity!=0.f){
                    const auto& Channels=Light->LightingChannels;
                    if(Light->GetAttachParent()!=Body || Channels.bChannel0 || Channels.bChannel1 || !Channels.bChannel2 ||
                       !FMath::IsNearlyEqual(Light->Intensity,3.3f,.001f)) return false;
                    if(!Frame) KnifeTint=Light->GetLightColor();
                    else if(!KnifeTint.Equals(Light->GetLightColor(),.001f)) return false;
                    ++Fills;
                }
                if(auto* Core=Cast<UProceduralMeshComponent>(Child); Core && Core->GetNumSections()) return false;
                auto* Mesh=Cast<UPrimitiveComponent>(Child);
                if(!Mesh || !Mesh->bOnlyOwnerSee || Mesh->GetAttachParent()!=Body) continue;
                if(Mesh->ComponentHasTag(TEXT("ArenaGrip")) && Mesh->IsA<UPoseableMeshComponent>()) ++Hands;
                auto* Cord=Cast<UStaticMeshComponent>(Mesh);
                if(!Cord || !Cord->ComponentHasTag(TEXT("ArenaMechanism"))) continue;
                const FVector Pivot(-4.59735,0.,-9.747975);
                const auto Local=Cord->GetRelativeTransform();
                if(!Cord->GetStaticMesh() || Cord->GetStaticMesh()->GetName()!=TEXT("SM_Knot158_Action") ||
                   Cord->IsCollisionEnabled() || Local.ContainsNaN() || !Local.TransformPosition(Pivot).Equals(Pivot,.001) ||
                   !Local.TransformVector(FVector::RightVector).Equals(FVector::RightVector,.001)) return false;
                ++Cords;
                Degrees=FMath::RadiansToDegrees(2.*FMath::Asin(Local.GetRotation().Y));
            }
        }
        if(Stocks!=1 || Hands!=1 || Cords!=1 || Fills!=1 || !FMath::IsFinite(Degrees)) return false;
        if(!Frame) KnifeRest=X;
        const int32 Age=KnifeLast<0?0:Frame-KnifeLast;
        if(Age>0 && Age<18){
            KnifePeak=FMath::Max(KnifePeak,X-KnifeRest);
            KnifeAngle=FMath::Max(KnifeAngle,Degrees);
            KnifeReverse=FMath::Min(KnifeReverse,Degrees);
        }else{
            if(FMath::Abs(X-KnifeRest)>.1 || FMath::Abs(Degrees)>.01) return false;
            if(Age==18){
                if(KnifePeak<14. || KnifePeak>16.1 || KnifeAngle<10. || KnifeReverse>-2.) return false;
                ++KnifeCycles;
                UE_LOG(LogTemp,Display,TEXT("REEL knifeCycle f=%d peakMm=%d outDeci=%d backDeci=%d recovered=1"),
                    KnifeLast,int32(FMath::RoundToInt(10.*KnifePeak)),int32(FMath::RoundToInt(10.*KnifeAngle)),
                    int32(FMath::RoundToInt(-10.*KnifeReverse)));
                KnifePeak=KnifeAngle=KnifeReverse=0.;
            }
        }
        if(Frame) ++KnifeSamples;
        return true;
    }

    // The FBX's Muzzle socket is the actual point of the rigid blade.
    // Measure unsigned tip distance to the posed LOD0 surface, separately
    // from the authoritative trace distance. Neither controls gameplay.
    bool KnifeGap(AArenaRunner& Hero,USkeletalMeshComponent& Victim)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Hero);
        UStaticMeshComponent* Blade=nullptr;
        for(auto* Part:Parts){
            if(!IsValid(Part) || Part->bOnlyOwnerSee || !Part->ComponentHasTag(TEXT("ArenaCollector")) ||
               !Part->IsAttachedTo(Hero.GetMesh())) continue;
            if(Blade || !Part->IsRegistered() || Part->bHiddenInGame || !Part->IsVisible() || !Part->GetStaticMesh() ||
               Part->GetStaticMesh()->GetName()!=TEXT("SM_Knot158") || !Part->DoesSocketExist(TEXT("Muzzle"))) return false;
            Blade=Part;
        }
        if(!Blade) return false;
        const FVector Tip=Blade->GetSocketLocation(TEXT("Muzzle"));
        if(Tip.ContainsNaN() || !Blade->GetComponentTransform().InverseTransformPosition(Tip).Equals(FVector(22.,0.,5.),.01))
            return false;
        // Same CPU skin data as the impact attachment path in LabSurface.
        const auto* Render=Victim.GetSkeletalMeshRenderData();
        if(!Render || Render->LODRenderData.IsEmpty() || Render->CurrentFirstLODIdx!=0) return false;
        const auto& LOD=Render->LODRenderData[0];
        const auto* Index=LOD.MultiSizeIndexContainer.GetIndexBuffer();
        const auto* Weights=Victim.GetSkinWeightBuffer(0);
        if(!Index || !Index->GetNeedsCPUAccess() || !LOD.StaticVertexBuffers.PositionVertexBuffer.GetVertexData() ||
           !Weights || !Weights->GetNeedsCPUAccess() || Weights->GetNumVertices()!=LOD.GetNumVertices()) return false;
        TArray<FMatrix44f> Matrices;
        TArray<FVector3f> Points;
        Victim.CacheRefToLocalMatrices(Matrices);
        if(Matrices.IsEmpty()) return false;
        USkinnedMeshComponent::ComputeSkinnedPositions(&Victim,Points,Matrices,LOD,*Weights);
        const auto Pose=Victim.GetComponentTransform();
        for(auto& Point:Points) Point=FVector3f(Pose.TransformPosition(FVector(Point))-Tip);
        double Gap=DBL_MAX;
        FVector Delta=FVector::ZeroVector;
        for(const auto& Section:LOD.RenderSections){
            const uint32 End=Section.BaseIndex+3*Section.NumTriangles;
            if(End>uint32(Index->Num())) return false;
            for(uint32 I=Section.BaseIndex;I<End;I+=3){
                const int32 IA=Index->Get(I),IB=Index->Get(I+1),IC=Index->Get(I+2);
                if(!Points.IsValidIndex(IA) || !Points.IsValidIndex(IB) || !Points.IsValidIndex(IC)) return false;
                const FVector A(Points[IA]),B(Points[IB]),C(Points[IC]);
                if(((B-A)^(C-A)).SizeSquared()<.00001) continue;
                const FVector Q=FMath::ClosestPointOnTriangleToPoint(FVector::ZeroVector,A,B,C);
                if(Q.SizeSquared()<Gap){ Delta=Q; Gap=Q.SizeSquared(); }
            }
        }
        if(Gap==DBL_MAX || !FMath::IsFinite(Gap)) return false;
        const FVector Local=Camera->GetActorQuat().UnrotateVector(Delta);
        UE_LOG(LogTemp,Display,TEXT("REEL knifeGap f=%d age=%d tipToSkinMm=%d sideRightMm=%d sideUpMm=%d depthMm=%d"),
            KnifeLast,CaptureFrame-KnifeLast,int32(FMath::RoundToInt(FMath::Sqrt(Gap)*10.)),
            int32(FMath::RoundToInt(Local.Y*10.)),int32(FMath::RoundToInt(Local.Z*10.)),int32(FMath::RoundToInt(Local.X*10.)));
        return true;
    }

    // The PNG is rendered after input and animation. Read the side camera
    // and the two world poses on that same tick, including frame 299.
    // Sample the live camera after recoil and the final actor update. The
    // reticle distance is a vertex measurement, not a framebuffer mask.
    bool SampleOptics(AArenaState& State,AArenaRunner& Hero,APlayerController& PC,
                      const UStaticMeshComponent& Body,const UStaticMeshComponent& Slide,bool Left=false) const
    {
        const auto* Root=Body.GetAttachParent();
        if(!Root || Root!=Slide.GetAttachParent() || !Body.DoesSocketExist(TEXT("Muzzle")) ||
           !PC.PlayerCameraManager || !Body.bOnlyOwnerSee || Body.bOwnerNoSee ||
           Body.FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
           Body.IsCollisionEnabled() || Slide.IsCollisionEnabled() ||
           !Slide.GetRelativeScale3D().Equals(FVector::OneVector,.001) ||
           (!RotarySurface() && !Slide.GetRelativeRotation().IsNearlyZero(.001))) return false;
        const bool Duet=DuetSurface();
        const bool Mini=MinigunSurface();
        const FString Id=Mini?TEXT("Minigun158"):ChorusSurface()?TEXT("Chorus158"):Duet?TEXT("Duet158"):RailCycle?TEXT("Glacier158"):TEXT("Pulse158");
        FString Shell,Moving;
        const int32 BodyWidth=ArenaReelTextures::Resident(Body,Id,&Shell);
        const int32 SlideWidth=ArenaReelTextures::Resident(Slide,Id,&Moving);
        if(!BodyWidth || !SlideWidth) return false;
        double Frost=0.;
        if(RailCycle){
            const int32 Slot=Body.GetMaterialIndex(TEXT("Chassis_Glacier158"));
            auto* Glass=Slot==INDEX_NONE?nullptr:Cast<UMaterialInstanceDynamic>(Body.GetMaterial(Slot));
            if(!Glass) return false;
            Frost=Glass->K2_GetScalarParameterValue(TEXT("EmissiveScale"));
        }
        const auto& View=PC.PlayerCameraManager->GetCameraCacheView();
        if(View.FOV<=0. || View.FOV>=180.) return false;
        const double Focal=.5*Width/FMath::Tan(FMath::DegreesToRadians(.5*View.FOV));
        auto Local=[&](const FVector& P){return View.Rotation.UnrotateVector(P-View.Location);};
        auto Project=[&](const FVector& P){
            const FVector V=Local(P);
            return FVector2D(V.Y,-V.Z)*(Focal/FMath::Max(1.,V.X));
        };
        const FVector Tip=View.TransformWorldToFirstPerson(Body.GetSocketLocation(TEXT("Muzzle")),false);
        const FVector2D Point=Project(Tip);
        double Edge=1.e6;
        FBox2D Lips[6];
        for(auto& Lip:Lips) Lip.Init();
        for(const auto* Part:{&Body,&Slide}){
            const auto* Data=Part->GetStaticMesh()->GetRenderData();
            if(!Data || Data->LODResources.IsEmpty()) return false;
            const auto& VB=Data->LODResources[0].VertexBuffers.PositionVertexBuffer;
            if(!VB.GetVertexData() || !VB.GetNumVertices()) return false;
            const auto& Pose=Part->GetComponentTransform();
            for(uint32 I=0;I<VB.GetNumVertices();++I){
                const FVector P(VB.VertexPosition(I));
                if(Mini && Part==&Slide && FMath::Abs(P.X-62.)<.005){
                    // The six muzzle rims surround one fixed firing axis.
                    const int32 Sector=FMath::RoundToInt(FMath::Atan2(P.Y,P.Z+1.)*3./UE_DOUBLE_PI);
                    Lips[(Sector+6)%6]+=FVector2D(P.Y,P.Z);
                }
                const auto At=View.TransformWorldToFirstPerson(Pose.TransformPosition(P),false);
                if(Local(At).X>10.) Edge=FMath::Min(Edge,Project(At).Size());
            }
        }
        // Only the core has triangles. The sibling ring on a mounted
        // collector is empty. Check actual registered flash geometry.
        int32 Cores=0;
        double Span=0.,Gap=0.,Pixels=0.;
        for(USceneComponent* Child:Root->GetAttachChildren()){
            auto* Core=Cast<UProceduralMeshComponent>(Child);
            if(!Core || !Core->GetNumSections()) continue;
            auto* Sect=Core->GetProcMeshSection(0);
            if(!Core->IsRegistered() || !Core->IsVisible() || Core->bHiddenInGame || Core->IsCollisionEnabled() ||
               !Core->bOnlyOwnerSee || Core->bOwnerNoSee || Core->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
               !Sect || !Sect->bSectionVisible || Sect->ProcIndexBuffer.IsEmpty() ||
               Sect->ProcVertexBuffer.Num()!=(RailCycle?64:12)) return false;
            ++Cores;
            const FVector Center=View.TransformWorldToFirstPerson(Core->GetComponentLocation(),false);
            Gap=FVector::Distance(Tip,Center);
            Pixels=(Point-Project(Center)).Size();
            if(Core->GetRelativeScale3D().IsNearlyZero()) continue;
            FBox2D Bounds(ForceInit);
            for(const auto& V:Sect->ProcVertexBuffer){
                const auto At=View.TransformWorldToFirstPerson(Core->GetComponentTransform().TransformPosition(V.Position),false);
                const auto Pixel=Project(At);
                Bounds+=Pixel;
                Edge=FMath::Min(Edge,Pixel.Size());
            }
            Span=Bounds.GetSize().GetMax();
        }
        if(Cores!=1 || Edge==1.e6) return false;
        if(ChorusSurface()){
            // Both green faces feed the one fixed opening. Read the two
            // live material instances, not the mechanism's intended side.
            const int32 Upper=Body.GetMaterialIndex(TEXT("Ion"));
            const int32 Lower=Body.GetMaterialIndex(TEXT("IonLower"));
            auto* High=Upper==INDEX_NONE?nullptr:Cast<UMaterialInstanceDynamic>(Body.GetMaterial(Upper));
            auto* Low=Lower==INDEX_NONE?nullptr:Cast<UMaterialInstanceDynamic>(Body.GetMaterial(Lower));
            const auto* Gear=Hero.FindComponentByClass<UArenaGear>();
            if(!High || !Low || Low==High || !Gear || BodyWidth<2048 || SlideWidth<2048 ||
               Hero.FiringCollector(uint8(ArenaCatalog::EForm::Chorus))!=&Body ||
               !Body.GetSocketTransform(TEXT("Muzzle"),RTS_Component).GetLocation().Equals(FVector(46.50,0.,-2.22),.01)) return false;
            const FLinearColor A=High->K2_GetVectorParameterValue(TEXT("Signal"));
            const FLinearColor B=Low->K2_GetVectorParameterValue(TEXT("Signal"));
            const FVector Up=Slide.GetRelativeTransform().GetRotation().GetAxisZ();
            const double Turn=FMath::RadiansToDegrees(FMath::Atan2(-Up.Y,Up.Z));
            UE_LOG(LogTemp,Display,TEXT("REEL chorusView f=%d engine=%llu life=%u round=%d lmb=%d rmb=%d ammo=%d cooldown=%.7f shell=%s wheel=%s angle=%.5f upper=%.5f,%.5f,%.5f lower=%.5f,%.5f,%.5f tip=%.5f,%.5f,%.5f depth=%.4f x=%.3f y=%.3f clear=%.3f flash=%.3f gapCm=%.4f gapPx=%.4f"),
                CaptureFrame,uint64(GFrameCounter),ArmedLife,SurfaceRound,int32(PC.IsInputKeyDown(EKeys::LeftMouseButton)),
                int32(PC.IsInputKeyDown(EKeys::RightMouseButton)),Gear->Charges(CircuitPlay::Chorus),Hero.NextPulse,
                *Shell,*Moving,Turn,A.R,A.G,A.B,B.R,B.G,B.B,Tip.X,Tip.Y,Tip.Z,Local(Tip).X,Point.X,Point.Y,Edge,Span,Gap,Pixels);
            if(!AltHold){
                // Plasma has no puffs. Track the visible vanes rather than
                // the hidden core, including departure after the lip sample.
                if(const auto* Bolt=ChorusBolt.Get(); Bolt && CaptureFrame-BoltFrame<=3 &&
                   Bolt->IsRegistered() && Bolt->IsVisible() && !Bolt->bHiddenInGame){
                    const FVector Delta=Bolt->GetComponentLocation()-BoltStart;
                    UE_LOG(LogTemp,Display,TEXT("REEL chorusBolt f=%d engine=%llu id=%u age=%d travel=%.4f forward=%.4f"),
                        CaptureFrame,uint64(GFrameCounter),BoltId,CaptureFrame-BoltFrame,Delta.Size(),Delta|Bolt->GetForwardVector());
                }
                return true;
            }
            if(OwnerShot<0 || CaptureFrame-OwnerShot>1) return true;
            // Recover both endpoints of every full-intensity core from its
            // actual registered sphere. The receipt joins a contiguous chain
            // back to this frame's posed bore and the owner's resolved hit.
            const auto Color=FMath::Lerp(FLinearColor(.08f,1.f,.36f),FLinearColor::White,.65f);
            for(const auto* Part:TInlineComponentArray<UStaticMeshComponent*>(&State)){
                if(!Part->IsRegistered() || !Part->IsVisible() || Part->bHiddenInGame || Part->IsCollisionEnabled() ||
                   Part->GetStaticMesh()!=State.Sphere.Get()) continue;
                const auto Size=Part->GetComponentScale()*100.;
                auto* Paint=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
                if(!Paint || Size.X<=0. || Size.Y<2.8 || Size.Y>3.201 || FMath::Abs(Size.Y-Size.Z)>.001 ||
                   !Paint->K2_GetVectorParameterValue(TEXT("Tint")).Equals(Color,.001f) ||
                   Paint->K2_GetScalarParameterValue(TEXT("Glow"))<8.f) continue;
                const FVector Half=Part->GetForwardVector()*(Size.X*.5);
                const FVector Begin=Part->GetComponentLocation()-Half,End=Part->GetComponentLocation()+Half;
                UE_LOG(LogTemp,Display,TEXT("REEL chorusLink f=%d engine=%llu id=%u gapCm=%.5f gapPx=%.5f from=%.5f,%.5f,%.5f to=%.5f,%.5f,%.5f"),
                    CaptureFrame,uint64(GFrameCounter),Part->GetUniqueID(),FVector::Distance(Begin,Tip),(Point-Project(Begin)).Size(),
                    Begin.X,Begin.Y,Begin.Z,End.X,End.Y,End.Z);
            }
            return true;
        }
        if(Mini){
            const auto* Gear=Hero.FindComponentByClass<UArenaGear>();
            const int32 Ion=Body.GetMaterialIndex(TEXT("Ion"));
            auto* Band=Ion==INDEX_NONE?nullptr:Cast<UMaterialInstanceDynamic>(Body.GetMaterial(Ion));
            if(!Band || !Gear || BodyWidth<2048 || SlideWidth<2048 ||
               Hero.FiringCollector(uint8(ArenaCatalog::EForm::Minigun))!=&Body ||
               !Body.GetSocketTransform(TEXT("Muzzle"),RTS_Component).GetLocation().Equals(FVector(62,0,-1),.01)) return false;
            FVector Center=FVector::ZeroVector;
            for(int32 I=0;I<6;++I){
                const auto& Lip=Lips[I];
                const double Theta=I*UE_DOUBLE_PI/3.;
                if(!Lip.bIsValid || Lip.GetSize().GetMin()<2.8 ||
                   !Lip.GetCenter().Equals(FVector2D(3.587*FMath::Sin(Theta),3.587*FMath::Cos(Theta)-1.),.02)) return false;
                Center+=FVector(62.,Lip.GetCenter().X,Lip.GetCenter().Y);
            }
            const FVector Mouth=View.TransformWorldToFirstPerson(Slide.GetComponentTransform().TransformPosition(Center/6.),false);
            const auto BandRGB=Band->K2_GetVectorParameterValue(TEXT("Signal"));
            const FVector Up=Slide.GetRelativeTransform().GetRotation().GetAxisZ();
            const double Turn=FMath::RadiansToDegrees(FMath::Atan2(-Up.Y,Up.Z));
            UE_LOG(LogTemp,Display,TEXT("REEL rotaryView f=%d engine=%llu life=%u round=%d lmb=%d rmb=%d ammo=%d cooldown=%.7f shell=%s rotor=%s angle=%.5f band=%.5f,%.5f,%.5f tip=%.5f,%.5f,%.5f depth=%.4f x=%.3f y=%.3f clear=%.3f flash=%.3f gapCm=%.5f gapPx=%.5f rimsCm=%.5f rimsPx=%.5f"),
                CaptureFrame,uint64(GFrameCounter),ArmedLife,SurfaceRound,int32(PC.IsInputKeyDown(EKeys::LeftMouseButton)),
                int32(PC.IsInputKeyDown(EKeys::RightMouseButton)),Gear->Charges(CircuitPlay::Minigun),Hero.NextPulse,
                *Shell,*Moving,Turn,BandRGB.R,BandRGB.G,BandRGB.B,Tip.X,Tip.Y,Tip.Z,Local(Tip).X,Point.X,Point.Y,Edge,Span,Gap,Pixels,
                FVector::Dist(Tip,Mouth),(Point-Project(Mouth)).Size());
        }else if(Duet){
            // Owner view at the end of the tick. The paired mount reflects
            // its stock, but the actor's matching hand must stay unmirrored.
            if(Root->GetAttachParent()!=Hero.Eyes || !Root->IsVisible() ||
               (Root->GetRelativeScale3D().Y<0.)!=Left || !Body.GetRelativeTransform().Equals(FTransform::Identity,.001) ||
               !Slide.bOnlyOwnerSee || Slide.bOwnerNoSee || Slide.FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson)
                return false;
            const UPoseableMeshComponent* Hand=nullptr;
            for(const auto& Child:Root->GetAttachChildren()){
                if(!Child || !Child->ComponentHasTag(TEXT("ArenaGrip"))) continue;
                if(Hand) return false;
                Hand=Cast<UPoseableMeshComponent>(Child);
            }
            if(!Hand || !Hand->IsRegistered() || !Hand->IsVisible() || Hand->bHiddenInGame || !Hand->bOnlyOwnerSee ||
               Hand->bOwnerNoSee || Hand->IsCollisionEnabled() || Hand->GetComponentScale().Y<=0. ||
               !ArenaView::MatchesCharacterGrip(Hand,Left)) return false;
            const int32 Ion=Body.GetMaterialIndex(TEXT("Ion"));
            auto* Meter=Ion==INDEX_NONE?nullptr:Cast<UMaterialInstanceDynamic>(Body.GetMaterial(Ion));
            if(!Meter) return false;
            const auto Signal=Meter->K2_GetVectorParameterValue(TEXT("Signal"));
            const FVector Stroke=Slide.GetRelativeLocation();
            UE_LOG(LogTemp,Display,TEXT("REEL duetView f=%d engine=%llu life=%u round=%d side=%d grip=%s shell=%s slide=%s stroke=%.5f signal=%.5f depth=%.3f x=%.3f y=%.3f flash=%.3f gapCm=%.5f gapPx=%.5f lmb=%d rmb=%d tip=%.5f,%.5f,%.5f clear=%.3f"),
                CaptureFrame,uint64(GFrameCounter),ArmedLife,SurfaceRound,int32(Left),*Hand->GetSkinnedAsset()->GetName(),
                *Shell,*Moving,-Stroke.X,Signal.R+Signal.G+Signal.B,Local(Tip).X,Point.X,Point.Y,Span,Gap,Pixels,
                int32(PC.IsInputKeyDown(EKeys::LeftMouseButton)),int32(PC.IsInputKeyDown(EKeys::RightMouseButton)),
                Tip.X,Tip.Y,Tip.Z,Edge);
            // Verify each full atlas, the mounted bore and the active card
            // independently of the inventory's alternating-side flag.
            const bool Fired=OwnerShot==CaptureFrame;
            const bool Active=Left==(PairedHold() && Accepted%2==0);
            if(BodyWidth<2048 || SlideWidth<2048 || FMath::Abs(Stroke.Y)>=.001 || FMath::Abs(Stroke.Z)>=.001 ||
               Local(Tip).X<=10. || (Left?Point.X>=0.:Point.X<=0.) || FMath::Abs(Point.X)>=Width*.5 ||
               FMath::Abs(Point.Y)>=Height*.5 || Gap>=.01 || Pixels>=.5 ||
               (Fired && (Active?(Span<=1. || Hero.FiringCollector(uint8(ArenaCatalog::EForm::Duet))!=&Body):Span!=0.)))
                return false;
            // Scan the actual registered glint just once, relative to the
            // same firing socket on the shot and possible next-tick draw.
            if(!Active) return true;
        }else UE_LOG(LogTemp,Display,TEXT("REEL bore f=%d engine=%llu life=%u held=%d alt=%d shell=%s slide=%s frost=%.5f recoil=%.5f impulse=%.5f tip=%.5f,%.5f,%.5f depth=%.4f x=%.3f y=%.3f clear=%.3f flash=%.3f gapCm=%.4f gapPx=%.4f"),
            CaptureFrame,uint64(GFrameCounter),ArmedLife,int32(PC.IsInputKeyDown(EKeys::LeftMouseButton)),
            int32(PC.IsInputKeyDown(EKeys::RightMouseButton)),*Shell,*Moving,Frost,Hero.RecoilPitch,Hero.RecoilPitchVel,
            Tip.X,Tip.Y,Tip.Z,Local(Tip).X,Point.X,Point.Y,Edge,Span,Gap,Pixels);
        if(OwnerShot<0 || CaptureFrame-OwnerShot>1) return true;
        if(RailCycle){
            for(auto* Ribbon:TInlineComponentArray<UProceduralMeshComponent*>(&State)){
                if(!Ribbon->IsRegistered() || !Ribbon->IsVisible() || Ribbon->bHiddenInGame ||
                   Ribbon->IsCollisionEnabled() || Ribbon->GetNumSections()!=3) continue;
                const auto* Line=Ribbon->GetProcMeshSection(0);
                if(!Line || !Line->bSectionVisible || Line->ProcVertexBuffer.Num()!=12 ||
                   Line->ProcIndexBuffer.IsEmpty()) continue;
                auto RingCenter=[&](int32 Base){
                    FVector Sum=FVector::ZeroVector;
                    for(int32 J=0;J<6;++J) Sum+=Line->ProcVertexBuffer[Base+J].Position;
                    return Ribbon->GetComponentTransform().TransformPosition(Sum/6.);
                };
                const FVector Start=RingCenter(0),End=RingCenter(6);
                UE_LOG(LogTemp,Display,TEXT("REEL rail f=%d engine=%llu id=%u gapCm=%.5f gapPx=%.5f end=%.5f,%.5f,%.5f"),
                    CaptureFrame,uint64(GFrameCounter),Ribbon->GetUniqueID(),FVector::Dist(Tip,Start),
                    (Point-Project(Start)).Size(),End.X,End.Y,End.Z);
            }
        }else{
            // This is a moving, intentionally downrange glint. Compare the
            // registered mesh with the independently logged hit and path.
            for(const auto* Part:TInlineComponentArray<UStaticMeshComponent*>(&State)){
                if(!Part->IsRegistered() || !Part->IsVisible() || Part->bHiddenInGame || Part->IsCollisionEnabled() ||
                   Part->GetStaticMesh()!=State.Block.Get()) continue;
                const auto Size=Part->GetComponentScale()*100.;
                if(Size.X<=0. || Size.X>9.01 || FMath::Abs(Size.Z-.44*Size.Y)>.0001) continue;
                auto* Paint=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
                if(!Paint || !Paint->K2_GetVectorParameterValue(TEXT("Tint")).Equals(FLinearColor(1.f,.74f,.28f),.001f)) continue;
                const FVector At=Part->GetComponentLocation(),Axis=Part->GetForwardVector();
                const FVector From=At-Axis*((At-Tip)|Axis);
                UE_LOG(LogTemp,Display,TEXT("REEL glint f=%d engine=%llu id=%u gapCm=%.5f gapPx=%.5f at=%.5f,%.5f,%.5f axis=%.8f,%.8f,%.8f length=%.5f"),
                    CaptureFrame,uint64(GFrameCounter),Part->GetUniqueID(),FVector::Dist(Tip,From),(Point-Project(From)).Size(),
                    At.X,At.Y,At.Z,Axis.X,Axis.Y,Axis.Z,Size.X);
            }
        }
        return true;
    }

    bool SampleContact(AArenaState& State,AArenaRunner& Hero,APlayerController& PC,
                    const UStaticMeshComponent& Body,const UStaticMeshComponent& Wheel,const FLinearColor& Signal) const
    {
        auto Reject=[this](const TCHAR* Gate){
            UE_LOG(LogTemp,Display,TEXT("REEL %sMismatch f=%d gate=%s"),Hammer()?TEXT("hammer"):TEXT("flux"),CaptureFrame,Gate);
            return false;
        };
        const auto* Root=Body.GetAttachParent();
        if(!Root || Root!=Wheel.GetAttachParent() || Root->GetAttachParent()!=Hero.Eyes || !Root->IsVisible() ||
           !Body.bOnlyOwnerSee || Body.bOwnerNoSee || Body.FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
           !Body.GetRelativeTransform().Equals(FTransform::Identity,.001) || Body.IsCollisionEnabled() ||
           Wheel.IsCollisionEnabled() || !Body.DoesSocketExist(TEXT("Muzzle"))) return Reject(TEXT("mount"));
        FString Fixed,Moving;
        const FString Asset=Hammer()?TEXT("ImpactHammer158"):TEXT("Flux158");
        if(ArenaReelTextures::Resident(Body,Asset,&Fixed)<2048 ||
           ArenaReelTextures::Resident(Wheel,Asset,&Moving)<2048) return Reject(TEXT("atlas"));
        const UPoseableMeshComponent* Grip=nullptr;
        for(USceneComponent* Child:Root->GetAttachChildren()){
            if(!Child) continue;
            if(Child->ComponentHasTag(TEXT("ArenaGrip"))){
                if(Grip) return Reject(TEXT("duplicate grip"));
                Grip=Cast<UPoseableMeshComponent>(Child);
            }
            // A contact tool has no mounted muzzle cards, even during a swing.
            if(auto* Flash=Cast<UProceduralMeshComponent>(Child); Flash && Flash->GetNumSections()) return Reject(TEXT("flash card"));
        }
        // SyncLight keeps one channel-two fill on the stock. A firing
        // light is a separate child of the muzzle, never this fill.
        int32 Fills=0;
        for(auto* Light:TInlineComponentArray<UPointLightComponent*>(&Hero)){
            if(!Light->IsAttachedTo(Root) || !Light->IsVisible() || Light->Intensity<=0.f) continue;
            const auto& Channels=Light->LightingChannels;
            if(Light->GetAttachParent()!=Root || Channels.bChannel0 || Channels.bChannel1 || !Channels.bChannel2 ||
               !FMath::IsNearlyEqual(Light->AttenuationRadius,53.f,.01f)) return Reject(TEXT("unexpected light"));
            ++Fills;
        }
        if(Fills!=1) return Reject(TEXT("private fill"));
        if(!Grip || !Grip->IsVisible() || Grip->bHiddenInGame || !Grip->IsRegistered() || Grip->IsCollisionEnabled() ||
           !Grip->bOnlyOwnerSee || Grip->bOwnerNoSee || Grip->GetComponentScale().Y<=0. ||
           !ArenaView::MatchesCharacterGrip(Grip,false)) return Reject(TEXT("actor grip"));
        if(Hammer()){
            // The fixed socket marks the relaxed contact plane. Follow the
            // actual moving LOD0 diamond in the owner's view.
            const auto& Piston=Wheel.GetRelativeTransform();
            const auto* Data=Wheel.GetStaticMesh()->GetRenderData();
            if(!Data || Data->LODResources.IsEmpty() || !Piston.IsValid() ||
               !Piston.GetRotation().IsIdentity(.001) || !Piston.GetScale3D().Equals(FVector::OneVector,.001) ||
               !Body.GetSocketTransform(TEXT("Muzzle"),RTS_Component).GetLocation().Equals(FVector(42,0,0),.01) ||
               !Piston.GetLocation().Equals(FVector(Piston.GetLocation().X,0,0),.001)) return Reject(TEXT("piston"));
            const auto& VB=Data->LODResources[0].VertexBuffers.PositionVertexBuffer;
            if(!VB.GetVertexData()) return Reject(TEXT("head vertices"));
            FBox2D Diamond(ForceInit);
            for(uint32 I=0;I<VB.GetNumVertices();++I){
                const FVector P(VB.VertexPosition(I));
                if(P.X>42.01) return Reject(TEXT("strike plane"));
                if(FMath::Abs(P.X-42.)<.005) Diamond+=FVector2D(P.Y,P.Z);
            }
            if(!Diamond.bIsValid || Diamond.GetSize().GetMin()<3.9 ||
               !Diamond.GetCenter().IsNearlyZero(.01)) return Reject(TEXT("pad center"));
            const FVector Front=Piston.TransformPosition(FVector(42.,Diamond.GetCenter().X,Diamond.GetCenter().Y));
            const auto& CameraView=PC.PlayerCameraManager->GetCameraCacheView();
            const FVector Tip=CameraView.TransformWorldToFirstPerson(Body.GetComponentTransform().TransformPosition(Front),false);
            const FVector Pad=CameraView.Rotation.UnrotateVector(Tip-CameraView.Location);
            if(Pad.X<=10. || CameraView.FOV<=0.f || CameraView.FOV>=180.f) return Reject(TEXT("projection"));
            const double Scale=.5*Width/(FMath::Tan(FMath::DegreesToRadians(.5*CameraView.FOV))*Pad.X);
            UE_LOG(LogTemp,Display,TEXT("REEL hammerView f=%d engine=%llu life=%u round=%d shell=%s head=%s tipCm=%.5f x=%.3f y=%.3f signal=%.5f,%.5f,%.5f lmb=%d rmb=%d hp=%d"),
                CaptureFrame,uint64(GFrameCounter),ArmedLife,SurfaceRound,*Fixed,*Moving,Front.X,Pad.Y*Scale,-Pad.Z*Scale,
                Signal.R,Signal.G,Signal.B,int32(PC.IsInputKeyDown(EKeys::LeftMouseButton)),
                int32(PC.IsInputKeyDown(EKeys::RightMouseButton)),int32(Hero.Health));
            // Recover the surface point from the actual 1..4 cm compression mark.
            for(const auto* Part:TInlineComponentArray<UStaticMeshComponent*>(&State)){
                if(!Part->IsRegistered() || !Part->IsVisible() || Part->bHiddenInGame || Part->IsCollisionEnabled() ||
                   Part->GetStaticMesh()!=State.Sphere.Get()) continue;
                const FVector Size=Part->GetComponentScale()*100.;
                if(FMath::Abs(Size.X-3.)>.001 || Size.Y<1.2 || Size.Y>2.11 || FMath::Abs(Size.Y-Size.Z)>.001) continue;
                auto* Paint=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
                if(!Paint || !Paint->K2_GetVectorParameterValue(TEXT("Tint")).Equals(FLinearColor(1.f,.32f,.06f),.001f)) continue;
                const FVector Surface=Part->GetComponentLocation()-Part->GetForwardVector()*2.5;
                UE_LOG(LogTemp,Display,TEXT("REEL hammerMark f=%d engine=%llu hit=%.5f,%.5f,%.5f width=%.5f"),
                    CaptureFrame,uint64(GFrameCounter),Surface.X,Surface.Y,Surface.Z,Size.Y);
            }
            return true;
        }
        const FVector Hub(20.,0.,-3.84);
        const auto& Pose=Wheel.GetRelativeTransform();
        if(!Pose.IsValid() || !Pose.GetScale3D().Equals(FVector::OneVector,.001) ||
           !Pose.GetRotation().GetAxisY().Equals(FVector::RightVector,.001) ||
           !Body.GetSocketTransform(TEXT("Muzzle"),RTS_Component).GetLocation().Equals(FVector(28.,0.,-3.84),.01))
            return Reject(TEXT("wheel axis or rim socket"));
        const double Gap=FVector::Dist(Pose.TransformPosition(Hub),Hub);
        const FVector Up=Pose.GetRotation().GetAxisZ();
        const double Angle=FMath::RadiansToDegrees(FMath::Atan2(Up.X,Up.Z));
        const auto& View=PC.PlayerCameraManager->GetCameraCacheView();
        const FVector At=View.TransformWorldToFirstPerson(Body.GetComponentTransform().TransformPosition(Hub),false);
        const FVector Local=View.Rotation.UnrotateVector(At-View.Location);
        if(Gap>.01 || Local.X<=1. || View.FOV<=0.f || View.FOV>=180.f) return Reject(TEXT("pivot or projection"));
        const double Lens=.5*Width/FMath::Tan(FMath::DegreesToRadians(.5*View.FOV));
        UE_LOG(LogTemp,Display,TEXT("REEL fluxView f=%d engine=%llu life=%u round=%d grip=%s shell=%s wheel=%s angle=%.5f pivot=%.5f x=%.3f y=%.3f signal=%.5f lmb=%d rmb=%d hp=%d"),
            CaptureFrame,uint64(GFrameCounter),ArmedLife,SurfaceRound,*Grip->GetSkinnedAsset()->GetName(),
            *Fixed,*Moving,Angle,Gap,Local.Y*Lens/Local.X,-Local.Z*Lens/Local.X,Signal.R+Signal.G+Signal.B,
            int32(PC.IsInputKeyDown(EKeys::LeftMouseButton)),int32(PC.IsInputKeyDown(EKeys::RightMouseButton)),int32(Hero.Health));
        // Other players can be firing simultaneously. The verifier associates
        // this cyan sweep with the owner's resolved contact axis and tick.
        for(const auto* Part:TInlineComponentArray<UStaticMeshComponent*>(&State)){
            if(!Part->IsRegistered() || !Part->IsVisible() || Part->bHiddenInGame || Part->IsCollisionEnabled() ||
               Part->GetStaticMesh()!=State.Sphere.Get()) continue;
            const FVector Size=Part->GetComponentScale()*100.;
            if(Size.X<=0. || Size.X>34.21 || Size.Y<1.73 || Size.Y>3.01 || FMath::Abs(Size.Y-Size.Z)>.001) continue;
            auto* Paint=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
            if(!Paint || !Paint->K2_GetVectorParameterValue(TEXT("Tint")).Equals(FLinearColor(.16f,.92f,1.f),.001f)) continue;
            const FVector P=Part->GetComponentLocation();
            UE_LOG(LogTemp,Display,TEXT("REEL fluxArc f=%d engine=%llu at=%.5f,%.5f,%.5f size=%.5f,%.5f"),
                CaptureFrame,uint64(GFrameCounter),P.X,P.Y,P.Z,Size.X,Size.Y);
        }
        return true;
    }

    bool SampleBeacon(AArenaState& State,AArenaRunner& Hero,APlayerController& PC,
                      const UStaticMeshComponent& Body,const FLinearColor& Signal)
    {
        const auto* Card=Hero.Scorecard();
        const auto* Root=Body.GetAttachParent();
        const FVector Axle(20.,0.,.5);
        if(!Card || !PC.PlayerCameraManager || !Root || Root->GetAttachParent()!=Hero.Eyes || !Root->IsVisible() ||
           !Body.bOnlyOwnerSee || Body.bOwnerNoSee || Body.IsCollisionEnabled() ||
           Body.FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
           !Body.GetRelativeTransform().Equals(FTransform::Identity,.001) ||
           !Body.DoesSocketExist(TEXT("Muzzle")) ||
           !Body.GetSocketTransform(TEXT("Muzzle"),RTS_Component).GetLocation().Equals(FVector(26.,0.,.5),.001)) return false;
        // SyncCradle deliberately hides the indexed part during deployment.
        // Locate the registered attachment even when the visible list omits it.
        const UStaticMeshComponent* DiscPart=nullptr;
        for(const USceneComponent* Child:Root->GetAttachChildren()){
            if(!Child) continue;
            if(Child->ComponentHasTag(TEXT("ArenaMechanism"))){
                if(DiscPart) return false;
                DiscPart=Cast<UStaticMeshComponent>(Child);
            }
            if(const auto* Flash=Cast<UProceduralMeshComponent>(Child); Flash && Flash->GetNumSections()) return false;
        }
        if(!DiscPart || !DiscPart->IsRegistered() || DiscPart->bHiddenInGame || !DiscPart->bOnlyOwnerSee ||
           DiscPart->bOwnerNoSee || DiscPart->IsCollisionEnabled() || !DiscPart->GetStaticMesh() ||
           DiscPart->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
           DiscPart->GetStaticMesh()->GetOutermost()->GetName()!=TEXT("/Game/Pickups/Armory/Actions/SM_Translocator158_Action")) return false;
        const auto& Pose=DiscPart->GetRelativeTransform();
        if(!Pose.IsValid() || !Pose.GetScale3D().Equals(FVector::OneVector,.001) ||
           !Pose.TransformPosition(Axle).Equals(Axle,.001) ||
           !Pose.GetRotation().GetAxisZ().Equals(FVector::UpVector,.001)) return false;
        const auto& View=PC.PlayerCameraManager->GetCameraCacheView();
        if(!ArenaVortexGripProof::MeasureTranslocator(Hero,Body,*DiscPart,CaptureFrame,View)) return false;
        FString ShellMaps,DiscMaps;
        const int32 StockSize=ArenaReelTextures::Resident(Body,TEXT("Translocator158"),&ShellMaps);
        const int32 DiscSize=ArenaReelTextures::Resident(*DiscPart,TEXT("Translocator158"),&DiscMaps);
        const bool Deployed=State.HasDeployedBeacon(Card->GetPlayerId());
        const FVector Hub=View.TransformWorldToFirstPerson(Body.GetComponentTransform().TransformPosition(Axle),false);
        const FVector Rim=View.TransformWorldToFirstPerson(Body.GetSocketLocation(TEXT("Muzzle")),false);
        const double Focal=.5*Width/FMath::Tan(FMath::DegreesToRadians(.5*View.FOV));
        auto Project=[&](const FVector& At){
            const FVector V=View.Rotation.UnrotateVector(At-View.Location);
            return FVector2D(V.Y,-V.Z)*(Focal/FMath::Max(1.,V.X));
        };
        const FVector2D XY=Project(Hub);
        const FVector Forward=Pose.GetRotation().GetAxisX();
        UE_LOG(LogTemp,Display,TEXT("REEL cradle f=%d engine=%llu life=%u round=%d id=%u deployed=%d docked=%d shell=%s disc=%s rad=%.7f signal=%.5f,%.5f,%.5f hub=%.4f,%.4f,%.4f xy=%.3f,%.3f rimPx=%.3f lmb=%d rmb=%d hp=%d"),
            CaptureFrame,uint64(GFrameCounter),ArmedLife,SurfaceRound,DiscId,int32(Deployed),int32(DiscPart->IsVisible()),
            *ShellMaps,*DiscMaps,FMath::Atan2(Forward.Y,Forward.X),Signal.R,Signal.G,Signal.B,
            Hub.X,Hub.Y,Hub.Z,XY.X,XY.Y,(Project(Rim)-XY).Size(),int32(PC.IsInputKeyDown(EKeys::LeftMouseButton)),
            int32(PC.IsInputKeyDown(EKeys::RightMouseButton)),int32(Hero.Health));
        if(StockSize<2048 || DiscSize<2048) return false;

        // Bind the detached mesh through the first owner launch callback.
        // The invisible proxy sphere or an unrelated beacon cannot stand in
        // for the actual mesh nested below its procedural pivot.
        const auto* Core=BeaconCore.Get();
        const auto* Pivot=BeaconPivot.Get();
        if(!Core && !Pivot) return !FlyingDisc.IsValid() && (!Deployed || CaptureFrame==DiscFrame);
        if(!Core || !Pivot || !Deployed || !Pivot->IsRegistered() || !Pivot->IsVisible() || Pivot->bHiddenInGame ||
           Pivot->GetAttachParent()!=Core || !Pivot->ComponentHasTag(TEXT("ArenaBeaconPivot")) ||
           Core->GetOwner()!=&State || !Core->IsRegistered()) return false;
        const UStaticMeshComponent* Field=nullptr;
        for(const USceneComponent* Child:Pivot->GetAttachChildren()){
            if(!Child || !Child->ComponentHasTag(TEXT("ArenaBeaconDisc"))) continue;
            if(Field) return false;
            Field=Cast<UStaticMeshComponent>(Child);
        }
        if(!Field || !Field->IsRegistered() || !Field->IsVisible() || Field->bHiddenInGame ||
           Field->bOnlyOwnerSee || Field->bOwnerNoSee || Field->IsCollisionEnabled() ||
           Field->GetStaticMesh()!=DiscPart->GetStaticMesh() ||
           (CaptureFrame!=BeaconFirst && FlyingDisc.Get()!=Field)) return false;
        FlyingDisc=Field;
        const FVector Center=Field->GetComponentTransform().TransformPosition(Axle);
        const FVector Scale=Field->GetComponentScale();
        if(!Center.Equals(Pivot->GetComponentLocation(),.001) || Scale.ContainsNaN() || Scale.GetMin()<=0.) return false;
        const FVector2D Draw=Project(Center);
        const double Depth=(Center-View.Location)|View.Rotation.Vector();
        // Measure the actual projected spans of the dressed LOD, including
        // the lower contact face, instead of the 24 cm proxy sphere.
        const auto* Data=Field->GetStaticMesh()->GetRenderData();
        if(!Data || Data->LODResources.IsEmpty()) return false;
        const auto& Points=Data->LODResources[0].VertexBuffers.PositionVertexBuffer;
        if(!Points.GetVertexData() || !Points.GetNumVertices()) return false;
        FBox2D Box(ForceInit),Seated(ForceInit);
        double Base=DBL_MAX;
        for(uint32 I=0;I<Points.GetNumVertices();++I){
            const FVector Local(Points.VertexPosition(I));
            const FVector V=Field->GetComponentTransform().TransformPosition(Local);
            Box+=Project(V);
            if(CaptureFrame==BeaconFirst)
                Seated+=Project(View.TransformWorldToFirstPerson(DiscPart->GetComponentTransform().TransformPosition(Local),false));
            Base=FMath::Min(Base,(V-Center)|Field->GetUpVector());
        }
        if(CaptureFrame==BeaconFirst){
            // Measure the indexed action in its hidden dock, using the same
            // final camera as the free mesh. No diameter or proxy assumption.
            UE_LOG(LogTemp,Display,TEXT("REEL seatedDisc f=%d engine=%llu id=%u part=%u span=%.3f,%.3f"),
                CaptureFrame,uint64(GFrameCounter),DiscId,Field->GetUniqueID(),Seated.GetSize().X,Seated.GetSize().Y);
            PreviousDisc=Field->GetComponentQuat();
        }
        // Parallel transport removes the tilt toward level. World yaw alone
        // can vary even when spin around the moving disc normal is constant.
        const FQuat CurrentDisc=Field->GetComponentQuat();
        const FVector Up=CurrentDisc.GetAxisZ();
        const FVector Transport=FQuat::FindBetweenNormals(PreviousDisc.GetAxisZ(),Up).RotateVector(PreviousDisc.GetAxisX());
        const FVector Nose=CurrentDisc.GetAxisX();
        const double Spin=FMath::RadiansToDegrees(FMath::Atan2((Transport^Nose)|Up,Transport|Nose));
        PreviousDisc=CurrentDisc;
        UE_LOG(LogTemp,Display,TEXT("REEL discPose f=%d engine=%llu part=%u scale=%.6f,%.6f,%.6f level=%.6f twist=%.4f"),
            CaptureFrame,uint64(GFrameCounter),Field->GetUniqueID(),Scale.X,Scale.Y,Scale.Z,Up.Z,Spin);
        FString Maps;
        const int32 WorldSize=ArenaReelTextures::Resident(*Field,TEXT("Translocator158"),&Maps);
        const FVector Normal=Core->GetUpVector();
        const double Seat=(Core->GetComponentLocation()-Center)|Normal;
        double Gap=-1.;
        if(Seat>.1){
            if(!Up.Equals(Normal,.001)) return false;
            FHitResult Floor;
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(ReelDiscFloor),false,&Hero);
            if(State.GetWorld()->LineTraceSingleByChannel(Floor,Center+Normal*3.,Center-Normal*5.,ECC_Visibility,Query) &&
               (Floor.ImpactNormal|Normal)>.99) Gap=((Center-Floor.ImpactPoint)|Normal)+Base;
        }
        UE_LOG(LogTemp,Display,TEXT("REEL freeDisc f=%d engine=%llu id=%u object=%u part=%u maps=%s at=%.4f,%.4f,%.4f xy=%.3f,%.3f depth=%.4f scale=%.6f span=%.3f,%.3f gapCm=%.4f gapPx=%.3f yaw=%.3f seat=%.4f floor=%.4f"),
            CaptureFrame,uint64(GFrameCounter),DiscId,Core->GetUniqueID(),Field->GetUniqueID(),*Maps,Center.X,Center.Y,Center.Z,
            Draw.X,Draw.Y,Depth,Scale.X,Box.GetSize().X,Box.GetSize().Y,FVector::Dist(Hub,Center),(XY-Draw).Size(),
            Field->GetComponentRotation().Yaw,Seat,Gap);
        return WorldSize>=2048;
    }

    #include "ArenaServiceReel.inl"

    // Use both triggers, a short strafe and the class support key (haste or barrier).
    // Never grant stock or teleport the class pawn.
    void FilmRelay(UWorld& World,AArenaRunner& Hero,APlayerController& PC,float Dt)
    {
        auto* Pawn=Cast<ARelayRunner>(&Hero);
        if(!Pawn || PC.GetViewTarget()!=Pawn || Hero.bMenu || Pawn->bRoleMenu)
            return Stop(TEXT("lost Relay pawn"));
        if(ServiceRun()) return FilmService(World,*Pawn,PC,Dt);
        if(!Frame){
            Pawn->SelectRole(RelayJob());
            if(Pawn->RelayRole!=RelayJob() || Pawn->RelayWeaponSlot || !Pawn->SupportReady() ||
               Pawn->Loaded()!=(Swift?36:4) || Pawn->Spare()!=(Swift?144:24) || Pawn->Health!=Pawn->MaxHP()) return Stop(TEXT("Relay kit unavailable"));
            ArmedLife=Pawn->Wounds.Life;
            FocusController=&PC;
            FocusOwner=Pawn;
            Watch=Hero.GetMesh();
            // Both stock flag maps have a screen directly ahead of spawn.
            // Face the open transverse lane and fire toward the apron.
            const FVector Start=Hero.GetActorLocation();
            AnchorAim=FRotator(-11.,Start.Y<0.?80.:-80.,0.);
            UE_LOG(LogTemp,Display,TEXT("REEL armed f=0 life=%u granted=0"),ArmedLife);
        }
        if(FocusOwner.Get()!=Pawn || FocusController.Get()!=&PC || ArmedLife!=Pawn->Wounds.Life ||
           Pawn->RelayRole!=RelayJob() || Pawn->RelayWeaponSlot) return Stop(TEXT("Relay role changed"));
        PC.SetControlRotation(AnchorAim);
        // Hasted Courier needs a shorter tap to stay within the lit lane.
        const bool Slide=Frame>=(Swift?142:141) && Frame<(Swift?145:146);
        if(Slide!=Strafing){Strafing=Slide;Press(PC,EKeys::D,Slide);}
        const bool Aid=Frame>=120 && Frame<122;
        if(Aid!=SupportHeld){SupportHeld=Aid;Press(PC,EKeys::E,Aid);}
        const bool Attack=(Frame>=60 && Frame<(Swift?105:62)) || (Frame>=144 && Frame<(Swift?180:146));
        if(Attack!=Held){
            Held=Attack;
            if(Held) RightHeld=Frame>=144;
            Press(PC,RightHeld?EKeys::RightMouseButton:EKeys::LeftMouseButton,Held);
            if(!Held) RightHeld=false;
        }
        Frame3rd(World,Hero,Dt);
        if(FScreenshotRequest::IsScreenshotRequested()) return Stop(TEXT("outstanding screenshot"));
        FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("fp/F%05d.png"),Frame),false,false);
        ++Frame;
    }

    bool SampleSwift(AArenaState& State,AArenaRunner& Hero,APlayerController& PC,const UArenaGear& Gear,
                     const UStaticMeshComponent& Body,const UStaticMeshComponent& LeftFin,
                     const UStaticMeshComponent& RightFin,const FLinearColor& Signal)
    {
        const auto* Pawn=Cast<ARelayRunner>(&Hero);
        if(!Pawn || !PC.PlayerCameraManager || !Pawn->Scorecard() || Hero.FiringCollector(uint8(ArenaCatalog::EForm::Courier))!=&Body ||
           !Body.DoesSocketExist(TEXT("Muzzle")) || !Body.GetSocketTransform(TEXT("Muzzle"),RTS_Component).GetLocation().Equals(FVector(45.,0.,.87),.01) ||
           !Body.GetRelativeTransform().Equals(FTransform::Identity,.001) || Body.IsCollisionEnabled() ||
           !Body.bOnlyOwnerSee || Body.bOwnerNoSee || Body.FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson) return false;
        const auto& View=PC.PlayerCameraManager->GetCameraCacheView();
        if(!ArenaVortexGripProof::MeasureSwift(Hero,Body,LeftFin,RightFin,CaptureFrame,View)) return false;
        FString BodyMaps,LeftMaps,RightMaps;
        const int32 StockSize=ArenaReelTextures::Resident(Body,TEXT("Swift158"),&BodyMaps);
        const int32 LeftSize=ArenaReelTextures::Resident(LeftFin,TEXT("Swift158"),&LeftMaps);
        const int32 RightSize=ArenaReelTextures::Resident(RightFin,TEXT("Swift158"),&RightMaps);
        const FVector Socket=Body.GetSocketLocation(TEXT("Muzzle"))+
            Body.GetComponentTransform().TransformVector(FVector(0,Gear.LastSwiftRight()?2.055:-2.055,0));
        const FVector Muzzle=View.TransformWorldToFirstPerson(Socket,false);
        const FVector V=View.Rotation.UnrotateVector(Muzzle-View.Location);
        const double Focal=.5*Width/FMath::Tan(FMath::DegreesToRadians(.5*View.FOV));
        const FVector2D XY=FVector2D(V.Y,-V.Z)*(Focal/FMath::Max(1.,V.X));
        UE_LOG(LogTemp,Display,TEXT("REEL swift f=%d engine=%llu owner=%d life=%u round=%d slot=%d ammo=%d reserve=%d hp=%d haste=%.4f ready=%d next=%.4f now=%.4f lmb=%d rmb=%d aid=%d maps=%s left=%s right=%s fins=%.5f,%.5f seq=%u port=%d signal=%.5f,%.5f,%.5f tip=%.4f,%.4f,%.4f xy=%.3f,%.3f"),
            CaptureFrame,uint64(GFrameCounter),Pawn->Scorecard()->GetPlayerId(),ArmedLife,SurfaceRound,ArenaCatalog::Kit(Pawn),
            Pawn->Loaded(),Pawn->Spare(),int32(Pawn->Health),Pawn->HasteUntil,int32(Pawn->SupportReady()),Pawn->ReadyAt,State.Elapsed,
            int32(PC.IsInputKeyDown(EKeys::LeftMouseButton)),int32(PC.IsInputKeyDown(EKeys::RightMouseButton)),int32(PC.IsInputKeyDown(EKeys::E)),
            *BodyMaps,*LeftMaps,*RightMaps,LeftFin.GetRelativeLocation().X,RightFin.GetRelativeLocation().X,
            Gear.SwiftSequence(),int32(Gear.LastSwiftRight()),Signal.R,Signal.G,Signal.B,Muzzle.X,Muzzle.Y,Muzzle.Z,XY.X,XY.Y);
        return V.X>0. && StockSize>=2048 && LeftSize>=2048 && RightSize>=2048;
    }

    bool SampleAnchor(AArenaState& State,AArenaRunner& Hero,APlayerController& PC,
                      const UStaticMeshComponent& Body,const UStaticMeshComponent& Sleeve,const FLinearColor& Signal)
    {
        const auto* Pawn=Cast<ARelayRunner>(&Hero);
        if(!Pawn || !PC.PlayerCameraManager || !Pawn->Scorecard() || Hero.FiringCollector(uint8(ArenaCatalog::EForm::Anchor))!=&Body ||
           !Body.DoesSocketExist(TEXT("Muzzle")) || !Body.GetSocketTransform(TEXT("Muzzle"),RTS_Component).GetLocation().Equals(FVector(32.63,0.,.11),.01) ||
           Body.GetAttachParent()!=Sleeve.GetAttachParent() || !Body.GetRelativeTransform().Equals(FTransform::Identity,.001) ||
           Body.IsCollisionEnabled() || Sleeve.IsCollisionEnabled() || !Body.bOnlyOwnerSee || Body.bOwnerNoSee ||
           Body.FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
           !Sleeve.GetRelativeRotation().IsNearlyZero(.001) || !Sleeve.GetRelativeScale3D().Equals(FVector::OneVector,.001))
            return false;
        const auto& View=PC.PlayerCameraManager->GetCameraCacheView();
        if(!ArenaVortexGripProof::MeasureAnchor(Hero,Body,Sleeve,CaptureFrame,View)) return false;
        FString BodyMaps,SleeveMaps;
        const int32 StockSize=ArenaReelTextures::Resident(Body,TEXT("Anchor158"),&BodyMaps);
        const int32 SleeveSize=ArenaReelTextures::Resident(Sleeve,TEXT("Anchor158"),&SleeveMaps);
        const FVector Muzzle=View.TransformWorldToFirstPerson(Body.GetSocketLocation(TEXT("Muzzle")),false);
        const double Focal=.5*Width/FMath::Tan(FMath::DegreesToRadians(.5*View.FOV));
        auto Project=[&](const FVector& At){
            const FVector V=View.Rotation.UnrotateVector(At-View.Location);
            return FVector2D(V.Y,-V.Z)*(Focal/FMath::Max(1.,V.X));
        };
        const FVector2D XY=Project(Muzzle);
        const auto Stem=Sleeve.GetRelativeLocation();
        UE_LOG(LogTemp,Display,TEXT("REEL anchor f=%d engine=%llu owner=%d life=%u round=%d slot=%d ammo=%d reserve=%d hp=%d shield=%d until=%.4f ready=%d next=%.4f now=%.4f lmb=%d rmb=%d aid=%d maps=%s sleeve=%s stroke=%.5f,%.5f,%.5f signal=%.5f,%.5f,%.5f tip=%.4f,%.4f,%.4f xy=%.3f,%.3f"),
            CaptureFrame,uint64(GFrameCounter),Pawn->Scorecard()->GetPlayerId(),ArmedLife,SurfaceRound,ArenaCatalog::Kit(Pawn),
            Pawn->Loaded(),Pawn->Spare(),int32(Pawn->Health),int32(Pawn->Barrier),Pawn->BarrierUntil,int32(Pawn->SupportReady()),Pawn->ReadyAt,State.Elapsed,
            int32(PC.IsInputKeyDown(EKeys::LeftMouseButton)),int32(PC.IsInputKeyDown(EKeys::RightMouseButton)),int32(PC.IsInputKeyDown(EKeys::E)),
            *BodyMaps,*SleeveMaps,Stem.X,Stem.Y,Stem.Z,Signal.R,Signal.G,Signal.B,Muzzle.X,Muzzle.Y,Muzzle.Z,XY.X,XY.Y);
        if(StockSize<2048 || SleeveSize<2048) return false;
        auto* Shell=AnchorShell.Get();
        if(!Shell) return true;
        if(!Shell->IsRegistered() || !Shell->IsVisible() || Shell->bHiddenInGame || !Shell->GetStaticMesh() ||
           Shell->GetStaticMesh()->GetOutermost()->GetName()!=TEXT("/Game/Projectiles/SM_Proj_Rocket")) return false;
        UProceduralMeshComponent* Jet=nullptr;
        for(USceneComponent* Child:Shell->GetAttachChildren()){
            if(Child && Child->ComponentHasTag(TEXT("ArenaProjectileChassis"))){
                if(Jet) return false;
                Jet=Cast<UProceduralMeshComponent>(Child);
            }
        }
        if(!Jet || Jet->GetNumSections()!=2 || !Jet->IsRegistered() || !Jet->IsVisible() || Jet->bHiddenInGame ||
           !Jet->GetComponentTransform().Equals(Shell->GetComponentTransform(),.001)) return false;
        const auto At=Shell->GetComponentLocation();
        const auto Scale=Shell->GetComponentScale();
        const double Depth=(At-View.Location)|View.Rotation.Vector();
        double Tail=DBL_MAX,Head=-DBL_MAX,Near=DBL_MAX;
        FBox2D Box(ForceInit);
        for(int32 I=0;I<2;++I){
            auto* Section=Jet->GetProcMeshSection(I);
            if(!Section || !Section->bSectionVisible || !Jet->GetMaterial(I) || Section->ProcIndexBuffer.IsEmpty()) return false;
            for(const auto& Vertex:Section->ProcVertexBuffer){
                const FVector P=Jet->GetComponentTransform().TransformPosition(Vertex.Position);
                const double X=(P-At)|Shell->GetForwardVector();
                Tail=FMath::Min(Tail,X);
                Head=FMath::Max(Head,X);
                Near=FMath::Min(Near,(P-View.Location)|View.Rotation.Vector());
                Box+=Project(P);
            }
        }
        const auto Pixel=Project(At);
        UE_LOG(LogTemp,Display,TEXT("REEL anchorFlight f=%d engine=%llu shot=%d object=%u jet=%u at=%.4f,%.4f,%.4f xy=%.3f,%.3f depth=%.4f scale=%.6f tail=%.4f head=%.4f near=%.4f span=%.3f,%.3f"),
            CaptureFrame,uint64(GFrameCounter),AnchorStart,Shell->GetUniqueID(),Jet->GetUniqueID(),At.X,At.Y,At.Z,Pixel.X,Pixel.Y,
            Depth,Scale.X,Tail,Head,Near,Box.GetSize().X,Box.GetSize().Y);
        return Scale.Equals(FVector(Scale.X),.001);
    }

    void SurfacePost(UWorld* World,ELevelTick,float)
    {
        // Observe the live owner's components after input. Do not change residency,
        // the player's exposure or the HUD for a surface review.
        if(Done || SurfaceArena.IsEmpty() || !Camera.IsValid() || Camera->GetWorld()!=World || CaptureFrame<0) return;
        auto* Hero=FocusOwner.Get();
        auto* PC=FocusController.Get();
        auto* State=World->GetGameState<AArenaState>();
        if(!Hero || !Hero->Eyes || !PC || !State || Hero->Health<=0 || State->Layout!=SurfaceArena ||
           PC->GetViewTarget()!=Hero || State->FreeRun || State->ComputeMatchPhase()!=EArenaMatchPhase::Live)
            return Stop(TEXT("lost live surface view"));
        FString Mesh=TEXT("none");
        const auto* Gear=Hero->FindComponentByClass<UArenaGear>();
        if(CaptureFrame==0) SurfaceRound=State->RoundNumber;
        if(!Gear || Hero->Frozen || (RelaySurface()?Hero->Wounds.Life!=ArmedLife:
           Gear->InventoryLife()!=ArmedLife || Gear->Local.Life!=ArmedLife) ||
           State->RoundNumber!=SurfaceRound) return Stop(TEXT("surface life or round changed"));
        const bool Legacy=!Circuit && !RelaySurface() && (FocusKey==2 || FocusKey==3);
        const bool Lance=RailSurface && State->Playlist=="INSTAGIB";
        const bool Vortex=!Circuit && FocusKey==6;
        const bool Duet=DuetSurface();
        const UStaticMeshComponent* Pistols[2]={};
        const UStaticMeshComponent* Slides[2]={};
        const int32 MapWidth=(Lance || Vortex)?4096:Legacy?512:2048;
        int32 Sleeves=0,Actions=0;
        const UStaticMeshComponent *Body=nullptr,*Drum=nullptr,*SwiftRight=nullptr;
        FVector Stroke=FVector::ZeroVector;
        double Collar=0.;
        FLinearColor Signal=FLinearColor::Transparent;
        float Backing=0.f;
        const auto& Item=ArenaCatalog::View(State,FocusKey-1,ArenaCatalog::Kit(Hero));
        int32 Maps=0,Low=0,Hands=0,Collectors=0;
        TInlineComponentArray<UMeshComponent*> Parts(Hero);
        for(auto* Part:Parts){
            if(!Part->IsRegistered() || !Part->IsAttachedTo(Hero->Eyes) || !Part->IsVisible() || Part->bHiddenInGame) continue;
            if(Part->ComponentHasTag(TEXT("ArenaGrip")) || Part->ComponentHasTag(TEXT("ArenaSupportGrip"))) ++Hands;
            auto* Stock=Cast<UStaticMeshComponent>(Part);
            if(Stock && Stock->ComponentHasTag(TEXT("ArenaLanceArm"))){
                if(!ArenaView::MatchesCharacter(Stock) ||
                   !Stock->bOnlyOwnerSee || Stock->bOwnerNoSee || Stock->IsCollisionEnabled() ||
                   Stock->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
                   (CaptureFrame>=(RailCycle?32:45) && !Stock->GetRelativeTransform().Equals(FTransform::Identity,.001)))
                    return Stop(TEXT("incorrect sleeve attachment"));
                const int32 ArmWidth=ArenaReelTextures::ArmResident(*Stock);
                if(CaptureFrame==0 || CaptureFrame==58 || ArmWidth<2048)
                    UE_LOG(LogTemp,Display,TEXT("PLAYER_ARM frame=%d character=%s mesh=%s material=%s width=%d"),
                        CaptureFrame,*GetNameSafe(Hero->GetMesh()->GetSkeletalMeshAsset()),
                        *Stock->GetStaticMesh()->GetName(),*GetNameSafe(Stock->GetMaterial(0)),ArmWidth);
                if(CaptureFrame>=32 && ArmWidth<2048) return Stop(TEXT("Missing or undersized character arm maps"));
                ++Sleeves;
            }
            if(Swift && Stock && Stock->ComponentHasTag(TEXT("ArenaMechanism")) && Stock->ComponentHasTag(TEXT("ArenaSwiftRight"))){
                SwiftRight=Stock;
                ++Actions;
                continue;
            }
            if((FocusKey==1 || VaultSurface() || WispSurface() || Vortex || ContactSurface() || RotarySurface() || RelaySurface()) && Stock && Stock->ComponentHasTag(TEXT("ArenaMechanism")) &&
               Stock->bOnlyOwnerSee && !Stock->bOwnerNoSee && Stock->GetStaticMesh() &&
               Stock->FirstPersonPrimitiveType==EFirstPersonPrimitiveType::FirstPerson &&
               Stock->GetStaticMesh()->GetOutermost()->GetName()==FString(TEXT("/Game/Pickups/Armory/Actions/"))+
                   FPaths::GetCleanFilename(Item.Collector)+TEXT("_Action")){
                ++Actions;
                if(Duet && Stock->GetAttachParent()) Slides[int32(Stock->GetAttachParent()->GetRelativeLocation().Y<0.)]=Stock;
                Stroke=Stock->GetRelativeLocation();
                if(OwnerOptics || ContactSurface() || RelaySurface()) Drum=Stock;
                if(Vortex || VaultSurface() || WispSurface() || RotarySurface()){
                    Drum=Stock;
                    const auto& Pose=Stock->GetRelativeTransform();
                    const FVector Pivot(0,0,MinigunSurface()?-1.:ChorusSurface()?-2.22:Vortex?-4.8:WispSurface()?-.59:-1.62);
                    const FVector Up=Pose.GetRotation().GetAxisZ();
                    Collar=FMath::RadiansToDegrees(FMath::Atan2(-Up.Y,Up.Z));
                    if(!Pose.IsValid() || !Pose.GetScale3D().Equals(FVector::OneVector,.001) ||
                       !Pose.GetRotation().GetAxisX().Equals(FVector::ForwardVector,.001) ||
                       !Pose.TransformPosition(Pivot).Equals(Pivot,.01) || Stock->IsCollisionEnabled())
                        return Stop(TEXT("invalid drum pivot"));
                }
            }
            if(!Stock || !Stock->ComponentHasTag(TEXT("ArenaCollector")) || !Stock->GetStaticMesh()) continue;
            ++Collectors;
            Body=Stock;
            if(Duet && Stock->GetAttachParent()) Pistols[int32(Stock->GetAttachParent()->GetRelativeLocation().Y<0.)]=Stock;
            Mesh=Stock->GetStaticMesh()->GetName();
            const int32 Ion=Stock->GetMaterialIndex(TEXT("Ion"));
            if(auto* Meter=Ion==INDEX_NONE?nullptr:Cast<UMaterialInstanceDynamic>(Stock->GetMaterial(Ion))){
                Signal=Meter->K2_GetVectorParameterValue(TEXT("Signal"));
                Backing=Meter->K2_GetVectorParameterValue(TEXT("Tint")).B;
            }
            for(auto* Mat:Stock->GetMaterials()){
                if(!Mat) continue;
                TArray<UTexture*> Used;
                Mat->GetUsedTextures(Used);
                for(auto* Tex:Used){
                    auto* Map=Cast<UTexture2D>(Tex);
                    if(!Map || !Map->GetPathName().StartsWith(TEXT("/Game/Pickups/Armory/Atelier/"))) continue;
                    ++Maps;
                    const int32 Resident=Map->GetNumResidentMips();
                    if(!Resident || (Map->GetSizeX() >> FMath::Max(0,Map->GetNumMips()-Resident))<MapWidth) ++Low;
                }
            }
        }
        const FVector Eye=Hero->Eyes->GetComponentLocation();
        auto* Sun=State->FindComponentByClass<UDirectionalLightComponent>();
        bool Direct=Sun && Sun->IsVisible() && Sun->Intensity>0 && Sun->CastShadows;
        if(Direct){
            FCollisionQueryParams Params(SCENE_QUERY_STAT(ReelSurface),false,Hero);
            FHitResult Hit;
            const FVector End=Eye-Sun->GetForwardVector()*6000.;
            int32 Skipped=0;
            while(World->LineTraceSingleByChannel(Hit,Eye,End,ECC_Visibility,Params)){
                auto* Blocker=Hit.GetComponent();
                if(!Blocker || Blocker->CastShadow || (!Blocker->bHiddenInGame && Blocker->IsVisible()) || ++Skipped>8){
                    Direct=false;
                    break;
                }
                Params.AddIgnoredComponent(Blocker);
            }
        }
        if(ServiceRun() && CaptureFrame>=30 && (!Body || !Drum || Collectors!=1 || Actions!=1 ||
           Hands!=(Service=="Injector"?2:1) || !SampleService(*State,*Hero,*PC,*Body,*Drum,Signal))){
            UE_LOG(LogTemp,Warning,TEXT("REEL invalid %s f=%d collectors=%d actions=%d hands=%d shots=%d rays=%d"),
                *Service,CaptureFrame,Collectors,Actions,Hands,Accepted,ServiceRays);
            return Stop(TEXT("invalid service assembly or outcome"));
        }
        if(Swift && CaptureFrame>=30 && (Item.Form!=ArenaCatalog::EForm::Courier || !Body || !Drum || !SwiftRight ||
            Collectors!=1 || Actions!=2 || Hands!=2 || !SampleSwift(*State,*Hero,*PC,*Gear,*Body,*Drum,*SwiftRight,Signal)))
            return Stop(TEXT("invalid Swift assembly"));
        if(Anchor && CaptureFrame>=30){
            if(Item.Form!=ArenaCatalog::EForm::Anchor || !Body || !Drum || Collectors!=1 || Actions!=1 || Hands!=2 ||
               !SampleAnchor(*State,*Hero,*PC,*Body,*Drum,Signal)){
                UE_LOG(LogTemp,Warning,TEXT("REEL invalid Anchor f=%d collectors=%d actions=%d hands=%d flights=%d"),
                    CaptureFrame,Collectors,Actions,Hands,AnchorCount);
                return Stop(TEXT("invalid Anchor assembly"));
            }
        }
        if(BeaconSurface() && CaptureFrame>=30){
            if(Item.Form!=ArenaCatalog::EForm::Translocator || Gear->ConfirmedSlot()!=CircuitPlay::Translocator ||
               Gear->DisplaySlot()!=CircuitPlay::Translocator || Gear->Charges(CircuitPlay::Translocator)!=-1 ||
               !Body || Collectors!=1 || Hands!=1 || !Body->GetStaticMesh() ||
               Body->GetStaticMesh()->GetOutermost()->GetName()!=Item.Collector ||
               !SampleBeacon(*State,*Hero,*PC,*Body,Signal)) return Stop(TEXT("invalid Translocator owner assembly"));
        }
        if(MinigunSurface() && CaptureFrame>=30){
            if(Item.Form!=ArenaCatalog::EForm::Minigun || Gear->ConfirmedSlot()!=CircuitPlay::Minigun ||
               Gear->DisplaySlot()!=CircuitPlay::Minigun || Hero->HasteTime>0.f || !Body || !Drum ||
               Collectors!=1 || Actions!=1 || Hands!=2 || !SampleOptics(*State,*Hero,*PC,*Body,*Drum))
                return Stop(TEXT("invalid Minigun owner optics"));
            if(!ArenaVortexGripProof::MeasureMinigun(*Hero,*Body,*Drum,CaptureFrame,PC->PlayerCameraManager->GetCameraCacheView()))
                return Stop(TEXT("invalid Minigun grip geometry"));
        }
        if(ChorusSurface() && CaptureFrame>=30){
            if(Item.Form!=ArenaCatalog::EForm::Chorus || Gear->ConfirmedSlot()!=CircuitPlay::Chorus ||
               Gear->DisplaySlot()!=CircuitPlay::Chorus || Hero->HasteTime>0.f || !Body || !Drum ||
               Collectors!=1 || Actions!=1 || Hands!=2 || !SampleOptics(*State,*Hero,*PC,*Body,*Drum))
                return Stop(TEXT("invalid Chorus owner optics"));
            if(!ArenaVortexGripProof::MeasureChorus(*Hero,*Body,*Drum,CaptureFrame,PC->PlayerCameraManager->GetCameraCacheView()))
                return Stop(TEXT("invalid Chorus grip geometry"));
        }
        if(HammerSurface() && CaptureFrame>=30){
            if(Item.Form!=ArenaCatalog::EForm::ImpactHammer || Gear->ConfirmedSlot()!=CircuitPlay::ImpactHammer ||
               Gear->DisplaySlot()!=CircuitPlay::ImpactHammer || Gear->Charges(CircuitPlay::ImpactHammer)!=-1 ||
               Hands!=2 || Collectors!=1 || Actions!=1 || !Body || !Drum || !PC->PlayerCameraManager ||
               Body->GetStaticMesh()->GetOutermost()->GetName()!=Item.Collector || Hero->HasteTime>0.f)
                return Stop(TEXT("invalid Hammer owner assembly"));
            if(!SampleContact(*State,*Hero,*PC,*Body,*Drum,Signal)) return Stop(TEXT("invalid Hammer pose"));
            if(!ArenaVortexGripProof::MeasureHammer(*Hero,*Body,*Drum,CaptureFrame,PC->PlayerCameraManager->GetCameraCacheView()))
                return Stop(TEXT("invalid Hammer grip geometry"));
        }
        if(FluxSurface() && CaptureFrame>=30){
            if(Item.Form!=ArenaCatalog::EForm::Flux || Gear->ConfirmedSlot()!=FluxKey-1 || Gear->DisplaySlot()!=FluxKey-1 ||
               Hands!=1 || Collectors!=1 || Actions!=1 || !Body || !Drum || !PC->PlayerCameraManager ||
               Body->GetStaticMesh()->GetOutermost()->GetName()!=Item.Collector || Hero->HasteTime>0.f)
                return Stop(TEXT("invalid Flux owner assembly"));
            if(!SampleContact(*State,*Hero,*PC,*Body,*Drum,Signal)) return Stop(TEXT("invalid Flux pose"));
            if(!ArenaVortexGripProof::MeasureFlux(*Hero,*Body,*Drum,CaptureFrame,PC->PlayerCameraManager->GetCameraCacheView()))
                return Stop(TEXT("invalid Flux grip geometry"));
        }
        if(Duet && CaptureFrame>=30){
            const bool Pair=Collectors==2;
            if(Gear->ConfirmedSlot()!=CircuitPlay::Duet || Gear->DisplaySlot()!=CircuitPlay::Duet ||
               Item.Form!=ArenaCatalog::EForm::Duet || Hero->HasteTime>0.f ||
               (Collectors!=1 && !Pair) || Hands!=Collectors || Actions!=Collectors ||
               ((!PairedHold() || CaptureFrame<=50) && Pair) || (PairedHold() && CaptureFrame>=96 && !Pair) ||
               (CaptureFrame>=96 && Pair!=Gear->IsDualWielding()) ||
               (OwnerShot==CaptureFrame && (Gear->HasCommittedDuetShot()!=Pair ||
                 Gear->CommittedDuetLeft()!=(Pair && Accepted%2==0))))
                return Stop(TEXT("invalid Duet owner assemblies"));
            for(int32 I=0;I<Collectors;++I){
                if(!Pistols[I] || !Slides[I] || Pistols[I]->GetStaticMesh()->GetOutermost()->GetName()!=Item.Collector ||
                   !SampleOptics(*State,*Hero,*PC,*Pistols[I],*Slides[I],I!=0))
                    return Stop(TEXT("invalid Duet owner optics"));
            }
        }
        if(WispSurface() && CaptureFrame>=30){
            const auto Load=Gear->LoadCue();
            if(Gear->ConfirmedSlot()!=CircuitPlay::Wisp || Gear->DisplaySlot()!=CircuitPlay::Wisp ||
               Item.Form!=ArenaCatalog::EForm::Wisp || Collectors!=1 || Actions!=1 || !Body || !Drum ||
               Body->GetStaticMesh()->GetOutermost()->GetName()!=Item.Collector ||
               Body->GetAttachParent()!=Drum->GetAttachParent() || Body->IsCollisionEnabled() ||
               !Body->bOnlyOwnerSee || Body->bOwnerNoSee || Body->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson ||
               !Signal.Equals(FLinearColor(float(Load.Count),0,0)))
                return Stop(TEXT("invalid Wisp surface assembly"));
            const int32 BodyWidth=ArenaReelTextures::Resident(*Body,TEXT("Wisp158"));
            if(!WispLaunches.IsEmpty()){
                if(!PC->PlayerCameraManager || !Body->DoesSocketExist(TEXT("Muzzle"))) return Stop(TEXT("missing owner muzzle"));
                const auto& View=PC->PlayerCameraManager->GetCameraCacheView();
                const FVector Tip=View.TransformWorldToFirstPerson(Body->GetSocketLocation(TEXT("Muzzle")),false);
                const double Focal=.5*Width/FMath::Tan(FMath::DegreesToRadians(.5*View.FOV));
                auto Project=[&](const FVector& P){
                    const FVector V=View.Rotation.UnrotateVector(P-View.Location);
                    return FVector2D(V.Y,-V.Z)*(Focal/FMath::Max(1.,V.X));
                };
                for(const auto& Weak:WispLaunches){
                    const auto* Shell=Weak.Get();
                    if(!Shell || !Shell->IsVisible() || !Shell->IsRegistered()) return Stop(TEXT("missing owner shell"));
                    const FVector Point=Shell->GetComponentLocation();
                    const double Depth=FVector::DotProduct(Point-View.Location,View.Rotation.Vector());
                    UE_LOG(LogTemp,Display,TEXT("REEL exit f=%d id=%u gapCm=%.4f gapPx=%.3f widthPx=%.3f engine=%llu"),
                        CaptureFrame,Shell->GetUniqueID(),FVector::Dist(Point,Tip),(Project(Point)-Project(Tip)).Size(),
                        (Load.Grenades?16.:12.4)*Shell->GetComponentScale().X*Focal/FMath::Max(1.,Depth),uint64(GFrameCounter));
                }
                WispLaunches.Reset();
            }
            const int32 DrumWidth=ArenaReelTextures::Resident(*Drum,TEXT("Wisp158"));
            UE_LOG(LogTemp,Display,TEXT("REEL wisp f=%d life=%u actions=%d angle=%.4f cells=%.4f released=%d grenades=%d body=%d drum=%d"),
                CaptureFrame,ArmedLife,Actions,Collar,Signal.R,int32(Load.Released),int32(Load.Grenades),BodyWidth,DrumWidth);
            if(BodyWidth<MapWidth || DrumWidth<MapWidth) return Stop(TEXT("incomplete Wisp atlas"));
        }
        if(VaultSurface() && CaptureFrame>=45){
            if(Gear->ConfirmedSlot()!=CircuitPlay::Vault || Gear->DisplaySlot()!=CircuitPlay::Vault ||
               Item.Form!=ArenaCatalog::EForm::Vault || Actions!=1 || !Signal.Equals(FLinearColor(float(Gear->LoadCue().Count),0,0)))
                return Stop(TEXT("invalid Vault surface assembly"));
            UE_LOG(LogTemp,Display,TEXT("REEL vault f=%d life=%u actions=%d angle=%.4f cells=%.4f"),
                CaptureFrame,ArmedLife,Actions,Collar,Signal.R);
        }
        // Sample the actual owner mounts, including the first switched frame.
        // Do not warm up the texture pool or hold back the shot for this check.
        if(Vortex && (CaptureFrame>0 || Mesh==TEXT("SM_Vortex158"))){
            if(!Body || !Drum || Actions!=1 || Collectors!=1 || !Body->GetStaticMesh() ||
               Body->GetStaticMesh()->GetOutermost()->GetName()!=Item.Collector ||
               Body->GetAttachParent()!=Drum->GetAttachParent() || Body->IsCollisionEnabled() ||
               !Body->bOnlyOwnerSee || Body->bOwnerNoSee || Body->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson)
                return Stop(TEXT("invalid Vortex surface assembly"));
            FString BodyMaps,DrumMaps;
            const int32 ShellSize=ArenaReelTextures::Resident(*Body,TEXT("Vortex158"),&BodyMaps);
            const int32 RotorSize=ArenaReelTextures::Resident(*Drum,TEXT("Vortex158"),&DrumMaps);
            UE_LOG(LogTemp,Display,TEXT("REEL vortex f=%d life=%u body=%s drum=%s angle=%.4f"),
                CaptureFrame,ArmedLife,*BodyMaps,*DrumMaps,Collar);
            if(ShellSize<4096 || RotorSize<4096) ++Low;
            if(!PC->PlayerCameraManager || !ArenaVortexGripProof::MeasurePair(*Hero,*Body,*Drum,CaptureFrame,
                &PC->PlayerCameraManager->GetCameraCacheView(),ArenaVortexGripProof::EGripTrial::Vortex))
                return Stop(TEXT("Vortex grip or assembly verification failed"));
        }
        if(OwnerOptics && (CaptureFrame>0 || Body)){
            if(!Body || !Drum || Collectors!=1 || Actions!=1 ||
               Body->GetStaticMesh()->GetOutermost()->GetName()!=Item.Collector ||
               !SampleOptics(*State,*Hero,*PC,*Body,*Drum)) return Stop(TEXT("invalid owner optics assembly"));
            if(FParse::Param(FCommandLine::Get(),TEXT("OwnerGripStudy")) &&
               !ArenaVortexGripProof::Measure(*Hero,*Body,*Drum,CaptureFrame,&PC->PlayerCameraManager->GetCameraCacheView(),RailCycle))
                return Stop(TEXT("owner grip or assembly verification failed"));
        }
        if(FocusKey==1 && !Duet && !Swift){
            UE_LOG(LogTemp,Display,TEXT("REEL optic f=%d mode=%s life=%u round=%d arms=%d actions=%d stroke=%.4f,%.4f,%.4f signal=%.4f,%.4f,%.4f backing=%.4f"),
                CaptureFrame,*State->Playlist,ArmedLife,SurfaceRound,Sleeves,Actions,Stroke.X,Stroke.Y,Stroke.Z,Signal.R,Signal.G,Signal.B,Backing);
        }
        UE_LOG(LogTemp,Display,TEXT("REEL surface f=%d map=%s mesh=%s hud=%d reduced=%d stable=%d fx=%d maps=%d complete=%d hands=%d direct=%d eye=%s fov=%.2f fp=%.2f"),
            CaptureFrame,*State->Layout,*Mesh,int32(PC->GetHUD() && PC->GetHUD()->bShowHUD && !Hero->bMenu && !Hero->bCleanView),
            int32(Hero->bReduced),int32(Hero->bStableView),int32(Hero->EffectsPreset),Maps,
            int32((Duet?(Collectors==1 || Collectors==2):Collectors==1) && Sleeves==int32(Lance) &&
                  (Legacy?Maps>=4:Maps==4*Collectors) && !Low),Hands,
            int32(Direct),*Eye.ToString(),Hero->Eyes->FieldOfView,Hero->Eyes->FirstPersonFieldOfView);
    }

    void KnifePost(UWorld* World,ELevelTick,float Dt)
    {
        if(!Knife || Done || !World || !Camera.IsValid() || Camera->GetWorld()!=World || CaptureFrame<0) return;
        auto* Hero=FocusOwner.Get();
        auto* Other=Runner.Get();
        if(!Hero || !Other || !Hero->GetMesh() || KnifeSide!=CaptureFrame || !KnifeHUD.IsValid() || KnifeHUD->bShowHUD)
            return Stop(TEXT("knife sync or HUD"));
        if(Other->Health<=0 && Other->FallRig && Other->FallRig->Body) Watch=Other->FallRig->Body.Get();
        if(!Watch.IsValid()) return Stop(TEXT("knife lost side subject"));
        Frame3rd(*World,*Hero,Dt);
        if(Done) return;
        if(KnifeLast>=0 && CaptureFrame-KnifeLast<=12 && !KnifeGap(*Hero,*Watch.Get()))
            return Stop(TEXT("knife world tip or posed skin"));
        ++KnifeSide;
    }

    void FilmKnife(UWorld& World,AArenaMode& Mode,AArenaState& State,AArenaRunner& Hero,APlayerController& PC,float Dt)
    {
        auto* Salt=Cast<ASaltRunner>(&Hero);
        auto* Board=Cast<ASaltRunState>(&State);
        if(!Salt || !Board || Stray || KnifeTraces || !FMath::IsNearlyEqual(Dt,1.f/60.f,.0001f))
            return Stop(TEXT("knife input, tracer or timing"));
        if(!KnifeWarm){
            if(++Warm>60*90) return Stop(TEXT("no live Salt round"));
            if(Board->Flow.Phase!="Live" || Salt->bBuyMenuOpen || PC.bShowMouseCursor || Hero.bMenu) return;
            if(Salt->ActiveSlot==2 || Salt->Kit==SaltShop::Knot) return Stop(TEXT("knife already equipped"));
            FocusController=&PC;
            FocusOwner=&Hero;
            ArmedLife=Hero.Wounds.Life;
            SelectingKnife=true;
            Press(PC,EKeys::Three,true);
            ++KnifeWarm;
            return;
        }
        if(Board->Flow.Phase!="Live" || FocusController.Get()!=&PC || FocusOwner.Get()!=&Hero ||
           PC.GetViewTarget()!=&Hero || Salt->bBuyMenuOpen || Hero.bMenu || !KnifeReady(*Salt))
            return Stop(TEXT("knife slot, camera, motion or flash"));
        if(SelectingKnife){
            if(!PC.IsInputKeyDown(EKeys::Three)) return Stop(TEXT("knife missing key"));
            ReleaseFocus();
            UE_LOG(LogTemp,Display,TEXT("REEL knifeSelect key=3 slot=2 life=%u phase=Live"),ArmedLife);
        }
        // Let the ordinary spawn shield lapse before staging a contact.
        if(!Frame && ++KnifeWarm>600) return Stop(TEXT("no sunlit knife start"));
        if(KnifeWarm<75 || Hero.ProtectedNow()) return;
        if(!ReadKnife(*Salt)) return Stop(TEXT("knife rig, stroke or light"));
        if(Frame>=MaxFrames) return Stop(TEXT("complete"));
        if(!Frame){
            // Stage just the operator once. Leave the target, its team, AI,
            // armor, health, weapons, and normal combat entirely untouched.
            Approach(World,Mode,State,Hero);
            if(!Subjects) return; // wait for a sunlit opponent before the first frame
            if(Teleports!=1 || !Runner.IsValid() || Runner->ProtectedNow() || !Enemy(State,Hero,*Runner.Get()))
                return Stop(TEXT("knife approach"));
            KnifeHUD=PC.GetHUD();
            if(!KnifeHUD.IsValid()) return Stop(TEXT("knife HUD missing"));
            KnifeHUDWasOn=KnifeHUD->bShowHUD;
            KnifeHUD->bShowHUD=false; // bCleanView also hides the actual held blade
        }
        if(!Runner.IsValid() || int32(Runner->Wounds.Life)!=SubjectLife) return Stop(TEXT("knife subject"));
        if(Hero.Health<400) Hero.Health=500; // Same camera protection as the ordinary reel.
        CaptureFrame=Frame;
        const double Now=World.GetTimeSeconds();
        if(Held && Frame>=SwingFrame+3){
            if(KnifeLast!=SwingFrame) return Stop(TEXT("knife press rejected"));
            Press(PC,EKeys::LeftMouseButton,false);
            Held=false;
        }
        if(LiveMesh(Mode)){
            const FVector Center=Runner->GetActorLocation()+FVector(0.,0.,34.);
            const double Distance=FVector::Dist2D(Center,Hero.GetActorLocation());
            PC.SetControlRotation((Center-Hero.Eyes->GetComponentLocation()).Rotation());
            const bool Follow=Distance>(Walking?69.:73.);
            if(Follow!=Walking){
                Press(PC,EKeys::W,Follow);
                Walking=Follow;
            }
            // Wait out a retreat rather than filming long-range trace hits.
            // Test current spacing and a short lead through the stroke peak.
            const FVector Delta=Runner->GetActorLocation()-Hero.GetActorLocation();
            const double Lead=(Delta+(Runner->GetVelocity()-Hero.GetVelocity())*.07).Size2D();
            if(Frame>=6 && Frame<=MaxFrames-24 && (SwingFrame<0 || Frame-SwingFrame>=48) &&
               Distance<=82. && Lead<=88. && FMath::Abs(Delta.Z)<12. &&
               KnifeSun(World,State,Hero,*Runner.Get(),Hero.GetActorLocation()) && Visible(World,Hero,*Runner->GetMesh())){
                UE_LOG(LogTemp,Display,TEXT("REEL knifeNear f=%d centersMm=%d leadMm=%d sun=1"),
                    Frame,int32(FMath::RoundToInt(Distance*10.)),int32(FMath::RoundToInt(Lead*10.)));
                SwingFrame=Frame;
                Held=true;
                Press(PC,EKeys::LeftMouseButton,true);
            }
        }else{
            if(DeadAt<0.){
                DeadAt=Now;
                ++Deaths;
                UE_LOG(LogTemp,Display,TEXT("REEL death f=%d knifeSubject=1"),Frame);
            }
            if(Walking){
                Press(PC,EKeys::W,false);
                Walking=false;
            }
            if(Runner->FallRig && Runner->FallRig->Body) Watch=Runner->FallRig->Body.Get();
            if(auto* Mesh=Watch.Get()){
                const FVector Aim=Mesh->GetBoneLocation("pelvis")+FVector(0,0,14);
                PC.SetControlRotation(FMath::RInterpTo(PC.GetControlRotation(),
                    (Aim-Hero.Eyes->GetComponentLocation()).Rotation(),Dt,4.f));
            }
        }
        Sample(Mode,State,Hero,Now);
        // KnifePost captures the side after the same input as this PNG.
        if(FScreenshotRequest::IsScreenshotRequested()) return Stop(TEXT("outstanding screenshot"));
        FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("fp/F%05d.png"),Frame),false,false);
        ++Frame;
    }

    void Direct(UWorld* World,ELevelTick,float Dt)
    {
        if(Done || !World || World->WorldType!=EWorldType::Game) return;
        CaptureFrame=INDEX_NONE;
        // Let the last focused frame reach actor input, acceptance and render
        // before finishing. The normal multiweapon reel keeps its timing.
        if(FocusKey && (Frame>=MaxFrames || Stray)) return Stop(TEXT("complete"));
        auto* Mode=World->GetAuthGameMode<AArenaMode>();
        auto* State=World->GetGameState<AArenaState>();
        auto* PC=World->GetFirstPlayerController();
        auto* Hero=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        if(!Mode || !State || !State->Ready || !PC){
            if(Knife && FocusOwner.IsValid()) return Stop(TEXT("knife lost world"));
            ReleaseFocus();
            return;
        }
        if(!Camera.IsValid() && !Prepare(*World)) return Stop(TEXT("setup"));
        const bool Ice=State->FreezeGame();
        if(State->Warmup>0 || !Hero || Hero->Health<=0 || !Hero->Eyes){
            if(Knife && FocusOwner.IsValid()) return Stop(TEXT("knife lost player"));
            ReleaseFocus();
            if(Ice && Held){Press(*PC,EKeys::LeftMouseButton,false);Held=false;}
            if(++Warm>60*90) Stop(TEXT("no live player"));
            return;
        }
        if(Knife) return FilmKnife(*World,*Mode,*State,*Hero,*PC,Dt);
        const double Now=World->GetTimeSeconds();
        CaptureFrame=Frame;
        if(RelaySurface()) return FilmRelay(*World,*Hero,*PC,Dt);
        if(!Ice && !ContactSurface() && !BeaconSurface() && Hero->Health<400) Hero->Health=500;
        if(Hero->bMenu) Press(*PC,EKeys::Escape,true),Press(*PC,EKeys::Escape,false);

        USkeletalMeshComponent* Live=LiveMesh(*Mode);
        // Frozen opponents can thaw, and have no corpse or wound to film.
        if(Ice && !Live) Watch.Reset();
        // An elimination by anyone, including other bots, starts the review
        // of the fall. Count it once even when another shooter landed it.
        if(!Ice && !Live && DeadAt<0. && (Runner.IsValid() || SubjectRig.IsValid())){
            DeadAt=Now;
            ++Deaths;
            const FArenaWounds* W=Runner.IsValid()?&Runner->Wounds:RigStats(*Mode,RigIndex)?&RigStats(*Mode,RigIndex)->Wounds:nullptr;
            UE_LOG(LogTemp,Display,TEXT("REEL death f=%d mine=%d shatter=%d energy=%d region=%d fatalSeverity=%d weakened=%d"),
                Frame,int32(SeenHealth<=0),W?int32(W->bShatter):-1,W?int32(W->Energy):-1,W?int32(W->Region):-1,
                W?int32(W->Fatal.Severity):-1,W?int32(W->Fatal.Weakened):-1);
            SeenHealth=0;
        }
        // Keep filming a fresh fall. Continue shooting the remains briefly.
        if(!Live && DeadAt>=0.){
            if(auto* P=Runner.Get()){
                if(P->FallRig && P->FallRig->Body) Watch=P->FallRig->Body.Get();
            }else if(auto* Rig=SubjectRig.Get()){
                Watch=Rig->Body.Get();
            }
        }
        const bool Mourning=DeadAt>=0. && Now-DeadAt<3.;
        if(!Live && !Mourning){
            Runner.Reset();
            SubjectRig.Reset();
            RigIndex=INDEX_NONE;
            if(!Choose(*World,*Mode,*State,*Hero,true)){
                if(LostSince<0.) LostSince=Now;
                if(Now-LostSince>1.5) Approach(*World,*Mode,*State,*Hero);
            }
            Live=LiveMesh(*Mode);
        }else if(Live && !Visible(*World,*Hero,*Live)){
            if(LostSince<0.) LostSince=Now;
            // Stay with this opponent until the elimination. Reposition the
            // reviewing player instead of picking someone else.
            if(Now-LostSince>2.){
                Approach(*World,*Mode,*State,*Hero);
                LostSince=Now;
                Live=LiveMesh(*Mode);
            }
        }else LostSince=-1.;

        // Move only the reviewing player. A visible opponent can still
        // be out of reach, even when there is a clear shot.
        const bool CloseTake=Close();
        if(CloseTake && Live && Now>=NextApproach && Now-ChoseAt>.15 &&
           (LostSince>=0. || FVector::Dist(Hero->GetActorLocation(),FluxCenter(*Live))>Reach())){
            Approach(*World,*Mode,*State,*Hero);
            NextApproach=Now+.50;
            if(Visible(*World,*Hero,*Live)) LostSince=-1.;
        }

        // Every weapon in the mode's catalog, granted each life.
        if(FocusKey && (FocusController.Get()!=PC || FocusOwner.Get()!=Hero)){
            ReleaseFocus();
            FocusController=PC;
            FocusOwner=Hero;
            ArmedLife=MAX_uint32;
        }
        if(RailSurface){
            const auto* Gear=Hero->FindComponentByClass<UArenaGear>();
            if(!Gear || Hero->Frozen || !State->BeamGame()) return Stop(TEXT("rail owner unavailable"));
            if(Frame==0) ArmedLife=Gear->InventoryLife();
            if(ArmedLife!=Gear->InventoryLife()) return Stop(TEXT("rail owner changed"));
        }else if(auto* Gear=Hero->FindComponentByClass<UArenaGear>(); Gear && !Ice){
            if(Gear->InventoryLife()!=ArmedLife){
                ReleaseFocus();
                ArmedLife=Gear->InventoryLife();
                if(FocusKey) NextKey=0.;
                int32 Granted=0;
                if(BeaconSurface()){
                    if(Gear->Charges(CircuitPlay::Translocator)!=-1) return Stop(TEXT("missing Translocator starter"));
                }else if(HammerSurface()){
                    if(Gear->Charges(CircuitPlay::ImpactHammer)!=-1) return Stop(TEXT("missing Hammer starter"));
                }else if(FluxSurface()) Granted=Gear->Grant(FluxKey-1)?1:0;
                else for(uint8 Slot=0;Slot<ArenaCatalog::MaxSlots;++Slot) Granted+=Gear->Grant(Slot)?1:0;
                UE_LOG(LogTemp,Display,TEXT("REEL armed f=%d life=%u granted=%d"),Frame,ArmedLife,Granted);
            }
            // A normal empty Commit selects the starter. Use the existing
            // fixture grant only when depleted and record each refill.
            if(FocusKey && Gear->Charges(FocusKey-1)==0){
                if(!Gear->Grant(FocusKey-1) || Gear->Charges(FocusKey-1)==0) return Stop(TEXT("focus unavailable"));
                UE_LOG(LogTemp,Display,TEXT("REEL refill f=%d key=%d"),Frame,FocusKey);
            }
        };

        // Real input. Alternate body regions so legs, torso, arms and head
        // all take ordinary rounds. Tap continuously for semi-automatic guns.
        bool Fire=false;
        if(auto* Mesh=Watch.Get()){
            if(Now>=NextZone){++Zone;NextZone=Now+1.1;}
            const bool Remains=!Live;
            const FName Bone=Remains || Ice || CloseTake?FName("spine_03"):ZoneBone(Zone,Subjects);
            FVector Aim=Mesh->GetBoneLocation(Mesh->GetBoneIndex(Bone)!=INDEX_NONE?Bone:FName("pelvis"));
            if(CloseTake && Live) Aim=FluxCenter(*Live);
            // Lead slower projectiles. Splash weapons aim low, as players do.
            if(const auto* Gear=Hero->FindComponentByClass<UArenaGear>(); Gear && !CloseTake){
                const auto& R=ArenaCatalog::View(State,Gear->ConfirmedSlot(),ArenaCatalog::Kit(Hero));
                static const TCHAR* Slow[]={TEXT("arc"),TEXT("impact"),TEXT("control"),TEXT("split"),TEXT("vault"),
                    TEXT("triad"),TEXT("resonance"),TEXT("guide"),TEXT("return")};
                for(const TCHAR* C:Slow) if(!FCString::Strcmp(R.Category,C) && !Remains){
                    const FVector V=Runner.IsValid()?Runner->GetVelocity():Mesh->GetComponentVelocity();
                    const double Time=FVector::Dist(Aim,Hero->Eyes->GetComponentLocation())/1900.;
                    Aim+=FVector(V.X,V.Y,0.)*Time;
                    if(!FCString::Strcmp(C,TEXT("arc")) || !FCString::Strcmp(C,TEXT("impact")))
                        Aim.Z=Mesh->GetComponentLocation().Z+12.;
                }
            }
            const FRotator Want=(Aim-Hero->Eyes->GetComponentLocation()).Rotation();
            const FRotator Turned=FMath::RInterpTo(PC->GetControlRotation(),Want,Dt,14.f);
            // After the last primary strike keep the current look direction
            // so the sidestep continues straight instead of orbiting a body.
            if(!HammerSurface() || AltHold || Frame<205) PC->SetControlRotation(Turned);
            const double Error=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Turned.Vector()|Want.Vector(),-1.,1.)));
            const bool Sighted=LostSince<0.;
            if(CloseTake && Live){
                const auto* S=RigStats(*Mode,RigIndex);
                const bool Ready=Runner.IsValid()?!Runner->ProtectedNow():(S && S->Grace<=0);
                const FVector Delta=FluxCenter(*Live)-Hero->GetActorLocation();
                Fire=Sighted && Ready && Now-ChoseAt>.15 && Delta.Size()<=Reach() &&
                    FVector::DotProduct(Turned.Vector(),Delta.GetSafeNormal())>=UE_INV_SQRT_2;
            }else Fire=!CloseTake && Sighted && Error<2.5 && (!Remains || Now-DeadAt<1.6) && Now-ChoseAt>.15;
        }
        // The optional focused take still uses normal selection and trigger
        // input. Never fire a different item during a swap or after respawn.
        const auto* FocusGear=FocusKey?Hero->FindComponentByClass<UArenaGear>():nullptr;
        const bool Selected=!FocusKey || (FocusGear && FocusGear->Local.Life==ArmedLife &&
            FocusGear->Inventory.Selected==FocusKey-1 && FocusGear->ConfirmedSlot()==FocusKey-1 &&
            FocusGear->DisplaySlot()==FocusKey-1);
        if(AltHold && Frame>=30 && !Selected) return Stop(TEXT("alternate focus lost"));
        // The charge proof owns both button edges and checks its display through frame 299.
        const bool SurfaceWindow=RailCycle?(Frame>=58 && Frame<60):SurfaceArena.IsEmpty() || BeaconSurface() || VaultSurface() || WispSurface() || (HammerSurface() && AltHold) ||
            DuetSurface() || (RotarySurface() && AltHold) || (Frame>=60 && Frame<200);
        // Isolate the starter's sustained input from interruptions caused by
        // the camera director losing a target or following an elimination.
        if((OwnerOptics && !RailCycle) || RotarySurface()) Fire=true;
        if(ContactSurface()){
            // Close the real spawn gap using ordinary forward input.
            const bool ApproachTarget=Live && LostSince<0. && Frame>=8 && Frame<200 &&
                FVector::Dist2D(Hero->GetActorLocation(),FluxCenter(*Live))>145.;
            if(Walking!=ApproachTarget){
                Walking=ApproachTarget;
                Press(*PC,EKeys::W,Walking);
            }
            // Dodge the respawned opponent's return fire, then settle for the
            // final recovery. Leave the opening engagement and HP unchanged.
            if(HammerSurface()){
                const bool Dodge=Frame>=(AltHold?149:127) && Frame<(AltHold?262:238);
                const bool Jump=!AltHold && Frame>=206 && Frame<211;
                const bool Edge=Dodge!=Strafing || Leap!=Jump;
                if(Dodge!=Strafing){
                    Strafing=Dodge;
                    Press(*PC,EKeys::D,Strafing);
                }
                if(Leap!=Jump){
                    Leap=Jump;
                    Press(*PC,EKeys::SpaceBar,Leap);
                }
                if(Edge)
                    UE_LOG(LogTemp,Display,TEXT("REEL hammerDodge f=%d right=%d jump=%d"),Frame,int32(Strafing),int32(Leap));
            }
            Fire=true;
        }
        // Duet LMB is semi-automatic. Hold across two cooldowns to prove
        // no automatic repeat, then release and tap ten more times.
        if(DuetSurface() && Sustained)
            Fire=(Frame>=60 && Frame<96) || (Frame>=106 && Frame<261 && (Frame-106)%17<2);
        const bool Tap=SurfaceWindow && Selected && (AltHold?AltInput(*Hero,*FocusGear,*PC):
            Beacon()?DiscInput(*Hero,*State,*PC):Fire && (Sustained || (Frame%8)<4));
        if(Tap!=Held){
            if(Tap) RightHeld=PairedHold()?Frame>=180:RocketHold()?Frame>=282:AltHold || (Beacon() && Disc==EDisc::Deployed);
            else ReleasedFrame=Frame;
            Held=Tap;
            if(PairedHold()){
                UE_LOG(LogTemp,Display,TEXT("REEL pairKey f=%d life=%u lmb=%d rmb=%d"),
                    Frame,ArmedLife,int32(Held && !RightHeld),int32(Held && RightHeld));
            }else if(RocketHold()){
                UE_LOG(LogTemp,Display,TEXT("REEL rocketKey f=%d life=%u lmb=%d rmb=%d"),
                    Frame,ArmedLife,int32(Held && !RightHeld),int32(Held && RightHeld));
            }else if(AltHold) UE_LOG(LogTemp,Display,TEXT("REEL secondary f=%d life=%u down=%d"),Frame,ArmedLife,int32(Tap));
            Press(*PC,RightHeld?EKeys::RightMouseButton:EKeys::LeftMouseButton,Held);
            if(!Held) RightHeld=false;
        }
        if(!Ice && !RailSurface && Now>=NextKey && (!FocusKey || !Selected)){
            static const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,
                EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero,EKeys::Hyphen,EKeys::Equals};
            const int32 Count=ArenaCatalog::IsCircuit(State)?12:9;
            if(FocusKey) Key=FocusKey-1;
            else for(int32 Tries=0;Tries<Count;++Tries){
                Key=(Key+1)%Count;
                const auto& R=ArenaCatalog::View(State,Key,ArenaCatalog::Kit(Hero));
                if(FCString::Strcmp(R.Category,TEXT("melee")) && FCString::Strcmp(R.Category,TEXT("beacon"))) break;
            }
            Press(*PC,Keys[Key],true);
            Press(*PC,Keys[Key],false);
            NextKey=Now+(FocusKey?.5:3.5);
        }
        Sample(*Mode,*State,*Hero,Now);
        Frame3rd(*World,*Hero,Dt);
        if(FScreenshotRequest::IsScreenshotRequested()) return Stop(TEXT("outstanding screenshot"));
        FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("fp/F%05d.png"),Frame),false,false);
        if(++Frame>=MaxFrames && !FocusKey) Stop(TEXT("complete"));
    }
};

uint32 VaultLaunch(AArenaRunner* Source,uint32 Life,uint32 Id,bool Alt,int32 Cells)
{
    auto* R=ActiveReel;
    if(!R || R->Done || !R->Circuit || R->FocusKey!=CircuitPlay::Vault+1 || R->CaptureFrame<0 ||
       R->FocusOwner.Get()!=Source || !Source->Scorecard() || R->ArmedLife!=Life) return 0;
    UE_LOG(LogTemp,Display,TEXT("REEL bioCast f=%d owner=%d life=%u root=%u alt=%d cells=%d"),
        R->CaptureFrame,Source->Scorecard()->GetPlayerId(),Life,Id,int32(Alt),Cells);
    return Id;
}

// Bracket just this projectile's synchronous damage dispatch. A wound sampled
// on the next tick can include another player or multiple simultaneous globs.
TFunction<void()> VaultContact(AArenaMode& Mode,ACharacter* Source,uint32 Life,uint32 Root,
    uint32 Id,AActor* Target,bool Shard,const TCHAR* Path)
{
    auto* R=ActiveReel;
    auto* Owner=R?R->FocusOwner.Get():nullptr;
    if(!Owner || R->Done || R->CaptureFrame<0 || Owner!=Source || !Owner->Scorecard() ||
       R->ArmedLife!=Life || !IsValid(Target) || Target==Owner || !Mode.Match) return {};
    auto* Pawn=Cast<AArenaRunner>(Target);
    if(Pawn && !R->Enemy(*Mode.Match,*Owner,*Pawn)) return {};
    const int32 Index=Pawn?INDEX_NONE:Mode.Bots.IndexOfByKey(Cast<AImpactRig>(Target));
    auto Read=[&Mode,Pawn,Target,Index](int32& Generation){
        if(!IsValid(Target)) return -1;
        if(Pawn){ Generation=Pawn->Wounds.Life; return Pawn->Health; }
        const auto* Record=FReel::RigStats(Mode,Index);
        if(!Record || !Mode.Bots.IsValidIndex(Index) || Mode.Bots[Index].Get()!=Target) return -1;
        Generation=Record->Life;
        return Record->HP;
    };
    int32 Generation=INDEX_NONE;
    const int32 Before=Read(Generation);
    if(Before<=0) return {};
    const int32 Player=Owner->Scorecard()->GetPlayerId();
    const bool Watched=(R->Runner.Get()==Target || R->SubjectRig.Get()==Target) && R->SubjectLife==Generation;
    const FString Name=Target->GetName();
    return [=]{
        int32 Current=INDEX_NONE;
        const int32 After=FMath::Max(0,Read(Current));
        if(Current!=Generation || After>=Before) return;
        ++R->VaultHits;
        R->VaultLoss+=Before-After;
        R->VaultWatched+=int32(Watched);
        UE_LOG(LogTemp,Display,TEXT("REEL bioDamage f=%d owner=%d life=%u root=%u orb=%u shard=%d path=%s target=%s generation=%d before=%d after=%d watched=%d"),
            R->CaptureFrame,Player,Life,Root,Id,int32(Shard),Path,*Name,Generation,Before,After,int32(Watched));
    };
}

void ObserveKnifePulse(const ACharacter* Source)
{
    // PresentPulse invokes this immediately before the authoritative
    // PULSE_SEND and the local draw. Exclude bot shots in the same tick.
    if(ActiveReel && ActiveReel->ServiceRun() && !ActiveReel->Done && ActiveReel->CaptureFrame>=0 &&
       Source==ActiveReel->FocusOwner.Get()) ++ActiveReel->ServiceRays;
    if(ActiveReel && (ActiveReel->OwnerOptics || ActiveReel->DuetSurface() || ActiveReel->ContactSurface() || ActiveReel->RotarySurface() || ActiveReel->ServiceRun()) &&
       !ActiveReel->Done && ActiveReel->CaptureFrame>=0 &&
       Source==ActiveReel->FocusOwner.Get())
        UE_LOG(LogTemp,Display,TEXT("REEL ownerRay f=%d engine=%llu"),ActiveReel->CaptureFrame,uint64(GFrameCounter));
    if(ActiveReel && ActiveReel->Knife && !ActiveReel->Done && ActiveReel->CaptureFrame>=0 &&
       Source==ActiveReel->FocusOwner.Get()) ++ActiveReel->KnifeTraces;
}

void ObserveKnife(AArenaRunner* Source,AArenaRunner* Victim,double Range,int32 Value)
{
    if(!ActiveReel || !ActiveReel->Knife || ActiveReel->Done || Source!=ActiveReel->FocusOwner.Get()) return;
    FReel& Reel=*ActiveReel;
    if(Reel.KnifeLast<0 || Reel.KnifeLast!=Reel.CaptureFrame || Victim!=Reel.Runner.Get() ||
       int32(Victim->Wounds.Life)!=Reel.SubjectLife || !FMath::IsFinite(Range) || Range<=0. || Range>195.01 ||
       (Value!=55 && Value!=110) || Victim->Health>=Reel.SwingHP){
        ++Reel.Stray;
        return;
    }
    ++Reel.Contacts;
    UE_LOG(LogTemp,Display,TEXT("REEL knifeHit f=%d mm=%d base=%d before=%d after=%d"),
        Reel.KnifeLast,int32(FMath::RoundToInt(10.*Range)),Value,Reel.SwingHP,FMath::Max(0,Victim->Health));
}

void ObserveFlux(AArenaMode& Mode,AArenaRunner* Source,AActor* Victim,int32 Value)
{
    if(ActiveReel) ActiveReel->OnFlux(Mode,Source,Victim,Value);
}

void ObserveLaunch(UStaticMeshComponent* Mesh,const USceneComponent* Visible,uint8 Form,bool Right)
{
    if(ActiveReel && !ActiveReel->Done && ActiveReel->Anchor && Form==uint8(ArenaCatalog::EForm::Anchor)){
        if(ActiveReel->AnchorShell.IsValid() || Mesh!=Visible || ActiveReel->AnchorCount+1!=ActiveReel->Accepted ||
           ActiveReel->CaptureFrame!=(ActiveReel->AnchorCount==0?60:144))
            ++ActiveReel->Stray;
        ActiveReel->AnchorShell=Mesh;
        ActiveReel->AnchorStart=ActiveReel->CaptureFrame;
        ++ActiveReel->AnchorCount;
    }
    if(ActiveReel && !ActiveReel->Done && ActiveReel->BeaconSurface() && Form==uint8(ArenaCatalog::EForm::Translocator)){
        if(ActiveReel->BeaconCore.IsValid() || (ActiveReel->Disc!=FReel::EDisc::Launch &&
           ActiveReel->Disc!=FReel::EDisc::Airborne &&
           ActiveReel->Disc!=FReel::EDisc::Deployed)) ++ActiveReel->Stray;
        ActiveReel->BeaconCore=Mesh;
        ActiveReel->BeaconPivot=Visible;
        ActiveReel->BeaconFirst=ActiveReel->CaptureFrame;
    }
    if(LaunchAudit && !LaunchAudit->Done)
        LaunchAudit->Launches.Add({Mesh,Visible,Form,Right});
}

void ObserveWispMesh(UStaticMeshComponent* Mesh)
{
    if(ActiveReel && ActiveReel->WispSurface()) ActiveReel->WispLaunches.AddUnique(Mesh);
}

void ObserveChorus(const AArenaRunner* Hero,int32 Segments,float Distance)
{
    if(ActiveReel) ActiveReel->OnBeam(Hero,Segments,Distance);
}

void ObserveBeacon(AArenaRunner* Source,bool Teleport,uint32 Id)
{
    if(ActiveReel) ActiveReel->OnBeacon(Source,Teleport,Id);
}

void ObserveVolley(AArenaRunner* Source,uint8 Slot,bool Tight,uint8 Count)
{
    if(ActiveReel) ActiveReel->OnShot(Source,Tight,Slot,Count);
}

void ObserveShot(AArenaRunner* Source,bool Heavy)
{
    if(ActiveReel) ActiveReel->OnShot(Source,Heavy);
}

void ObserveFreeze(AArenaRunner* Victim,AArenaRunner* Source)
{
    if(ActiveReel) ActiveReel->OnFreeze(Victim,Source);
}

static FDelayedAutoRegisterHelper Register(EDelayedRegisterRunPhase::EndOfEngineInit,[]{
    const TCHAR* Args=FCommandLine::Get();
    const bool Filming=FCString::Strifind(Args,TEXT("-ReactionReel="))!=nullptr;
    if((!Filming && !FParse::Param(Args,TEXT("LaunchProof"))) || !FParse::Param(Args,TEXT("game"))) return;
    static FReel Reel;
    LaunchAudit=&Reel;
    Reel.LaunchTick=FWorldDelegates::OnWorldTickEnd.AddRaw(&Reel,&FReel::CheckLaunches);
    FCoreDelegates::OnEnginePreExit.AddLambda([]{
        LaunchAudit=nullptr;
        FWorldDelegates::OnWorldTickEnd.Remove(Reel.LaunchTick);
    });
    if(!Filming) return;
    ActiveReel=&Reel;
    Reel.Tick=FWorldDelegates::OnWorldPreActorTick.AddRaw(&Reel,&FReel::Direct);
    if(FParse::Param(Args,TEXT("ReelKnife")))
        Reel.KnifeTick=FWorldDelegates::OnWorldPostActorTick.AddRaw(&Reel,&FReel::KnifePost);
    else if(FParse::Param(Args,TEXT("ServiceGripStudy")) || FParse::Param(Args,TEXT("ReelOwnerOptics")) || FParse::Param(Args,TEXT("ReelDuetSurface")) ||
            FParse::Param(Args,TEXT("FluxGripStudy")) || FParse::Param(Args,TEXT("ChorusGripStudy")) ||
            FParse::Param(Args,TEXT("MinigunGripStudy")) || FParse::Param(Args,TEXT("HammerGripStudy")) || FParse::Param(Args,TEXT("TranslocatorGripStudy")) ||
            (FCString::Strifind(Args,TEXT("-ReelSurface=")) && FCString::Strifind(Args,TEXT("-ReelWeaponKey=8")) && FParse::Param(Args,TEXT("ReelAlternateHold"))))
        Reel.KnifeTick=FWorldDelegates::OnWorldTickEnd.AddRaw(&Reel,&FReel::SurfacePost);
    else if(FCString::Strifind(Args,TEXT("-ReelSurface=")))
        Reel.KnifeTick=FWorldDelegates::OnWorldPostActorTick.AddRaw(&Reel,&FReel::SurfacePost);
    FCoreDelegates::OnEnginePreExit.AddLambda([]{
        ActiveReel=nullptr;
        FWorldDelegates::OnWorldPreActorTick.Remove(Reel.Tick);
        if(Reel.KnifeTick.IsValid()) FWorldDelegates::OnWorldPostActorTick.Remove(Reel.KnifeTick);
        if(Reel.KnifeTick.IsValid()) FWorldDelegates::OnWorldTickEnd.Remove(Reel.KnifeTick);
    });
});
}
#endif
