#include "ArenaMode.h"
#include "GoreLab.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWaveProcedural.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"

namespace {
void SoundCue(UWorld* World,float Hz,float Length,float Noise)
{
    if(!World->AllowAudioPlayback()) return;
    constexpr int Rate=24000;
    TArray<int16> PCM;
    FRandomStream Rand(314);
    for(int i=0;i<int(Rate*Length);++i){
        float T=float(i)/Rate, Life=T/Length;
        float Tone=FMath::Sin(2*PI*Hz*T*(1-.39f*Life));
        PCM.Add(int16((Tone*(1-Noise)+Noise*Rand.FRandRange(-1.f,1.f))*FMath::Exp(-5*Life)*14500));
    }
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Rate); Wave->NumChannels=1; Wave->Duration=Length;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*2);
    if(auto* Audio=UGameplayStatics::SpawnSound2D(World,Wave,.5f)) Audio->StopDelayed(Length+.02f);
}
}

void AArenaMode::AddOpponent(FVector Start)
{
    if(Match->FreeRun) return;
    auto* Bot=GetWorld()->SpawnActor<AImpactRig>(RigClass);
    Bot->Origin=Start;
    Bot->Intensity=Match->Rules.Spray;
    int Index=Bots.Add(Bot);
    Stats.AddDefaulted();
    RespawnBot(Index);
}

void AArenaMode::RespawnBot(int32 Index)
{
    AImpactRig* Bot=Bots[Index];
    Bot->Model=Index%2;
    Bot->Rebuild();
    Bot->Body->SetCollisionResponseToChannel(ECC_Pawn,ECR_Ignore);
    if(Index>0) Bot->Body->PlayAnimation(Strafe,true);
    Stats[Index]={100,0,2.f+.65f*Index};
}

int32 AArenaMode::ImpactDamage_Implementation(FName Joint,bool Heavy)
{
    return Joint=="head"?110:(Heavy?105:36);
}

void AArenaMode::Pulse(AArenaRunner* Who,bool Heavy)
{
    if(!Match || Match->Frags>=Match->Rules.Goal) return;
    FVector Start=Who->Eyes->GetComponentLocation();
    FVector Aim=Who->GetControlRotation().Vector();
    FHitResult Hit;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(Pulse),false,Who);
    GetWorld()->LineTraceSingleByChannel(Hit,Start,Start+Aim*8000,ECC_Visibility,Q);
    const FVector From=Start+Who->GetControlRotation().RotateVector({45,17,-16});
    const FVector End=Hit.bBlockingHit?Hit.ImpactPoint:Start+Aim*4000;
    if(!Trail) Trail=Panel(From,FVector(1),FLinearColor::White,6,false);
    Trail->SetWorldLocationAndRotation((From+End)*.5,(End-From).Rotation());
    const double Width=Heavy?.026:.009;
    Trail->SetWorldScale3D({(End-From).Size()/100,Width,Width});
    Trail->SetVisibility(true);
    Trail->SetVectorParameterValueOnMaterials(TEXT("Tint"),Heavy?FVector(1,.26,.04):FVector(.08,.77,1));
    TrailTime=Heavy?.102f:.055f;
    SoundCue(GetWorld(),Heavy?155:460,Heavy?.32f:.14f,.39f);
    const int Id=Bots.IndexOfByKey(Cast<AImpactRig>(Hit.GetActor()));
    if(Id==INDEX_NONE || Hit.BoneName.IsNone()) return;
    AImpactRig* Rig=Bots[Id];
    auto& S=Stats[Id];
    const FName Joint=Rig->SelectJoint(Hit.BoneName);
    bool Alive=S.HP>0;
    int Damage=FMath::Clamp(ImpactDamage(Joint,Heavy),0,500);
    S.HP-=Damage;
    Rig->Strike(Hit.BoneName,Hit.ImpactPoint,Heavy || S.HP<=0);
    Who->Confirm=.17f;
    if(!Alive || S.HP>0) return;
    if(Heavy && Joint.IsNone()){
        for(FName Extra:{FName("upperarm_r"),FName("upperarm_l"),FName("head")})
            Rig->Strike(Extra,Hit.ImpactPoint,true);
    }
    Rig->Collapse(Aim*(Heavy?485:260)+FVector(0,0,175));
    S.Respawn=3.25f;
    Match->Frags++;
    OnFrag(Match->Frags);
    if(Match->Frags>=Match->Rules.Goal) OnRoundComplete();
    SoundCue(GetWorld(),980,.22f,.15f);
}

