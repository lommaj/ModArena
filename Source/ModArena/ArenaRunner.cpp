#include "ArenaMode.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Net/UnrealNetwork.h"

void FArenaRules::Load(const FString& Profile)
{
    if(Profile.IsEmpty() || Profile.Len()>40) return;
    for(TCHAR C:Profile) if(!FChar::IsAlnum(C) && C!='_' && C!='-') return;
    FString Text;
    if(!FFileHelper::LoadFileToString(Text,*(FPaths::ProjectDir()/TEXT("Mods")/(Profile+TEXT(".ini"))))) return;
    FConfigFile Config;
    Config.ProcessInputFileContents(Text,Profile);
    auto Read=[&](const TCHAR* Name,float& V,float Min,float Max){
        float Value=0;
        if(Config.GetFloat(TEXT("Arena"),Name,Value) && FMath::IsFinite(Value)) V=FMath::Clamp(Value,Min,Max);
    };
    Read(TEXT("Speed"),Speed,350,1600);
    Read(TEXT("Gravity"),Gravity,.5f,4);
    Read(TEXT("JumpSpeed"),JumpSpeed,300,1100);
    Read(TEXT("AirAccel"),AirAccel,.2f,6);
    Read(TEXT("GroundAccel"),GroundAccel,3,25);
    Read(TEXT("Friction"),Friction,1,12);
    Read(TEXT("Fov"),Fov,80,125);
    Read(TEXT("Spray"),Spray,.1f,3);
    Read(TEXT("BotDelay"),BotDelay,.7f,8);
    float Limit=Goal;
    Read(TEXT("Goal"),Limit,1,99);
    Goal=FMath::RoundToInt(Limit);
    Title=Profile.ToUpper();
}

void AArenaState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AArenaState,Rules);
    DOREPLIFETIME(AArenaState,Layout);
    DOREPLIFETIME(AArenaState,FreeRun);
    DOREPLIFETIME(AArenaState,Frags);
    DOREPLIFETIME(AArenaState,Deaths);
    DOREPLIFETIME(AArenaState,Elapsed);
}

// Limit acceleration along the input direction. Preserve orthogonal momentum.
FVector UArenaMovement::Accelerate(FVector V,FVector Wish,bool Ground,float Dt,const FArenaRules& R,FVector* Mean)
{
    const FVector Dir=Wish.GetSafeNormal2D();
    // Only subdivide the math. Unreal still handles the sweep, steps and floor once
    // per movement update. In air PhysFalling already uses the mean velocity.
    const int32 Steps=Ground?FMath::Clamp(FMath::CeilToInt(Dt*1200.f),1,120):1;
    const double H=double(Dt)/Steps;
    const double Threshold=R.Speed*.31;
    const double Decay=Ground?FMath::Exp(-R.Friction*H):1.;
    FVector Sum=FVector::ZeroVector;
    for(int32 I=0;I<Steps;++I){
        const FVector Before=V;
        const double Speed=V.Size2D();
        if(Ground && Speed>0){
            // Above the control speed drag is proportional. Below it, brake at
            // constant acceleration until rest, without reversing direction.
            const double Retain=Speed>Threshold?Decay:FMath::Max(0.,1.-Threshold*R.Friction*H/Speed);
            V.X*=Retain;
            V.Y*=Retain;
        }
        const double Room=R.Speed-FVector::DotProduct(V,Dir);
        if(Room>0) V+=Dir*FMath::Min(Room,R.Speed*(Ground?R.GroundAccel:R.AirAccel)*H);
        Sum+=Before+V;
    }
    if(Mean) *Mean=Sum/(2.*Steps);
    return V;
}

void UArenaMovement::MaintainHorizontalGroundVelocity()
{
    Super::MaintainHorizontalGroundVelocity();
    if(!bGroundStep) return;
    bGroundStep=false;
    // PhysWalking reconstructs velocity from the distance it actually swept.
    // Keep that collision response if a wall or step changed the requested move.
    if(!bJustTeleported && IsMovingOnGround() && Velocity.Equals(PlannedMean,.001))
        Velocity=PlannedEnd;
}

void UArenaMovement::CalcVelocity(float Dt,float Friction,bool Fluid,float Brake)
{
    const auto* State=GetWorld()->GetGameState<AArenaState>();
    if(!State || (!IsMovingOnGround() && !IsFalling()) || HasAnimRootMotion()){
        Super::CalcVelocity(Dt,Friction,Fluid,Brake);
        return;
    }
    bGroundStep=IsMovingOnGround();
    if(bGroundStep){
        PlannedEnd=Accelerate(Velocity,Acceleration,true,Dt,State->Rules,&PlannedMean);
        Velocity=PlannedMean;
    }else{
        Velocity=Accelerate(Velocity,Acceleration,false,Dt,State->Rules);
    }
}

