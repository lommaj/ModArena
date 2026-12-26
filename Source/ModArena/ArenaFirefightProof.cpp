#include "ArenaMode.h"

#if WITH_EDITOR
#include "ArenaAnimInstance.h"
#include "ArenaGear.h"
#include "GoreLab.h"
#include "ArenaTeamBots.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace ArenaTrauma { uint8 Region(const AArenaRunner* Target,const FHitResult& Hit); }

// One continuous offline match. The director controls only initial staging,
// movement, sightlines and trigger presses. Both pawns keep their ordinary
// gear, health, collision, damage, clocks, animation and first-person feedback.
namespace ArenaFirefight
{
enum class EZone { Arm, Body, Leg };

static bool Matches(EZone Zone,uint8 Region)
{
    return Zone==EZone::Arm?Region<2:Zone==EZone::Leg?(Region==2 || Region==3):Region==5;
}

struct FTake
{
    static constexpr int32 Start=-100,Frames=384,ReturnFire=79;
    static constexpr int32 Shots[]={26,117,186,212};
    static constexpr EZone Zones[]={EZone::Arm,EZone::Body,EZone::Leg,EZone::Body};
    FDelegateHandle Tick;
    TWeakObjectPtr<AArenaRunner> Rival,Flanker;
    static constexpr int32 LongFrames=1200,Period=300,VariantFrames=3*Period;
    static constexpr int32 AfterFrames=480;
    bool After=false,Extended=false,Variant=false,Held=false,CheckOnly=false;
    int32 LegSteps=0,LegDeckIds=0,Flinches=0;
    int32 Returns=0,Bursts=0,Overlap=0;
    float LegLoad=0.f,ArmLoad=0.f,ChestLoad=0.f,StockTravel=0.f;
    FString Folder,Evidence;
    int32 Step=Start,Count=0;
    uint16 Serial=0;
    float LastShot=-1.f,Guard=0.f,Knee=0.f,Collapse=0.f,PeakStep=0.f;
    double BeforeFollow=0.,FollowTravel=0.;
    // A single 10 HP Pulse hit has strength 39. REACT-4 reserves the
    // planted knee and collapse for heavy hits (see ArenaReactionTest).
    static constexpr int32 PulseStrength=39;
    bool OpeningPassed(const FArenaReaction& Pose) const
    {
        return Count==4 && Guard>=.05f && PeakStep>.5f && Knee==0.f && Collapse==0.f &&
            Drop>=12. && Drop<22. && FollowTravel>1. && Pose.Step<=.02f;
    }
    double Standing=0.,Drop=0.,Strafe=0.;
    FVector AimOffset=FVector::ZeroVector;
    bool Done=false;
    bool Study=false;
    static constexpr int StudyFrames=900;

