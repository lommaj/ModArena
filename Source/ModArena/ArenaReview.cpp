#include "ArenaMode.h"
#include "ArenaInstance.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
#include "Kismet/GameplayStatics.h"

// Opt-in test harness. Only the start of a route teleports. All legs use normal movement.
void AArenaMode::RunCourse(float Dt)
{
    if(Match->Layout=="Saltworks"){ RunSaltCourse(Dt); return; }
    const bool Indoor=Match->Layout==TEXT("PumpHouse");
    const bool Outdoor=Match->Layout==TEXT("Spillway");
    auto* Move=Runner->GetCharacterMovement();
    const FVector Pos=Runner->GetActorLocation();
    auto Begin=[&](FVector P){
        Move->StopMovementImmediately();
        Runner->SetActorLocation(P,false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Falling);
        Stage++; Leg=0; Lap=0;
        CheckTime=0; MaxZ=0; CourseFrames=0;
    };
    auto Fail=[&](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("COURSE %s stage=%d leg=%d pos=%s"),Why,Stage,Leg,*Pos.ToString());
        FPlatformMisc::RequestExit(false);
    };
#if WITH_EDITOR
    // A separate first-person pass for the phone review. Preserve the measured
    // course, saved settings and normal movement integration on both maps.
    if(FParse::Param(FCommandLine::Get(),TEXT("MovementFilm"))){
        if((!Indoor && !Outdoor) || !FMath::IsNearlyEqual(Dt,1.f/60.f,.00001f) ||
           !Runner->GetController() || GetNetMode()!=NM_Standalone){
            Fail(TEXT("film requires standalone arena at 60 Hz"));
            return;
        }
        // Spillway's lower culvert is too low for a full jump. Start on the service deck.
        if(Stage==0) Begin(Indoor?FVector(-920,1390,92):FVector(-570,1110,404));
        const int32 Frame=CourseFrames++-60;
        const double T=FMath::Clamp(Frame/300.,0.,1.);
        Runner->GetController()->SetControlRotation(FRotator(-6.,-67.-15.*FMath::Sin(T*UE_TWO_PI),0.));
        if(Frame<0) return;
        if(Frame<275){
            const float Sign=Frame>=84 && Frame<194?-1.f:1.f;
            Runner->AddMovementInput(FVector::ForwardVector,Sign);
        }
        if(Frame==23 || Frame==120 || Frame==212){
            if(!Move->IsMovingOnGround()){ Fail(TEXT("jump start")); return; }
            CheckTime=Pos.Z;
            MaxZ=0;
            Runner->Jump();
        }else Runner->StopJumping();
        MaxZ=FMath::Max(MaxZ,float(Pos.Z-CheckTime));
        if(Frame==82 || Frame==185 || Frame==274){
            if(MaxZ<80 || !Move->IsMovingOnGround() || (Frame==185?-1:1)*Move->Velocity.X<400){
                Fail(TEXT("missing jump, reversal or landing"));
                return;
            }
            ++Leg;
            UE_LOG(LogTemp,Display,TEXT("MOVEMENTFILM landing=%d height=%.1f speedX=%.1f"),Leg,MaxZ,Move->Velocity.X);
        }
        if(Frame<300 && Frame%2==0 && FApp::CanEverRender()){
            if(FScreenshotRequest::IsScreenshotRequested()){ Fail(TEXT("missed frame")); return; }
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Route%04d.png"),Frame/2),false,false);
        }
        if(Frame==304){
            UE_LOG(LogTemp,Display,TEXT("MOVEMENTFILM complete %s landings=%d"),*Match->Layout,Leg);
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
#endif
    Lap+=Dt;
    ++CourseFrames;
    if(Stage==0){
        if(Lap>.3f) Begin(Indoor?FVector(-1500,0,92):Spawn);
        return;
    }
    if(Lap>32){ Fail(TEXT("timeout")); return; }
    if(Lap<.15f) return;
    if(Stage==1){
        if(Lap<.93f){
            Runner->AddMovementInput(FVector::ForwardVector);
            MaxZ=FMath::Max(MaxZ,float(Move->Velocity.Size2D()));
        }else if(!Leg){
            // Measure at input release, after the last frame of forward motion.
            CheckTime=Pos.X;
            Leg=1;
        }else if(Move->Velocity.Size2D()<1){
            UE_LOG(LogTemp,Display,TEXT("METRIC speed=%.2f stop=%.2f"),MaxZ,Pos.X-CheckTime);
            if(MaxZ<Match->Rules.Speed*.98f){ Fail(TEXT("run speed")); return; }
            // Proportional drag down to 31% of speed, then linear braking to rest.
            const float Expected=.845f*Match->Rules.Speed/Match->Rules.Friction;
            if(FMath::Abs((Pos.X-CheckTime)-Expected)>.5){ Fail(TEXT("stopping distance")); return; }
            Begin({0,0,92});
        }
        return;
    }
    if(Stage==2){
        MaxZ=FMath::Max(MaxZ,float(Pos.Z-90.15));
        if(Move->IsMovingOnGround() && Lap-CheckTime>.12f){
            if(Leg==3){
                UE_LOG(LogTemp,Display,TEXT("METRIC hops=3 height=%.2f time=%.3f hz=%.2f"),MaxZ,Lap-.15f,CourseFrames/Lap);
                if(MaxZ<80){ Fail(TEXT("hop height")); return; }
                if(!Indoor && !Outdoor && FParse::Param(FCommandLine::Get(),TEXT("ArenaBenchmark"))){
                    Begin({-1100,-305,92});
                    return;
                }
                if(!Indoor && !Outdoor){ UE_LOG(LogTemp,Display,TEXT("COURSE complete")); FPlatformMisc::RequestExit(false); return; }
                Begin(Indoor?FVector(-1970,-1390,92):FVector(-2040,-1110,92));
                return;
            }
            Runner->Jump(); CheckTime=Lap; ++Leg;
        }else Runner->StopJumping();
        return;
    }
    if(Stage==5){
        if(Move->IsMovingOnGround()){
            if(Pos.Z>140){Fail(TEXT("missed drop"));return;}
            UE_LOG(LogTemp,Display,TEXT("COURSE complete"));
            FPlatformMisc::RequestExit(false);
        }else if(Lap-CheckTime>2) Fail(TEXT("landing timeout"));
        return;
    }
    const double X0=Indoor?-1970.:-2040.,X1=Indoor?1400.:2040.,Y=Indoor?1390.:1110.;
    const FVector Stable[]={{1100,-305,0},{1100,305,0},{-1100,305,0},{-1100,-305,0}};
    const FVector Loop[]={{X1,-Y,0},{X1,Y,0},{X0,Y,0},{X0,-Y,0}};
    const FVector Gallery[]={{-1970,-915,0},{-1970,-1390,0},{1970,-1390,0},{1970,1390,0},{-1970,1390,0},{-1970,0,0},{-1110,0,0}};
    const FVector Deck[]={{385,1534,0},{385,1110,0},{385,285,0}};
    const FVector* Route=!Indoor && !Outdoor?Stable:Stage==3?Loop:(Indoor?Gallery:Deck);
    const int Count=Stage==3?4:(Indoor?7:3);
    FVector To=Route[Leg]-Pos;
    MaxZ=FMath::Max(MaxZ,float(Pos.Z));
    if(To.Size2D()<45){
        UE_LOG(LogTemp,Display,TEXT("COURSE waypoint %d/%d at %s"),Stage,Leg,*Pos.ToString());
        if(!Indoor && !Outdoor && Leg<3 && FParse::Param(FCommandLine::Get(),TEXT("CourseCapture"))){
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("FoundryLap%d.png"),Leg),false,false);
        }
        if(++Leg==Count){
            UE_LOG(LogTemp,Display,TEXT("METRIC route=%d elapsed=%.3f highest=%.1f"),Stage,Lap-.15f,MaxZ);
            if(!Indoor && !Outdoor){
                UE_LOG(LogTemp,Display,TEXT("COURSE complete"));
                FPlatformMisc::RequestExit(false);
                return;
            }
            if((Stage==4 || Outdoor) && MaxZ<370){Fail(TEXT("missed upper level"));return;}
            if(Stage==3){ Begin(Indoor?FVector(-1030,-915,92):FVector(1270,1534,92)); return; }
            Stage=5; CheckTime=Lap;
            return;
        }
        // Switch input on the same tick. Coasting for one frame at each corner
        // changes the physical route with the render rate.
        To=Route[Leg]-Pos;
    }
    const FVector Heading=To.GetSafeNormal2D();
    Runner->GetController()->SetControlRotation(Heading.Rotation());
    Runner->AddMovementInput(Heading);
}

