#include "ArenaMechanism.h"
#include "ArenaActionPath.h"
#include "ArenaCatalog.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"

namespace ArenaView
{
using ArenaCatalog::EForm;
static constexpr float PulseIdle=2.1f, PulsePeak=6.f;

FMechanism::FProfile FMechanism::Profile(EForm Form)
{
    if(Form==EForm::Tranquilizer) return {0,2.,.3,FVector::ZeroVector,FLinearColor(1.f,.27f,.035f),false};
    if(Form==EForm::Incendiary) return {0,3.6,.51,FVector::ZeroVector,FLinearColor(1.f,.27f,.035f),false};
    if(Form==EForm::Courier) return {0,2.,.105,FVector::ZeroVector,FLinearColor(1.f,.34191f,.03434f),false};
    // The Soldier's silver collar retracts along a fixed journal.
    if(Form==EForm::Anchor) return {0,2.4,.56,FVector::ZeroVector,FLinearColor(1.f,.39157f,.07036f),false};
    // The Warden carousel advances one pocket for either projectile.
    if(Form==EForm::Warden) return {1,60.,.52,FVector(0,0,-.38),FLinearColor(.035f,.8f,1.f),false};
    // Vortex retains its original half-second cycle on the lower drum axle.
    if(Form==EForm::Vortex) return {1,60.,.53,FVector(0,0,-4.8),FLinearColor(.0865f,.847f,1.f),false};
    if(Form==EForm::Pulse) return {0,2.2,.105,FVector::ZeroVector,FLinearColor(1.f,.27f,.035f),false,false,true};
    // Independent Glacier display. Keep the old travel and return timing.
    if(Form==EForm::Frost) return {0,3.8,.55,FVector::ZeroVector,FLinearColor(.16827f,.79130f,1.f),false,true};
    if(Form==EForm::Beam) return {0,6.,.64,FVector::ZeroVector,FLinearColor(.045f,.72f,1.f),false,true};
    switch(Form){
        // Authored separately from the bulk Atelier catalog.
        case EForm::Sleeve: return {0,1.4,.67,FVector::ZeroVector,FLinearColor(.03f,.85f,1.f),false,true};
        #include "ArmoryProfiles.inl"
        default: return {};
    }
}

void FMechanism::Remove(USceneComponent* Parent)
{
    if(!Parent) return;
    for(int32 I=Parent->GetNumChildrenComponents()-1;I>=0;--I){
        auto* Child=Parent->GetChildComponent(I);
        if(!IsValid(Child) || !Child->ComponentHasTag(TEXT("ArenaMechanism"))) continue;
        Child->DestroyComponent();
    }
}

UStaticMeshComponent* FMechanism::Mount(USceneComponent* Parent,UStaticMeshComponent* Stock,bool Camera,bool Held)
{
    Remove(Parent);
    if(!Stock || !Stock->GetStaticMesh()) return nullptr;
    const FString Path=ArenaActionPath(Stock->GetStaticMesh()->GetName());
    if(!FPackageName::DoesPackageExist(Path)) return nullptr;
    auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
    if(!Mesh) return nullptr;
    UStaticMesh* Feed=nullptr;
    const FString ReceiverPackage=Stock->GetStaticMesh()->GetOutermost()->GetName();
    const bool Courier=ReceiverPackage==ArenaSwiftStock;
    if(ReceiverPackage==ArenaMenderStock || Courier){
        const TCHAR* Extra=Courier?ArenaSwiftRight:ArenaMenderLower;
        if(!FPackageName::DoesPackageExist(Extra)) return nullptr;
        Feed=LoadObject<UStaticMesh>(nullptr,Extra);
        if(!Feed) return nullptr;
    }
    UStaticMesh* Pointer=nullptr;
    if(Stock->GetStaticMesh()->GetName()==TEXT("SM_Arc158")){
        Pointer=LoadObject<UStaticMesh>(nullptr,ArenaArcNeedle);
        if(!Pointer) return nullptr;
    }
    auto Add=[&](UStaticMesh* Asset,int32 Piece){
        auto* Component=NewObject<UStaticMeshComponent>(Parent->GetOwner());
        Component->ComponentTags.Add(TEXT("ArenaMechanism"));
        if(Piece==Right) Component->ComponentTags.Add(TEXT("ArenaRightFork"));
        if(Piece==Needle) Component->ComponentTags.Add(TEXT("ArenaDial"));
        if(Asset==Feed) Component->ComponentTags.Add(Courier?TEXT("ArenaSwiftRight"):TEXT("ArenaMenderLower"));
        Component->SetupAttachment(Parent);
        Component->SetStaticMesh(Asset);
        if(Piece==Right) Component->SetRelativeTransform(ArcPose(Right,0.));
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetGenerateOverlapEvents(false);
        Component->SetCanEverAffectNavigation(false);
        Component->SetOwnerNoSee(Held);
        Component->SetCastShadow(Stock->CastShadow);
        Component->SetAffectDynamicIndirectLighting(false);
        if(Camera){
            Component->SetOnlyOwnerSee(true);
            Component->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
            Component->SetVisibleInRayTracing(false);
            Component->SetLightingChannels(true,false,true);
        }
        return Component;
    };
    auto* Action=Add(Mesh,Left);
    const int32 Slot=Stock->GetMaterialIndex(TEXT("Ion"));
    if(Slot!=INDEX_NONE){
        if(Held) Stock->CreateDynamicMaterialInstance(Slot);
        // The removable beacon keeps its cyan bars independent of the amber cradle.
        if(Mesh->GetName()!=TEXT("SM_Translocator158_Action") && Action->GetMaterialIndex(TEXT("Ion"))!=INDEX_NONE)
            Action->SetMaterialByName(TEXT("Ion"),Stock->GetMaterial(Slot));
    }
    Action->RegisterComponent();
    if(Feed) Add(Feed,Left)->RegisterComponent();
    if(Pointer){
        Add(Mesh,Right)->RegisterComponent();
        Add(Pointer,Needle)->RegisterComponent();
    }
    return Action;
}

void FMechanism::Bind(USceneComponent* Parent,EForm Form)
{
    *this={};
    Tune=Profile(Form);
    HeatShield=Form==EForm::Flamethrower;
    Rime=Form==EForm::Frost;
    Swift=Form==EForm::Courier;
    VortexIndex=Form==EForm::Vortex;
    FluxWheel=Form==EForm::Flux;
    Selector=Form==EForm::M4A1S;
    Rotary=Form==EForm::Minigun;
    Weaver=Form==EForm::Weaver;
    MeterSize=Form==EForm::Wisp?6:Form==EForm::Vault?5:Form==EForm::Surge?3:0;
    if(Tune.Axis>=1 && Tune.Axis<=3) Age=0;
    if(!Parent) return;
    for(USceneComponent* Child:Parent->GetAttachChildren()){
        auto* Mesh=Cast<UStaticMeshComponent>(Child);
        if(!Mesh) continue;
        if(Mesh->ComponentHasTag(TEXT("ArenaRightFork"))) RightFork=Mesh;
        else if(Mesh->ComponentHasTag(TEXT("ArenaDial"))) Dial=Mesh;
        else if(Mesh->ComponentHasTag(TEXT("ArenaMenderLower"))){
            if(Form==EForm::Mender) SecondFeed=Mesh;
        }else if(Mesh->ComponentHasTag(TEXT("ArenaSwiftRight"))){
            if(Swift) SecondFeed=Mesh;
        }else if(Mesh->ComponentHasTag(TEXT("ArenaMechanism"))) Part=Mesh;
        if(Mesh->ComponentHasTag(TEXT("ArenaCollector"))){
            const int32 Slot=Mesh->GetMaterialIndex(TEXT("Ion"));
            if(Slot!=INDEX_NONE) Emitter=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Slot));
            if(Form==EForm::Beam && Emitter.IsValid()){
                const int32 Panel=Mesh->GetMaterialIndex(TEXT("Chassis_Glacier158"));
                if(Panel!=INDEX_NONE){
                    GlacierWindow=Mesh->CreateDynamicMaterialInstance(Panel);
                    if(GlacierWindow.IsValid()) GlacierWindow->SetScalarParameterValue(TEXT("EmissiveScale"),0.f);
                }
            }
            if(HeatShield && Emitter.IsValid()){
                const int32 Gust=Mesh->GetMaterialIndex(TEXT("IonBlast"));
                if(Gust!=INDEX_NONE) BlastEmitter=Mesh->CreateDynamicMaterialInstance(Gust);
            }
            if(Form==EForm::Chorus && Emitter.IsValid()){
                const int32 Lower=Mesh->GetMaterialIndex(TEXT("IonLower"));
                if(Lower!=INDEX_NONE) LowerBank=Mesh->CreateDynamicMaterialInstance(Lower);
            }
        }
    }
    if(SecondFeed.IsValid() && Part.IsValid()){
        Tune.Period=.105;
        Part->SetRelativeTransform(FTransform::Identity);
        SecondFeed->SetRelativeTransform(FTransform::Identity);
    }
    // These displays only consume the owner's utility state in the view model.
    // World meshes retain their authored symbol through firing and reloading.
    if(Form==EForm::Chime || Form==EForm::Veil || Form==EForm::Wrench || Form==EForm::Warden || Form==EForm::Anchor ||
        Form==EForm::Kite ||
        (Form==EForm::Mender && Parent->ComponentHasTag(TEXT("ArenaForm.injector")))) Emitter.Reset();
    // Only held collectors have a dynamic emitter. Pickups keep their authored level.
    if(Weaver) Spin(0.f,false);
    else if(HeatShield) SyncHeat(false);
    // A newly mounted emitter should match a fully recovered one. The
    // static pickup uses its own authored light level.
    else if(Rime && Emitter.IsValid())
        Emitter->SetVectorParameterValue(TEXT("Signal"),Tune.Light*ChargeLevel(Charge));
    else if(LowerBank.IsValid()) SyncBanks(0.f);
    else if(MeterSize) SyncMeter(0);
    else if(Tune.MatchCadence && Emitter.IsValid())
        Emitter->SetVectorParameterValue(TEXT("Signal"),Tune.Light*PulseIdle);
}