AArenaRunner::AArenaRunner(const FObjectInitializer& Init)
 :Super(Init.SetDefaultSubobjectClass<UArenaMovement>(ACharacter::CharacterMovementComponentName))
{
    GetCapsuleComponent()->InitCapsuleSize(34,88);
    Eyes=CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    Eyes->SetupAttachment(GetCapsuleComponent());
    Eyes->SetRelativeLocation({0,0,66});
    Eyes->bUsePawnControlRotation=true;
    auto& PP=Eyes->PostProcessSettings;
    PP.bOverride_AutoExposureMinBrightness=PP.bOverride_AutoExposureMaxBrightness=true;
    PP.AutoExposureMinBrightness=PP.AutoExposureMaxBrightness=0;
    PP.bOverride_MotionBlurAmount=true; PP.MotionBlurAmount=0;
    PP.bOverride_BloomIntensity=true; PP.BloomIntensity=.48f;
    auto* Move=GetCharacterMovement();
    Move->AirControl=1;
    Move->AirControlBoostMultiplier=1;
    Move->MaxAcceleration=10000;
    Move->MaxStepHeight=42;
    Move->MaxSimulationTimeStep=.0125f;
    Move->MaxSimulationIterations=24;
    Move->bUseFlatBaseForFloorChecks=true;
    Move->bOrientRotationToMovement=false;
    bUseControllerRotationYaw=true;
}

void AArenaRunner::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AArenaRunner,Health);
}

void AArenaRunner::ServerPulse_Implementation(bool Heavy)
{
    auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
    float Now=GetWorld()->GetTimeSeconds();
    if(!Mode || Now<LastAccepted || Health<=0) return;
    LastAccepted=Now+(Heavy?.65f:.14f);
    Mode->Pulse(this,Heavy);
}

void AArenaRunner::SetFieldCamera(bool Enabled)
{
    bFieldCamera=Enabled;
    auto& P=Eyes->PostProcessSettings;
    // Optical treatment only. Leave the projection, camera transform and mouse input alone.
    P.bOverride_ColorContrast=P.bOverride_ColorSaturation=P.bOverride_ColorGain=Enabled;
    P.bOverride_VignetteIntensity=P.bOverride_SceneFringeIntensity=P.bOverride_FilmGrainIntensity=Enabled;
    P.ColorContrast=FVector4(1.,1.,1.,1.09);
    P.ColorSaturation=FVector4(1.,1.,1.,.84);
    P.ColorGain=FVector4(.965,1.,1.038,1.);
    P.VignetteIntensity=.51f;
    P.SceneFringeIntensity=.58f;
    P.FilmGrainIntensity=.21f;
    P.BloomIntensity=Enabled?.68f:.48f;
}

namespace { const TCHAR* ViewSection=TEXT("ModArena.View"); }

void AArenaRunner::LoadViewSettings(bool Test)
{
    bool Field=!Test || FParse::Param(FCommandLine::Get(),TEXT("FieldCamera"));
    if(!Test){
        GConfig->GetBool(ViewSection,TEXT("Field"),Field,GGameUserSettingsIni);
        GConfig->GetBool(ViewSection,TEXT("InvertPitch"),bInvertPitch,GGameUserSettingsIni);
        GConfig->GetFloat(ViewSection,TEXT("Sensitivity"),LookScale,GGameUserSettingsIni);
        GConfig->GetFloat(ViewSection,TEXT("Fov"),PlayerFov,GGameUserSettingsIni);
        if(!FMath::IsFinite(LookScale)) LookScale=1.7f;
        LookScale=FMath::Clamp(LookScale,.1f,5.f);
        if(!FMath::IsFinite(PlayerFov) || PlayerFov<80 || PlayerFov>125) PlayerFov=0;
    }
    SetFieldCamera(Field);
    UE_LOG(LogTemp,Display,TEXT("VIEW field=%d fovOverride=%.0f"),Field,PlayerFov);
}

