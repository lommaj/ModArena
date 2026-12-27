#if WITH_EDITOR
#include "Core/ArenaGameState.h"
#include "Core/ArenaGameMode.h"
#include "ArenaGripPose.h"
#include "Core/ArenaPlayerState.h"
#include "Core/ArenaRunner.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "ArenaMechanismProof.h"
#include "ArenaReelTextures.h"
#include "ArenaViewModel.h"
#include "Conversion/CircuitPlay.h"
#include "Conversion/RelayMode.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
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
// films its own copy of the host. Pickup staging happens before filming.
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
    bool Duet=false,Paired=false,Chorus=false,Minigun=false,Hammer=false;
    bool Translocator=false,Anchor=false;
    bool RoleTapped=false,RoleUp=false,ShieldTapped=false,ShieldUp=false;
    int32 Impacts=0;
    uint32 DiscId=0;
    FVector Ground=FVector::ZeroVector;
    uint32 TargetLife=0;
    double TargetReady=0.;
    FVector Home;
    double LastAngle=0.;
    int32 LoadPeak=0,Settled=0;
    int32 Preroll=0;
    TSet<uint32> SeenFlights;
    bool Turning[2]={};
    bool Moving=false,Strafing=false;
    FVector ObserverStart,Stride,PreviousRoot,PreviousTip;
    double StrafeTime=0.;

    bool Circuit() const { return Vault || Wisp || Chorus || Minigun || Hammer || Translocator; }
    bool Launcher() const { return Circuit() || Vortex || Anchor; }
    uint8 Slot() const { return Translocator?uint8(CircuitPlay::Translocator):Hammer?uint8(CircuitPlay::ImpactHammer):Minigun?uint8(CircuitPlay::Minigun):Chorus?uint8(CircuitPlay::Chorus):Wisp?uint8(CircuitPlay::Wisp):Vault?uint8(CircuitPlay::Vault):Vortex?5:0; }
    FKey SlotKey() const { return Translocator?EKeys::Equals:Hammer?EKeys::Zero:Minigun?EKeys::Hyphen:Chorus?EKeys::Four:Wisp?EKeys::Eight:Vault?EKeys::Three:Vortex?EKeys::Six:EKeys::One; }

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

    // The guest's real death creates the pickup. Stage the host at the empty
    // drop for a normal overlap tick, then return home before arming either
    // camera. No inventory grant, input cue, or synthetic projectile.
    void Pair(AArenaState& S,AArenaRunner& Hero,AArenaRunner& Guest,UArenaGear& Gear)
    {
        if(!Collecting){
            auto* Mode=S.GetWorld()->GetAuthGameMode<AArenaMode>();
            if(!Mode || Gear.IsDualWielding() || !S.DroppedEnforcers.IsEmpty() ||
               Hero.Health<=0 || Guest.Health<=0 || Guest.Frozen || Hero.Frozen ||
               !Guest.GetVelocity().IsNearlyZero(1.) || !Hero.GetVelocity().IsNearlyZero(1.)) return;
            Home=Hero.GetActorLocation();
            const FVector At=Guest.GetActorLocation();
            if(FVector::Dist(Home,At)<160.) return Stop(TEXT("spawn overlap"));
            Mode->HurtPlayer(&Guest,100);
            if(Guest.Health>0 || S.DroppedEnforcers.Num()!=1 ||
               !FVector(S.DroppedEnforcers[0]).Equals(At-FVector(0,0,70),1.))
                return Stop(TEXT("missing Duet death drop"));
            UE_LOG(LogTemp,Display,TEXT("REMOTE duetDrop owner=%d victim=%d dual=0 drops=1"),
                Hero.Scorecard()->GetPlayerId(),Guest.Scorecard()->GetPlayerId());
            Hero.SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
            Collecting=true;
            return;
        }
        if(!Gear.IsDualWielding()) return;
        if(!S.DroppedEnforcers.IsEmpty() || Guest.Health>0) return Stop(TEXT("Duet pickup"));
        Hero.SetActorLocation(Home,false,nullptr,ETeleportType::TeleportPhysics);
        Hero.ForceNetUpdate();
        Paired=true;
        Collecting=false;
        UE_LOG(LogTemp,Display,TEXT("REMOTE duetPickup owner=%d dual=1 drops=0"),Hero.Scorecard()->GetPlayerId());
    }

    void FirePair(APlayerController& PC,AArenaRunner& Hero,UArenaGear& Gear)
    {
        if(!Gear.IsDualWielding()) return Stop(TEXT("lost pair"));
        const bool Alt=Accepted>=2;
        const FKey Button=Alt?EKeys::RightMouseButton:EKeys::LeftMouseButton;
        if(Hero.LastAccepted!=Deadline){
            if(!Pressed || Released || Hero.LastAccepted<Deadline) return Stop(TEXT("unexpected Duet shot"));
            Deadline=Hero.LastAccepted;
            ++Accepted;
            if(!Gear.HasCommittedDuetShot() || Gear.CommittedDuetLeft()!=(Accepted%2==0))
                return Stop(TEXT("wrong committed Duet side"));
            UE_LOG(LogTemp,Display,TEXT("REMOTE accepted n=%d id=%d life=%u slot=0 deadline=%.6f alt=%d left=%d"),
                Accepted,Id,Life,Deadline,int32(Alt),int32(Gear.CommittedDuetLeft()));
            Key(PC,Button,false);
            UE_LOG(LogTemp,Display,TEXT("REMOTE input %s up"),Alt?TEXT("RMB"):TEXT("LMB"));
            Pressed=false;
            Released=Accepted==Goal;
        }else if(!Pressed && !Released && Seen(TEXT("fire")) &&
                 Hero.GetWorld()->GetTimeSeconds()>Deadline+.30){
            // Deliberately let each slide return so the idle hand can be
            // audited independently. The owner reel covers a held burst.
            Key(PC,Button,true);
            UE_LOG(LogTemp,Display,TEXT("REMOTE input %s down"),Alt?TEXT("RMB"):TEXT("LMB"));
            Pressed=true;
        }
    }

    // Wait for both channels to settle between real held inputs.
    void FireBursts(APlayerController& PC,AArenaRunner& Hero,UArenaGear& Gear)
    {
        const int32 Primary=Minigun?6:4;
        if(Minigun && (Hero.HasteTime>0.f || !PC.GetControlRotation().Equals(Aim,.01)))
            return Stop(TEXT("unexpected Minigun rate or aim"));
        if(Hero.LastAccepted!=Deadline){
            const int32 Ammo=Gear.Charges(Slot());
            if(!Pressed || Released || Charging!=(Accepted>=Primary) || Hero.LastAccepted<=Deadline ||
               Ammo!=CircuitPlay::Rule(Slot()).MaxCharge-Accepted-1)
                return Stop(TEXT("unexpected burst debit"));
            Deadline=Hero.LastAccepted;
            ++Accepted;
            UE_LOG(LogTemp,Display,TEXT("REMOTE accepted n=%d id=%d life=%u slot=%d deadline=%.6f alt=%d ammo=%d"),
                Accepted,Id,Life,int32(Slot()),Deadline,int32(Charging),Ammo);
            if(Accepted==Primary || Accepted==Goal){
                if(Minigun && !Mark(Charging?TEXT("overdrive"):TEXT("primary"))) return Stop(TEXT("burst signal"));
                Key(PC,Charging?EKeys::RightMouseButton:EKeys::LeftMouseButton,false);
                UE_LOG(LogTemp,Display,TEXT("REMOTE input %s up"),Charging?TEXT("RMB"):TEXT("LMB"));
                Pressed=false;
                Released=Charging;
            }
        }else if(!Pressed && !Released && (Accepted==0?Seen(TEXT("fire")):
                 Hero.GetWorld()->GetTimeSeconds()>Deadline+.62 && Seen(TEXT("charge")))){
            Charging=Accepted==Primary;
            Key(PC,Charging?EKeys::RightMouseButton:EKeys::LeftMouseButton,true);
            Pressed=true;
            UE_LOG(LogTemp,Display,TEXT("REMOTE input %s down"),Charging?TEXT("RMB"):TEXT("LMB"));
        }
    }

    // Two opposing Soldiers in the clear north lane. Only their positions
    // are staged. Role, shield, ammunition and damage use normal play.
    // Same two-player Relay lane as Anchor. The host uses ordinary primary
    // inputs and waits for the peer's replicated damage and rendered flight.
    void FirePistol(APlayerController& PC,ARelayRunner& Hero,ARelayRunner& Guest)
    {
        const double Now=Hero.GetWorld()->GetTimeSeconds();
        if(!Hero.GetActorLocation().Equals(Home,1.) || Hero.Health!=100 || Hero.RelayArmor!=25 ||
           Guest.Wounds.Life!=TargetLife || Hero.Reserve!=64 || Hero.ReloadEnd>0 || Guest.Barrier)
            return Stop(TEXT("unexpected Engineer state"));
        if(Hero.LastAccepted!=Deadline){
            if(!Pressed || Released || Hero.LastAccepted<=Deadline || Hero.Magazine!=15-Accepted)
                return Stop(TEXT("unexpected pistol shot"));
            Deadline=Hero.LastAccepted;
            ++Accepted;
            UE_LOG(LogTemp,Display,TEXT("REMOTE accepted n=%d id=%d life=%u slot=0 deadline=%.6f alt=0 role=%d ammo=%d spare=%d"),
                Accepted,Id,Life,Deadline,int32(Hero.RelayRole),Hero.Magazine,Hero.Reserve);
            Key(PC,EKeys::LeftMouseButton,false);
            UE_LOG(LogTemp,Display,TEXT("REMOTE input LMB up"));
            Pressed=false;
            UE_LOG(LogTemp,Display,TEXT("REMOTE impact n=%d guest=%d life=%u hp=%d armor=%d barrier=%d clock=%.6f"),
                Accepted,Guest.Scorecard()->GetPlayerId(),TargetLife,Guest.Health,Guest.RelayArmor,int32(Guest.Barrier),Now);
            if(Guest.Health!=150-16*Accepted || Guest.RelayArmor!=100-16*Accepted)
                return Stop(TEXT("wrong pistol damage"));
            if(!Mark(Accepted==1?TEXT("firstHit"):TEXT("secondHit"))) return Stop(TEXT("impact signal"));
            Released=Accepted==2;
        }
        if(Pressed || Released || !Seen(TEXT("fire")) || Hero.ProtectedNow() || Guest.ProtectedNow()) return;
        if(Accepted && !Charging){
            if(!Seen(TEXT("charge")) || Now<Deadline+.10 || !Guest.GetVelocity().IsNearlyZero(2.)) return;
            Charging=true;
            PlaceSoldier(Guest);
            return;
        }
        if(Now<TargetReady) return;
        const FVector From=Hero.GetPawnViewLocation();
        FHitResult Trace;
        if(!Hero.GetWorld()->LineTraceSingleByChannel(Trace,From,From+Aim.Vector()*840.,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(RemotePistol),false,&Hero)) ||
            Trace.GetActor()!=&Guest || Trace.Distance<716.f || Trace.Distance>790.f)
            return Stop(TEXT("pistol sight line"));
        Key(PC,EKeys::LeftMouseButton,true);
        UE_LOG(LogTemp,Display,TEXT("REMOTE input LMB down"));
        Pressed=true;
    }

    bool Pistol=false;
    int32 Draws=0,LastPistolFrame=INDEX_NONE;
    FVector PistolOrigin=FVector::ZeroVector;
    TMap<uint32,double> Strands;

    bool PistolFrame(AArenaState& State,const ARelayRunner& Guest,const UStaticMeshComponent& Stock,
                     const FVector& Tip,const FVector& Head,const FVector& Palm,TFunctionRef<FVector2D(const FVector&)> Pixel,
                     const FCollisionQueryParams& Query)
    {
        if(!Frame) TargetLife=Guest.Wounds.Life;
        const auto& Fixed=Stock.GetComponentTransform();
        const FVector Bore=Fixed.InverseTransformPosition(Tip);
        const double HeadPx=(Pixel(Head)-Pixel(Tip)).Size();
        const double Seat=FVector::Distance(Palm,Fixed.TransformPosition(FVector(0,0,-6.5)));
        UE_LOG(LogTemp,Display,TEXT("REMOTE pistol f=%d engine=%llu role=8 rear=%.5f bore=%.4f,%.4f,%.4f head=%.4f,%.4f,%.4f headPx=%.4f guest=%d life=%u hp=%d armor=%d barrier=%d"),
            Frame,uint64(GFrameCounter),Seat,Bore.X,Bore.Y,Bore.Z,Head.X,Head.Y,Head.Z,HeadPx,Guest.Scorecard()->GetPlayerId(),
            Guest.Wounds.Life,Guest.Health,Guest.RelayArmor,int32(Guest.Barrier));
        if(Guest.Wounds.Life!=TargetLife || Guest.Barrier || !Bore.Equals(FVector(27,0,1.2),.01) ||
           !Fixed.GetScale3D().Equals(FVector(ArenaGripPose::HeldScale),.001) || Seat>.05 || HeadPx<140. ||
           State.OrbPositions.Num()) return false;

        const int32 Shot=Charging?2:1;
        const bool First=Draws<Shot;
        const FLinearColor Tint(.16f,.84f,1.f);
        TSet<uint32> FrameIds;
        for(const auto* Part:TInlineComponentArray<UStaticMeshComponent*>(&State)){
            if(!Part->IsRegistered() || !Part->IsVisible() || Part->bHiddenInGame ||
               Part->IsCollisionEnabled() || Part->GetStaticMesh()!=State.Sphere.Get()) continue;
            const FVector Size=Part->GetComponentScale()*100.;
            auto* Paint=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
            if(!Paint || Size.X<16. || Size.X>32.01 || Size.Y>2.11 || Size.Y<1.1 ||
               FMath::Abs(Size.Y-Size.Z)>.001) continue;
            const auto Color=Paint->K2_GetVectorParameterValue(TEXT("Tint"));
            if(!Color.Equals(Tint,.001f) && !Color.Equals(FMath::Lerp(Tint,FLinearColor::White,.55f),.001f)) continue;
            const FVector At=Part->GetComponentLocation();
            const auto Spot=Pixel(At);
            const double Gap=FVector::Distance(Tip,At),Px=(Spot-Pixel(Tip)).Size();
            const FVector Half=Part->GetForwardVector()*(Size.X*.5);
            const double SpanPx=(Pixel(At+Half)-Pixel(At-Half)).Size();
            const double Range=FVector::Distance(First?Tip:PistolOrigin,At);
            const uint32 Object=Part->GetUniqueID();
            UE_LOG(LogTemp,Display,TEXT("REMOTE pistolRay f=%d engine=%llu shot=%d id=%u gapCm=%.5f gapPx=%.5f travel=%.5f span=%.5f at=%.5f,%.5f,%.5f"),
                Frame,uint64(GFrameCounter),Shot,Object,Gap,Px,Range,SpanPx,At.X,At.Y,At.Z);
            if(First){
                if(Frame<30 || Gap>.4 || Px>4. || SpanPx<6. || Spot.X<48 || Spot.X>1232 || Spot.Y<64 || Spot.Y>656 ||
                   State.GetWorld()->LineTraceTestByChannel(Eye,At,ECC_Visibility,Query)) return false;
            }else if(LastPistolFrame+1!=Frame || !Strands.Contains(Object) || Range<=Strands.FindRef(Object)) return false;
            FrameIds.Add(Object);
            Strands.Add(Object,Range);
        }
        if(!FrameIds.IsEmpty()){
            if(FrameIds.Num()!=(Reduced?1:2)) return false;
            if(First){
                PistolOrigin=Tip;
                ++Draws;
            }
            LastPistolFrame=Frame;
        }
        return true;
    }

    void StageAnchor(ARelayRunner& Hero,ARelayRunner& Guest)
    {
        Home=FVector(-390.,-800.,Hero.GetActorLocation().Z);
        Hero.SetActorLocation(Home,false,nullptr,ETeleportType::TeleportPhysics);
        Hero.ForceNetUpdate();
        Aim=FRotator(-3.,0.,0.);
        Selected=true;
        TargetLife=Guest.Wounds.Life;
        if(Pistol){
            if(Hero.Health!=100 || Hero.RelayArmor!=25 || Hero.Magazine!=16 || Hero.Reserve!=64 ||
               Hero.Barrier || Guest.Health!=150 || Guest.RelayArmor!=100 || Guest.Barrier)
                return Stop(TEXT("unexpected Engineer kit"));
            PlaceSoldier(Guest);
            return;
        }
        if(Hero.Health!=125 || Hero.RelayArmor!=55 || Hero.Magazine!=4 || Hero.Reserve!=24 ||
           Hero.Barrier || Guest.Health!=125 || Guest.RelayArmor!=55 || Guest.Barrier)
            return Stop(TEXT("unexpected Soldier kit"));
        PlaceSoldier(Guest);
    }

    void PlaceSoldier(ARelayRunner& Guest)
    {
        const FVector At=Home+FVector(780.,0.,0.);
        Guest.SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
        Guest.ForceNetUpdate();
        TargetReady=Guest.GetWorld()->GetTimeSeconds()+.40;
        UE_LOG(LogTemp,Display,TEXT("REMOTE stage n=%d guest=%d life=%u hp=%d armor=%d at=%.3f,%.3f,%.3f"),
            Accepted+1,Guest.Scorecard()->GetPlayerId(),TargetLife,Guest.Health,Guest.RelayArmor,At.X,At.Y,At.Z);
    }

    void FireAnchor(APlayerController& PC,ARelayRunner& Hero,ARelayRunner& Guest)
    {
        const double Now=Hero.GetWorld()->GetTimeSeconds();
        if(!Hero.GetActorLocation().Equals(Home,1.) || Hero.Health!=125 || Hero.RelayArmor!=55 ||
           Guest.Wounds.Life!=TargetLife || Hero.Reserve!=24 || Hero.ReloadEnd>0)
            return Stop(TEXT("unexpected Soldier motion, life or supply"));
        if(Hero.LastAccepted!=Deadline){
            if(!Pressed || Released || Hero.LastAccepted<=Deadline || Hero.Magazine!=3-Accepted)
                return Stop(TEXT("unexpected Soldier launch"));
            Deadline=Hero.LastAccepted;
            const bool Alt=Accepted==1;
            ++Accepted;
            UE_LOG(LogTemp,Display,TEXT("REMOTE accepted n=%d id=%d life=%u slot=0 deadline=%.6f alt=%d role=%d ammo=%d spare=%d"),
                Accepted,Id,Life,Deadline,int32(Alt),int32(Hero.RelayRole),Hero.Magazine,Hero.Reserve);
            Key(PC,Alt?EKeys::RightMouseButton:EKeys::LeftMouseButton,false);
            UE_LOG(LogTemp,Display,TEXT("REMOTE input %s up"),Alt?TEXT("RMB"):TEXT("LMB"));
            Pressed=false;
        }
        if(Accepted>Impacts){
            if(Guest.Health==Health) return;
            UE_LOG(LogTemp,Display,TEXT("REMOTE impact n=%d guest=%d life=%u hp=%d armor=%d barrier=%d clock=%.6f"),
                Accepted,Guest.Scorecard()->GetPlayerId(),TargetLife,Guest.Health,Guest.RelayArmor,int32(Guest.Barrier),Now);
            if(Guest.Health!=(Accepted==1?77:10) || Guest.RelayArmor!=(Accepted==1?8:0) || Guest.Barrier)
                return Stop(TEXT("wrong Soldier damage"));
            Health=Guest.Health;
            Impacts=Accepted;
            if(!Mark(Accepted==1?TEXT("firstHit"):TEXT("secondHit"))) return Stop(TEXT("hit signal"));
            Released=Accepted==2;
        }
        if(Pressed || Released || !Seen(TEXT("fire")) || Hero.ProtectedNow() || Guest.ProtectedNow()) return;
        if(!ShieldTapped){
            if(!Hero.SupportReady()) return;
            ShieldTapped=true;
            Key(PC,EKeys::E,true);
            UE_LOG(LogTemp,Display,TEXT("REMOTE input E down"));
            return;
        }
        if(!ShieldUp){
            Key(PC,EKeys::E,false);
            ShieldUp=true;
            UE_LOG(LogTemp,Display,TEXT("REMOTE input E up"));
        }
        const bool Alt=Accepted==1;
        if(Alt && !Charging){
            if(!Seen(TEXT("charge")) || Now<Deadline+.10 || !Guest.GetVelocity().IsNearlyZero(2.)) return;
            Charging=true;
            PlaceSoldier(Guest);
            return;
        }
        if(Now<TargetReady || !Seen(Alt?TEXT("enemyShield"):TEXT("hostShield"))) return;
        const FVector EyeAt=Hero.Eyes->GetComponentLocation();
        const FCollisionQueryParams Q(SCENE_QUERY_STAT(RemoteAnchor),false,&Hero);
        FHitResult Hit;
        if(Hero.Barrier!=40 || Guest.Barrier!=(Alt?40:0) || Hero.Magazine!=4-Accepted ||
           Guest.Health!=Health || !Hero.GetWorld()->LineTraceSingleByChannel(Hit,EyeAt,EyeAt+Aim.Vector()*840.,ECC_Visibility,Q) ||
           Hit.GetActor()!=&Guest || Hit.Distance<716.f || Hit.Distance>790.f)
            return Stop(TEXT("Soldier shield, target or aim"));
        UE_LOG(LogTemp,Display,TEXT("REMOTE rocket n=%d ammo=%d host=%d target=%d eye=%.3f,%.3f,%.3f hit=%.3f,%.3f,%.3f trigger=%.6f"),
            Accepted+1,Hero.Magazine,int32(Hero.Barrier),int32(Guest.Barrier),
            EyeAt.X,EyeAt.Y,EyeAt.Z,Hit.ImpactPoint.X,Hit.ImpactPoint.Y,Hit.ImpactPoint.Z,Now);
        Key(PC,Alt?EKeys::RightMouseButton:EKeys::LeftMouseButton,true);
        UE_LOG(LogTemp,Display,TEXT("REMOTE input %s down"),Alt?TEXT("RMB"):TEXT("LMB"));
        Pressed=true;
    }

    // Foundry Circuit's east Mega Health pickup keeps the second client alive
    // through both stock hits. No health grant, damage call or forced trigger.
    void StageHammer(AArenaState& S,AArenaRunner& Hero,AArenaRunner& Guest)
    {
        const auto* Pool=S.FindComponentByClass<UArenaGearPool>();
        const auto* Mask=FindFProperty<FByteProperty>(UArenaGearPool::StaticClass(),TEXT("PowerupMask"));
        if(!Pool || !Mask) return Stop(TEXT("missing powerup state"));
        const bool Fresh=(Mask->GetPropertyValue_InContainer(Pool)&4)!=0;
        const FVector Pad(880,0,76);
        if(!Collecting){
            if(!Fresh || Guest.Health!=100) return Stop(TEXT("Mega Health not fresh"));
            Home=Hero.GetActorLocation();
            Collecting=true;
            Guest.SetActorLocation(Pad+FVector(0,0,16),false,nullptr,ETeleportType::TeleportPhysics);
            Guest.ForceNetUpdate();
            ReadyAt=S.GetWorld()->GetTimeSeconds()+3.;
            return;
        }
        if(Fresh && Guest.Health==100 && S.GetWorld()->GetTimeSeconds()<ReadyAt) return;
        if(Fresh || Guest.Health!=200 || FVector::Dist(Guest.GetActorLocation(),Pad)>112.)
            return Stop(TEXT("Mega Health not consumed"));
        UE_LOG(LogTemp,Display,TEXT("REMOTE mega id=%d life=%u before=100 after=%d pad=2"),
            Guest.Scorecard()->GetPlayerId(),Guest.Wounds.Life,Guest.Health);
        Collecting=false;
        TargetLife=Guest.Wounds.Life;
        Key(*S.GetWorld()->GetFirstPlayerController(),SlotKey(),true);
        UE_LOG(LogTemp,Display,TEXT("REMOTE input Zero down"));
        PlaceTarget(Guest);
    }

    void PlaceTarget(AArenaRunner& Guest)
    {
        // The first hit causes real knockback. Restage only the target once
        // between settled actions. Keep the host and the side camera fixed.
        const FVector At=Home+FRotator(0.,Aim.Yaw,0.).Vector()*211.;
        Guest.SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
        Guest.ForceNetUpdate();
        TargetReady=Guest.GetWorld()->GetTimeSeconds()+.60;
        if(!Accepted) ReadyAt=TargetReady;
        UE_LOG(LogTemp,Display,TEXT("REMOTE stage n=%d guest=%d life=%u hp=%d at=%.3f,%.3f,%.3f"),
            Accepted+1,Guest.Scorecard()->GetPlayerId(),Guest.Wounds.Life,Guest.Health,At.X,At.Y,At.Z);
    }

    void FireHammer(APlayerController& PC,AArenaRunner& Hero,AArenaRunner& Guest,UArenaGear& Gear)
    {
        const bool Alt=Accepted==1;
        const FKey Button=Alt?EKeys::RightMouseButton:EKeys::LeftMouseButton;
        const auto& Rule=CircuitPlay::Rule(Slot(),Alt);
        const double Now=Hero.GetWorld()->GetTimeSeconds();
        if(!Hero.GetActorLocation().Equals(Home,1.) || Hero.HasteTime>0 || Hero.QuadTime>0 ||
           Guest.Wounds.Life!=TargetLife || Gear.Charges(Slot())!=-1){
            UE_LOG(LogTemp,Display,TEXT("REMOTE mismatch root=%.3f haste=%.2f quad=%.2f life=%u supply=%d"),
                FVector::Dist(Hero.GetActorLocation(),Home),Hero.HasteTime,Hero.QuadTime,Guest.Wounds.Life,Gear.Charges(Slot()));
            return Stop(TEXT("unexpected Hammer motion, life or supply"));
        }
        if(Hero.LastAccepted!=Deadline){
            const int32 Lost=Health-Guest.Health;
            UE_LOG(LogTemp,Display,TEXT("REMOTE damage n=%d lost=%d clock=%.6f"),Accepted+1,Lost,Now);
            if(!Pressed || Released || Hero.LastAccepted<=Deadline ||
               Lost<Rule.Value || Lost>Rule.Value+1 || Guest.Health<=0)
                return Stop(TEXT("wrong Hammer contact damage"));
            Deadline=Hero.LastAccepted;
            ++Accepted;
            UE_LOG(LogTemp,Display,TEXT("REMOTE accepted n=%d id=%d life=%u slot=%d deadline=%.6f alt=%d target=%d lifeHit=%u before=%d after=%d delay=%d"),
                Accepted,Id,Life,int32(Slot()),Deadline,int32(Alt),Guest.Scorecard()->GetPlayerId(),TargetLife,
                Health,Guest.Health,int32(Rule.DelayMS));
            if(!Mark(Alt?TEXT("secondHit"):TEXT("firstHit"))) return Stop(TEXT("Hammer hit signal"));
            Key(PC,Button,false);
            UE_LOG(LogTemp,Display,TEXT("REMOTE input %s up"),Alt?TEXT("RMB"):TEXT("LMB"));
            Released=Alt;
            Pressed=false;
        }else if(!Pressed && !Released){
            if(Alt && !Charging){
                if(!Seen(TEXT("charge")) || Now<Deadline+.75 || !Guest.GetVelocity().IsNearlyZero(2.)) return;
                Charging=true;
                PlaceTarget(Guest);
                return;
            }
            if((!Alt && !Seen(TEXT("fire"))) || Now<TargetReady || Guest.ProtectedNow()) return;
            const FVector Center=Hero.GetActorLocation(),At=Guest.GetActorLocation();
            const double Range=FVector::Dist(Center,At);
            const FCollisionQueryParams Q(SCENE_QUERY_STAT(RemoteHammer),false,&Hero);
            FHitResult Hit;
            const FVector StartEye=Hero.Eyes->GetComponentLocation();
            if(Range<205. || Range>218. || FVector::DotProduct(Aim.Vector(),(At-Center).GetSafeNormal())<.98 ||
               !Hero.GetWorld()->LineTraceSingleByChannel(Hit,Center,At,ECC_Visibility,Q) || Hit.GetActor()!=&Guest ||
               Hero.GetWorld()->LineTraceTestByChannel(StartEye,StartEye+Aim.Vector()*160.,ECC_Visibility,Q))
                return Stop(TEXT("Hammer target range, aim or sight"));
            Health=Guest.Health;
            UE_LOG(LogTemp,Display,TEXT("REMOTE sweep n=%d range=%.3f from=%.3f,%.3f,%.3f hit=%.3f,%.3f,%.3f trigger=%.6f"),
                Accepted+1,Range,Center.X,Center.Y,Center.Z,Hit.ImpactPoint.X,Hit.ImpactPoint.Y,Hit.ImpactPoint.Z,Now);
            Key(PC,Button,true);
            UE_LOG(LogTemp,Display,TEXT("REMOTE input %s down"),Alt?TEXT("RMB"):TEXT("LMB"));
            Pressed=true;
        }
    }

    // Use the starter tool in place. The only move is the actual RMB teleport.
    void FireDisc(APlayerController& PC,AArenaState& S,AArenaRunner& Hero,UArenaGear& Gear)
    {
        const bool Alt=Accepted==1;
        const FKey Button=Alt?EKeys::RightMouseButton:EKeys::LeftMouseButton;
        const double Now=Hero.GetWorld()->GetTimeSeconds();
        const FVector Root=Hero.GetActorLocation();
        if(Hero.HasteTime>0.f || Gear.Charges(Slot())!=-1 || S.OrbPositions.Num()>1)
            return Stop(TEXT("unexpected beacon state"));
        if(Hero.LastAccepted!=Deadline){
            if(!Pressed || Released || Hero.LastAccepted<=Deadline || S.HasDeployedBeacon(Id)==Alt)
                return Stop(TEXT("unconfirmed beacon action"));
            // LastAccepted and HasDeployedBeacon read live authority. The
            // replicated array can be published on the following mode tick.
            if(S.OrbPositions.Num()==int32(Alt)){
                if(Now>Hero.LastAccepted-.20) return Stop(TEXT("beacon snapshot timeout"));
                return;
            }
            if(!Alt){
                if(S.OrbPositions.Num()!=1 || S.OrbPositions[0].BeaconOwner!=Id ||
                   S.OrbPositions[0].Kind!=Slot() || S.OrbPositions[0].Field || !S.OrbPositions[0].Id)
                    return Stop(TEXT("host missed disc launch"));
                DiscId=S.OrbPositions[0].Id;
            }else if(!S.OrbPositions.IsEmpty() || FVector::Dist2D(Root,Ground)>5. || FVector::Dist2D(Root,Home)<150.)
                return Stop(TEXT("teleport missed beacon"));
            Deadline=Hero.LastAccepted;
            ++Accepted;
            UE_LOG(LogTemp,Display,TEXT("REMOTE accepted n=%d id=%d life=%u slot=%d deadline=%.6f alt=%d disc=%u root=%.4f,%.4f,%.4f"),
                Accepted,Id,Life,int32(Slot()),Deadline,int32(Alt),DiscId,Root.X,Root.Y,Root.Z);
            Key(PC,Button,false);
            UE_LOG(LogTemp,Display,TEXT("REMOTE input %s up"),Alt?TEXT("RMB"):TEXT("LMB"));
            Released=Alt;
            Pressed=false;
        }else if(!Pressed && !Released && Seen(Alt?TEXT("charge"):TEXT("fire")) && Now>Deadline+.75){
            if(!Root.Equals(Home,1.) || S.OrbPositions.Num()!=int32(Alt)) return Stop(TEXT("beacon staging"));
            if(Alt){
                const auto& Orb=S.OrbPositions[0];
                if(!Orb.Field || Orb.Id!=DiscId || Orb.BeaconOwner!=Id ||
                   !FVector(Orb.BeaconNormal).Equals(FVector::UpVector,.001)) return Stop(TEXT("missing settled beacon"));
                Ground=Orb.Location;
            }
            UE_LOG(LogTemp,Display,TEXT("REMOTE castDisc alt=%d t=%.6f at=%.4f,%.4f,%.4f"),
                int32(Alt),Now,Ground.X,Ground.Y,Ground.Z);
            Key(PC,Button,true);
            UE_LOG(LogTemp,Display,TEXT("REMOTE input %s down"),Alt?TEXT("RMB"):TEXT("LMB"));
            Pressed=true;
        }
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
        const int32 Directions=Chorus?180:48;
        for(int32 I=0;I<Directions;++I){
            const FRotator R(-3.,I*360./Directions,0.);
            const FVector D=R.Vector();
            FHitResult Hit;
            // Foundry builds its solid wall panels on AArenaState with
            // BlockAllDynamic. Never accept arbitrary dynamic props or pawns.
            if(!W.LineTraceSingleByChannel(Hit,Origin,Origin+D*4000.,ECC_Visibility,Q) ||
               Hit.Distance<500.f || (Chorus && Hit.Distance>1060.f) || !Hit.GetComponent() ||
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
        if((Launcher() || Moving || Duet || Pistol) && !Host && Camera.IsValid()){
            if(PC->GetViewTarget()!=Camera.Get()) return Stop(TEXT("lost side camera"));
        }else if(PC->GetViewTarget()!=Me) return;
        if(!Anchor && !Pistol && S->Playlist!="DM" && S->Playlist!="INSTAGIB" && S->Playlist!="INSTAFREEZE")
            return Stop(TEXT("wrong match"));
        if(Moving && (Launcher() || S->Layout!="Foundry" || ArenaCatalog::IsCircuit(S)))
            return Stop(TEXT("wrong moving match"));
        if(Launcher() && !Anchor && (S->Playlist!="DM" || S->Layout!="Foundry" || ArenaCatalog::IsCircuit(S)!=Circuit()))
            return Stop(TEXT("wrong launcher match"));
        auto* Hero=Host?Me:Peer;
        auto* Guest=Host?Peer:Me;
        auto* Gear=Hero->FindComponentByClass<UArenaGear>();
        if(!Gear || !Hero->Eyes || !Hero->Wounds.Life) return;
        if(Anchor || Pistol){
            auto* Soldier=Cast<ARelayRunner>(Me);
            auto* Rival=Cast<ARelayRunner>(Peer);
            if(!Soldier || !Rival || S->Playlist!="CTF" || S->Layout!="Sunlock" || S->BotSlots ||
               Me->Scorecard()->Team==Peer->Scorecard()->Team) return Stop(TEXT("wrong Soldier match"));
            if(S->Elapsed<.3f || Me->Health<=0 || Peer->Health<=0 || !PC->PlayerInput || (!Host && PC->AcknowledgedPawn!=Me)) return;
            const FKey RoleKey=Pistol?(Host?EKeys::Nine:EKeys::Six):EKeys::Four;
            if(!RoleTapped){
                RoleTapped=true;
                Key(*PC,RoleKey,true);
                UE_LOG(LogTemp,Display,TEXT("REMOTE input %s down"),*RoleKey.ToString());
                return;
            }
            if(!RoleUp){
                RoleUp=true;
                Key(*PC,RoleKey,false);
                UE_LOG(LogTemp,Display,TEXT("REMOTE input %s up"),*RoleKey.ToString());
            }
            if(Soldier->RelayRole!=(Pistol?(Host?Relay::Engineer:Relay::Weaver):Relay::Anchor) ||
               Rival->RelayRole!=(Pistol?(Host?Relay::Weaver:Relay::Engineer):Relay::Anchor) ||
               Soldier->RelayWeaponSlot || Rival->RelayWeaponSlot){
                if(Id!=INDEX_NONE) Stop(TEXT("changed Soldier role"));
                return;
            }
            if(Anchor && !Host && Charging && !ShieldUp){
                if(!ShieldTapped && Soldier->SupportReady()){
                    ShieldTapped=true;
                    Key(*PC,EKeys::E,true);
                    UE_LOG(LogTemp,Display,TEXT("REMOTE input E down"));
                }else if(ShieldTapped){
                    ShieldUp=true;
                    Key(*PC,EKeys::E,false);
                    UE_LOG(LogTemp,Display,TEXT("REMOTE input E up"));
                }
            }
        }
        if(Duet){
            if(Launcher() || S->Playlist!="DM" || S->Layout!="Foundry" || !ArenaCatalog::IsCircuit(S))
                return Stop(TEXT("wrong Duet match"));
            if(Host && !Paired) return Pair(*S,*Hero,*Guest,*Gear);
            if(Id==INDEX_NONE && (!Gear->IsDualWielding() || !Gear->HeldDuetLeft())) return;
        }
        if(Id==INDEX_NONE){
            if(Hero->Health<=0 || Guest->Health<=0 || Hero->Frozen || Guest->Frozen) return;
            // The pad mask first becomes live in GearPool's component tick
            // after warmup. Let that tick complete before testing its bit.
            if((Launcher() || Pistol) && Host && ReadyAt==0.){ ReadyAt=W->GetTimeSeconds()+.1; return; }
            if((Launcher() || Pistol) && Host && W->GetTimeSeconds()<ReadyAt) return;
            Id=Hero->Scorecard()->GetPlayerId();
            Life=Hero->Wounds.Life;
            if(!Host && !Seen(TEXT("aim"))){ Id=INDEX_NONE; return; }
            Shooter=Hero; Other=Guest; Health=Guest->Health;
            Goal=Minigun?16:Chorus?12:Duet?4:(Anchor || Pistol || Circuit())?2:S->Playlist=="DM"?3:1;
            Deadline=Hero->LastAccepted;
            ReadyAt=W->GetTimeSeconds()+.55;
            InitialSequence=Gear->ShotSequence();
            UE_LOG(LogTemp,Display,TEXT("REMOTE ready role=%s mode=%s id=%d life=%u guest=%d"),
                Host?TEXT("host"):TEXT("observer"),*S->Playlist,Id,Life,Guest->Scorecard()->GetPlayerId());
            if(Host){
                if(Anchor || Pistol) return StageAnchor(*CastChecked<ARelayRunner>(Hero),*CastChecked<ARelayRunner>(Guest));
                if(!Wall(*W,*Hero,*Guest)) return Stop(TEXT("no safe wall"));
                if(Hammer) return StageHammer(*S,*Hero,*Guest);
                if(Translocator){
                    Home=Hero->GetActorLocation();
                    Aim.Pitch=-38.;
                    PC->SetControlRotation(Aim);
                    Key(*PC,SlotKey(),true);
                    UE_LOG(LogTemp,Display,TEXT("REMOTE input Equals down"));
                    return;
                }
                if(Launcher()) return VisitPad(*S,*Hero,*Gear);
                PC->SetControlRotation(Aim);
                Key(*PC,EKeys::One,true);
                return;
            }
        }
        if(Hero!=Shooter.Get() || Guest!=Other.Get() || Hero->Scorecard()->GetPlayerId()!=Id ||
           Hero->Wounds.Life!=Life || Hero->Health<=0 || ((Hammer || Anchor || Pistol)?Guest->Health<=0:Guest->Health<Health) || Guest->Frozen ||
           Hero->Frozen || S->Winner>=0) return Stop(TEXT("life or target changed"));
        if(!Host) return;
        if(Collecting){
            if(Hammer) return StageHammer(*S,*Hero,*Guest);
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
        if(Pistol) return FirePistol(*PC,*CastChecked<ARelayRunner>(Hero),*CastChecked<ARelayRunner>(Guest));
        if(Anchor) return FireAnchor(*PC,*CastChecked<ARelayRunner>(Hero),*CastChecked<ARelayRunner>(Guest));
        if(Translocator) return FireDisc(*PC,*S,*Hero,*Gear);
        if(Hammer) return FireHammer(*PC,*Hero,*Guest,*Gear);
        if(Duet) return FirePair(*PC,*Hero,*Gear);
        if(Chorus || Minigun) return FireBursts(*PC,*Hero,*Gear);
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

    bool CheckChorus(const UArenaGear& Gear,const UStaticMeshComponent& Body,
                     const UStaticMeshComponent& Action,const FLinearColor& Upper,double HeadPx)
    {
        const int32 Section=Body.GetMaterialIndex(TEXT("IonLower"));
        auto* Bank=Section<0?nullptr:Cast<UMaterialInstanceDynamic>(Body.GetMaterial(Section));
        if(!Bank || Bank==Body.GetMaterial(Body.GetMaterialIndex(TEXT("Ion")))) return false;
        const FLinearColor Lower=Bank->K2_GetVectorParameterValue(TEXT("Signal"));
        const auto& Pose=Action.GetRelativeTransform();
        const FVector Pivot(29.,0.,-2.22),Up=Pose.GetRotation().GetAxisZ();
        const double Angle=LastAngle+FMath::FindDeltaAngleDegrees(LastAngle,FMath::RadiansToDegrees(FMath::Atan2(-Up.Y,Up.Z)));
        const double Gap=FVector::Distance(Pose.TransformPosition(Pivot),Pivot);
        UE_LOG(LogTemp,Display,TEXT("REMOTE chorus f=%d seq=%d beam=%d lower=%.5f,%.5f,%.5f angle=%.5f pivot=%.5f headPx=%.3f"),
            Frame,Accepted,int32(Gear.RemoteChorusBeam()),Lower.R,Lower.G,Lower.B,Angle,Gap,HeadPx);
        if(!Pose.GetRotation().GetAxisX().Equals(FVector::ForwardVector,.001) ||
           !Pose.GetScale3D().Equals(FVector::OneVector,.001) || Gap>.01 || HeadPx<160. ||
           (Frame<30 && Accepted) || Accepted<0 || Accepted>Goal || Angle<LastAngle-.02 ||
           Angle>(Reduced?0.:90.*Accepted)+.02 || (Accepted>4 && !Charging)) return false;
        const bool Idle=FMath::Abs(Upper.G-.42f)<.001f && FMath::Abs(Lower.G-.42f)<.001f &&
            FMath::Abs(Angle-LastAngle)<.001 && Gear.RemoteFlashTime()<=0.;
        LastAngle=Angle;
        Settled=Idle && Accepted==(Charging?Goal:4) && SeenFlights.Num()==4?Settled+1:0;
        return true;
    }

    // Read the six LOD0 lips and the two raised strokes on the front band.
    // A socket alone does not establish where the moving barrels actually are.
    bool CheckMinigun(const UArenaGear& Gear,const UStaticMeshComponent& Action,FVector Tip,double HeadPx)
    {
        const auto* Data=Action.GetStaticMesh()->GetRenderData();
        if(!Data || Data->LODResources.IsEmpty() || HeadPx<160.) return false;
        const auto& VB=Data->LODResources[0].VertexBuffers.PositionVertexBuffer;
        if(!VB.GetVertexData() || !VB.GetNumVertices()) return false;
        FBox2D Lips[6],Marks[2];
        for(auto& Lip:Lips) Lip.Init();
        for(auto& Stroke:Marks) Stroke.Init();
        for(uint32 I=0;I<VB.GetNumVertices();++I){
            const FVector P(VB.VertexPosition(I));
            if(FMath::Abs(P.X-62.)<.005){
                const int32 Sector=FMath::RoundToInt(FMath::Atan2(P.Y,P.Z+1.)*3./UE_DOUBLE_PI);
                Lips[(Sector+6)%6]+=FVector2D(P.Y,P.Z);
            }
            const int32 MarkIndex=P.X<53.9?0:1;
            if(FMath::Abs(P.X-(MarkIndex?54.225:53.593))<.201 && P.Y<0. &&
               P.Z>0. && FVector2D(P.Y,P.Z+1.).Size()>5.79)
                Marks[MarkIndex]+=FVector2D(P.Y,P.Z);
        }
        FVector Center=FVector::ZeroVector;
        for(int32 I=0;I<6;++I){
            const double Theta=I*UE_DOUBLE_PI/3.;
            const auto& Lip=Lips[I];
            if(!Lip.bIsValid || Lip.GetSize().GetMin()<2.8 ||
               !Lip.GetCenter().Equals(FVector2D(3.587*FMath::Sin(Theta),3.587*FMath::Cos(Theta)-1.),.02)) return false;
            Center+=FVector(62.,Lip.GetCenter().X,Lip.GetCenter().Y);
        }
        if(!Marks[0].bIsValid || !Marks[1].bIsValid || Marks[0].GetSize().GetMin()<1.3 ||
           !Marks[0].GetCenter().Equals(Marks[1].GetCenter(),.03)) return false;
        const auto& Pose=Action.GetRelativeTransform();
        const FVector Pivot(0,0,-1);
        const FVector2D Mid=Marks[0].GetCenter();
        const FVector Stripe(53.593,Mid.X,Mid.Y);
        const FVector A=Stripe-Pivot,B=Pose.TransformPosition(Stripe)-Pivot;
        const double Rotation=FMath::RadiansToDegrees(FMath::Atan2(A.Y*B.Z-A.Z*B.Y,A.Y*B.Y+A.Z*B.Z));
        const double Angle=LastAngle+FMath::FindDeltaAngleDegrees(LastAngle,Rotation);
        const double Gap=FVector::Distance(Action.GetComponentTransform().TransformPosition(Center/6.),Tip);
        const auto& Drum=Gear.RemoteDrum();
        UE_LOG(LogTemp,Display,TEXT("REMOTE minigun f=%d seq=%d marker=%.6f speed=%.6f target=%.6f hold=%.6f rimsCm=%.5f headPx=%.3f"),
            Frame,Accepted,Angle,Drum.Speed,Drum.Target,Drum.Hold,Gap,HeadPx);
        if(!Pose.GetRotation().GetAxisX().Equals(FVector::ForwardVector,.001) ||
           !Pose.TransformPosition(Pivot).Equals(Pivot,.001) || !Pose.GetScale3D().Equals(FVector::OneVector,.001) ||
           Gap>.01 || FMath::Abs(FMath::FindDeltaAngleDegrees(Angle,Drum.Angle))>.01 ||
           Angle<LastAngle-.001 || Accepted<0 || Accepted>(Reduced?0:Charging?Goal:6) || (Frame<30 && Accepted)) return false;
        LastAngle=Angle;
        const bool Rest=Drum.Speed==0. && Drum.Hold==0. && Gear.RemoteFlashTime()<=0.f;
        const bool BurstEnded=Reduced?Seen(Charging?TEXT("overdrive"):TEXT("primary")):Accepted==(Charging?Goal:6);
        Settled=Rest && BurstEnded?Settled+1:0;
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
            if(Minigun){
                const FVector Local=(Look-Eye).Rotation().UnrotateVector(At-Eye);
                const double Scale=640./FMath::Tan(FMath::DegreesToRadians(24.))/FMath::Max(1.,Local.X);
                const FCollisionQueryParams Q(SCENE_QUERY_STAT(RemoteGlint),false,Shooter.Get());
                const bool Clear=Local.X>10. && !State.GetWorld()->LineTraceTestByChannel(Eye,At,ECC_Visibility,Q);
                UE_LOG(LogTemp,Display,TEXT("REMOTE glintView engine=%llu x=%.3f y=%.3f depth=%.3f clear=%d"),
                    uint64(GFrameCounter),640.+Local.Y*Scale,360.-Local.Z*Scale,Local.X,int32(Clear));
            }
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
           S->Winner>=0 || Guest->Frozen || ((Hammer || Anchor || Pistol)?Guest->Health<=0:Guest->Health<Health) || Pawn->Frozen || Pawn->Health<=0)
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
        const bool Vacant=Translocator && S->HasDeployedBeacon(Id);
        if(!Lens || Lens->GetViewOwner() || Hero.IsHidden() ||
            !Visible(Rig) || !Rig->GetSkeletalMeshAsset() || Rig->GetBoneIndex(TEXT("head"))==INDEX_NONE ||
            !Visible(Mount) || Mount->GetAttachParent()!=Rig || Gear.ConfirmedSlot()!=Slot() ||
            (!Vacant && !ArenaMechanismProof::Complete(Mount))) return Stop(TEXT("missing shooter assembly"));
        const auto Socket=Mount->GetAttachSocketName();
        if(Socket!=TEXT("hand_r") && Socket!=TEXT("lowerarm_r")) return Stop(TEXT("missing shooter grip"));
        const UStaticMeshComponent *Stock=nullptr,*Action=nullptr;
        for(const USceneComponent* Child:Mount->GetAttachChildren()){
            const auto* Mesh=Cast<UStaticMeshComponent>(Child);
            if(!Mesh) continue;
            if(Translocator && ((Stock && Mesh->ComponentHasTag(TEXT("ArenaCollector"))) ||
                (Action && Mesh->ComponentHasTag(TEXT("ArenaMechanism"))))) return Stop(TEXT("duplicate cradle part"));
            if(Mesh->ComponentHasTag(TEXT("ArenaCollector"))) Stock=Mesh;
            if(Mesh->ComponentHasTag(TEXT("ArenaMechanism"))) Action=Mesh;
        }
        if(Translocator && (!IsValid(Action) || !Action->IsRegistered() || !Action->GetStaticMesh() ||
           Action->GetStaticMesh()->GetOutermost()->GetName()!=TEXT("/Game/Pickups/Armory/Actions/SM_Translocator158_Action") ||
           Action->IsVisible()==Vacant || Action->bHiddenInGame || Action->bOnlyOwnerSee || !Action->bOwnerNoSee ||
           Action->IsCollisionEnabled() || Action->GetGenerateOverlapEvents() || Action->CanEverAffectNavigation() ||
           Action->FirstPersonPrimitiveType==EFirstPersonPrimitiveType::FirstPerson))
            return Stop(TEXT("incorrect mounted disc or vacancy"));
        if(!Visible(Stock) || !Stock->GetStaticMesh() || (!Vacant && !Visible(Action)) || !Stock->DoesSocketExist(TEXT("Muzzle")) ||
           Stock->GetStaticMesh()->GetOutermost()->GetName()!=Item.Collector)
            return Stop(TEXT("incorrect shooter stock or action"));
        const int32 Ion=Stock->GetMaterialIndex(TEXT("Ion"));
        auto* Meter=Ion==INDEX_NONE?nullptr:Cast<UMaterialInstanceDynamic>(Stock->GetMaterial(Ion));
        if(!Meter) return Stop(TEXT("missing shooter signal"));
        const FLinearColor Signal=Meter->K2_GetVectorParameterValue(TEXT("Signal"));
        const FVector Stroke=Action->GetRelativeLocation();
        const FVector Head=Rig->GetBoneLocation(TEXT("head"));
        const FVector Grip=Rig->GetBoneLocation(Socket);
        FVector Tip=Item.Form==ArenaCatalog::EForm::Sleeve?
            Action->GetComponentTransform().TransformPosition(Moving?
                Stock->GetSocketTransform(TEXT("Muzzle"),RTS_Component).GetLocation():ArenaView::Muzzle(Item.Form)):
            Stock->GetSocketLocation(TEXT("Muzzle"));
        if(Translocator) Tip=Action->GetComponentTransform().TransformPosition(FVector(20.,0.,.5));
        const auto* Left=Duet?Gear.HeldDuetLeft():nullptr;
        const UStaticMeshComponent *Twin=nullptr,*Slide=nullptr;
        FVector LeftTip=FVector::ZeroVector,LeftHand=FVector::ZeroVector;
        if(Duet){
            if(Item.Form!=ArenaCatalog::EForm::Duet || !Gear.IsDualWielding() || !Visible(Left) ||
               Left->GetAttachParent()!=Rig || Left->GetAttachSocketName()!=TEXT("hand_l") ||
               Socket!=TEXT("hand_r") || !ArenaMechanismProof::Complete(Left) ||
               Rig->bHiddenInGame || Rig->IsBoneHidden(Rig->GetBoneIndex(TEXT("head"))))
                return Stop(TEXT("missing remote Duet hands"));
            for(const USceneComponent* Child:Left->GetAttachChildren()){
                const auto* Mesh=Cast<UStaticMeshComponent>(Child);
                if(!Mesh) continue;
                if(Mesh->ComponentHasTag(TEXT("ArenaCollector"))) Twin=Mesh;
                if(Mesh->ComponentHasTag(TEXT("ArenaMechanism"))) Slide=Mesh;
            }
            if(!Visible(Twin) || !Visible(Slide) || Twin->GetStaticMesh()!=Stock->GetStaticMesh() ||
               Slide->GetStaticMesh()!=Action->GetStaticMesh() || !Twin->DoesSocketExist(TEXT("Muzzle")) ||
               Stock->bHiddenInGame || Twin->bHiddenInGame || Mount->bHiddenInGame || Left->bHiddenInGame)
                return Stop(TEXT("missing paired Duet geometry"));
            LeftTip=Twin->GetSocketLocation(TEXT("Muzzle"));
            LeftHand=Rig->GetBoneLocation(TEXT("hand_l"));
        }
        const FVector Center=Stock->Bounds.Origin;
        if(Chorus && (Item.Form!=ArenaCatalog::EForm::Chorus || Rig->IsBoneHidden(Rig->GetBoneIndex(TEXT("head"))) ||
           Rig->bHiddenInGame || Stock->bHiddenInGame || Action->bHiddenInGame || Mount->bHiddenInGame ||
           !Mount->GetComponentTransform().TransformPosition(FVector(46.5,0,-2.22)).Equals(Tip,.01)))
            return Stop(TEXT("invalid Chorus bore"));
        if(Minigun && (Item.Form!=ArenaCatalog::EForm::Minigun || Rig->IsBoneHidden(Rig->GetBoneIndex(TEXT("head"))) ||
           Rig->bHiddenInGame || Stock->bHiddenInGame || Action->bHiddenInGame || Mount->bHiddenInGame ||
           !Mount->GetComponentTransform().TransformPosition(FVector(62.,0.,-1.)).Equals(Tip,.01)))
            return Stop(TEXT("invalid Minigun bore"));
        if(Hammer){
            if(Item.Form!=ArenaCatalog::EForm::ImpactHammer || Socket!=TEXT("hand_r") || Rig->bHiddenInGame ||
               Rig->IsBoneHidden(Rig->GetBoneIndex(TEXT("head"))) || Rig->GetBoneIndex(TEXT("hand_l"))==INDEX_NONE ||
               Mount->bHiddenInGame || Stock->bHiddenInGame || Action->bHiddenInGame || Gear.RemoteFlashTime()!=0.f ||
               Gear.RemoteFlashSection()!=INDEX_NONE || !S->OrbPositions.IsEmpty() || !S->RemoteOrbs.IsEmpty())
                return Stop(TEXT("Hammer visibility, flash or flight"));
            const auto& Fixed=Stock->GetComponentTransform();
            const auto& Piston=Action->GetComponentTransform();
            const auto* Data=Action->GetStaticMesh()->GetRenderData();
            if(!Data || Data->LODResources.IsEmpty()) return Stop(TEXT("missing Hammer head"));
            const auto& VB=Data->LODResources[0].VertexBuffers.PositionVertexBuffer;
            if(!VB.GetVertexData() || !VB.GetNumVertices()) return Stop(TEXT("missing Hammer vertices"));
            FBox Face(ForceInit);
            for(uint32 I=0;I<VB.GetNumVertices();++I){
                const FVector V(VB.VertexPosition(I));
                if(V.X>=41.989) Face+=V;
            }
            if(!Face.IsValid || !Face.GetCenter().Equals(FVector(42.,0.,0.),.015) || Face.Max.X>42.015 ||
               !Fixed.TransformPosition(FVector(42.,0.,0.)).Equals(Tip,.01) ||
               !Fixed.GetRotation().Equals(Piston.GetRotation(),.001) || !Fixed.GetScale3D().Equals(Piston.GetScale3D(),.001) ||
               !Stroke.Equals(FVector(Stroke.X,0.,0.),.001) || Stroke.X>.001 || Stroke.X< -7.801)
                return Stop(TEXT("invalid Hammer striking face"));
            // Project the moving solid face, not the resting socket.
            Tip=Piston.TransformPosition(Face.GetCenter());
            const FVector Local=Fixed.InverseTransformPosition(Tip);
            const FVector Palm=Rig->GetSocketTransform(Socket).TransformPosition(ArenaGripPose::HandPalmLocalOffset());
            const FVector Support=Rig->GetSocketTransform(TEXT("hand_l")).TransformPosition(ArenaGripPose::SupportPalmLocalOffset());
            const double Rear=FVector::Distance(Palm,Fixed.TransformPosition(FVector(2.,0.,-9.)));
            const double Front=FVector::Distance(Support,Fixed.TransformPosition(FVector(18.,0.,-6.5)));
            if(Rear>.05 || Front>.1 || !Local.Equals(FVector(42.+Stroke.X,0.,0.),.02))
                return Stop(TEXT("invalid Hammer grip or stroke"));
            if(Preroll>=30){
                const FVector Root=Rig->GetComponentLocation();
                if(!Frame){ Home=Root; TargetLife=Guest->Wounds.Life; }
                if(!Root.Equals(Home,1.) || Guest->Wounds.Life!=TargetLife)
                    return Stop(TEXT("Hammer shooter moved or target respawned"));
                UE_LOG(LogTemp,Display,TEXT("REMOTE hammer f=%d engine=%llu rear=%.5f support=%.5f face=%.5f guest=%d life=%u hp=%d move=%.4f flash=%d orbs=%d"),
                    Frame,uint64(GFrameCounter),Rear,Front,Local.X,Guest->Scorecard()->GetPlayerId(),TargetLife,
                    Guest->Health,FVector::Dist(Root,Home),Gear.RemoteFlashSection(),S->OrbPositions.Num());
            }
        }
        if(Anchor && Preroll>=30){
            const auto* Soldier=Cast<ARelayRunner>(Pawn);
            const auto* Target=Cast<ARelayRunner>(Guest);
            const auto& Fixed=Stock->GetComponentTransform();
            const FVector Root=Rig->GetComponentLocation();
            if(!Frame){ Home=Root; TargetLife=Guest->Wounds.Life; }
            const FVector Palm=Rig->GetSocketTransform(Socket).TransformPosition(ArenaGripPose::HandPalmLocalOffset());
            const FVector Support=Rig->GetSocketTransform(TEXT("hand_l")).TransformPosition(ArenaGripPose::SupportPalmLocalOffset());
            const double Rear=FVector::Dist(Palm,Fixed.TransformPosition(FVector(4.,0.,-9.5)));
            const double Front=FVector::Dist(Support,Fixed.TransformPosition(FVector(20.,0.,-8.)));
            const FVector Bore=Fixed.InverseTransformPosition(Tip);
            if(!Soldier || !Target || Item.Form!=ArenaCatalog::EForm::Anchor || Socket!=TEXT("hand_r") ||
               Rig->bHiddenInGame || Rig->IsBoneHidden(Rig->GetBoneIndex(TEXT("head"))) ||
               Mount->bHiddenInGame || Stock->bHiddenInGame || Action->bHiddenInGame ||
               !Fixed.GetScale3D().Equals(FVector(ArenaGripPose::HeldScale),.001) ||
               !Action->GetRelativeRotation().IsNearlyZero(.01) || !Action->GetRelativeScale3D().Equals(FVector(1.),.001) ||
               Guest->Wounds.Life!=TargetLife || S->OrbPositions.Num()>1)
                return Stop(TEXT("Soldier visibility or life"));
            UE_LOG(LogTemp,Display,TEXT("REMOTE soldier f=%d engine=%llu role=%d rear=%.5f support=%.5f bore=%.4f,%.4f,%.4f move=%.4f head=%.4f,%.4f,%.4f host=%d guest=%d life=%u hp=%d armor=%d barrier=%d rockets=%d"),
                Frame,uint64(GFrameCounter),int32(Soldier->RelayRole),Rear,Front,Bore.X,Bore.Y,Bore.Z,FVector::Dist(Home,Root),
                Head.X,Head.Y,Head.Z,int32(Soldier->Barrier),Guest->Scorecard()->GetPlayerId(),TargetLife,
                Guest->Health,Target->RelayArmor,int32(Target->Barrier),S->OrbPositions.Num());
            if(Rear>.05 || Front>.10 || !Bore.Equals(FVector(32.63,0.,.11),.02) || !Root.Equals(Home,1.))
                return Stop(TEXT("Soldier grip, bore or motion"));
            if(!PrimeSeen && Soldier->Barrier==40){
                PrimeSeen=true;
                if(!Mark(TEXT("hostShield"))) return Stop(TEXT("support signal"));
            }
            if(!FullSeen && Target->Barrier==40){
                FullSeen=true;
                if(!Mark(TEXT("enemyShield"))) return Stop(TEXT("counter signal"));
            }
        }
        // Vortex has a rocket jet but no separate translucent flash card.
        if(Vortex && Gear.RemoteFlashSection()!=INDEX_NONE) return Stop(TEXT("unexpected Vortex flash"));
        if(Moving && Item.Form!=ArenaCatalog::EForm::Pulse && Gear.RemoteFlashSection()!=INDEX_NONE)
            return Stop(TEXT("unexpected rail flash"));
        if(Item.Form==ArenaCatalog::EForm::Pulse || ((Circuit() || Anchor || Pistol) && !Hammer && !Translocator && Preroll>=30)){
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
            if(!FMath::IsFinite(Span) || Span<(Translocator?45.:Duet?100.:Pistol?140.:170.)) return false;
            if(Duet){
                if((Pixel(LeftTip)-Pixel(LeftHand)).Size()<100. || (Pixel(Tip)-Pixel(LeftTip)).Size()<90. ||
                   (Pixel(Head)-Pixel(Tip)).Size()<140. || (Pixel(Head)-Pixel(LeftTip)).Size()<140.) return false;
                for(const FVector& P:{LeftHand,LeftTip,Twin->Bounds.Origin,Slide->Bounds.Origin}){
                    const FVector2D UV=Pixel(P);
                    if(UV.X<48 || UV.X>Width-48 || UV.Y<64 || UV.Y>Height-64 ||
                       World.LineTraceTestByChannel(Eye,P,ECC_Visibility,Query)) return false;
                }
            }
            for(const FVector& P:{Head,Grip,Tip,Center,Action->Bounds.Origin}){
                const FVector2D UV=Pixel(P);
                if(UV.X<48 || UV.X>Width-48 || UV.Y<64 || UV.Y>Height-64 ||
                   World.LineTraceTestByChannel(Eye,P,ECC_Visibility,Query)) return false;
            }
            return true;
        };
        if(!Frame && !Preroll){
            // Leave space beyond the socket for the first travelling samples.
            Look=(Launcher() || Pistol)?FMath::Lerp(Head,Tip,.80):FMath::Lerp(Head,Center,.6)-FVector::UpVector*4.;
            const FVector Forward=Hero.GetActorForwardVector().GetSafeNormal2D();
            auto Select=[&](){
                if(Translocator){
                    // One continuous wide side shot. Reserve the far half for
                    // the floor contact and the player's actual destination.
                    Look=Hero.GetActorLocation()+Forward*138.;
                    for(double Angle:{90.,-90.,85.,-85.,95.,-95.})
                        for(double Range:{540.,570.,605.}){
                            Eye=Look+Forward.RotateAngleAxis(Angle,FVector::UpVector)*Range+FVector::UpVector*155.;
                            if(Clear()) return true;
                        }
                    return false;
                }
                if(Duet){
                    Look=FMath::Lerp(Head,(LeftTip+Tip)*.5,.55);
                    // Elevated three-quarter angle keeps the two hands apart.
                    for(double Angle:{-52.,52.,-43.,43.,-61.,61.})
                        for(double Range:{265.,305.,235.,340.}){
                            Eye=Look+Forward.RotateAngleAxis(Angle,FVector::UpVector)*Range+FVector::UpVector*83.;
                            if(Clear()) return true;
                        }
                    return false;
                }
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
                if(Hammer){
                    const FVector Strike=Guest->GetActorLocation()-Forward*34.;
                    Look=FMath::Lerp(Head,Strike,.52);
                    for(double Angle:{90.,-90.,84.,-84.,96.,-96.})
                        for(double Range:{260.,245.,230.,280.,300.,320.,350.}){
                            Eye=Look+Forward.RotateAngleAxis(Angle,FVector::UpVector)*Range+FVector::UpVector*12.;
                            if(!Clear() || Span<220.) continue;
                            const FVector2D UV=Pixel(Strike);
                            if(UV.X<80 || UV.X>Width-80 || UV.Y<86 || UV.Y>Height-86) continue;
                            FCollisionQueryParams Q(SCENE_QUERY_STAT(RemoteHammerView),false,&Hero);
                            Q.AddIgnoredActor(Guest);
                            if(!World.LineTraceTestByChannel(Eye,Strike,ECC_Visibility,Q)) return true;
                        }
                    return false;
                }
                if(Minigun){
                    // The first glint has often travelled several metres by
                    // readback. Frame both the barrel and the distant cone.
                    const FVector Side=Forward.RotateAngleAxis(90.,FVector::UpVector);
                    const FVector Downrange=Forward-FVector::UpVector*FMath::Tan(FMath::DegreesToRadians(3.));
                    for(double Offset:{.76,.68,.60,-.76,-.68})
                        for(double Back:{165.,180.,200.,150.,135.,120.}){
                            Eye=Head+(-Forward+Side*Offset+FVector::UpVector*.25)*Back;
                            Look=Eye+((Head-Eye).GetSafeNormal()+Downrange.GetSafeNormal()).GetSafeNormal()*250.
                                -FVector::UpVector*16.;
                            if(!Clear() || Span<185.) continue;
                            const FVector2D Far=Pixel(Head+Downrange*1500.);
                            if(Far.X<86 || Far.X>Width-86 || Far.Y<80 || Far.Y>Height-80) continue;
                            UE_LOG(LogTemp,Display,TEXT("REMOTE oblique back=%.1f offset=%.2f span=%.3f"),Back,Offset,Span);
                            return true;
                        }
                    UE_LOG(LogTemp,Display,TEXT("REMOTE side fallback"));
                    Look=(Head+Tip)*.5+Forward*38.;
                    for(double Angle:{-86.,86.,-78.,78.})
                        for(double Range:{255.,280.,310.}){
                            Eye=Look+Forward.RotateAngleAxis(Angle,FVector::UpVector)*Range+FVector::UpVector*12.;
                            if(Clear()) return true;
                        }
                    return false;
                }
                if(Pistol){
                    for(double Angle:{86.,-86.,90.,-90.})
                        for(double Range:{245.,270.,220.}){
                            Eye=Look+Forward.RotateAngleAxis(Angle,FVector::UpVector)*Range+FVector::UpVector*12.;
                            if(Clear() && (Pixel(Tip)-Pixel(Head)).Size()>=150.) return true;
                        }
                    return false;
                }
                if(Anchor){
                    // Allow a delayed second replication sample to travel
                    // beyond the muzzle without losing the head or grip.
                    Look=Tip+Forward*30.;
                    for(double Angle:{86.,-86.,90.,-90.})
                        for(double Range:{280.,300.,320.}){
                            Eye=Look+Forward.RotateAngleAxis(Angle,FVector::UpVector)*Range+FVector::UpVector*12.;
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
            if(Launcher() || Moving || Duet || Pistol) W->GetFirstPlayerController()->SetViewTarget(Cam);
        }
        const auto& PP=Lens->PostProcessSettings;
        if(!Clear() || (PP.bOverride_AutoExposureMethod && PP.AutoExposureMethod==EAutoExposureMethod::AEM_Manual))
            return Stop(TEXT("framing or exposure"));
        ArenaReelTextures::StreamingView(W,Eye,Width,Lens->FOVAngle);
        if(Launcher() || Duet || Pistol){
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
        if(Duet){
            const auto* Viewer=W->GetFirstPlayerController();
            if(!Viewer || Viewer->GetViewTarget()!=Cam || !Lens->GetComponentLocation().Equals(Eye,.01) ||
               !Lens->GetForwardVector().Equals((Look-Eye).GetSafeNormal(),.001)) return Stop(TEXT("lost Duet observer"));
            // Sample each visible assembly independently of the action's
            // selected hand, including the rendered triangles of its flash.
            auto Gun=[&](const UProceduralMeshComponent* Root,const UStaticMeshComponent* Body,
                         const UStaticMeshComponent* Crown,FVector Lip,bool Offhand){
                const int32 Section=Root->GetNumSections()-1;
                if(Section<0 || (!Offhand && Section!=Gear.RemoteFlashSection())) return false;
                const auto* Card=const_cast<UProceduralMeshComponent*>(Root)->GetProcMeshSection(Section);
                if(!Card || Card->ProcVertexBuffer.Num()!=12 || !Root->GetMaterial(Section)) return false;
                const FTransform& Space=Root->GetComponentTransform();
                if(!Space.TransformPosition(FVector(23.5,0.,1.61)).Equals(Lip,.01)) return false;
                const FVector Palm=Rig->GetSocketTransform(Root->GetAttachSocketName()).TransformPosition(
                    Offhand?ArenaGripPose::SupportPalmLocalOffset():ArenaGripPose::HandPalmLocalOffset());
                const double Seat=FVector::Distance(Palm,Body->GetComponentTransform().TransformPosition(FVector(0,0,-6.5)));
                double Near=1.e6,Far=-1.e6;
                FVector Sum=FVector::ZeroVector;
                for(const auto& Vertex:Card->ProcVertexBuffer){
                    const FVector Delta=Vertex.Position-FVector(23.5,0,1.61);
                    Near=FMath::Min(Near,Delta.X);
                    Far=FMath::Max(Far,Delta.X);
                    Sum+=FVector(0,Delta.Y,Delta.Z);
                }
                // GunFlashScale=.95 and the two cards extend -.70 / +5.60
                // from a .22 cm inset in local, unscaled mount coordinates.
                if(FMath::Abs(Near+.445)>.01 || FMath::Abs(Far-5.54)>.01 || Sum.Size()/12.>.01 || Seat>.05)
                    return false;
                const FVector Move=Crown->GetRelativeLocation();
                if(!Move.Equals(FVector(Move.X,0.,0.),.001) || Move.X>0.001 || Move.X< -3.001) return false;
                const int32 Atlas=FMath::Min(ArenaReelTextures::Resident(*Body,TEXT("Duet158")),
                    ArenaReelTextures::Resident(*Crown,TEXT("Duet158")));
                UE_LOG(LogTemp,Display,TEXT("REMOTE duet f=%d engine=%llu hand=%s tip=%.5f,%.5f,%.5f depth=%.3f headPx=%.3f separationPx=%.3f seat=%.4f atlas=%d flash=%d slide=%.5f lastLeft=%d"),
                    Frame,uint64(GFrameCounter),*Root->GetAttachSocketName().ToString(),Lip.X,Lip.Y,Lip.Z,
                    FVector::DotProduct(Lip-Eye,(Look-Eye).GetSafeNormal()),(Pixel(Lip)-Pixel(Head)).Size(),
                    (Pixel(Tip)-Pixel(LeftTip)).Size(),Seat,Atlas,int32(Card->bSectionVisible),-Move.X,int32(Gear.LastDuetLeft()));
                return Atlas>=1024;
            };
            if(!Gun(Mount,Stock,Action,Tip,false) || !Gun(Left,Twin,Slide,LeftTip,true))
                return Stop(TEXT("Duet pose, atlas or flash geometry"));
            RecordGlint(*S);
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
        if(Pistol){
            const FVector Palm=Rig->GetSocketTransform(Socket).TransformPosition(ArenaGripPose::HandPalmLocalOffset());
            if(Socket!=TEXT("hand_r") || Item.Form!=ArenaCatalog::EForm::RailPistol || Rig->bHiddenInGame ||
               Rig->IsBoneHidden(Rig->GetBoneIndex(TEXT("head"))) || Stock->bHiddenInGame || Mount->bHiddenInGame ||
               Action->bHiddenInGame || W->GetFirstPlayerController()->GetViewTarget()!=Cam ||
               !PistolFrame(*S,*CastChecked<ARelayRunner>(Guest),*Stock,Tip,Head,Palm,Pixel,Query))
                return Stop(TEXT("pistol grip, pose or flight"));
        }
        if(Launcher()){
            auto* Viewer=W->GetFirstPlayerController();
            if(!Viewer || Viewer->GetViewTarget()!=Cam) return Stop(TEXT("missing launch observer"));
            FVector ViewEye;
            FRotator Facing;
            Viewer->GetPlayerViewPoint(ViewEye,Facing);
            if(!ViewEye.Equals(Eye,.1) || !Facing.Vector().Equals((Look-Eye).GetSafeNormal(),.001) ||
               S->RemoteOrbs.Num()!=S->OrbPositions.Num()) return Stop(TEXT("launch observer mismatch"));
            if(Translocator){
                // The action's exported origin is at the grip. Use its axle
                // in BOTH instances, not the lip socket or the sphere proxy.
                const FVector Axle(20.,0.,.5);
                const auto& Fixed=Stock->GetComponentTransform();
                const FVector Dock=Action->GetComponentTransform().TransformPosition(Axle);
                const FVector Palm=Rig->GetSocketTransform(Socket).TransformPosition(ArenaGripPose::HandPalmLocalOffset());
                const double Seat=FVector::Distance(Palm,Fixed.TransformPosition(FVector(0.,0.,-6.5)));
                const int32 Cyan=Action->GetMaterialIndex(TEXT("Ion"));
                const bool Free=S->HasDeployedBeacon(Id);
                const FVector Root=Hero.GetActorLocation();
                if(!Frame) Home=Root;
                if(Item.Form!=ArenaCatalog::EForm::Translocator || Socket!=TEXT("hand_r") || Rig->bHiddenInGame ||
                   Rig->IsBoneHidden(Rig->GetBoneIndex(TEXT("head"))) || Mount->bHiddenInGame || Stock->bHiddenInGame ||
                   !Dock.Equals(Fixed.TransformPosition(Axle),.02) || !Action->GetComponentScale().Equals(Stock->GetComponentScale(),.001) ||
                   !Action->GetUpVector().Equals(Stock->GetUpVector(),.001) || Seat>.05 || Cyan==INDEX_NONE ||
                   !Action->GetMaterial(Cyan) || Action->GetMaterial(Cyan)==Meter || Gear.RemoteFlashSection()!=INDEX_NONE ||
                   Gear.RemoteFlashTime()!=0.f || S->OrbPositions.Num()!=int32(Free) ||
                   !Lens->GetComponentLocation().Equals(Eye,.01) || !Lens->GetForwardVector().Equals(Facing.Vector(),.001))
                    return Stop(TEXT("invalid beacon grip, signal or flash"));
                const UStaticMeshComponent* Disc=nullptr;
                for(const auto* Part:TInlineComponentArray<UStaticMeshComponent*>(S)){
                    if(!Part->IsRegistered() || (Part->GetStaticMesh()!=Action->GetStaticMesh() &&
                       !Part->ComponentHasTag(TEXT("ArenaBeaconDisc")))) continue;
                    if(Disc || !Free || !Part->IsVisible() || Part->bHiddenInGame || Part->bOnlyOwnerSee || Part->bOwnerNoSee ||
                       Part->GetStaticMesh()!=Action->GetStaticMesh() || !Part->ComponentHasTag(TEXT("ArenaBeaconDisc")) ||
                       Part->IsCollisionEnabled() || Part->GetNumMaterials()!=Action->GetNumMaterials())
                        return Stop(TEXT("duplicate, hidden or incorrect disc"));
                    for(int32 I=0;I<Part->GetNumMaterials();++I)
                        if(!Part->GetMaterial(I) || Part->GetMaterial(I)!=Action->GetMaterial(I))
                            return Stop(TEXT("deployed disc material changed"));
                    Disc=Part;
                }
                if(bool(Disc)!=Free) return Stop(TEXT("missing beacon mesh"));
                const FVector HeldUp=Action->GetUpVector(),HeldAxis=Action->GetForwardVector();
                UE_LOG(LogTemp,Display,TEXT("REMOTE cradle f=%d engine=%llu root=%.4f,%.4f,%.4f seat=%.5f docked=%d free=%d held=%u scale=%.5f head=%.4f,%.4f,%.4f flash=%d yaw=%.5f up=%.7f,%.7f,%.7f axis=%.7f,%.7f,%.7f"),
                    Frame,uint64(GFrameCounter),Root.X,Root.Y,Root.Z,Seat,int32(Action->IsVisible()),int32(Free),
                    Action->GetUniqueID(),Action->GetComponentScale().X,Head.X,Head.Y,Head.Z,Gear.RemoteFlashSection(),Action->GetComponentRotation().Yaw,
                    HeldUp.X,HeldUp.Y,HeldUp.Z,HeldAxis.X,HeldAxis.Y,HeldAxis.Z);
                if(Disc){
                    const auto& Orb=S->OrbPositions[0];
                    const auto* Core=S->RemoteOrbs[0].Get();
                    const auto* Pivot=Disc->GetAttachParent();
                    const bool Field=Orb.Field,First=!DiscId;
                    if(!Orb.Id || Orb.Kind!=Slot() || Orb.BeaconOwner!=Id || Orb.StyleFlags ||
                       Orb.LaunchPlayer!=(Field?INDEX_NONE:Id) || (First?Field:Orb.Id!=DiscId) ||
                       !IsValid(Core) || !Core->IsRegistered() || Core->GetOwner()!=S || !IsValid(Pivot) ||
                       !Pivot->IsRegistered() || !Pivot->IsVisible() || !Pivot->ComponentHasTag(TEXT("ArenaBeaconPivot")) ||
                       Pivot->GetAttachParent()!=Core || Pivot->GetNumChildrenComponents()!=1)
                        return Stop(TEXT("wrong beacon proxy or identity"));
                    const FVector At=Disc->GetComponentTransform().TransformPosition(Axle);
                    const FVector Sim=Orb.Location,Up=Disc->GetUpVector();
                    const double Size=Disc->GetComponentScale().X;
                    const FVector2D UV=Pixel(At);
                    const double Depth=(At-Eye)|Facing.Vector();
                    const double WidthPx=12.*Size*Focal/FMath::Max(1.,Depth);
                    const int32 Atlas=ArenaReelTextures::Resident(*Disc,TEXT("Translocator158"));
                    const double Gap=FVector::Dist(At,Dock),GapPx=(UV-Pixel(Dock)).Size();
                    double HeightCm=0.;
                    if(Field){
                        FHitResult Floor;
                        if(!FVector(Orb.BeaconNormal).Equals(FVector::UpVector,.001) || !FVector(Orb.Velocity).IsNearlyZero() ||
                           !World.LineTraceSingleByChannel(Floor,At+Up*5.,At-Up*6.,ECC_Visibility,Query) ||
                           !FVector(Floor.ImpactNormal).Equals(Up,.001) || !At.Equals(Sim-Up*.5,.02))
                            return Stop(TEXT("invalid beacon surface"));
                        HeightCm=At.Z-Floor.ImpactPoint.Z;
                        Ground=Sim;
                    }
                    const FVector Arrow=Disc->GetForwardVector();
                    UE_LOG(LogTemp,Display,TEXT("REMOTE disc f=%d engine=%llu id=%u owner=%d launch=%d object=%u core=%u field=%d at=%.5f,%.5f,%.5f sim=%.5f,%.5f,%.5f scale=%.5f widthPx=%.4f gap=%.5f gapPx=%.4f prev=%.5f height=%.5f atlas=%d yaw=%.5f up=%.7f,%.7f,%.7f axis=%.7f,%.7f,%.7f"),
                        Frame,uint64(GFrameCounter),uint32(Orb.Id),Orb.BeaconOwner,Orb.LaunchPlayer,Disc->GetUniqueID(),Core->GetUniqueID(),
                        int32(Field),At.X,At.Y,At.Z,Sim.X,Sim.Y,Sim.Z,Size,WidthPx,Gap,GapPx,FVector::Dist(At,PreviousTip),HeightCm,Atlas,Disc->GetComponentRotation().Yaw,
                        Up.X,Up.Y,Up.Z,Arrow.X,Arrow.Y,Arrow.Z);
                    if(!Disc->GetComponentScale().Equals(FVector(Size),.001) || !Up.Equals(Core->GetUpVector(),.001) ||
                       (Field && !Up.Equals(FVector::UpVector,.001)) ||
                       !At.Equals(Core->GetComponentLocation()-Up*(Field?.5:0.),.02) || Depth<=0. ||
                       !Atlas || Atlas!=ArenaReelTextures::Resident(*Action,TEXT("Translocator158")) ||
                       UV.X<32. || UV.X>Width-32 || UV.Y<32. || UV.Y>Height-32 || WidthPx<24. ||
                       World.LineTraceTestByChannel(Eye,At,ECC_Visibility,Query) ||
                       (Field && (FMath::Abs(HeightCm-1.5)>.07 || FMath::Abs(Size-1.)>.001)))
                        return Stop(TEXT("beacon visibility, atlas or floor gap"));
                    if(First && (Frame<30 || !Up.Equals(HeldUp,.001) || !Arrow.Equals(HeldAxis,.001) ||
                       FMath::Abs(FRotator::NormalizeAxis(
                       Disc->GetComponentRotation().Yaw-Action->GetComponentRotation().Yaw))>.05 || Gap>4. || GapPx>4. || (UV-Pixel(Head)).Size()<100. ||
                       FMath::Abs(Size-Action->GetComponentScale().X)>.001 || FVector::Dist(At,PreviousTip)>4.))
                        return Stop(TEXT("beacon did not leave posed cradle"));
                    DiscId=Orb.Id;
                    if(Field && !Charging && ++Settled>=30){
                        if(!Mark(TEXT("charge"))) return Stop(TEXT("disc recall signal"));
                        Charging=true;
                        Settled=0;
                    }
                }else if(DiscId){
                    if(!Charging) return Stop(TEXT("early beacon retirement"));
                    Settled=FVector::Dist2D(Root,Ground)<5. && Gear.ShotSequence()-InitialSequence==(Reduced?0u:2u)
                        ?Settled+1:0;
                }
                PreviousTip=Dock;
                RecordGlint(*S);
            }
            if(Hammer) RecordGlint(*S);
            if(Minigun){
                if(!S->OrbPositions.IsEmpty()) return Stop(TEXT("unexpected Minigun projectile"));
                RecordGlint(*S);
            }
            // Sample after all proxy updates, immediately before CaptureScene.
            // The replicated center is simulation data, not the rendered shell.
            for(int32 I=0;!Translocator && I<S->OrbPositions.Num();++I){
                const auto& Orb=S->OrbPositions[I];
                if(!Anchor && SeenFlights.Contains(Orb.Id)) continue;
                // A split droplet is a contact effect, never a new barrel exit.
                if(Vault && Orb.Kind==Slot() && (Orb.StyleFlags&2) && Orb.LaunchPlayer==INDEX_NONE) continue;
                const auto* Core=S->RemoteOrbs[I].Get();
                const bool Alt=(Orb.StyleFlags&1)!=0;
                if(Orb.Kind!=(Anchor?uint8(Relay::Anchor):Slot()) || Orb.LaunchPlayer!=Id || Orb.Field ||
                   Orb.StyleFlags!=((Anchor?4:0)|(Alt?1:0)) || (Alt && (Vortex || Chorus)) ||
                   !IsValid(Core) || Core->GetOwner()!=S || !Core->GetStaticMesh() ||
                   (!Vault && !Chorus && Core->GetStaticMesh()->GetName()!=((Alt && !Anchor)?TEXT("SM_Proj_Grenade"):TEXT("SM_Proj_Rocket"))))
                    return Stop(TEXT("wrong launcher proxy"));
                const UProceduralMeshComponent* Trim=nullptr;
                for(const USceneComponent* Child:Core->GetAttachChildren())
                    if(Child && Child->ComponentHasTag(TEXT("ArenaProjectileChassis"))) Trim=Cast<UProceduralMeshComponent>(Child);
                if(!IsValid(Trim) || Trim->ComponentHasTag(TEXT("ArenaLaunchProxy"))!=(Vault || Chorus))
                    return Stop(TEXT("wrong projectile chassis"));
                // Plasma and gel use the procedural shell's visible scale.
                const UPrimitiveComponent* Shell=Core;
                if(Vault || Chorus) Shell=Trim;
                if(Chorus && (Trim->GetNumSections()!=2 || !Trim->IsMeshSectionVisible(1) ||
                   !Trim->GetMaterial(0) || !Trim->GetMaterial(1) || !Core->IsRegistered()))
                    return Stop(TEXT("missing Chorus glow or core"));
                const FVector At=Shell->GetComponentLocation(),Size=Shell->GetComponentScale();
                const FVector2D UV=Pixel(At);
                auto Drawn=[](const UPrimitiveComponent* C){
                    return IsValid(C) && C->IsRegistered() && C->IsVisible() && !C->bHiddenInGame && !C->bOnlyOwnerSee;
                };
                const bool Lit=(Chorus || (Vault?!Core->IsVisible() && Core->IsRegistered():Drawn(Core))) &&
                    Drawn(Trim) && Trim->GetNumSections()>0 && Trim->IsMeshSectionVisible(0) &&
                    Trim->GetComponentScale().Equals(Size,.001) && Trim->GetComponentLocation().Equals(Core->GetComponentLocation(),.01) &&
                    UV.X>=0 && UV.X<Width && UV.Y>=0 && UV.Y<Height && !World.LineTraceTestByChannel(Eye,At,ECC_Visibility,Query);
                const double GapPx=(UV-Pixel(Tip)).Size(),HeadPx=(UV-Pixel(Head)).Size();
                const double Depth=(At-Eye)|Facing.Vector();
                if(Anchor){
                    const FVector V=Orb.Velocity,JetAxis=V.GetSafeNormal();
                    // The two nested flame sections must actually extend behind
                    // the moving shell. Continue sampling after it leaves crop.
                    if(!Drawn(Core) || !Drawn(Trim) || Trim->GetNumSections()!=2 || Trim->GetAttachParent()!=Core ||
                       !Trim->GetComponentLocation().Equals(At,.01) || !Trim->GetComponentScale().Equals(Size,.001) ||
                       !Size.Equals(FVector(Size.X),.001) || !Core->GetForwardVector().Equals(JetAxis,.001) ||
                       !Trim->GetForwardVector().Equals(JetAxis,.001) || FMath::Abs(V.Size()-1750.)>1.)
                        return Stop(TEXT("invalid rocket jet"));
                    double Tail[2]={};
                    for(int32 Layer=0;Layer<2;++Layer){
                        const auto* Section=const_cast<UProceduralMeshComponent*>(Trim)->GetProcMeshSection(Layer);
                        if(!Section || !Section->bSectionVisible || !Trim->GetMaterial(Layer) || Section->ProcIndexBuffer.IsEmpty())
                            return Stop(TEXT("missing jet section"));
                        for(const auto& Pt:Section->ProcVertexBuffer){
                            const double Back=(At-Trim->GetComponentTransform().TransformPosition(Pt.Position))|JetAxis;
                            Tail[Layer]=FMath::Max(Tail[Layer],Back);
                            if(Back<25.99*Size.X) return Stop(TEXT("jet ahead of nozzle"));
                        }
                    }
                    UE_LOG(LogTemp,Display,TEXT("REMOTE jet f=%d engine=%llu id=%u object=%u alt=%d at=%.5f,%.5f,%.5f scale=%.6f velocity=%.3f,%.3f,%.3f outer=%.5f inner=%.5f crop=%d"),
                        Frame,uint64(GFrameCounter),uint32(Orb.Id),Core->GetUniqueID(),int32(Alt),At.X,At.Y,At.Z,
                        Size.X,V.X,V.Y,V.Z,Tail[0],Tail[1],int32(Lit && Depth>0.));
                    if(SeenFlights.Contains(Orb.Id)) continue;
                }
                // Minimum projected transverse diameter of the modeled central
                // lobe or the 12.4 cm Vortex jet. This is not a pixel count.
                const double Diameter=(Chorus?13.6:Vault?12.8*(Alt?1.35:1.):12.4)*Size.X*Focal/FMath::Max(1.,Depth);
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
        if(Duet && (Accepted>Goal || Gear.LastDuetLeft()!=(Accepted>0 && Accepted%2==0)))
            return Stop(TEXT("wrong remote Duet side"));
        if(Vault && (Item.Form!=ArenaCatalog::EForm::Vault || !CheckVault(Gear,*Action,Signal)))
            return Stop(TEXT("invalid Vault meter or index"));
        if(Wisp && (Item.Form!=ArenaCatalog::EForm::Wisp || !CheckWisp(Gear,*Action,Signal)))
            return Stop(TEXT("invalid Wisp meter or drum"));
        if(Chorus && !CheckChorus(Gear,*Stock,*Action,Signal,(Pixel(Head)-Pixel(Tip)).Size()))
            return Stop(TEXT("invalid Chorus cue, angle or pose"));
        if(Minigun && !CheckMinigun(Gear,*Action,Tip,(Pixel(Head)-Pixel(Tip)).Size()))
            return Stop(TEXT("invalid Minigun marker, cue or pose"));
        if(Vortex && (Item.Form!=ArenaCatalog::EForm::Vortex || !CheckVortex(*Action)))
            return Stop(TEXT("invalid Vortex drum"));
        UE_LOG(LogTemp,Display,TEXT("REMOTE frame f=%d t=%.6f dt=%.6f id=%d life=%u mesh=%s action=%s socket=%s stroke=%.5f,%.5f,%.5f signal=%.5f,%.5f,%.5f eye=%.6f,%.6f,%.6f look=%.6f,%.6f,%.6f fov=48 span=%.3f tip=%.6f,%.6f,%.6f tipPx=%.3f,%.3f gripPx=%.3f,%.3f seq=%u flash=%.5f reduced=%d clear=1 field=1 engine=%llu"),
            Frame,W->GetTimeSeconds()-Start,Dt,Id,Life,*Stock->GetStaticMesh()->GetName(),
            *Action->GetStaticMesh()->GetName(),*Socket.ToString(),Stroke.X,Stroke.Y,Stroke.Z,
            Signal.R,Signal.G,Signal.B,Eye.X,Eye.Y,Eye.Z,Look.X,Look.Y,Look.Z,Span,
            Tip.X,Tip.Y,Tip.Z,TipPx.X,TipPx.Y,GripPx.X,GripPx.Y,uint32(Accepted),Gear.RemoteFlashTime(),int32(Reduced),uint64(GFrameCounter));
        if(++Frame==30 && !Mark(TEXT("fire"))) return Stop(TEXT("trigger signal"));
        if(Pistol){
            const auto* Victim=CastChecked<ARelayRunner>(Guest);
            const int32 Shots=Charging?2:1;
            const bool Confirmed=Seen(Charging?TEXT("secondHit"):TEXT("firstHit"));
            const bool Damage=Victim->Health==150-16*Shots && Victim->RelayArmor==100-16*Shots;
            const bool Cued=Accepted==(Reduced?0:Shots) && Draws==Shots;
            Settled=Confirmed && Damage && Cued && LastPistolFrame<Frame-1 && Stroke.IsNearlyZero(.001)?Settled+1:0;
            if(!Charging && Settled>=8){
                if(!Mark(TEXT("charge"))) return Stop(TEXT("second pistol signal"));
                Charging=true;
                Strands.Reset();
                Settled=0;
            }
            if(Charging && Settled>=20 && Frame>=120) return Stop(TEXT("complete"));
            if(Frame>=480) Stop(TEXT("missing pistol recovery"));
            return;
        }
        if(Anchor){
            const bool Confirmed=Seen(Charging?TEXT("secondHit"):TEXT("firstHit"));
            const auto* Target=CastChecked<ARelayRunner>(Guest);
            const bool Damage=Guest->Health==(Charging?10:77) && Target->RelayArmor==(Charging?0:8) && !Target->Barrier;
            const bool Cued=Accepted==(Reduced?0:Charging?2:1) && SeenFlights.Num()==(Charging?2:1);
            Settled=Confirmed && Damage && Cued && S->OrbPositions.IsEmpty() && Stroke.IsNearlyZero(.001)?Settled+1:0;
            if(!Charging && Settled>=8){
                if(!Mark(TEXT("charge"))) return Stop(TEXT("second Soldier signal"));
                Charging=true;
                Settled=0;
            }
            if(Charging && Settled>=20 && Frame>=120) return Stop(TEXT("complete"));
            if(Frame>=480) Stop(TEXT("missing Soldier recovery"));
            return;
        }
        if(Translocator){
            if(Charging && Settled>=42 && Frame>=120) return Stop(TEXT("complete"));
            if(Frame>=480) Stop(TEXT("missing disc recovery"));
            return;
        }
        if(Duet){
            if(Accepted==Goal && Action->GetRelativeLocation().IsNearlyZero(.001) &&
               Slide->GetRelativeLocation().IsNearlyZero(.001) && Gear.RemoteFlashTime()<=0.) ++Settled;
            else Settled=0;
            if(Frame>=120 && Settled>=15) return Stop(TEXT("complete"));
            if(Frame>=360) Stop(TEXT("missing Duet shots or recovery"));
            return;
        }
        if(Vortex){
            if(Settled>=15 && Frame>=120) return Stop(TEXT("complete"));
            if(Frame>=480) Stop(TEXT("missing Vortex recovery"));
            return;
        }
        if(Hammer){
            const bool Confirmed=Seen(Charging?TEXT("secondHit"):TEXT("firstHit"));
            const bool Cued=Reduced?Accepted==0:Accepted==(Charging?2:1);
            Settled=Confirmed && Cued && Stroke.IsNearlyZero(.001)?Settled+1:0;
        }
        if(Circuit()){
            if(!Charging && Settled>=6){
                if(!Mark(TEXT("charge"))) return Stop(TEXT("charge signal"));
                Charging=true;
                Settled=0;
            }
            if(Charging && Settled>=15 && Frame>=120)
                return Stop(SeenFlights.Num()!=((Hammer || Minigun)?0:Wisp?9:Chorus?4:2)?TEXT("missing Circuit proxies"):TEXT("complete"));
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
    Take.Duet=FParse::Param(Args,TEXT("RemoteDuet"));
    Take.Translocator=FParse::Param(Args,TEXT("RemoteTranslocator"));
    Take.Anchor=FParse::Param(Args,TEXT("RemoteAnchor"));
    Take.Pistol=FParse::Param(Args,TEXT("RemoteRailPistol"));
    Take.Hammer=FParse::Param(Args,TEXT("RemoteHammer"));
    Take.Minigun=FParse::Param(Args,TEXT("RemoteMinigun"));
    Take.Chorus=FParse::Param(Args,TEXT("RemoteChorus"));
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