void FMechanism::SyncHeat(bool Subtle)
{
    const bool Gust=Airblast && HeatTime>0.f;
    const float Glow=FMath::Clamp(HeatTime/.075f,0.f,1.f);
    if(auto* FireLight=Emitter.Get())
        FireLight->SetVectorParameterValue(TEXT("Signal"),
            Tune.Light*(Gust?.012f:1.45f+(Subtle?.45f:2.25f)*Glow));
    if(auto* AirLight=BlastEmitter.Get())
        AirLight->SetVectorParameterValue(TEXT("Signal"),
            FLinearColor(.126f,.807f,1.f)*(Gust?(Subtle?1.9f:3.35f):.012f));
}

void FMechanism::SyncBanks(float Pulse)
{
    const float Peak=2.7f*FMath::Clamp(Pulse,0.f,1.f);
    if(auto* Top=Emitter.Get())
        Top->SetVectorParameterValue(TEXT("Signal"),Tune.Light*(.42f+(!LastLower || BeamShot?Peak:0.f)));
    if(auto* Bottom=LowerBank.Get())
        Bottom->SetVectorParameterValue(TEXT("Signal"),Tune.Light*(.42f+(LastLower || BeamShot?Peak:0.f)));
}

void FMechanism::SyncMeter(int32 Count)
{
    if(MeterSize && Emitter.IsValid())
        Emitter->SetVectorParameterValue(TEXT("Signal"),FLinearColor(float(FMath::Clamp(Count,0,MeterSize)),0,0));
}