void AArenaRunner::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* State=GetWorld()->GetGameState<AArenaState>();
    if(!State) return;
    const auto& R=State->Rules;
    auto* Move=GetCharacterMovement();
    Move->MaxWalkSpeed=R.Speed;
    Move->GravityScale=R.Gravity;
    Move->JumpZVelocity=R.JumpSpeed;
    Eyes->SetFieldOfView(PlayerFov>0?PlayerFov:R.Fov);
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC || !PC->IsLocalController()) return;
    Flash=FMath::Max(Flash-Dt,0.f); Confirm=FMath::Max(Confirm-Dt,0.f); Hurt=FMath::Max(Hurt-Dt,0.f);
    if(bPractice) return;
    auto Key=[&](FKey K){return PC->WasInputKeyJustPressed(K);};
    SettingsTimer=FMath::Max(0.f,SettingsTimer-Dt);
    if(Key(EKeys::F7)) bCleanView=!bCleanView;
    if(Key(EKeys::F8)) SettingsTimer=SettingsTimer>0?0.f:12.f;
    const int ViewStep=int(Key(EKeys::RightBracket))-int(Key(EKeys::LeftBracket));
    const int LookStep=int(Key(EKeys::Equals))-int(Key(EKeys::Hyphen));
    if(Key(EKeys::F6) || ViewStep || LookStep || Key(EKeys::I) || Key(EKeys::BackSpace)){
        if(Key(EKeys::F6)) SetFieldCamera(!bFieldCamera);
        if(Key(EKeys::I)) bInvertPitch=!bInvertPitch;
        if(ViewStep) PlayerFov=FMath::Clamp((PlayerFov>0?PlayerFov:R.Fov)+2*ViewStep,80.f,125.f);
        LookScale=FMath::Clamp(LookScale+.1f*LookStep,.1f,5.f);
        if(Key(EKeys::BackSpace)){
            PlayerFov=0;
            LookScale=1.7f;
            bInvertPitch=false;
            SetFieldCamera(true);
        }
        SettingsTimer=Key(EKeys::F6)?2.5f:6.f;
        if(!FParse::Param(FCommandLine::Get(),TEXT("ArenaTest"))){
            GConfig->SetBool(ViewSection,TEXT("Field"),bFieldCamera,GGameUserSettingsIni);
            GConfig->SetBool(ViewSection,TEXT("InvertPitch"),bInvertPitch,GGameUserSettingsIni);
            GConfig->SetFloat(ViewSection,TEXT("Sensitivity"),LookScale,GGameUserSettingsIni);
            GConfig->SetFloat(ViewSection,TEXT("Fov"),PlayerFov,GGameUserSettingsIni);
            GConfig->Flush(false,GGameUserSettingsIni);
        }
    }
    const bool NextMap=Key(EKeys::F4), SwitchRules=Key(EKeys::F3), ChangePractice=Key(EKeys::F5);
    const bool StartLab=Key(EKeys::F2);
    if(Key(EKeys::R) || NextMap || SwitchRules || ChangePractice || StartLab){
        const auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
        if(!Mode) return;
        FString Map=State->Layout, Profile=R.Title;
        if(NextMap) Map=Map==TEXT("Foundry")?TEXT("PumpHouse"):(Map==TEXT("PumpHouse")?TEXT("Spillway"):TEXT("Foundry"));
        if(SwitchRules) Profile=Profile==TEXT("ORBIT")?TEXT("Foundry"):TEXT("Orbit");
        const FString Options=FString::Printf(TEXT("?Arena=%s?Profile=%s?Practice=%d"),*Map,*Profile,State->FreeRun!=ChangePractice);
        const bool BuiltIn=NextMap || SwitchRules || StartLab;
        const FString Class=StartLab?TEXT("/Script/ModArena.GoreLab"):(BuiltIn?FString(TEXT("/Script/ModArena.ArenaMode")):Mode->GetClass()->GetPathName());
        const FName Level=BuiltIn?FName(TEXT("/Engine/Maps/Entry")):FName(*UGameplayStatics::GetCurrentLevelName(this));
        UGameplayStatics::OpenLevel(this,Level,true,TEXT("game=")+Class+Options);
        return;
    }
    if(Key(EKeys::Escape) && GetWorld()->WorldType==EWorldType::Game){PC->ConsoleCommand(TEXT("quit"));return;}
    if(State->Frags>=R.Goal) return;
    float X=0,Y=0;
    PC->GetInputMouseDelta(X,Y);
    FRotator View=PC->GetControlRotation().GetNormalized();
    View.Yaw+=X*LookScale;
    View.Pitch=FMath::Clamp(View.Pitch+Y*LookScale*(bInvertPitch?-1.f:1.f),-87.,87.);
    PC->SetControlRotation(View);
    auto Down=[&](FKey K){return int(PC->IsInputKeyDown(K));};
    FRotator Facing(0,View.Yaw,0);
    AddMovementInput(Facing.Vector(),Down(EKeys::W)-Down(EKeys::S));
    AddMovementInput(Facing.RotateVector(FVector::RightVector),Down(EKeys::D)-Down(EKeys::A));
    if(Down(EKeys::SpaceBar) && Move->IsMovingOnGround()) Jump(); else StopJumping();
    NextPulse-=Dt;
    bool Heavy=Down(EKeys::RightMouseButton)!=0;
    if(NextPulse<=0 && (Heavy || Down(EKeys::LeftMouseButton))){
        Flash=.085f;
        NextPulse=Heavy?.67f:.15f;
        ServerPulse(Heavy);
    }
}
