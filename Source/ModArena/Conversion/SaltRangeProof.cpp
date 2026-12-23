#include "SaltRun.h"
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "SaltGrenades.h"
#include "../GoreLab.h"
#include "../ArenaCatalog.h"
#include "Components/StaticMeshComponent.h"
#include "../ArenaTimbre.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/CameraComponent.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

// Real local player input in a private standalone match. The drill uses the
// same keys and checks in headless CI and the optional 30 Hz video pass.
class FSaltRangeSession : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    TWeakObjectPtr<UWorld> Scene;
    FString Folder;
    static constexpr int32 Stride=ArenaTimbre::SampleRate/30;
    const bool WaveReview,Handling;
    int32 FiredByLane[4]={};
    bool SawHeat=false,SawBrass=false;
    // Four stations in the empty approach to site A, only in this drill.
    static FVector Target(int32 I){return {1315.,-2410.+I*163.,112.};}
    void SetUpLane(ASaltRunState& State)
    {
        State.Rules.Switches|=FArenaRules::Penetration;
        State.Surface(Target(0),{22,151,224},FLinearColor(1.26f,1.22f,1.1f),0);
        State.Surface(Target(1),{14,151,224},FLinearColor(.29f,.54f,.53f),5);
        const FLinearColor Iron(.038f,.051f,.058f);
        const auto At=Target(2);
        auto* Wood=State.Panel(At,{14,151,224},FLinearColor(.17f,.076f,.027f));
        Wood->ComponentTags.AddUnique(TEXT("Wood"));
        FRandomStream Rng(440);
        for(int32 I=0;I<12;++I){
            const auto Tint=FLinearColor(.51f,.245f,.092f)*Rng.FRandRange(.65f,1.04f);
            State.Panel(At+FVector(-7.,0.,(I-5.5)*18.6),{1,150,17.9},Tint,0,false);
            for(int32 J=0;J<7;++J){
                State.Panel(At+FVector(-7.6,Rng.FRandRange(-44.f,44.f),(I-5.5)*18.6+Rng.FRandRange(-8.f,8.f)),
                    {.3,Rng.FRandRange(5.f,52.f),.36},Tint*Rng.FRandRange(.49f,.86f),0,false);
            }
        }
        for(int32 I=0;I<3;++I){
            const FVector Center=Target(I);
            for(double Sign:{-1.,1.}){
                State.Panel(Center+FVector(0,Sign*74,0),{23,5,224},Iron,0,false);
                State.Panel(Center+FVector(0,0,Sign*110),{23,151,5},Iron,0,false);
                for(int32 J=0;J<5;++J)
                    State.Panel(Center+FVector(-12,Sign*74,(J-2)*44),{1,2,2},FLinearColor::Gray,0,false);
            }
            State.Panel(Center+FVector(-12,0,109),{1,139,2},FLinearColor(.86f,.44f,.06f),.22f,false);
        }
        if(!State.Window) State.InstallPane();
        State.Window->BuildArenaPane(Target(3)-FVector(0,0,8),FRotator::ZeroRotator);
    }
    void AimAtLane(APlayerController* PC) const
    {
        FVector Aim=Target(0);
        for(int32 I=1;I<4;++I){
            const double Begin=I==1?66.:I==2?133.:209.;
            Aim+=(Target(I)-Target(I-1))*FMath::SmoothStep(Begin,Begin+21.,double(Frame));
        }
        PC->SetControlRotation((Aim-FVector(905,-2150,158)).Rotation());
    }
    const int32 Frames;
    int32 CheckedShots=0;
    int32 Frame=-20,Wait=0,Shots=0,Previous=30;
    bool Bought=false,ReloadSeen=false;
    float LastReload=0;
    TArray<int16> Mix;
    void Audio(int32 At,TConstArrayView<int16> PCM,float Gain)
    {
        if(Mix.IsEmpty() || At<0) return;
        for(int32 I=0;I<PCM.Num() && At*Stride+I<Mix.Num();++I){
            int16& Sample=Mix[At*Stride+I];
            Sample=int16(FMath::Clamp(Sample+Gain*PCM[I],-32767.f,32767.f));
        }
    }