void FMechanism::IndexWisp(FLoadCue Cue,bool Animate,float Interval)
{
    if(MeterSize!=6 || !Part.IsValid()) return;
    const FLoadCue Prior=PreviousLoad;
    PreviousLoad=Cue;
    if(!Animate){
        if(Active) Advance(0.f,0.,false);
        return;
    }
    // A release may be the only sample of the final load, or may repeat
    // the already indexed count. Grenades index once for all three lanes.
    const bool NewLoad=Prior.Released && !Cue.Released;
    const int32 Steps=Cue.Grenades?int32(!Prior.Grenades):
        int32(Cue.Count)-(NewLoad?0:int32(Prior.Count));
    if(Steps<=0){
        if(!Cue.Count && Prior.Count && !Prior.Released && Active){
            // Interrupted before release. Ease the unfinished step back to
            // its last detent, without a flash or a fabricated launch.
            const double At=TurnDegrees();
            IndexStroke=FMath::FloorToDouble(At/Tune.Stroke)*Tune.Stroke-At;
            Start=At;
            Age=0.;
            ShotPeriod=.15f;
        }
        return;
    }
    // Preserve the actual angle when an update arrives early. Include any
    // skipped levels if a late observer joins during a multi-unit load.
    const double At=TurnDegrees();
    const double Goal=(Active?Start+IndexStroke:At)+Steps*Tune.Stroke;
    Fire(Interval,true);
    IndexStroke=Goal-At;
}