void AArenaMode::SimulateBots(float Dt)
{
    const FVector Player=Runner->GetActorLocation();
    const float Now=Match->Elapsed;
    for(int i=0;i<Bots.Num();++i){
        auto& S=Stats[i];
        AImpactRig* Rig=Bots[i];
        if(S.HP<=0){
            S.Respawn-=Dt;
            if(S.Respawn<=0) RespawnBot(i);
            continue;
        }
        FVector Pos=Rig->Origin;
        if(i>0){
            const float Angle=Now*(1.3f+.12f*i)+i*2;
            Pos.Y+=FMath::Sin(Angle)*(i==3?515:175);
            Rig->Body->SetPlayRate(FMath::Cos(Angle)>0?-1.f:1.f);
        }
        FVector Dir=Player-Pos;
        Rig->Body->SetWorldLocationAndRotation(Pos,FRotator(0,Dir.Rotation().Yaw-90,0));
        S.Next-=Dt;
        if(S.Next>0) continue;
        S.Next=Match->Rules.BotDelay+.2f*i;
        FVector Hand=Pos+FVector(0,0,120);
        FVector V=(Player-Hand).GetSafeNormal();
        auto* Orb=Panel(Hand+V*55,FVector(24),{1,.095f,.01f},12,false);
        Orb->SetStaticMesh(Sphere);
        Orbs.Add({Orb,V*565,5});
    }
    for(int i=Orbs.Num()-1;i>=0;--i){
        auto& Orb=Orbs[i];
        FVector A=Orb.Visual->GetComponentLocation(), B=A+Orb.Velocity*Dt;
        Orb.TTL-=Dt;
        FHitResult Hit;
        FCollisionQueryParams Params;
        for(AImpactRig* Bot:Bots) Params.AddIgnoredActor(Bot);
        bool Blocked=GetWorld()->LineTraceSingleByChannel(Hit,A,B,ECC_Visibility,Params);
        bool Touched=FMath::PointDistToSegment(Player,A,B)<55;
        if(Touched && (!Blocked || Hit.GetActor()==Runner)){
            Runner->Health-=14;
            Runner->Hurt=.32f;
            SoundCue(GetWorld(),82,.24f,.45f);
            if(Runner->Health<=0){
                Match->Deaths++;
                Runner->Health=100;
                Runner->GetCharacterMovement()->StopMovementImmediately();
                Runner->SetActorLocation(Spawn);
                Runner->GetController()->SetControlRotation(FRotator(-4,0,0));
            }
        }
        if(Orb.TTL<=0 || Blocked || Touched){
            Orb.Visual->DestroyComponent();
            Orbs.RemoveAtSwap(i);
        }else Orb.Visual->SetWorldLocation(B);
    }
}

void AArenaMode::Tick(float Dt)
{
    Super::Tick(Dt);
    if(!Runner || !Match) return;
    if(TrailTime>0 && (TrailTime-=Dt)<=0 && Trail) Trail->SetVisibility(false);
    if(CourseTest){ RunCourse(Dt); return; }
    if(PhotoTest){ Survey(Dt); return; }
    if(Automated) RunChecks(Dt);
    if(Match->Frags>=Match->Rules.Goal) return;
    Match->Elapsed+=Dt;
    const FVector Loc=Runner->GetActorLocation();
    PadDelay-=Dt;
    for(FVector Pad:Pads){
        if(PadDelay<=0 && Loc.Z<Pad.Z+120 && FVector::Dist2D(Loc,Pad)<115){
            Runner->LaunchCharacter({Runner->GetVelocity().X*.4f,FMath::Sign(Pad.Y)*480,1270},true,true);
            SoundCue(GetWorld(),690,.42f,.08f);
            PadDelay=.7f;
        }
    }
    if(HealthItem){
        PickupTime-=Dt;
        if(HealthItem->IsVisible()!=(PickupTime<=0)) HealthItem->SetVisibility(PickupTime<=0,true);
        HealthItem->SetWorldRotation(FRotator(0,Match->Elapsed*49,0));
        if(PickupTime<=0 && Runner->Health<100 && FVector::Dist(Loc,HealthItem->GetComponentLocation())<100){
            Runner->Health=FMath::Min(100,Runner->Health+35);
            PickupTime=9;
            HealthItem->SetVisibility(false,true);
            SoundCue(GetWorld(),1150,.38f,.02f);
        }
    }
    SimulateBots(Dt);
}