public:
    FSaltRangeSession(FAutomationTestBase& Owner,UWorld* World) : Test(Owner),Scene(World),
        WaveReview(FParse::Param(FCommandLine::Get(),TEXT("WaveReview"))),Handling(FParse::Param(FCommandLine::Get(),TEXT("HandlingReview"))),
        Frames(Handling?300:WaveReview?180:384)
    {
        if(FParse::Value(FCommandLine::Get(),TEXT("StrikeFilm="),Folder)){
            IFileManager::Get().MakeDirectory(*Folder,true);
            Mix.SetNumZeroed(Stride*Frames);
        }
    }

    bool Update() override
    {
        auto* World=Scene.Get();
        auto* Mode=World?World->GetAuthGameMode<ASaltRunMode>():nullptr;
        auto* State=World?World->GetGameState<ASaltRunState>():nullptr;
        auto* PC=World?World->GetFirstPlayerController():nullptr;
        auto* P=PC?Cast<ASaltRunner>(PC->GetPawn()):nullptr;
        auto Fail=[&](const TCHAR* Why){
            Test.AddError(FString::Printf(TEXT("Salt drill %s frame=%d phase=%s kit=%d loaded=%d reserve=%d shots=%d mask=%d"),
                Why,Frame,State?*State->Flow.Phase.ToString():TEXT("none"),P?P->Kit:-1,P?P->Ammo.Loaded:-1,
                P?P->Ammo.Reserve:-1,Shots,P?int32(P->GrenadeMask):-1));
            return true;
        };
        if(!World || World->GetNetMode()!=NM_Standalone || !Mode || !State || !PC || !P) return Fail(TEXT("context"));
        if(!Bought){
            if(++Wait>360) return Fail(TEXT("buy timeout"));
            if(State->Warmup>0 || !State->Ready) return false;
            if(!State->bFromLobby || State->bLobbyOpen)
                return Fail(TEXT("missing first-person match context, launch Saltworks with ?Front=Match"));
            // Test discovery can finish after the first buy phase on fast GPUs.
            if(State->Flow.Phase=="Live" || State->Flow.Phase=="RoundEnd"){
                if(!Mode->SignalPhase("RosterLost") || !Mode->SignalPhase("StartGame")) return Fail(TEXT("round reset"));
            }
            if(State->Flow.Phase!="Buy") return false;
            P->ChooseKit(1);
            if(P->Kit!=1) return Fail(TEXT("purchase"));
            Mode->AdvanceLifecycle(State->Flow.Deadline);
            P->SetActorLocationAndRotation(FVector(905,-2150,92),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
            P->GetCharacterMovement()->StopMovementImmediately();
            PC->SetControlRotation(FRotator(-3,0,0));
            P->bCleanView=P->bStableView=P->bReduced=P->bMenu=false;
            P->EffectsPreset=2;
            P->PlayerFov=84;
            P->Eyes->PostProcessSettings.bOverride_MotionBlurAmount=true;
            P->Eyes->PostProcessSettings.MotionBlurAmount=0;
            if(Handling){
                SetUpLane(*State);
                AimAtLane(PC);
            }
            Bought=true;
        }
        if(State->Flow.Phase!="Live" || P->Health<=0) return Fail(TEXT("round"));
        if(Frame<0){ ++Frame; return false; }
        if(Frame==Frames){
            if(Handling){
                if(FiredByLane[0]<10 || FiredByLane[1]<6 || FiredByLane[2]!=2 || FiredByLane[3]!=1 ||
                   !SawHeat || !SawBrass || !State->PaneBroken) return Fail(TEXT("handling sequence"));
            }else if(WaveReview){
                if(!Shots || Shots!=CheckedShots || P->Ammo.Loaded!=30-Shots || P->Ammo.Reserve!=90 ||
                   P->GrenadeMask!=7 || P->Ammo.Reloading() || P->WeaponFocus.Sights()>.001f)
                    return Fail(TEXT("Wave final state"));
            }else if(P->GrenadeMask || P->Ammo.Loaded!=30 || P->Ammo.Reserve!=90-Shots || !ReloadSeen) return Fail(TEXT("final state"));
            if(!Folder.IsEmpty()){
                TArrayView<const uint8> Bytes(reinterpret_cast<const uint8*>(Mix.GetData()),Mix.Num()*sizeof(int16));
                if(!FFileHelper::SaveArrayToFile(Bytes,*(Folder/TEXT("strike.pcm")))) return Fail(TEXT("audio export"));
            }
            if(Handling)
                Test.AddInfo(FString::Printf(TEXT("Salt drill handling fired %d/%d/%d/%d with brass, barrel smoke and broken pane"),
                    FiredByLane[0],FiredByLane[1],FiredByLane[2],FiredByLane[3]));
            else if(WaveReview)
                Test.AddInfo(FString::Printf(TEXT("Wave tap and four bursts verified hip, sights, hip. Fired %d rounds, %d left"),Shots,P->Ammo.Loaded));
            else Test.AddInfo(FString::Printf(TEXT("Salt drill fired %d rounds, reloaded and threw three grenades"),Shots));
            return true;
        }
        auto Key=[&](FKey Button,bool Down){
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Button,
                Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        if(Handling){
            AimAtLane(PC);
            const int32 Lane=Frame<68?0:Frame<135?1:Frame<211?2:3;
            constexpr int32 Kits[]={1,3,5,2};
            if(P->Kit!=Kits[Lane]){
                // Stage a fresh kit without reopening the shop mid-round.
                P->Kit=Kits[Lane];
                P->Ammo.Equip(P->Kit);
                Previous=P->Ammo.Loaded;
            }
            if(Frame==12 || Frame==96 || Frame==163 || Frame==189 || Frame==235)
                Key(P->Bindings.Key(EKeys::LeftMouseButton),true);
            if(Frame==53 || Frame==121 || Frame==164 || Frame==190 || Frame==236)
                Key(P->Bindings.Key(EKeys::LeftMouseButton),false);
            if(P->Ammo.Loaded<Previous) ++FiredByLane[Lane];
            TInlineComponentArray<UPrimitiveComponent*> Parts(P);
            int32 Plumes=0,Brass=0;
            for(const auto* Part:Parts){
                if(!Part->IsVisible()) continue;
                Plumes+=Part->ComponentHasTag(TEXT("ArenaBarrelSmoke"));
                Brass+=Part->ComponentHasTag(TEXT("ArenaCasing"));
            }
            if(Plumes>6 || Brass>24 || (Frame>152 && Plumes>0) || (Frame==299 && Brass>0))
                return Fail(TEXT("lingering smoke or casing"));
            SawHeat|=Plumes>0 && Lane==0;
            SawBrass|=Brass>4 && Lane==0;
        }else if(WaveReview){
            // Hold the camera still without disabling the weapon animation
            // and normal sight transition that Stable View would suppress.
            P->ShakeTrauma=0.f;
            PC->SetControlRotation(FRotator(-3,0,0));
            if(P->Kit!=1 || P->Ammo.Kit!=1 || P->GrenadeMask!=7 || P->Ammo.Reloading() ||
               P->Ammo.Reserve!=90 || P->Ammo.Loaded>Previous || P->Ammo.Loaded<Previous-1)
                return Fail(TEXT("Wave equipment or unexpected ammo change"));

            // RMB toggles once on the press edge. The two automatic strings
            // between these clicks must fire after the sight has settled.
            if(Frame==52 || Frame==53 || Frame==120 || Frame==121)
                Key(P->Bindings.Key(EKeys::RightMouseButton),Frame==52 || Frame==120);
            const bool Aimed=Frame>=60 && Frame<120;
            if(Aimed || Frame<52 || Frame>=128){
                const float ExpectedFov=Aimed?P->PlayerFov*.74f:P->PlayerFov;
                if(!FMath::IsNearlyEqual(P->WeaponFocus.Sights(),Aimed?1.f:0.f,.001f) ||
                   !FMath::IsNearlyEqual(P->Eyes->FieldOfView,ExpectedFov,.1f))
                    return Fail(Aimed?TEXT("Wave sights not engaged"):TEXT("Wave hip view not restored"));
            }
            struct FTrigger { int32 Down,Up,Minimum,Maximum; };
            constexpr FTrigger Strings[]={{12,13,1,1},{28,41,3,5},{69,82,3,5},{97,110,3,5},{138,154,4,6}};
            bool InString=false;
            for(const auto& String:Strings){
                if(Frame==String.Down || Frame==String.Up)
                    Key(P->Bindings.Key(EKeys::LeftMouseButton),Frame==String.Down);
                InString|=Frame>=String.Down && Frame<=String.Up+1;
                if(Frame==String.Up+3){
                    const int32 Count=Shots-CheckedShots;
                    if(Count<String.Minimum || Count>String.Maximum) return Fail(TEXT("Wave tap or burst length"));
                    CheckedShots=Shots;
                }
            }
            // At 30 Hz each 25 ms flash is present only on the shot frame.
            if(!P->VerifyWaveFlash(P->Ammo.Loaded<Previous)) return Fail(TEXT("Wave flash alignment or timing"));
            if(!InString && P->Ammo.Loaded!=Previous) return Fail(TEXT("Wave unexpected shot between bursts"));
        }else{
            if(Frame==10 || Frame==53) Key(P->Bindings.Key(EKeys::LeftMouseButton),Frame==10);
            if(Frame==60 || Frame==61) Key(EKeys::R,Frame==60);
            if(Frame==85 || Frame==86) Key(P->Bindings.Key(EKeys::LeftMouseButton),Frame==85);
            if(Frame==92 || Frame==93) Key(EKeys::C,Frame==92);
            if(Frame==55 || Frame==145){
                if(!P->VerifyWaveReload(false)) return Fail(TEXT("Wave did not seat the magazine"));
            }
            if(Frame==85 && !P->VerifyWaveReload(true)) return Fail(TEXT("Wave did not detach the magazine"));
            if(Frame==145 && (Shots<10 || Shots>15 || P->Ammo.Loaded!=30 || P->Ammo.Reserve!=90-Shots || !ReloadSeen ||
                P->GrenadeMask!=7)) return Fail(TEXT("magazine or reload lock"));
            if(Frame>=134 && Frame<158){
                const double T=FMath::SmoothStep(134.,157.,double(Frame));
                PC->SetControlRotation(FRotator(-3.-12.*T,0,0));
            }
            if(Frame==158 || Frame==159 || Frame==227 || Frame==228 || Frame==289 || Frame==290)
                Key(EKeys::C,Frame==158 || Frame==227 || Frame==289);
            if(Frame==218 || Frame==219) Key(EKeys::H,Frame==218);
            if(Frame==190 && P->GrenadeMask!=6) return Fail(TEXT("HE"));
            if(Frame==248 && P->GrenadeMask!=2) return Fail(TEXT("flash"));
            if(Frame==350 && !ASaltGrenade::Obscures(World,FVector(905,-2150,100),FVector(2100,-2150,100)))
                return Fail(TEXT("smoke sight line"));
            if(P->Ammo.Reloading()){
                ReloadSeen=true;
                const float Progress=P->Ammo.Progress(State->GetServerWorldTimeSeconds());
                const float Marks[]={.18f,.64f,.785f};
                for(int32 I=0;I<3;++I)
                    if(LastReload<Marks[I] && Progress>=Marks[I])
                        Audio(Frame,ArenaTimbre::ReloadSamples(ArenaTimbre::EReload(I)),.32f);
                LastReload=Progress;
            }
        }
        if(P->Ammo.Loaded<Previous){
            if(ReloadSeen) return Fail(TEXT("fired while reloading"));
            ++Shots;
            Audio(Frame,ArenaTimbre::Samples(ArenaCatalog::Rows(TEXT("salt"))[P->Kit].Action,false),.46f);
        }
        Previous=P->Ammo.Loaded;
        if(!Handling && Frame==203) Audio(Frame,ArenaTimbre::ExplosionSamples(0,ArenaTimbre::EBlast::Comet),.59f);
        if(!Handling && Frame==263) Audio(Frame,ArenaTimbre::ExplosionSamples(0,ArenaTimbre::EBlast::Eclipse),.35f);
        if(Frame==334) Audio(Frame,ArenaTimbre::ExplosionSamples(0),.29f);
        if(!Folder.IsEmpty())
            FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("Frame%04d.png"),Frame),true,false);
        ++Frame;
        return false;
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltRangeTest,"ModArena.QA.StrikeDrill",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSaltRangeTest::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("StrikeDrill"))){
        AddInfo(TEXT("Use -StrikeDrill in standalone Saltworks with ?Front=Match and a fixed 30 Hz step"));
        return true;
    }
    for(const auto& C:GEngine->GetWorldContexts()){
        if(C.WorldType==EWorldType::Game && C.World() && C.World()->GetNetMode()==NM_Standalone){
            ADD_LATENT_AUTOMATION_COMMAND(FSaltRangeSession(*this,C.World()));
            return true;
        }
    }
    AddError(TEXT("Requires standalone Saltworks"));
    return false;
}
#endif