void FMechanism::SyncCradle(bool Deployed)
{
    auto* Disc=Part.Get();
    const auto* MountPoint=Disc?Disc->GetAttachParent():nullptr;
    if(!MountPoint) return;
    // Keep the action mounted and indexing. Never unhide a hidden view or
    // change the collector, glove, owner visibility flags or pickup mesh.
    const bool Docked=!Deployed && MountPoint->IsVisible();
    if(Disc->IsVisible()!=Docked) Disc->SetVisibility(Docked);
}

float FMechanism::Spin(float Dt,bool Enabled)
{
    if(!Part.IsValid() || !Weaver) return 0.f;
    const float Demand=FMath::Clamp(SpinDemand,0.f,1.f);
    // The last sector means full spin. Clearing the input clears this
    // indicator immediately, even as the stationary housing surrounds a
    // coasting drum. An accepted alternate briefly powers all eight.
    const int32 Sectors=FMath::FloorToInt(8.f*Demand);
    if(auto* Led=Emitter.Get())
        Led->SetVectorParameterValue(TEXT("Signal"),FLinearColor(float(Sectors),0.f,0.f));
    if(!Enabled){
        RotorAngle=RotorSpeed=0.;
    }else{
        // Integrate the moving interval separately from the constant-speed
        // remainder. A long frame can contain the entire coast to rest.
        const double Step=FMath::Max(0.,double(Dt));
        const double Before=RotorSpeed;
        const double Ramp=FMath::Min(Step,FMath::Abs(double(Demand)-Before)/3.);
        RotorSpeed=FMath::FInterpConstantTo(Before,double(Demand),Step,3.);
        const double Turns=.5*(Before+RotorSpeed)*Ramp+RotorSpeed*(Step-Ramp);
        RotorAngle=FMath::Fmod(RotorAngle+Turns*745.,360.);
    }
    Active=RotorSpeed>0.;
    const FQuat Rotation(FVector::ForwardVector,FMath::DegreesToRadians(RotorAngle));
    Part->SetRelativeTransform(FTransform(Rotation,Tune.Pivot-Rotation.RotateVector(Tune.Pivot)));
    return float(RotorSpeed);
}

void FMechanism::FDrum::Step(double Seconds)
{
    // Integrate the ramp and the constant portion separately. A long tick
    // may pass both full speed and the end of the drive window.
    auto Travel=[this](double Dt,double Goal){
        if(Dt<=0.) return;
        const double Rate=Goal>Speed?2850.:1600.;
        const double Ramp=FMath::Abs(Goal-Speed)/Rate;
        const double End=Dt>=Ramp?Goal:Speed+(Goal>Speed?Rate:-Rate)*Dt;
        const double Rise=FMath::Min(Dt,Ramp);
        Angle=FMath::Fmod(Angle+.5*(Speed+End)*Rise+End*(Dt-Rise),360.);
        Speed=End;
    };
    const double Powered=FMath::Min(Seconds,Hold);
    Hold-=Powered;
    Travel(Powered,Target);
    Travel(Seconds-Powered,0.);
}

double FMechanism::TurnDegrees() const
{
    if(Rotary) return Drum.Angle;
    if(VortexIndex) return Start+IndexStroke*FMath::SmoothStep(0.,1.,Age);
    if(!FluxWheel) return Start+(MeterSize==6?IndexStroke:Tune.Stroke)*Age*(2.-Age);
    // Coast through the last 16%. At 20 Hz even the full revolution
    // advances less than half the 120-degree spacing between spokes.
    const double Tail=FMath::Max(0.,(Age-.84)/.16);
    return Start+(HeavyTurn?360.:Tune.Stroke)*(Age-.08*Tail*Tail)/.92;
}