    void Capture()
    {
        const int32 Length=Study?StudyFrames:After?AfterFrames:Variant?VariantFrames:Extended?LongFrames:Frames;
        if(CheckOnly || Step<0 || Step>=Length || ((Extended || After || Study) && Step%2)) return;
        if(FScreenshotRequest::IsScreenshotRequested()) return Stop(TEXT("outstanding screenshot"));
        FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),(Extended || After || Study)?Step/2:Step),false,false);
    }

    void Stop(const TCHAR* Why=nullptr)
    {
        Done=true;
        if(Why) UE_LOG(LogTemp,Error,TEXT("FIREFIGHT failed frame=%d hits=%d guard=%.3f knee=%.3f collapse=%.3f drop=%.2f reason=%s"),
            Step,Count,Guard,Knee,Collapse,Drop,Why);
        FPlatformMisc::RequestExit(false);
    }

    bool Stage(AArenaMode& Mode,AArenaRunner& Hero)
    {
        if(!FParse::Value(FCommandLine::Get(),TEXT("FirefightOutput="),Folder) || FPaths::IsRelative(Folder) ||
           !FPaths::DirectoryExists(Folder) || !Hero.Scorecard() || Mode.Players.Num()!=1 ||
           !FMath::IsWithinInclusive(Hero.Scorecard()->Team,0,1)) return false;
        After=FParse::Param(FCommandLine::Get(),TEXT("FirefightAftermath"));
        Study=FParse::Param(FCommandLine::Get(),TEXT("FallStudy"));
        Variant=FParse::Param(FCommandLine::Get(),TEXT("FirefightVariations"));
        Extended=Variant || FParse::Param(FCommandLine::Get(),TEXT("Crossfire"));
        CheckOnly=FParse::Param(FCommandLine::Get(),TEXT("CheckFirefight"));
        for(int32 Slot=1;Slot<=(Extended?2:1);++Slot){
            auto* Bot=Mode.GetWorld()->SpawnActor<AArenaTeamController>();
            if(!Bot || !Bot->Prepare(10000+Slot,1-Hero.Scorecard()->Team,Slot==1?TEXT("Rival"):TEXT("Flanker"))) return false;
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto* P=Mode.GetWorld()->SpawnActor<AArenaRunner>(Mode.RunnerClass,Mode.Spawn,FRotator::ZeroRotator,Params);
            if(!P) return false;
            Bot->Possess(P);
            if(Bot->GetPawn()!=P || !P->Scorecard() || !P->Scorecard()->IsABot()) return false;
            P->Slot=Slot;
            Mode.Players.Add(P);
            Mode.Record(TEXT("participant.join"),P,P->Scorecard()->Team);
            Mode.ResetRunner(P);
            if(Slot==1) Rival=P;
            else Flanker=P;
        }
        auto* P=Rival.Get();
        Hero.PlayerFov=72.f;
        Hero.bCleanView=false;
        Hero.EffectsPreset=1;
        if(Extended){
            // The normal pickup pool grants Nova during the pre-roll.
            for(auto* Pawn:{&Hero,P,Flanker.Get()}){
                const FVector Pos=Pawn==&Hero?FVector(75,370,92):
                    Pawn==P?FVector(140,49,92):FVector(Variant?-134:-62,Variant?10:-140,92);
                const FRotator Face(0,Pawn==&Hero?-90.:90.,0);
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->GetController()->SetControlRotation(Face);
                Pawn->SetActorLocationAndRotation(Pos,Face,false,nullptr,ETeleportType::TeleportPhysics);
            }
            return true;
        }
        for(auto* Pawn:{&Hero,P}){
            Pawn->GetCharacterMovement()->StopMovementImmediately();
            const FRotator Face(0,Pawn==P?180.:0.,0);
            Pawn->GetController()->SetControlRotation(Face);
            Pawn->SetActorLocationAndRotation(Pawn==P?FVector(-735,-65,92):FVector(-1045,0,92),
                Face,false,nullptr,ETeleportType::TeleportPhysics);
        }
        return true;
    }

    // Find a line with room for ordinary Pulse dispersion. These are read-only
    // sighting traces. The actual shot uses the unmodified weapon spread and
    // is accepted only when a new authoritative wound confirms the region.
    static bool Sight(AArenaMode& Mode,AArenaRunner& From,AArenaRunner& To,EZone Zone,FVector& Offset)
    {
        const FVector StartPoint=From.Eyes->GetComponentLocation(),Center=To.GetActorLocation();
        const FVector Right=To.GetActorRightVector();
        auto* Mesh=To.GetMesh();
        const FVector Expected=Mesh->GetBoneLocation(Zone==EZone::Arm?FName("upperarm_r"):
            Zone==EZone::Leg?FName("calf_r"):FName("spine_02"))-Center;
        const double Height=Zone==EZone::Leg?-33.:Zone==EZone::Arm?21.:Expected.Z;
        const double Side=Zone==EZone::Leg?12.:Zone==EZone::Arm?21.:0.;
        auto Trace=[&](FVector At,bool NeedBone){
            FHitResult Hit;
            Mode.TraceArenaPulse(StartPoint,StartPoint+(Center+At-StartPoint).GetSafeNormal()*8000.,&From,Hit);
            return Hit.GetActor()==&To && (!NeedBone || !Hit.BoneName.IsNone()) &&
                Matches(Zone,ArenaTrauma::Region(&To,Hit));
        };
        for(bool NeedBone:{true,false}){
            for(int Z:{0,-5,5,-10,10,-15,15,-20,20}){
                for(int Y:{0,-4,4,-8,8,-12,12}){
                    for(int Sign:{1,-1}){
                        const FVector At=Right*((Side+Y)*Sign)+FVector(0,0,Height+Z);
                        if(Trace(At,NeedBone) && Trace(At+Right*2.,NeedBone) && Trace(At-Right*2.,NeedBone) &&
                           Trace(At+FVector(0,0,2),NeedBone) && Trace(At-FVector(0,0,2),NeedBone)){
                            Offset=At;
                            return true;
                        }
                    }
                }
            }
        }
        return false;
    }

    // Three passes through the same lane. Give the first player time to
    // plant, catch the shot and stand before turning to the other shooter.
    // The input never reads a style to decide when, where or whom to hit.
    void Variations(AArenaMode& Mode,AArenaRunner& Hero,AArenaRunner& First,AArenaRunner& Other,APlayerController& PC)
    {
        const int32 Round=Step/Period,T=Step%Period;
        const int32 Low=32,High=194;
        const bool Pan=T>=142 && T<258;
        if(T>=76 && T<82) Other.AddMovementInput(FVector::ForwardVector,Round==1?1.f:-1.f);
        if(T>=204 && T<209) First.AddMovementInput(FVector::ForwardVector,Round==1?-1.f:1.f);
        const FRotator Look=(Hero.GetActorLocation()+FVector(0,0,9)-Other.Eyes->GetComponentLocation()).Rotation();
        Other.GetController()->SetControlRotation(Look);
        Other.SetActorRotation(FRotator(0,Look.Yaw,0));
        ArenaBotMotion::Update(Other.GetMesh(),Other.GetVelocity(),Look.Vector(),Look.Pitch,
            Other.GetCharacterMovement()->IsFalling(),ArenaCatalog::EForm::Pulse,Other.bIsCrouched,Other.Flash);

        AArenaRunner& Target=Pan?Other:First;
        const EZone Zone=!Pan?EZone::Leg:Round==1?EZone::Body:EZone::Arm;
        const int32 Age=T-(Pan?High:Low);
        FVector At(0,0,Pan?9.:-10.);
        if(Step>=0 && Age>=-14 && Age<=0){
            if(!Sight(Mode,Hero,Target,Zone,At)) return Stop(TEXT("variant sightline"));
        }
        if(Age==0) AimOffset=At;
        if(Age==1 || Age==2) At=AimOffset;
        const FRotator Aim=(Target.GetActorLocation()+At-Hero.Eyes->GetComponentLocation()).Rotation();
        PC.SetControlRotation(!Age?Aim:FMath::RInterpTo(PC.GetControlRotation(),Aim,1.f/60.f,
            Age>=-14 && Age<0?15.f:7.f));
        if(Step<0) return;
        const auto* State=Hero.GetWorld()->GetGameState<AArenaState>();
        for(auto* Actor:{&Hero,&First,&Other}){
            const auto* Gear=Actor->FindComponentByClass<UArenaGear>();
            if(!Gear || Gear->ConfirmedSlot()!=0 || Actor->Health<=0 || Actor->Frozen || Actor->Wounds.Missing ||
               Actor->ProtectedNow() || ArenaCatalog::View(State,0,ArenaCatalog::Kit(Actor)).Form!=ArenaCatalog::EForm::Pulse)
                return Stop(TEXT("variant players or Pulse"));
        }
        auto* Mesh=Target.GetMesh();
        const auto* Anim=Cast<UArenaLocomotionAnimInstance>(Mesh->GetAnimInstance());
        if(!Anim || !Mesh->IsVisible() || Target.IsHidden() || Hero.bCleanView) return Stop(TEXT("variant character"));
        const auto& Pose=Anim->GetReaction();
        const double Hips=Mesh->GetBoneLocation("pelvis").Z-Target.GetActorLocation().Z;
        if(T==135 || T==253){
            auto& Shooter=T==135?Other:First;
            const int32 Before=Hero.Health;
            Shooter.ServerPulse(false);
            if(Hero.Health==Before-10) ++Returns;
        }
        if(Age==0){
            if(Pose.Active() || !Target.GetCharacterMovement()->IsMovingOnGround() || Target.GetVelocity().Size2D()>1.)
                return Stop(TEXT("isolation or planted feet"));
            Standing=Hips;
            Knee=Guard=PeakStep=0.f;
            Drop=0.;
            Serial=Target.Wounds.Serial;
            LastShot=Hero.LastAccepted;
        }
        if(Age==0 || Age==1){
            PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::LeftMouseButton,
                Age==0?IE_Pressed:IE_Released,Age==0?1.f:0.f,false,FPlatformTime::Cycles64()));
        }
        if(Age>=3 && Age<=(Pan?42:104)){
            const auto& Hit=Target.Wounds;
            if(Hero.LastAccepted<=LastShot || Target.Health!=90-10*Round || Hit.Serial!=Serial+1 ||
               !Matches(Zone,Hit.Region) || Hit.Recent.Num()!=1)
            {
                UE_LOG(LogTemp,Error,TEXT("FIREFIGHT target hp=%d region=%d samples=%d serial=%d"),
                    Target.Health,int32(Hit.Region),Hit.Recent.Num(),int32(Hit.Serial));
                return Stop(TEXT("variant weapon contact or region"));
            }
            const auto& Event=Hit.Recent.Last();
            const int32 Upper=Event.Style/3;
            if(Event.Support!=2 || Event.Strength!=PulseStrength || Event.Region!=Hit.Region || Upper>2 ||
               !Pose.Active() || !Pose.bFullBody || !FMath::IsWithinInclusive(Pose.Step,0.f,1.f) ||
               Pose.Knee!=0.f || Pose.Brace!=0.f || Pose.Collapse!=0.f)
                return Stop(TEXT("variant live light response"));
            if(!Pan && Pose.Step>.02f && Pose.KneeSide!=(Hit.Region==3?1:-1))
                return Stop(TEXT("variant changed support side"));
            PeakStep=FMath::Max(PeakStep,Pose.Step);
            Guard=FMath::Max3(Guard,Pose.Guard[0],Pose.Guard[1]);
            Drop=FMath::Max(Drop,Pan?Pose.Torso.Angle.Size():Standing-Hips);
            if(!Pan && Age==104){
                if(PeakStep<=.5f || Drop<12. || Drop>=22. || Pose.Step>.02f || FMath::Abs(Hips-Standing)>6.)
                    return Stop(TEXT("variant light step or recovery"));
                // Only the upper style deck advances on a light leg hit.
                ++LegSteps;
                LegDeckIds|=1<<Upper;
                Evidence+=FString::Printf(TEXT("frame=%d leg serial=%d region=%d hp=%d strength=%d upper=%d step=%.3f knee=%.3f dropCm=%.2f finalCm=%.2f\n"),
                    Step-Age,int32(Hit.Serial),int32(Hit.Region),Target.Health,int32(Event.Strength),Upper,PeakStep,Pose.Knee,Drop,Hips-Standing);
                ++Count;
            }else if(Pan && Age==42){
                if((Zone==EZone::Arm && Guard<.05f) || Drop<.1) return Stop(TEXT("variant upper motion"));
                Flinches|=1<<Upper;
                Evidence+=FString::Printf(TEXT("frame=%d upper serial=%d region=%d hp=%d upper=%d guard=%.3f turnDeg=%.2f\n"),
                    Step-Age,int32(Hit.Serial),int32(Hit.Region),Target.Health,Upper,Guard,Drop);
                ++Count;
            }
        }
        if(Step==VariantFrames+2){
            if(Count!=6 || LegSteps!=3 || LegDeckIds!=7 || Flinches!=7 || Returns<3 ||
               Hero.Health!=100-10*Returns || First.Health!=70 || Other.Health!=70)
                return Stop(TEXT("variant coverage or return fire"));
            Evidence+=FString::Printf(TEXT("PASS frames=%d playerHP=%d returns=%d steps=3 legDeckIds=3 flinches=3\n"),
                VariantFrames/2,Hero.Health,Returns);
            if(!FFileHelper::SaveStringToFile(Evidence,*(Folder/TEXT("verified.txt")))) return Stop(TEXT("evidence"));
            Stop();
        }
    }

    // Continue after the precision checks. No health, ammo, damage or
    // animation state is scripted. A second opponent provides crossfire.
    TWeakObjectPtr<AImpactRig> Body;
    int32 KillFrame=-1,InitialFrags=0,InitialDeaths=0,HitsAtExpiry=-1;
    double StartHeight=0.,LowestHeight=1.e6,LiveTravel=0.;
    void Aftermath(AArenaRunner& Hero,AArenaRunner& Target,APlayerController& PC)
    {
        const int32 T=Step;
        if(T==Start){
            Hero.GorePreset=2;
            InitialFrags=Hero.Scorecard()->Frags;
            InitialDeaths=Target.Scorecard()->Deaths;
        }
        if(Target.Health>0 && !Body.IsValid()){
            if(auto* Anim=Cast<UArenaLocomotionAnimInstance>(Target.GetMesh()->GetAnimInstance()))
                LiveTravel=FMath::Max(LiveTravel,Anim->GetReaction().TravelCm());
        }
        if(!Body.IsValid() && Target.FallRig){
            Body=Target.FallRig;
            KillFrame=T;
            if(!Body->bIntactFall || !Body->SoftPieces.IsEmpty() || !Body->Removed.IsEmpty() ||
                Body->Flying.Num()!=2 || Body->Body->GetSkeletalMeshAsset()!=Target.GetMesh()->GetSkeletalMeshAsset())
                return Stop(TEXT("ordinary death exploded or changed skin"));
            StartHeight=Body->Body->GetBoneLocation("spine_03").Z;
            UE_LOG(LogTemp,Display,TEXT("FIREFIGHT ordinary death at %d z=%.1f"),T,StartHeight);
        }
        bool Fire=false;
        FVector At=Target.GetMesh()->GetBoneLocation("spine_02");
        if(auto* Rig=Body.Get()){
            const int32 Age=T-KillFrame;
            auto* Mesh=Rig->Body.Get();
            const FVector Chest=Mesh->GetBoneLocation("spine_03");
            LowestHeight=FMath::Min(LowestHeight,Chest.Z);
            At=Chest;
            if(Age>=60 && Age<192){
                for(const FName Part:{FName("calf_l"),FName("calf_r"),FName("lowerarm_l"),FName("lowerarm_r")}){
                    if(Mesh->IsBoneHiddenByName(Part) || Rig->SelectJoint(Part).IsNone()) continue;
                    const FName End=Part=="calf_l"?"foot_l":Part=="calf_r"?"foot_r":Part=="lowerarm_l"?"hand_l":"hand_r";
                    At=FMath::Lerp(Mesh->GetBoneLocation(Part),Mesh->GetBoneLocation(End),.42);
                    break;
                }
            }
            Fire=(Age>=2 && Age<18) || (Age>=42 && Age<51) || (Age>=83 && Age<109) || (Age>=142 && Age<164);
            if(Age==246) HitsAtExpiry=Rig->RemainsHits;
            if(Age==264) Fire=true;
            if(Age%60==0) UE_LOG(LogTemp,Display,TEXT("FIREFIGHT remains age=%d contacts=%d detached=%d z=%.1f"),
                Age,Rig->RemainsHits,Rig->Removed.Num(),Chest.Z);
            if(Hero.Scorecard()->Frags!=InitialFrags+1 || Target.Scorecard()->Deaths!=InitialDeaths+1 ||
                (Target.Health>0 && Target.Health!=100)) return Stop(TEXT("repeat scoring or respawn damage"));
        }else if(Target.Health>0){
            Fire=(T>=32 && T<52) || (T>=78 && T<98) || (T>=121 && T<200);
            if(T==23 || T==66 || T==110) Target.ServerPulse(false);
        }
        const FRotator Look=(At-Hero.Eyes->GetComponentLocation()).Rotation();
        PC.SetControlRotation(FMath::RInterpTo(PC.GetControlRotation(),Look,1.f/60.f,18.f));
        if(Fire!=Held){
            Held=Fire;
            PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::LeftMouseButton,
                Fire?IE_Pressed:IE_Released,Fire?1.f:0.f,false,FPlatformTime::Cycles64()));
        }
        if(T==AfterFrames+2){
            if(Body.IsValid()) UE_LOG(LogTemp,Display,TEXT("FIREFIGHT liveTravel=%.2f firstMs=%.1f peakKick=%.1f"),
                LiveTravel,1000.*Body->FirstRemainsHit,Body->PeakRemainsImpulse);
            if(!Body.IsValid() || LiveTravel<1. || Body->FirstRemainsHit<AImpactRig::RemainsDelay ||
               Body->FirstRemainsHit>=.5 || Body->PeakRemainsImpulse<100.f || HitsAtExpiry<3 || Body->RemainsHits!=HitsAtExpiry ||
               Body->Removed.IsEmpty() || !Body->SoftPieces.IsEmpty() || StartHeight-LowestHeight<45. ||
               Target.Health!=100 || Hero.Health<=0 || !Hero.GetWorld()->GetGameState<AArenaState>()->Remains.Contains(Body))
                return Stop(TEXT("physical fall, follow-up, timeout or respawn"));
            Evidence=FString::Printf(TEXT("PASS frames=%d killFrame=%d contacts=%d detached=%d dropCm=%.2f liveCm=%.2f firstMs=%.1f peakKick=%.1f frags=1 respawnHP=100\n"),
                AfterFrames/2,KillFrame,Body->RemainsHits,Body->Removed.Num(),StartHeight-LowestHeight,LiveTravel,1000.*Body->FirstRemainsHit,Body->PeakRemainsImpulse);
            if(!FFileHelper::SaveStringToFile(Evidence,*(Folder/TEXT("verified.txt")))) return Stop(TEXT("evidence"));
            Stop();
        }
    }

    void Crossfire(AArenaRunner& Hero,AArenaRunner& First,AArenaRunner& Other,APlayerController& PC)
    {
        const int32 T=Step;
        auto Key=[&PC](FKey K,bool Down){
            PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
                Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        if(Other.Health>0){
            if((T>=125 && T<130) || (T>=412 && T<417) || (T>=511 && T<517))
                Other.AddMovementInput(FVector::ForwardVector,T>=511?1.f:-1.f);
            const FRotator Look=(Hero.GetActorLocation()+FVector(0,0,9)-Other.Eyes->GetComponentLocation()).Rotation();
            Other.GetController()->SetControlRotation(Look);
            Other.SetActorRotation(FRotator(0,Look.Yaw,0));
            ArenaBotMotion::Update(Other.GetMesh(),Other.GetVelocity(),Look.Vector(),Look.Pitch,
                Other.GetCharacterMovement()->IsFalling(),ArenaCatalog::EForm::Pulse,Other.bIsCrouched,Other.Flash);
        }
        for(auto* Pawn : {&First,&Other}){
            if(Pawn->Health<=0 || Pawn->Scorecard()->Deaths) continue;
            const auto* Anim=Cast<UArenaLocomotionAnimInstance>(Pawn->GetMesh()->GetAnimInstance());
            if(!Anim) continue;
            const auto& Motion=Anim->GetLocomotionProxy();
            StockTravel=FMath::Max(StockTravel,Motion.Stock.Compression);
            ArmLoad=FMath::Max(ArmLoad,Motion.Injury.Arm);
            if(Anim->GetReaction().Active()) continue;
            ChestLoad=FMath::Max(ChestLoad,FMath::Abs(Motion.Injury.Breath));
            if(Pawn->GetVelocity().Size2D()>95.)
                LegLoad=FMath::Max(LegLoad,Motion.Injury.Leg);
        }
        if(T<Frames) return;
        if(T==Frames){
            const auto* State=Hero.GetWorld()->GetGameState<AArenaState>();
            TInlineComponentArray<USpotLightComponent*> Lamps(State);
            const int32 Keys=Lamps.FilterByPredicate([](const USpotLightComponent* Lamp){
                return Lamp->IsRegistered() && Lamp->CastShadows && Lamp->ContactShadowLengthInWS &&
                    Lamp->ContactShadowLength>0 && Lamp->ContactShadowLength<=10.f;
            }).Num();
            if(Keys!=4) return Stop(TEXT("Foundry shadow coverage"));
            const auto* Opening=Cast<UArenaLocomotionAnimInstance>(First.GetMesh()->GetAnimInstance());
            if(!Opening || !OpeningPassed(Opening->GetReaction()) ||
                First.Health!=60 || Hero.Health!=90 || Other.Health!=100)
                return Stop(TEXT("opening exchange"));
            const double Height=First.GetMesh()->GetBoneLocation("pelvis").Z-First.GetActorLocation().Z;
            if(FMath::Abs(Height-Standing)>6.) return Stop(TEXT("recovered stance"));
            Evidence+=FString::Printf(TEXT("opening guard=%.3f step=%.3f knee=%.3f collapse=%.3f dropCm=%.2f followCm=%.2f finalCm=%.2f\n"),
                Guard,PeakStep,Knee,Collapse,Drop,FollowTravel,Height-Standing);
        }
        if(First.Health>0 && Other.Health>0){
            const auto* A=Cast<UArenaLocomotionAnimInstance>(First.GetMesh()->GetAnimInstance());
            const auto* B=Cast<UArenaLocomotionAnimInstance>(Other.GetMesh()->GetAnimInstance());
            if(A && B && A->GetReaction().Active() && B->GetReaction().Active()) ++Overlap;
        }
        if(T==391 || T==392) Key(EKeys::Three,T==391);
        if(T==798 || T==799) Key(EKeys::One,T==798);
        if(T==937 || T==938) Key(EKeys::Three,T==937);
        if((T>=396 && T<402) || (T>=632 && T<640) || (T>=815 && T<822))
            Hero.AddMovementInput(FVector::ForwardVector,T>=632 && T<640?1.f:-1.f);
        if((T>=442 && T<455) || (T>=588 && T<601) || (T>=860 && T<873) || (T>=1001 && T<1015))
            First.AddMovementInput(FVector::ForwardVector,(T>=588 && T<601) || T>=1001?1.f:-1.f);
        if(T==404 || T==475 || T==547 || T==625 || T==750 || T==901 || T==977 || T==1054){
            auto& Shooter=(T==475 || T==625 || T==750)?Other:First;
            if(Shooter.Health>0){
                const int32 HP=Hero.Health;
                Shooter.ServerPulse(false);
                if(Hero.Health<HP) ++Returns;
            }
        }
        if(Hero.Health<=0 || PC.GetViewTarget()!=&Hero) return Stop(TEXT("lost player"));
        const bool Swap=T>=485 && T<573;
        auto& Target=(T<485 || (T>=573 && T<790))?Other:First;
        // Follow the visible torso during reactions. Hold position over a
        // fall until the next pan, never chase a respawn across the map.
        if(Target.Health>0 && !Target.Scorecard()->Deaths){
            const bool Low=(T>=417 && T<=438) || (T>=826 && T<=855);
            const FVector At=Target.GetMesh()->GetBoneLocation(Low?TEXT("calf_l"):TEXT("spine_02"));
            const FRotator Look=(At-Hero.Eyes->GetComponentLocation()).Rotation();
            PC.SetControlRotation(FMath::RInterpTo(PC.GetControlRotation(),Look,1.f/60.f,Swap?8.f:10.f));
        }
        const auto* Gear=Hero.FindComponentByClass<UArenaGear>();
        if(!Gear) return Stop(TEXT("missing inventory"));
        const bool Nova=(T>=433 && T<443) || (T>=525 && T<535) ||
            (T>=607 && T<620) || (T>=668 && T<690) ||
            (T>=722 && T<748) || (T>=981 && T<991) || (T>=1090 && T<1125);
        const bool Pulse=T==850 || T==894;
        const bool Fire=(Nova || Pulse) && !Target.Scorecard()->Deaths && Target.Health>0;
        if(Fire && Gear->ConfirmedSlot()!=(Nova?2:0)) return Stop(TEXT("weapon switch"));
        if(Fire!=Held){
            Held=Fire;
            Key(EKeys::LeftMouseButton,Held);
            if(Held) ++Bursts;
        }
        if(T%60==0) Evidence+=FString::Printf(TEXT("frame=%d player=%d left=%d right=%d nova=%d\n"),
            T,Hero.Health,Other.Health,First.Health,Gear->Charges(2));
        if(T==LongFrames+2){
            UE_LOG(LogTemp,Display,TEXT("FIREFIGHT finish first=%d other=%d deaths=%d/%d returns=%d bursts=%d nova=%d"),
                First.Health,Other.Health,First.Scorecard()->Deaths,Other.Scorecard()->Deaths,Returns,Bursts,Gear->Charges(2));
            const FString Motion=FString::Printf(TEXT("movingLeg=%.3f arm=%.3f breathing=%.3f stockCm=%.2f"),
                LegLoad,ArmLoad,ChestLoad,StockTravel);
            UE_LOG(LogTemp,Display,TEXT("FIREFIGHT %s"),*Motion);
            Evidence+=Motion+TEXT("\n");
            if(LegLoad<.05f || ArmLoad<.05f || ChestLoad<.05f || StockTravel<.5f)
                return Stop(TEXT("persistent injury or return fire motion"));
            if(Overlap<1 || Returns<3 || Bursts<5 || First.Scorecard()->Deaths!=1 || Other.Scorecard()->Deaths!=1 ||
               Gear->Charges(2)<1 || Gear->Charges(2)>=ArenaCatalog::Base[2].MaxCharge)
                return Stop(TEXT("crossfire or eliminations"));
            Evidence+=FString::Printf(TEXT("simultaneous reaction frames=%d\n"),Overlap);
            Evidence+=FString::Printf(TEXT("PASS frames=%d playerHP=%d eliminations=2 returns=%d bursts=%d\n"),
                LongFrames/2,Hero.Health,Returns,Bursts);
            if(!FFileHelper::SaveStringToFile(Evidence,*(Folder/TEXT("verified.txt")))) return Stop(TEXT("evidence"));
            Stop();
        }
    }

#include "ArenaFallStudy.inl"

    void Direct(UWorld* World,ELevelTick,float Dt)
    {
        if(Done || !World || World->WorldType!=EWorldType::Game) return;
        auto* Mode=World->GetAuthGameMode<AArenaMode>();
        auto* S=World->GetGameState<AArenaState>();
        if(!Mode || !S || !S->Ready || S->Warmup>0) return;
        auto* PC=World->GetFirstPlayerController();
        auto* Hero=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        if(Mode->GetNetMode()!=NM_Standalone || S->Playlist!="CTF" || S->Layout!="Foundry" ||
           !Hero || S->Winner>=0 || S->bLobbyOpen || !S->bFromLobby || !FMath::IsNearlyEqual(Dt,1.f/60.f,.00001f))
            return Stop(TEXT("match or fixed clock"));
        if(Step==Start && !Stage(*Mode,*Hero)) return Stop(TEXT("staging"));
        auto* P=Rival.Get();
        if(Study && P){
            StudyFall(*S,*PC,*Hero,*P);
            if(!Done) Capture();
            ++Step;
            return;
        }
        if(!P || !P->GetController() || !P->Scorecard() || !Hero->Scorecard() ||
           P->Scorecard()->Team==Hero->Scorecard()->Team || PC->GetViewTarget()!=Hero || Hero->bMenu)
            return Stop(TEXT("players or combat camera"));

        // No AI team director runs in this fixture. Feed the same pawn animation
        // inputs as UpdateTeamBots, driving locomotion from actual velocity.
        if(!Variant && ((Step>=7 && Step<13) || (Step>=349 && Step<355)))
            P->AddMovementInput(Extended?FVector::ForwardVector:FVector::RightVector,Step<100?1.f:-1.f);
        const FRotator Look=(Hero->GetActorLocation()+FVector(0,0,14)-P->Eyes->GetComponentLocation()).Rotation();
        if(P->Health>0){
            P->GetController()->SetControlRotation(Look);
            P->SetActorRotation(FRotator(0,Look.Yaw,0));
            ArenaBotMotion::Update(P->GetMesh(),P->GetVelocity(),Look.Vector(),Look.Pitch,
                P->GetCharacterMovement()->IsFalling(),ArenaCatalog::EForm::Pulse,P->bIsCrouched,P->Flash);
        }
        auto* Anim=Cast<UArenaLocomotionAnimInstance>(P->GetMesh()->GetAnimInstance());
        if(!Anim) return Stop(TEXT("locomotion"));
        if(After){
            Aftermath(*Hero,*P,*PC);
            if(!Done) Capture();
            ++Step;
            return;
        }
        if(Extended){
            auto* Other=Flanker.Get();
            if(!Other || !Other->GetController() || !Other->Scorecard()) return Stop(TEXT("second player"));
            if(Variant) Variations(*Mode,*Hero,*P,*Other,*PC);
            else Crossfire(*Hero,*P,*Other,*PC);
            if(Done) return;
            if(Variant || Step>=Frames){
                Capture();
                ++Step;
                return;
            }
        }
        const auto& Pose=Anim->GetReaction();
        const double Hips=(P->GetMesh()->GetBoneLocation("pelvis")-P->GetActorLocation()).Z;
        if(Step>=0){
            if(!P->GetMesh()->IsVisible() || P->IsHidden() || Hero->bCleanView || P->Health<=0 ||
                Hero->Health<=0 || P->Wounds.Missing || P->Frozen || Hero->Frozen)
                return Stop(TEXT("live combatants"));
            for(auto* Actor:{Hero,P}){
                auto* Gear=Actor->FindComponentByClass<UArenaGear>();
                if(!Gear || Gear->ConfirmedSlot()!=0 || Actor->ProtectedNow() ||
                   ArenaCatalog::View(S,0,ArenaCatalog::Kit(Actor)).Form!=ArenaCatalog::EForm::Pulse)
                    return Stop(TEXT("Pulse loadout or spawn protection"));
            }
            Guard=FMath::Max3(Guard,Pose.Guard[0],Pose.Guard[1]);
            Knee=FMath::Max(Knee,Pose.Knee);
            Collapse=FMath::Max(Collapse,Pose.Collapse);
            if(Step==Shots[2]) Standing=Hips;
            if(Pose.Brace!=0.f || !FMath::IsWithinInclusive(Pose.Step,0.f,1.f))
                return Stop(TEXT("unexpected light reaction"));
            if(Step>Shots[2] && Step<=Shots[3]){
                PeakStep=FMath::Max(PeakStep,Pose.Step);
                Drop=FMath::Max(Drop,Standing-Hips);
            }
            if(Step>Shots[3] && Step<=Shots[3]+12)
                FollowTravel=FMath::Max(FollowTravel,Pose.TravelCm()-BeforeFollow);
        }
        if(Step==ReturnFire){
            const float Before=P->LastAccepted;
            P->ServerPulse(false);
            if(P->LastAccepted<=Before || Hero->Health!=90) return Stop(TEXT("bot return fire"));
            Evidence+=FString::Printf(TEXT("frame=%d bot Pulse playerHP=%d\n"),Step,Hero->Health);
        }
        auto Trigger=[PC](bool Press){
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::LeftMouseButton,
                Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        AimOffset*=.79;
        for(int32 I=0;I<4;++I){
            const int32 Until=Shots[I]-Step;
            if(Until>=0 && Until<=9){
                FVector At;
                if(!Sight(*Mode,*Hero,*P,Zones[I],At)) return Stop(TEXT("clear sightline"));
                AimOffset=FMath::Lerp(AimOffset,At,Until==0?1.:.52);
                if(!Until){
                    if(!I){
                        Strafe=P->GetVelocity().Size2D();
                        if(Strafe<45.) return Stop(TEXT("moving target"));
                    }
                    if(I==2 && (P->GetVelocity().Size2D()>1. || !P->GetCharacterMovement()->IsMovingOnGround()))
                        return Stop(TEXT("planted target"));
                    if(I==3){
                        if(!Pose.Active() || !Pose.bFullBody || Pose.Step<.2f ||
                           Pose.KneeSide!=(P->Wounds.Region==3?1:-1))
                            return Stop(TEXT("follow-up outside light step"));
                        BeforeFollow=Pose.TravelCm();
                    }
                    Serial=P->Wounds.Serial;
                    LastShot=Hero->LastAccepted;
                    PC->SetControlRotation((P->GetActorLocation()+AimOffset-Hero->Eyes->GetComponentLocation()).Rotation());
                    Trigger(true);
                }
            }
            if(Until==-1) Trigger(false);
            if(Until==-3){
                const auto& Hit=P->Wounds;
                UE_LOG(LogTemp,Display,TEXT("FIREFIGHT shot=%d hp=%d serial=%d region=%d accepted=%.3f speed=%.1f"),
                    I,P->Health,int32(Hit.Serial),int32(Hit.Region),Hero->LastAccepted,Strafe);
                if(Hero->LastAccepted<=LastShot || P->Health!=100-10*(I+1) || Hit.Serial!=Serial+1 ||
                   !Matches(Zones[I],Hit.Region) || Hit.Recent.IsEmpty()) return Stop(TEXT("weapon contact or region"));
                const auto& Event=Hit.Recent.Last();
                if(Event.Strength!=PulseStrength || Event.Region!=Hit.Region || (I==2 && Event.Support!=2))
                    return Stop(TEXT("Pulse strength or foot support"));
                Evidence+=FString::Printf(TEXT("frame=%d player Pulse region=%d opponentHP=%d serial=%d\n"),
                    Shots[I],int32(Hit.Region),P->Health,int32(Hit.Serial));
                ++Count;
            }
        }
        PC->SetControlRotation((P->GetActorLocation()+AimOffset-Hero->Eyes->GetComponentLocation()).Rotation());
        Capture();
        if(Step==Frames+2){
            if(!OpeningPassed(Pose) || FMath::Abs(Hips-Standing)>6. ||
               P->Health!=60 || Hero->Health!=90) return Stop(TEXT("reaction, recovery or health"));
            Evidence+=FString::Printf(TEXT("PASS frames=%d playerHP=90 opponentHP=60 speed=%.1f guard=%.3f step=%.3f knee=%.3f collapse=%.3f dropCm=%.2f followCm=%.2f finalCm=%.2f\n"),
                Frames,Strafe,Guard,PeakStep,Knee,Collapse,Drop,FollowTravel,Hips-Standing);
            if(!FFileHelper::SaveStringToFile(Evidence,*(Folder/TEXT("verified.txt")))) return Stop(TEXT("evidence"));
            return Stop();
        }
        ++Step;
    }
};

static FDelayedAutoRegisterHelper Register(EDelayedRegisterRunPhase::EndOfEngineInit,[]{
    const TCHAR* Args=FCommandLine::Get();
    if(!FParse::Param(Args,TEXT("FirefightProof")) || !FParse::Param(Args,TEXT("game")) ||
       !FParse::Param(Args,TEXT("RenderOffscreen")) || !FParse::Param(Args,TEXT("NoTeamBots"))) return;
    static FTake Take;
    Take.Tick=FWorldDelegates::OnWorldPreActorTick.AddRaw(&Take,&FTake::Direct);
    FCoreDelegates::OnEnginePreExit.AddLambda([]{FWorldDelegates::OnWorldPreActorTick.Remove(Take.Tick);});
});
}
#endif