void AArenaMode::Survey(float Dt)
{
    if(FParse::Param(FCommandLine::Get(),TEXT("MapReview"))){
        const int32 Id=Match->Layout=="2Fort"?0:Match->Layout=="Well"?1:Match->Layout=="Saltworks"?2:-1;
        if(Id<0){UE_LOG(LogTemp,Error,TEXT("PREVIEW invalid room")); FPlatformMisc::RequestExit(false);return;}
        const int32 Frame=Stage++-80;
        if(Frame==0) UE_LOG(LogTemp,Display,TEXT("PREVIEW room %s"),*Match->Layout);
        const double Alpha=FMath::Clamp(double(Frame)/51.,0.,1.);
        const double Ease=Alpha*Alpha*(3.-2.*Alpha);
        const FVector At[]={FVector(-870.+790*Alpha,0,452),FVector(-1880.+300*Alpha,0,312),FVector(-1230.,-1060.,452)};
        const FRotator View[]={FRotator(-7.+Ease*4.,-28.+Ease*41.,0),FRotator(2.+Ease*7.,22.-Ease*40.,0),FRotator(-11.,-14.+Ease*48.,0)};
        Runner->GetCharacterMovement()->DisableMovement();
        Runner->SetActorLocation(At[Id],false,nullptr,ETeleportType::TeleportPhysics);
        Runner->GetController()->SetControlRotation(View[Id]);
        if(Frame>=0 && Frame<52){
            const FString Name=FString::Printf(TEXT("MapPreviewFrames/Frame%04d.png"),Id*52+Frame);
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Name,false,false);
        }else if(Frame==54){
            if(Id==2){
                UE_LOG(LogTemp,Display,TEXT("PREVIEW complete frames=156"));
                FPlatformMisc::RequestExit(false);
            }else{
                const FString Options=Id==0?TEXT("game=/Script/ModArena.ArenaMode?Arena=Well?Mode=CTF"):TEXT("game=/Script/ModArena.SaltRunMode?Arena=Saltworks");
                UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,Options);
            }
        }
        return;
    }
    struct FShot {FVector Eye; FRotator Look;};
    const FShot Pump[]={
        {{-1390,-170,92},{5,8,0}},{{-1660,-1280,392},{-14,32,0}},{{-1720,1390,92},{0,-5,0}}};
    const FShot Spill[]={
        {{-1510,120,92},{5,-10,0}},{{-948,-1070,402},{-9,32,0}},{{-1010,1110,92},{-2,-6,0}}};
    // Capsule centers along playable routes. Keep the regular two arena
    // surveys and MapReview's video sequence independent of these stills.
    const FShot Fort[]={
        {{-860,0,452},{-7,6,0}},{{-1690,1000,452},{-4,-25,0}},{{-2400,-880,540},{2,170,0}}};
    const FShot Cableworks[]={
        {{-1340,0,512},{-3,9,0}},{{-790,-1690,92},{3,12,0}},{{-1060,820,92},{3,-9,0}}};
    const FShot Saltworks[]={
        {{-1130,-1060,452},{-10,-12,0}},{{2030,-1790,92},{2,157,0}},{{830,1820,92},{-3,-148,0}}};
    const FShot Morpheus[]={
        {{-1760,-1580,760},{-16,35,0}},{{420,-1060,460},{-18,42,0}},{{-620,-240,340},{-8,-156,0}}};
    // A measurement pan is driven entirely by PanStudy. Do not teleport it
    // to the still cameras between phases or block rendering on PNG writes.
    static const bool MeasurePan=FParse::Param(FCommandLine::Get(),TEXT("MeasureRaster")) &&
        FParse::Param(FCommandLine::Get(),TEXT("PanStudy")) && FParse::Param(FCommandLine::Get(),TEXT("ArenaBenchmark"));
    if(MeasurePan){
#if !UE_BUILD_SHIPPING && !UE_SERVER
        if(!CheckTime){
            FString Probe;
            if(FParse::Value(FCommandLine::Get(),TEXT("ScaleProbe="),Probe)){
                FString UserDir,Actual=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
                FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir);
                FPaths::NormalizeDirectoryName(UserDir);
                FPaths::NormalizeDirectoryName(Actual);
                auto* Game=GetGameInstance<UArenaInstance>();
                if(!Game || UserDir.IsEmpty() || !Actual.Equals(UserDir/TEXT("Saved"),ESearchCase::IgnoreCase)){
                    UE_LOG(LogTemp,Error,TEXT("SCALE isolated test directory required"));
                    FPlatformMisc::RequestExit(false);
                    return;
                }
                const FString Before=Game->ScaleLabel();
                if(Probe=="Enable" || Probe=="Native" || Probe=="Disable" || Probe=="Locked"){
                    Runner->ToggleMenu();
                    Runner->SelectMenu(UArenaInstance::ScaleRow);
                    Runner->ToggleMenu();
                }
                UE_LOG(LogTemp,Display,TEXT("SCALE %s before=[%s] after=[%s] screen=%.1f"),*Probe,*Before,*Game->ScaleLabel(),
                    IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"))->GetFloat());
                if(!FApp::CanEverRender() || Probe=="Fallback"){
                    FPlatformMisc::RequestExit(false);
                    return;
                }
            }
        }
#endif
        CheckTime+=FMath::Min(Dt,.035f);
        if(CheckTime>=6.3f){
            UE_LOG(LogTemp,Display,TEXT("RASTER pan complete"));
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(Stage>=3){FPlatformMisc::RequestExit(false); return;}
    const auto& Shot=Match->Layout==TEXT("PumpHouse")?Pump[Stage]:
        Match->Layout==TEXT("2Fort")?Fort[Stage]:
        Match->Layout==TEXT("Cableworks")?Cableworks[Stage]:
        Match->Layout==TEXT("Saltworks")?Saltworks[Stage]:
        Match->Layout==TEXT("Morpheus")?Morpheus[Stage]:Spill[Stage];
    if(CheckTime==0){
        if(Match->Layout==TEXT("Morpheus")){
            Runner->GetCharacterMovement()->DisableMovement();
            if(Stage==0){
                if(auto* View=GetWorld()?GetWorld()->GetGameViewport():nullptr){
                    const TCHAR* Cmd=FCommandLine::Get();
                    if(FParse::Param(Cmd,TEXT("NaniteStudy"))){
                        View->SetCurrentNaniteVisualizationMode(TEXT("Triangles"));
                        View->SetViewMode(VMI_VisualizeNanite);
                        UE_LOG(LogTemp,Display,TEXT("MAPSTUDY Morpheus Nanite triangles"));
                    }else if(FParse::Param(Cmd,TEXT("LumenStudy"))){
                        View->SetCurrentLumenVisualizationMode(TEXT("Overview"));
                        View->SetViewMode(VMI_VisualizeLumen);
                        UE_LOG(LogTemp,Display,TEXT("MAPSTUDY Morpheus Lumen overview"));
                    }
                }
            }
        }
        Runner->GetCharacterMovement()->StopMovementImmediately();
        Runner->SetActorLocation(Shot.Eye);
        Runner->GetController()->SetControlRotation(Shot.Look);
    }
    CheckTime+=FMath::Min(Dt,.035f);
    if(CheckTime>=2.1f){
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("%sView%d.png"),*Match->Layout,Stage),false,false);
        UE_LOG(LogTemp,Display,TEXT("SURVEY %d at %s"),Stage,*Runner->GetActorLocation().ToString());
        Stage++; CheckTime=0;
    }
}