void FMechanism::Fire(float Cooldown,bool Animate,bool Heavy)
{
    if(!Part.IsValid() || Weaver) return;
    // Both fast primaries can interrupt a longer mechanical cycle.
    if(HeatShield || Rime)
        SlideStart=Animate?FMath::Clamp(-Part->GetRelativeLocation().X,0.,Tune.Stroke):0.;
    if(HeatShield){
        Airblast=Heavy;
        HeatTime=Heavy?.30f:.155f;
        SyncHeat(!Animate);
        Age=Animate?0.:1.;
        Active=Animate;
        if(!Animate) Part->SetRelativeTransform(FTransform::Identity);
        return;
    }
    if(Rotary){
        if(!Animate){
            Advance(0.f,0.,false);
            return;
        }
        // Circuit uses the trigger's actual cooldown including Haste.
        // Limit to 26 degrees per 20 Hz frame so the six tubes never
        // appear to reverse. A lost cue must not restart the motor.
        ShotPeriod=Cooldown>0.f?Cooldown:(Heavy?.055f:.085f);
        Drum.Target=FMath::Clamp(25./ShotPeriod,240.,520.);
        Drum.Hold=2.*ShotPeriod+.05;
        Active=true;
        return;
    }
    // A missed sample at 20 Hz can separate adjacent cues by 100 ms.
    if(Tune.Axis==5){
        ArcSignal=1.f;
        ArcHold=Animate?.11:0.;
    }
    if(MeterSize) ShotPeriod=Cooldown>0.f?Cooldown:float(Tune.Period);
    if(LowerBank.IsValid()){
        BeamShot=Heavy;
        Subdued=!Animate;
        LastLower=NextLower;
        if(!Heavy) NextLower=!NextLower;
        ShotPeriod=Cooldown>0.f?Cooldown:(Heavy?.065f:.110f);
        // Hold across successive beam ticks, including 20 Hz spectators.
        // The cosmetic light also works with mechanical motion disabled.
        BankTime=Heavy?FMath::Max(.16f,ShotPeriod+.09f):.10f;
    }
    if(SecondFeed.IsValid()){
        // The server can choose the same Swift port on successive shots.
        // A retrigger before recovery must never leave the previous tab open.
        SecondActive=NextSecond;
        if(!Swift) NextSecond=!NextSecond;
        ShotPeriod=Cooldown>0.f?Cooldown:.115f;
        CycleElapsed=0.;
        Part->SetRelativeTransform(FTransform::Identity);
        SecondFeed->SetRelativeTransform(FTransform::Identity);
    }
    if(Tune.MatchCadence){
        ShotPeriod=Cooldown>0.f?Cooldown:.100f;
        CycleElapsed=0.;
    }
    if(Tune.Recharge){
        Charge=0.f;
        ChargePeriod=Cooldown>0.f?Cooldown:float(Tune.Period);
    }
    if(!Animate){
        if(Active) Advance(0.f,0.,false);
        return;
    }
    // Continue spinning from the actual angle on overlapping fire.
    if(VortexIndex){
        // An early cue carries any unfinished travel to the next pocket.
        // Use the current orientation so a network burst never snaps the rim.
        const double At=TurnDegrees();
        IndexStroke=Tune.Stroke+(Active?Start+IndexStroke-At:0.);
        Start=FMath::Fmod(At,360.);
        ShotPeriod=Cooldown;
    }else if(Tune.Axis>=1 && Tune.Axis<=3)
        Start=FMath::Fmod(TurnDegrees(),360.);
    // Resolve the interrupted turn with its original trigger before
    // selecting the stroke for this event.
    HeavyTurn=FluxWheel && Heavy;
    if(MeterSize==6) IndexStroke=Tune.Stroke;
    Active=true;
    Age=0;
}

FTransform FMechanism::ArcPose(int32 Piece,double Load)
{
    const bool Meter=Piece==Needle;
    const double Side=Piece==Right?1.:-1.;
    const FVector Pivot=Meter?FVector(-6.1,0.,-1.62):FVector(25.,Side*3.55,-1.41);
    const FQuat Turn(Meter?FVector::ForwardVector:FVector::UpVector,
        FMath::DegreesToRadians((Meter?64.:Side*3.)*FMath::Clamp(Load,0.,1.)));
    // Use an actual half-turn around the bore line for the opposite stalk.
    // A negative scale would flip the winding and the normal map.
    const FQuat Rotate=Piece==Right?Turn*FQuat(FVector::ForwardVector,UE_DOUBLE_PI):Turn;
    const FVector Authored=Piece==Right?FVector(25.,-3.55,-1.41):Pivot;
    return FTransform(Rotate,Pivot-Rotate.RotateVector(Authored));
}

