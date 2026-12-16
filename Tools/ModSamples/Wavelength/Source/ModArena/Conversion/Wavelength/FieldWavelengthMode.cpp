#include "FieldWavelengthMode.h"
#include "FieldWavelengthRules.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

AFieldWavelengthMode::AFieldWavelengthMode()
{
    GameStateClass=AFieldWavelengthState::StaticClass();
    RunnerClass=AFieldWavelengthRunner::StaticClass();
    HUDClass=AFieldWavelengthHUD::StaticClass();
}

void AFieldWavelengthMode::ConfigureMatch()
{
    // The base map selector is only a launch slot. Geometry is built by our state.
    Match->Playlist=TEXT("DM");
}

int32 AFieldWavelengthMode::PointsForFrag(AArenaRunner* Player) const
{
    if(!Player || !Match) return 1;
    const FVector At=Player->GetActorLocation();
    return FieldWavelength::Points(Match->Elapsed,At.X,At.Y);
}

void AFieldWavelengthState::BuildGeometry()
{
    using namespace FieldWavelength;
    Spawn=FVector(-1060,0,92);
    const FLinearColor Stone(.11f,.15f,.19f),Carbon(.039f,.048f,.06f);
    Panel({0,0,-20},{3200,2400,40},Stone);
    Panel({0,0,790},{3200,2400,40},Carbon);
    for(double Sign:{-1.,1.}){
        const FLinearColor Color=Sign<0?FLinearColor(.02f,.65f,1.f):FLinearColor(1.f,.37f,.05f);
        Panel({Sign*1570,0,390},{60,2400,780},Carbon);
        Panel({0,Sign*1170,390},{3200,60,780},Carbon);
        Panel({0,Sign*Offset,.5},{Radius*2,Radius*2,1},Color,1,false);
        Panel({0,Sign*Offset,745},{Radius*2,Radius*2,26},Color,5,false);
        for(double End:{-1.,1.}){
            Panel({End*665,Sign*640,110},{136,200,220},Stone);
            Panel({End*665,Sign*640,224},{144,208,8},Color,3,false);
        }
        auto* Lamp=NewObject<UPointLightComponent>(this);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetWorldLocation(FVector(0,Sign*Offset,570));
        Lamp->SetLightColor(Color);
        Lamp->SetIntensity(48000.f);
        Lamp->SetAttenuationRadius(1700.f);
        Lamp->RegisterComponent();
    }
    BuildHealthItem();
    AddOpponent({-280,0,0});
    AddOpponent({320,340,0});
    AddOpponent({320,-340,0});
    AddOpponent({1100,0,0});
}

void AFieldWavelengthRunner::Tick(float Dt)
{
    Super::Tick(Dt);
    const auto* State=GetWorld()->GetGameState<AFieldWavelengthState>();
    if(!State) return;
    const FVector At=GetActorLocation();
    const bool Active=Health>0 && State->Winner<0 && State->Warmup<=0 &&
        FieldWavelength::InBay(State->Elapsed,At.X,At.Y);
    GetCharacterMovement()->JumpZVelocity=State->Rules.JumpSpeed*FieldWavelength::Lift(Active);
    if(Active && !bInBay && IsLocallyControlled() && Volume>0 && GetWorld()->AllowAudioPlayback()){
        constexpr int32 Rate=24000, Samples=3600;
        const int32 Frequency=FieldWavelength::Note(FieldWavelength::Side(State->Elapsed));
        TArray<int16> Pcm;
        Pcm.SetNumUninitialized(Samples);
        for(int32 I=0;I<Samples;++I){
            const float Envelope=1.f-float(I)/Samples;
            Pcm[I]=int16(6500.f*Envelope*FMath::Sin(2.f*PI*Frequency*I/Rate));
        }
        auto* Sound=NewObject<USoundWaveProcedural>();
        Sound->SetSampleRate(Rate);
        Sound->NumChannels=1;
        Sound->Duration=float(Samples)/Rate;
        Sound->QueueAudio(reinterpret_cast<const uint8*>(Pcm.GetData()),Pcm.Num()*sizeof(int16));
        if(auto* Audio=UGameplayStatics::SpawnSound2D(this,Sound,Volume)) Audio->StopDelayed(Sound->Duration+.02f);
    }
    bInBay=Active;
}

void AFieldWavelengthHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* State=GetWorld()->GetGameState<AFieldWavelengthState>();
    const auto* Player=Cast<AFieldWavelengthRunner>(GetOwningPawn());
    if(!Canvas || !State || !Player || Player->bCleanView || Player->bMenu || State->Winner>=0) return;
    const auto At=Player->GetActorLocation();
    const bool Blue=FieldWavelength::Side(State->Elapsed)<0;
    const bool Active=FieldWavelength::InBay(State->Elapsed,At.X,At.Y);
    const auto Color=Blue?FLinearColor(.18f,.85f,1.f):FLinearColor(1.f,.65f,.2f);
    const FString Title=FString::Printf(TEXT("Wavelength    /    %s BAY    /    %s"),
        Blue?TEXT("BLUE"):TEXT("AMBER"),Active?TEXT("2x + LIFT"):TEXT("1x"));
    const float Scale=FMath::Min(Canvas->SizeX/1440.f,Canvas->SizeY/810.f);
    float W=0,H=0;
    GetTextSize(Title,W,H,GEngine->GetMediumFont(),Scale*1.3f);
    DrawRect(FLinearColor(.01f,.02f,.03f,.9f),(Canvas->SizeX-W)*.5f-14*Scale,25*Scale,W+28*Scale,H+16*Scale);
    DrawText(Title,Color,(Canvas->SizeX-W)*.5f,33*Scale,GEngine->GetMediumFont(),Scale*1.3f);
}