void AArenaMode::RunChecks(float Dt)
{
    CheckTime+=Dt;
    if(CheckTime<.4f) return;
    CheckTime=0;
    UE_LOG(LogTemp,Display,TEXT("ARENA check %d at %s score=%d"),Stage,*Runner->GetActorLocation().ToString(),Match->Frags);
    if(FParse::Param(FCommandLine::Get(),TEXT("ArenaShots")) && (Stage==0 || Stage==2 || Stage==6))
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Arena%d.png"),Stage),true,false);
    auto Input=[&](const FKey& Key,bool Down){
        auto* PC=CastChecked<APlayerController>(Runner->GetController());
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    switch(Stage++){
    case 0:{
        auto& R=Match->Rules;
        FVector V=UArenaMovement::Accelerate({R.Speed,0,0},{0,1,0},false,.01f,R);
        if(V.Size2D()<=R.Speed || !Runner->GetCharacterMovement()->IsMovingOnGround() || Bots.Num()!=4)
            UE_LOG(LogTemp,Error,TEXT("ARENA movement or spawn failed"));
        break;
    }
    case 1: Runner->ServerPulse(true); break;
    case 2:
        if(Match->Frags!=1 || !Bots[0]->Fallen) UE_LOG(LogTemp,Error,TEXT("ARENA impact failed"));
        Runner->Jump();
        break;
    case 3:
        if(Runner->GetActorLocation().Z<115) UE_LOG(LogTemp,Error,TEXT("ARENA jump failed"));
        Runner->StopJumping(); Runner->SetActorLocation(Pads[0]+FVector(0,0,94));
        break;
    case 4:
        if(Runner->GetActorLocation().Z<260) UE_LOG(LogTemp,Error,TEXT("ARENA pad failed"));
        break;
    case 5: Runner->GetCharacterMovement()->StopMovementImmediately(); Runner->SetActorLocation(Spawn); break;
    case 6:
        Runner->bPractice=false;
        // Exercise the local view controls without saving over player preferences.
        Runner->SetFieldCamera(false);
        Input(EKeys::F6,true);
        Input(EKeys::F7,true);
        Input(EKeys::W,true);
        break;
    case 7:
        if(!Runner->bFieldCamera || !Runner->bCleanView ||
           !Runner->Eyes->GetComponentRotation().Equals(Runner->GetControlRotation(),.1) ||
           !FMath::IsNearlyEqual(Runner->Eyes->FieldOfView,Match->Rules.Fov))
            UE_LOG(LogTemp,Error,TEXT("ARENA camera toggle or aim failed"));
        Input(EKeys::F6,false);
        Input(EKeys::F7,false);
        Input(EKeys::LeftBracket,true);
        Input(EKeys::I,true);
        Input(EKeys::Hyphen,true);
        if(Runner->GetVelocity().Size2D()<Match->Rules.Speed*.85f)
            UE_LOG(LogTemp,Error,TEXT("ARENA forward input failed"));
        Input(EKeys::W,false);
        Input(EKeys::SpaceBar,true);
        break;
    case 8:
        if(!Runner->bInvertPitch || !FMath::IsNearlyEqual(Runner->LookScale,1.6f) ||
           !FMath::IsNearlyEqual(Runner->Eyes->FieldOfView,FMath::Max(80.f,Match->Rules.Fov-2.f)))
            UE_LOG(LogTemp,Error,TEXT("ARENA view controls failed"));
        Input(EKeys::LeftBracket,false);
        Input(EKeys::I,false);
        Input(EKeys::Hyphen,false);
        Input(EKeys::F7,true);
        Input(EKeys::BackSpace,true);
        if(Runner->GetActorLocation().Z<115)
            UE_LOG(LogTemp,Error,TEXT("ARENA jump input failed"));
        Input(EKeys::SpaceBar,false);
        Runner->GetCharacterMovement()->StopMovementImmediately();
        Runner->Health=45;
        Runner->SetActorLocation(HealthItem->GetComponentLocation()+FVector(0,0,27));
        break;
    case 9:
        Input(EKeys::F7,false);
        Input(EKeys::BackSpace,false);
        if(Runner->bCleanView || Runner->bInvertPitch || Runner->PlayerFov!=0 ||
           !FMath::IsNearlyEqual(Runner->LookScale,1.7f))
            UE_LOG(LogTemp,Error,TEXT("ARENA view reset failed"));
        Runner->bPractice=true;
        if(PickupTime<=0 || Runner->Health<=45 || HealthItem->IsVisible())
            UE_LOG(LogTemp,Error,TEXT("ARENA pickup failed"));
        Runner->SetActorLocation(Spawn);
        break;
    case 11:
        if(Stats[0].HP<=0) UE_LOG(LogTemp,Error,TEXT("ARENA respawn failed"));
        UE_LOG(LogTemp,Display,TEXT("ARENA complete"));
        FPlatformMisc::RequestExit(false); break;
    }
}