FTransform FMechanism::Pose(double Reload) const
{
    if(HeatShield || Rime){
        const double Open=FMath::Lerp(SlideStart,Tune.Stroke,FMath::SmoothStep(0.,.27,Age));
        return FTransform(FVector(-Open*(1.-FMath::SmoothStep(.34,1.,Age)),0.,0.));
    }
    if(Tune.Axis==6){
        // The blade stays rigid. Only the free ends trail the wrist,
        // pass the resting angle and settle around their tie point.
        const double Degrees=Age>=1.?0.:Tune.Stroke*FMath::Sin(2.*UE_PI*Age)*(1.-Age);
        const FQuat Swing(FVector::RightVector,FMath::DegreesToRadians(Degrees));
        return FTransform(Swing,Tune.Pivot-Swing.RotateVector(Tune.Pivot));
    }
    if(Tune.Axis>=1 && Tune.Axis<=3){
        const FVector Axis=Tune.Axis==1?FVector::ForwardVector:Tune.Axis==2?FVector::RightVector:FVector::UpVector;
        // Scene components store a rotator. Compute the offset from that
        // same rotation so the cutting wheel stays centered near +/-90 pitch.
        const FQuat Requested(Axis,FMath::DegreesToRadians(TurnDegrees()));
        const FQuat Rotation=Requested.Rotator().Quaternion();
        return FTransform(Rotation,Tune.Pivot-Rotation.RotateVector(Tune.Pivot));
    }
    // Manual actions pause for recoil. Spring slides return as soon as the breech opens.
    const double Out=FMath::SmoothStep(Tune.Manual?.14:0.,Tune.Manual?.57:.27,Age);
    const double Back=FMath::SmoothStep(Tune.Manual?.66:.34,1.,Age);
    const double Rack=FMath::SmoothStep(.725,.795,Reload)-FMath::SmoothStep(.81,.895,Reload);
    const double Travel=Tune.Stroke*FMath::Max(Out-Back,Rack);
    if(Tune.Axis==7){
        const FQuat Hinge(FVector::ForwardVector,FMath::DegreesToRadians(-Travel));
        return FTransform(Hinge,Tune.Pivot-Hinge.RotateVector(Tune.Pivot));
    }
    return FTransform(Tune.Axis==4?FVector(0,0,-Travel):FVector(-Travel,0,0));
}

float FMechanism::Advance(float Dt,double Reload,bool Enabled)
{
    if(!Part.IsValid()) return 0.f;
    if(Weaver) return Spin(Dt,Enabled);
    if(HeatShield && HeatTime>0.f){
        HeatTime=FMath::Max(0.f,HeatTime-FMath::Max(Dt,0.f));
        SyncHeat(!Enabled);
    }
    if(Rotary){
        if(!Enabled) Drum={};
        else Drum.Step(FMath::Max(0.f,Dt));
        Active=Drum.Hold>0. || Drum.Speed>0.;
        Part->SetRelativeTransform(Pose(0.));
        const float Power=float(Drum.Speed/520.);
        if(auto* Led=Emitter.Get())
            Led->SetVectorParameterValue(TEXT("Signal"),Tune.Light*(2.6f+5.4f*Power));
        return Power;
    }
    if(LowerBank.IsValid() && BankTime>0.f){
        BankTime=FMath::Max(0.f,BankTime-FMath::Max(0.f,Dt));
        const float Bright=FMath::Min(1.f,BankTime/(BeamShot?.05f:.08f));
        SyncBanks(Bright*((Enabled && !Subdued)?1.f:.38f));
    }
    if(Tune.Axis==5){
        if(!Active && ArcSignal<=0.f) return 0.f;
        const double Step=FMath::Max(0.f,Dt);
        ArcSignal=FMath::Max(0.f,ArcSignal-float(Step)/.14f);
        const double Driven=Enabled?FMath::Min(ArcHold,Step):0.;
        ArcHold=Enabled?ArcHold-Driven:0.;
        ArcLoad=Enabled?FMath::Max(0.,FMath::Min(1.,ArcLoad+Driven/.075)-(Step-Driven)/Tune.Period):0.;
        Active=ArcLoad>0. || ArcHold>0.;
        Part->SetRelativeTransform(ArcPose(Left,ArcLoad));
        if(RightFork.IsValid()) RightFork->SetRelativeTransform(ArcPose(Right,ArcLoad));
        if(Dial.IsValid()) Dial->SetRelativeTransform(ArcPose(Needle,ArcLoad));
        if(auto* Led=Emitter.Get()) Led->SetVectorParameterValue(TEXT("Signal"),Tune.Light*DialLevel(FMath::Max(ArcSignal,float(ArcLoad))));
        return float(ArcLoad);
    }
    const bool Rack=Enabled && !HeatShield && Reload>.725 && Reload<.895;
    const bool Moving=Active || Rack || Racking;
    if(!Moving && Charge>=1.f) return 0.f;
    // A second camera query may arrive with no elapsed time. Preserve the
    // first-frame clamp and peak brightness until the next positive tick.
    const bool Feeds=SecondFeed.IsValid();
    const bool Timed=Tune.MatchCadence || Feeds;
    if(Timed && Enabled && Active && Dt<=0.f && CycleElapsed>0. && !Rack && !Racking)
        return SampledPulse;
    if(Charge<1.f) Charge=FMath::Min(1.f,Charge+FMath::Max(0.f,Dt)/ChargePeriod);
    Racking=Rack;
    const bool First=Timed && Active && Enabled && CycleElapsed==0.;
    if(Moving && !Enabled){
        Active=false;
        Age=(Tune.Axis>=1 && Tune.Axis<=3)?0.:1.;
        Start=0;
        Part->SetRelativeTransform(FTransform::Identity);
        if(Feeds) SecondFeed->SetRelativeTransform(FTransform::Identity);
    }else if(Moving){
        if(Active){
            if(Timed){
                const double Duration=Feeds?Tune.Period:FMath::Min(Tune.Period,.95*ShotPeriod);
                CycleElapsed+=FMath::Max(0.f,Dt);
                // Preserve one visible opening on slow displays without losing
                // elapsed time. The Pulse seats on the nearest frame. The
                // paired feeds have a fixed 105 ms stroke.
                const double End=CycleElapsed+(Feeds?1.e-7:.5*FMath::Max(0.f,Dt));
                Age=First?FMath::Min(.30,CycleElapsed/Duration):(End>=Duration?1.:CycleElapsed/Duration);
            }else{
                // Finish the full index before a fast primary (including Haste).
                const double StrokeTime=(MeterSize || LowerBank.IsValid() || (VortexIndex && ShotPeriod>0.f))?
                    FMath::Min(Tune.Period,.95*ShotPeriod):Tune.Period;
                Age=FMath::Min(1.,Age+FMath::Max(0.f,Dt)/StrokeTime);
            }
            Active=Age<1.;
        }
        const FTransform Stroke=Pose(Reload);
        if(Feeds){
            // The existing magazine beat seats both feeds together. It is
            // independent of the discharge count and never swaps the next tab.
            Part->SetRelativeTransform(!SecondActive || Rack?Stroke:FTransform::Identity);
            SecondFeed->SetRelativeTransform(SecondActive || Rack?Stroke:FTransform::Identity);
        }else Part->SetRelativeTransform(Stroke);
    }
    const float Pulse=First?1.f:(Active?float(FMath::Square(1.-Age)):0.f);
    SampledPulse=Pulse;
    // The glass frosts over on a real discharge and clears before the
    // 670 ms charge completes. The independent ready slit stays readable.
    if(auto* Glass=GlacierWindow.Get()){
        const float Frost=Enabled && Active?1.f-FMath::SmoothStep(.10f,.93f,Charge):0.f;
        Glass->SetScalarParameterValue(TEXT("EmissiveScale"),3.f*Frost);
    }
    if(auto* Led=Emitter.Get(); Led && !Selector && !MeterSize && !HeatShield && !LowerBank.IsValid()){
        const float Level=Tune.MatchCadence?FMath::Lerp(PulseIdle,PulsePeak,Pulse):
            (Tune.Recharge?ChargeLevel(Charge):2.6f+5.4f*Pulse);
        Led->SetVectorParameterValue(TEXT("Signal"),Tune.Light*Level);
    }
    return Pulse;
}
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaMechanismProof.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaVortexCycleTest,"ModArena.Gear.VortexCycle",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaVortexCycleTest::RunTest(const FString&)
{
    const auto& Row=ArenaCatalog::Base[5];
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Vortex test world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    const FVector Axle(12.,0.,-4.8);
    for(int32 View=0;View<3;++View){
        const bool Camera=View==0,Held=View==1;
        auto* Owner=World->SpawnActor<AActor>();
        if(!TestNotNull(TEXT("Vortex owner"),Owner)) return false;
        auto* Root=NewObject<USceneComponent>(Owner);
        Owner->SetRootComponent(Root);
        Root->RegisterComponent();
        auto* Body=NewObject<UStaticMeshComponent>(Owner);
        Body->SetupAttachment(Root);
        Body->ComponentTags.Add(TEXT("ArenaCollector"));
        Body->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Row.Collector));
        Body->SetOnlyOwnerSee(Camera);
        Body->SetOwnerNoSee(Held);
        Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Body->RegisterComponent();
        ArenaView::FMechanism Drive;
        auto* Drum=Drive.Mount(Root,Body,Camera,Held);
        if(!TestTrue(TEXT("Complete Vortex at rest"),Drum && ArenaMechanismProof::Complete(Root) &&
            Drum->GetRelativeTransform().Equals(FTransform::Identity))) return false;
        if(!Camera && !Held) continue; // Pickups mount without a shot clock.
        Drive.Bind(Root,Row.Form);
        if(!TestTrue(TEXT("Only the drum binds"),Drive.Part.Get()==Drum && !Drive.Active)) return false;
        for(int32 Hz:{20,60,144}){
            for(int32 Shot=1;Shot<=6;++Shot){
                const float Period=Shot<=2?.8f:Shot<=4?.8f*.74f:.2f;
                Drive.Fire(Period,true,Shot%2!=0);
                bool Valid=true;
                double Travel=0.;
                for(int32 I=0;I<FMath::CeilToInt(Period*Hz);++I){
                    const auto Before=Drum->GetRelativeTransform().TransformVector(FVector::RightVector);
                    Drive.Advance(1.f/Hz);
                    const auto Pose=Drum->GetRelativeTransform();
                    const auto After=Pose.TransformVector(FVector::RightVector);
                    const double Step=FMath::RadiansToDegrees(FMath::Atan2(
                        FVector::CrossProduct(Before,After).X,FVector::DotProduct(Before,After)));
                    Valid&=Step>=-.001 && Step<30. && Pose.TransformPosition(Axle).Equals(Axle,.001) &&
                        Body->GetRelativeTransform().Equals(FTransform::Identity);
                    Travel+=Step;
                    Drive.Advance(0.f);
                    Valid&=Drum->GetRelativeTransform().Equals(Pose,.001);
                }
                TestTrue(*FString::Printf(TEXT("Vortex %d Hz shot %d advances one pocket"),Hz,Shot),
                    Valid && !Drive.Active && FMath::IsNearlyEqual(Travel,60.,.001));
            }
            TestTrue(TEXT("Six shots complete one turn"),Drum->GetRelativeTransform().Equals(FTransform::Identity,.001));
        }
        Drive.Fire();
        Drive.Advance(.265f);
        const auto Mid=Drum->GetRelativeTransform();
        TestTrue(TEXT("Halfway through the original 530 ms cycle"),Drive.Active &&
            Mid.GetRotation().Equals(FQuat(FVector::ForwardVector,FMath::DegreesToRadians(30.)),.001));
        Drive.Fire();
        Drive.Advance(0.f);
        TestTrue(TEXT("Early shot keeps the current pose"),Mid.Equals(Drum->GetRelativeTransform(),.001));
        Drive.Advance(.54f);
        TestTrue(TEXT("Both shots finish on index"),!Drive.Active &&
            Drum->GetRelativeTransform().GetRotation().Equals(FQuat(FVector::ForwardVector,FMath::DegreesToRadians(120.)),.001));
        Drive.Fire();
        Drive.Advance(.05f);
        Drive.Advance(0.f,0.,false);
        TestTrue(TEXT("Reduced motion seats the drum"),!Drive.Active && Drum->GetRelativeTransform().Equals(FTransform::Identity));
    }
    return !HasAnyErrors();
}
#endif
