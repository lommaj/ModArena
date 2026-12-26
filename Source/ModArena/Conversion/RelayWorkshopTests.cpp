#include "RelayBuildables.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "RelayMode.h"
#include "../ArenaTeamBots.h"
#include "../Fortress.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Components/BoxComponent.h"

#if WITH_EDITOR
#include "../ArenaVFX.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "NiagaraComponent.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

namespace RelayWorkshopFilm
{
// Isolated, rendered second run. The ordinary Workshop tests still run on
// both maps. Pose and camera are staged, never the service or transit FX.
class FTake final : public IAutomationLatentCommand
{
    using Kind=ERelayBuildKind;
    FAutomationTestBase& Test;
    TWeakObjectPtr<ARelayRunner> Hero;
    TWeakObjectPtr<ACameraActor> Camera;
    TWeakObjectPtr<ARelayBuildable> Supply,Entry,Exit,Gun;
    int32 Frame=-1;
    double Until=0.;
    bool Fail(const TCHAR* Why){
        Test.AddError(FString::Printf(TEXT("Workshop film frame=%d %s"),Frame,Why));
        return true;
    }
public:
    FTake(FAutomationTestBase& T,ARelayRunner& P):Test(T),Hero(&P){}
    bool Update() override
    {
        auto* P=Hero.Get();
        auto* W=P?P->GetWorld():nullptr;
        auto* Mode=W?W->GetAuthGameMode<ARelayMode>():nullptr;
        auto* S=Mode?Mode->Match.Get():nullptr;
        auto* PC=P?Cast<APlayerController>(P->GetController()):nullptr;
        if(!PC || !PC->GetHUD() || !S || S->Layout!="2Fort" || S->Warmup>0 || S->Winner>=0 ||
           P->RelayRole!=Relay::Engineer || GUsingNullRHI || !FApp::CanEverRender())
            return Fail(TEXT("expected rendered 2Fort Engineer"));
        auto* FX=FArenaNiagaraPool::SharedForState(S);
        if(!FX || FScreenshotRequest::IsScreenshotRequested()) return Fail(TEXT("pending image or no FX pool"));
        ++Frame;
        auto Place=[&](Kind Type,FVector Ground){
            P->SetActorLocation(Ground+FVector(-115,0,90));
            PC->SetControlRotation(FRotator::ZeroRotator);
            P->Metal=200;
            P->ServerBuild(uint8(Type));
            for(TActorIterator<ARelayBuildable> It(W);It;++It){
                if(It->Kind!=Type || It->Builder.Get()!=P || P->Metal!=200-It->MetalCost(Type)) continue;
                It->SetActorTickEnabled(false);
                It->ReadyAt=0.;
                return *It;
            }
            return static_cast<ARelayBuildable*>(nullptr);
        };
        auto Look=[&](FVector At,FVector Delta){
            Camera->SetActorLocationAndRotation(At+Delta,(-Delta).Rotation());
        };
        auto Shot=[&](const TCHAR* Label){
            FScreenshotRequest::RequestScreenshot(
                FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("%s.png"),Label)),false,false);
            UE_LOG(LogTemp,Display,TEXT("WORKSHOP_FILM frame=%d capture=%s"),Frame,Label);
        };
        auto Point=[&](const TCHAR* Label,FVector At){
            FVector2D Pixel;
            if(!PC->ProjectWorldLocationToScreen(At,Pixel) || Pixel.X<12 || Pixel.Y<12 || Pixel.X>=1268 || Pixel.Y>=708)
                return false;
            UE_LOG(LogTemp,Display,TEXT("WORKSHOP_POINT %s %d %d"),Label,FMath::RoundToInt32(Pixel.X),FMath::RoundToInt32(Pixel.Y));
            return true;
        };
        auto Visible=[](ARelayBuildable* A,FName Name,int32 Count=1){
            int32 Found=0;
            TInlineComponentArray<UStaticMeshComponent*> Parts(A);
            for(auto* Part:Parts) if(Part->ComponentHasTag(Name) && Part->IsVisible() && Part->GetStaticMesh() &&
                Part->WasRecentlyRendered(.12f)) ++Found;
            return Found==Count;
        };
        if(!Frame){
            P->GetCharacterMovement()->StopMovementImmediately();
            P->GetCharacterMovement()->SetComponentTickEnabled(false);
            P->bReduced=P->bStableView=false;
            P->EffectsPreset=1;
            P->Grace=0;
            Camera=W->SpawnActor<ACameraActor>();
            if(!Camera.IsValid()) return Fail(TEXT("camera"));
            auto* Lens=Camera->GetCameraComponent();
            Lens->SetFieldOfView(60.f);
            Lens->bConstrainAspectRatio=false;
            Lens->PostProcessSettings.bOverride_MotionBlurAmount=true;
            Lens->PostProcessSettings.MotionBlurAmount=0;
            PC->bAutoManageActiveCameraTarget=false;
            PC->SetViewTarget(Camera.Get());
            PC->GetHUD()->bShowHUD=false;
            Supply=Place(Kind::Dispenser,{5150,-810,0});
            if(!Supply.IsValid()) return Fail(TEXT("station placement"));
            const FVector At=Supply->GetActorLocation();
            P->SetActorLocation(At+FVector(-220,0,46));
            Supply->Present(*S,0);
            Look(At+FVector(-110,0,32),{0,355,82});
            return false;
        }
        if(!Camera.IsValid() || PC->GetViewTarget()!=Camera.Get() || !Supply.IsValid())
            return Fail(TEXT("lost view or station"));
        auto Tracers=[&](){
            int32 N=0;
            for(const auto& E:FX->SupplyLinks) if(E.Shape.IsValid() && E.Shape->IsVisible() &&
               E.Start.Equals(Supply->GetActorLocation(),1.)) ++N;
            return N;
        };
        if(Frame==30){
            if(!Visible(Supply.Get(),"Station") || Tracers()) return Fail(TEXT("station before service"));
            // Probe the two recipient flags synchronously on this pawn so
            // Engineer ownership stays intact. No fake disguise is rendered.
            P->ResetKit();
            P->Metal=200;
            Supply->Tick(.01f);
            if(Tracers()) return Fail(TEXT("full station recipient"));
            for(int32 Control=0;Control<3;++Control){
                P->Health=70;
                P->DisguiseTeam=Control==0?1-P->Scorecard()->Team:-1;
                P->bFeigning=Control==1;
                P->bReduced=Control==2;
                Supply->Tick(1.01f);
                if(Tracers() || P->Health!=80) return Fail(TEXT("concealed or reduced service"));
            }
            P->bReduced=false;
            UE_LOG(LogTemp,Display,TEXT("WORKSHOP_FILM full=quiet disguised=quiet feigning=quiet reduced=quiet"));
            Shot(TEXT("Quiet"));
        }
        if(Frame==40){
            const FVector At=Supply->GetActorLocation();
            for(int32 I=0;I<7;++I)
                if(!Point(TEXT("beam"),FMath::Lerp(At,P->GetActorLocation(),.32+.06*I)))
                    return Fail(TEXT("station frame"));
            P->Health=70;
            P->Metal=100;
            Supply->Tick(1.01f);
            if(P->Health!=80 || P->Metal!=125 || Tracers()!=1) return Fail(TEXT("visible service"));
            UE_LOG(LogTemp,Display,TEXT("WORKSHOP_FILM service=70-80 metal=100-125 tracer=1"));
        }
        if(Frame==42 || Frame==45 || Frame==48){
            if(Tracers()!=1) return Fail(TEXT("tracer expired before capture"));
            Shot(Frame==42?TEXT("ServiceA"):Frame==45?TEXT("ServiceB"):TEXT("ServiceC"));
        }
        if(Frame==76){
            if(Tracers()) return Fail(TEXT("service expiry"));
            Shot(TEXT("Cleared"));
        }
        if(Frame==80){
            Entry=Place(Kind::TeleEntrance,{4800,580,0});
            Exit=Place(Kind::TeleExit,{5100,790,0});
            if(!Entry.IsValid() || !Exit.IsValid()) return Fail(TEXT("pad placement"));
            P->SetActorLocation(Entry->GetActorLocation()+FVector(-320,-200,80));
            Exit->ReadyAt=S->GetServerWorldTimeSeconds()+ARelayBuildable::AssemblyTime;
            Entry->Tick(.016f);
            Exit->Present(*S,0);
            Look((Entry->GetActorLocation()+Exit->GetActorLocation())*.5,{230,-330,315});
        }
        if(Frame>=80 && (!Entry.IsValid() || !Exit.IsValid())) return Fail(TEXT("lost pad"));
        if(Frame==99){
            if(Entry->Linked(*S) || !Visible(Entry.Get(),"Inbound")) return Fail(TEXT("unpaired entry"));
            Shot(TEXT("Unlinked"));
        }
        if(Frame==101){
            Exit->ReadyAt=0.;
            Entry->Tick(.016f);
            Exit->Present(*S,0);
        }
        auto Rings=[&](ARelayBuildable* Pad,const TCHAR* Label=nullptr){
            int32 Count=0;
            for(const auto& R:FX->Shockwaves){
                if(R.Age>=R.Duration || !R.RingA.IsValid() || !R.RingA->IsVisible() ||
                   !R.Center.Equals(Pad->GetActorLocation()+FVector(0,0,4),1.)) continue;
                ++Count;
                if(!Label) continue;
                const auto T=R.RingA->GetComponentTransform();
                if(T.GetScale3D().X<.42) return -1;
                for(int32 J=0;J<24;++J){
                    const double A=2.*PI*J/24.;
                    if(!Point(Label,T.TransformPosition(FVector(FMath::Cos(A),FMath::Sin(A),0)*100.))) return -1;
                }
            }
            return Count;
        };
        if(Frame==114){
            if(!Entry->PadAvailable(*S) || !Exit->PadAvailable(*S) || Rings(Entry.Get()) || Rings(Exit.Get()) ||
               !Visible(Entry.Get(),"Inbound") || !Visible(Exit.Get(),"Outbound") ||
               !Point(TEXT("in"),Entry->GetActorLocation()) || !Point(TEXT("out"),Exit->GetActorLocation()))
                return Fail(TEXT("ready pair"));
            Shot(TEXT("Ready"));
        }
        if(Frame==118){
            P->SetActorLocation(Entry->GetActorLocation()+FVector(0,0,80));
            Entry->Tick(.016f);
            Until=Entry->PadReadyAt;
            if(!P->GetActorLocation().Equals(Exit->GetActorLocation()+FVector(0,0,96),1.) ||
               Until!=Exit->PadReadyAt || !FMath::IsNearlyEqual(Until-S->GetServerWorldTimeSeconds(),5.,.01) ||
               Rings(Entry.Get())!=1 || Rings(Exit.Get())!=1) return Fail(TEXT("real transit"));
            Entry->SetActorTickEnabled(true);
            Exit->SetActorTickEnabled(true);
            UE_LOG(LogTemp,Display,TEXT("WORKSHOP_FILM destination=exit rings=2 cooldown=5"));
        }
        if(Frame==128){
            if(Rings(Entry.Get(),TEXT("entryRing"))!=1 || Rings(Exit.Get(),TEXT("exitRing"))!=1 ||
               Entry->PadAvailable(*S) || Exit->PadAvailable(*S)) return Fail(TEXT("ring pose"));
            Shot(TEXT("Transit"));
        }
        if(Frame==157){
            if(Rings(Entry.Get()) || Rings(Exit.Get()) || Entry->PadAvailable(*S) || Exit->PadAvailable(*S))
                return Fail(TEXT("transit expiry"));
            Shot(TEXT("After"));
        }
        if(Frame==160) P->SetActorLocation(Entry->GetActorLocation()+FVector(-320,-200,80));
        if(Frame==175) Shot(TEXT("Cooling"));
        if(Frame>=176 && Until>0.){
            if(Frame>490) return Fail(TEXT("pad recovery timeout"));
            if(S->GetServerWorldTimeSeconds()<Until+.12) return false;
            if(Entry->TeleCooldown>0 || !Entry->PadAvailable(*S) || !Exit->PadAvailable(*S) ||
               Rings(Entry.Get()) || Rings(Exit.Get())) return Fail(TEXT("pair recovery"));
            Until=0.;
            UE_LOG(LogTemp,Display,TEXT("WORKSHOP_FILM recovered=both"));
            Shot(TEXT("Recovered"));
            Frame=500;
        }
        if(Frame==502){
            Gun=Place(Kind::Sentry,{4900,-810,0});
            if(!Gun.IsValid()) return Fail(TEXT("gun placement"));
            P->SetActorLocation({4550,-1100,90});
            Gun->TurretYaw=90;
            Gun->Present(*S,0);
            Look(Gun->GetActorLocation()+FVector(0,0,22),{193,92,78});
        }
        if(Frame>=502 && !Gun.IsValid()) return Fail(TEXT("lost gun"));
        if(Frame==522 || Frame==542){
            P->Metal=200;
            for(int32 I=0;I<8;++I) if(!Gun->ApplyWrench(P)) return Fail(TEXT("upgrade swing"));
            if(P->Metal) return Fail(TEXT("upgrade cost"));
            Gun->Present(*S,0);
        }
        if(Frame==520 || Frame==540 || Frame==560){
            const int32 L=Frame==520?1:Frame==540?2:3;
            if(Gun->Level!=L || !Visible(Gun.Get(),"Receiver") ||
                !Visible(Gun.Get(),L==1?"Cannon":"Rotary",L==1?1:2) ||
                !Visible(Gun.Get(),"Pods",L==3?1:0)) return Fail(TEXT("sentry modules"));
            Shot(L==1?TEXT("Sentry1"):L==2?TEXT("Sentry2"):TEXT("Sentry3"));
        }
        if(Frame==562){
            auto* Controller=W->SpawnActor<AArenaTeamController>();
            if(!Controller || !Controller->Prepare(10901,1-P->Scorecard()->Team,TEXT("Target")))
                return Fail(TEXT("sentry target controller"));
            auto* Target=W->SpawnActor<ARelayRunner>(FVector(4900,-190,90),FRotator::ZeroRotator);
            if(!Target) return Fail(TEXT("sentry target spawn"));
            Controller->Possess(Target);
            Mode->Players.Add(Target);
            Target->Health=100;
            Target->Grace=0;
            Gun->RocketCooldown=1.f;
            Gun->Tick(.05f);
            if(Gun->FiringSerial!=1 || Gun->Ammo!=99 || Target->Health>=100)
                return Fail(TEXT("sentry did not land a shot"));
            // Isolate the action from target entry and the tracking turn.
            TInlineComponentArray<UStaticMeshComponent*> Parts(Gun.Get());
            const UStaticMeshComponent* Head=nullptr;
            for(auto* Part:Parts)
                if(Part->ComponentHasTag("Receiver") && Part->IsVisible()) Head=Part;
            if(!Head) return Fail(TEXT("missing sentry head"));
            int32 Verified=0;
            for(auto* Part:Parts){
                if(!Part->ComponentHasTag("Rotary") || !Part->IsVisible()) continue;
                const FTransform Local=Part->GetComponentTransform().GetRelativeTransform(Head->GetComponentTransform());
                const FVector At=Local.GetLocation();
                const bool Fired=At.Y>0.;
                if(!At.Equals(FVector(Fired?11.7:13.,Fired?9.:-9.,0.),.05) ||
                   !Local.Rotator().Equals(FRotator(0,0,Fired?56.5:-56.5),.2))
                    return Fail(TEXT("sentry kick or spin was not presented"));
                Verified|=Fired?1:2;
            }
            if(Verified!=3) return Fail(TEXT("missing paired sentry action"));
        }
        if(Frame==564) Shot(TEXT("SentryShot"));
        if(Frame<568) return false;
        UE_LOG(LogTemp,Display,TEXT("WORKSHOP_FILM sentry=1,2,3 ammo=99 direct=1"));
        return true;
    }
};
}
#endif

// Run only in a disposable -WorkshopCheck -NoTeamBots Relay match.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorkshopCheck,"ModArena.Fortress.Workshop",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FWorkshopCheck::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("WorkshopCheck"))){
        AddInfo(TEXT("Requires Tools/TestWorkshop.ps1 with a live Relay world"));
        return true;
    }
    ARelayMode* Mode=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts())
        if(auto* W=Context.World(); W && W->GetNetMode()==NM_Standalone && W->IsGameWorld())
            Mode=W->GetAuthGameMode<ARelayMode>();
    if(!Mode || !Mode->Match || !Mode->Fortress || Mode->Players.Num()!=1){
        AddError(TEXT("Expected one-player Relay world"));
        return false;
    }
    UWorld* World=Mode->GetWorld();
    auto* S=Mode->Match.Get();
    auto* Builder=CastChecked<ARelayRunner>(Mode->Players[0]);
    const int32 Side=Builder->Scorecard()->Team;
    S->Warmup=0;
    TArray<FVector> ActiveSpawns;
    const FVector StartAt=(Mode->GetActiveStageSpawns(Side,ActiveSpawns) && !ActiveSpawns.IsEmpty())
        ? ActiveSpawns[0] : Mode->Fortress->Spawns[Side][0];
    Builder->SetActorLocation(StartAt);
    Builder->SelectRole(Relay::Engineer);
    if(!TestEqual(TEXT("Human selects Engineer at spawn"),int32(Builder->RelayRole),int32(Relay::Engineer))) return false;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("WorkshopFilm"))){
        if(!FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")) ||
           !FParse::Param(FCommandLine::Get(),TEXT("NoTeamBots")) || S->Layout!="2Fort"){
            AddError(TEXT("Expected isolated offscreen 2Fort"));
            return false;
        }
        ADD_LATENT_AUTOMATION_COMMAND(RelayWorkshopFilm::FTake(*this,*Builder));
        return true;
    }
#endif
    if(S->AttackDefendGame()){
        TestTrue(TEXT("No flags in staged assault"),S->Flags.IsEmpty());
        Builder->Metal=0;
        Mode->AdvanceMode(1.f);
        TestTrue(TEXT("Spawn supplies in staged assault"),Builder->Metal>=12);
        Builder->ServerBuild(0);
        TestEqual(TEXT("Insufficient metal"),Builder->Metal,12);
        return true;
    }
    if(S->Layout!="2Fort") return false;
    using Kind=ERelayBuildKind;
    auto Place=[&](Kind Type,FVector Ground)->ARelayBuildable*{
        Builder->SetActorLocation(Ground+FVector(-115,0,90));
        Builder->GetController()->SetControlRotation(FRotator::ZeroRotator);
        Builder->ServerBuild(uint8(Type));
        for(TActorIterator<ARelayBuildable> It(World);It;++It)
            if(It->Kind==Type && It->Builder.Get()==Builder) return *It;
        return nullptr;
    };
    Builder->Metal=200;
    auto* Gun=Place(Kind::Sentry,{4900,-810,0});
    if(!TestNotNull(TEXT("Deployed gun"),Gun)) return false;
    TestEqual(TEXT("Build spends exact cost"),Builder->Metal,70);
    TestFalse(TEXT("Construction is offline"),Gun->Online(*S));
    TestFalse(TEXT("Construction cannot accept wrench"),Gun->ApplyWrench(Builder));
    Builder->Metal=200;
    TestTrue(TEXT("Unsupported replacement preserves gun"),Place(Kind::Sentry,{0,900,800})==Gun);
    TestEqual(TEXT("Rejected replacement is free"),Builder->Metal,200);
    TestTrue(TEXT("Immersed site rejected"),Place(Kind::Sentry,{0,900,0})==Gun);
    Gun->ReadyAt=0;
    Gun->ApplyDamage(20,nullptr);
    TestTrue(TEXT("Repair before upgrade"),Gun->ApplyWrench(Builder) && Gun->Health==150 && !Gun->UpgradeProgress && Builder->Metal==185);
    for(int32 Rank=2;Rank<=3;Rank++){
        Builder->Metal=200;
        for(int32 Swing=0;Swing<8;Swing++) TestTrue(TEXT("Accepted swing"),Gun->ApplyWrench(Builder));
        TestTrue(TEXT("Full upgrade"),Gun->Level==Rank && Gun->MaxHealth==(Rank==2?180:216) && Builder->Metal==0 && !Gun->UpgradeProgress);
    }
    Gun->Ammo=0;
    Gun->Rockets=0;
    Builder->Metal=200;
    TestTrue(TEXT("Reload both ammo types"),Gun->ApplyWrench(Builder) && Gun->Ammo==40 && Gun->Rockets==4 && Builder->Metal==190);
    auto* Supply=Place(Kind::Dispenser,{5150,-810,0});
    if(!TestNotNull(TEXT("Dispenser"),Supply)) return false;
    Supply->ReadyAt=0;
    Builder->Health=80;
    Supply->Tick(.016f);
    TestTrue(TEXT("Supply pulse"),Builder->Health==90 && Builder->Metal==115);
    Supply->Tick(.25f);
    TestTrue(TEXT("Station respects the one-second service interval"),Builder->Health==90 && Builder->Metal==115);
    const FVector ServedAt=Builder->GetActorLocation();
    auto* Partition=NewObject<UBoxComponent>(S);
    Partition->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Partition->SetCollisionResponseToAllChannels(ECR_Block);
    Partition->SetBoxExtent(FVector(6,36,65));
    Partition->SetWorldLocation((Supply->GetActorLocation()+ServedAt)*.5);
    Partition->RegisterComponent();
    Supply->Tick(.76f);
    TestTrue(TEXT("Station cannot supply through a map partition"),Builder->Health==90 && Builder->Metal==115);
    Partition->DestroyComponent();
    Builder->SetActorLocation(Supply->GetActorLocation()+FVector(0.,261.,0.));
    Supply->Tick(1.01f);
    TestTrue(TEXT("Station excludes out-of-range recipients"),Builder->Health==90 && Builder->Metal==115);
    Builder->SetActorLocation(ServedAt);
    Supply->Tick(1.01f);
    TestTrue(TEXT("Station resumes after a clear service interval"),Builder->Metal==140);
    Builder->Metal=200;
    auto* In=Place(Kind::TeleEntrance,{4800,580,0});
    Builder->Metal=200;
    auto* Out=Place(Kind::TeleExit,{5100,790,0});
    if(!In || !Out){AddError(TEXT("Pad placement"));return false;}
    In->ReadyAt=0;
    In->Tick(.016f);
    TestFalse(TEXT("An assembling exit is not paired"),In->Linked(*S));
    Out->ReadyAt=0;
    const int32 OwnerId=Out->OwnerPlayerId;
    Out->OwnerPlayerId=OwnerId+1;
    In->Tick(.016f);
    TestFalse(TEXT("Another engineer's exit cannot pair"),In->Linked(*S));
    Out->OwnerPlayerId=OwnerId;
    const FVector Entry=In->GetActorLocation()+FVector(0,0,80);
    Builder->SetActorLocation(Entry);
    auto* Wall=NewObject<UBoxComponent>(S);
    Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Wall->SetCollisionResponseToAllChannels(ECR_Block);
    Wall->SetBoxExtent(FVector(48,48,90));
    Wall->SetWorldLocation(Out->GetActorLocation()+FVector(0,0,96));
    Wall->RegisterComponent();
    // A wall on the same actor that owns the map cannot be ignored as a unit.
    Wall->SetBoxExtent(FVector(12,48,90));
    Wall->SetWorldLocation(Gun->GetActorLocation()+FVector(-80,0,0));
    const FVector Blast=Gun->GetActorLocation()-FVector(150,0,0);
    Mode->DamageModeActorsInRadius(Blast,210,48,nullptr,S);
    TestEqual(TEXT("Wall shields building"),Gun->Health,216);
    Wall->SetWorldLocation(Out->GetActorLocation()+FVector(0,0,96));
    Mode->DamageModeActorsInRadius(Blast,210,48,nullptr,Gun);
    TestEqual(TEXT("Direct strike excluded from splash"),Gun->Health,216);
    Mode->DamageModeActorsInRadius(Blast,210,48,nullptr,nullptr);
    TestTrue(TEXT("Exposed building receives splash"),Gun->Health<216);
    In->Tick(.016f);
    TestTrue(TEXT("Obstructed exit preserves cooldown and position"),In->TeleCooldown==0 && Builder->GetActorLocation().Equals(Entry));
    TestTrue(TEXT("Blocked transfer never starts a cooldown"),In->Linked(*S) && Out->Linked(*S) &&
        In->PadReadyAt==0. && Out->PadReadyAt==0.);
    Wall->DestroyComponent();
    In->Tick(.016f);
    TestTrue(TEXT("Paired transfer"),In->TeleCooldown>0 && FVector::Dist2D(Builder->GetActorLocation(),Out->GetActorLocation())<2);
    const double Until=In->PadReadyAt;
    TestTrue(TEXT("Both ends share a five-second recharge"),!In->PadAvailable(*S) && !Out->PadAvailable(*S) &&
        Until==Out->PadReadyAt && FMath::IsNearlyEqual(Until-S->GetServerWorldTimeSeconds(),5.,.01));
    const FVector Destination=Builder->GetActorLocation();
    Builder->SetActorLocation(Entry);
    In->Tick(.2f);
    TestTrue(TEXT("Recharge prevents an immediate repeat"),Builder->GetActorLocation().Equals(Entry) &&
        In->PadReadyAt==Until && In->TeleCooldown>4.f);
    Builder->SetActorLocation(Destination);
    auto Spawn=[&](int32 Id,FVector At){
        auto* Controller=World->SpawnActor<AArenaTeamController>();
        if(!Controller->Prepare(Id,1-Side,TEXT("Target"))) return (ARelayRunner*)nullptr;
        auto* Pawn=World->SpawnActor<ARelayRunner>(At,FRotator::ZeroRotator);
        if(Pawn){
            Controller->Possess(Pawn);
            Mode->Players.Add(Pawn);
            Pawn->Health=100;
            Pawn->Grace=0;
        }
        return Pawn;
    };
    auto* Target=Spawn(10901,{4900,-190,90});
    auto* Nearby=Spawn(10902,{5020,-240,90});
    if(!Target || !Nearby) return false;
    Target->DisguiseTeam=Nearby->DisguiseTeam=Side;
    Gun->TurretYaw=90;
    Gun->Tick(.05f);
    TestEqual(TEXT("Disguised targets ignored"),Gun->Ammo,40);
    Target->DisguiseTeam=-1;
    Gun->Ammo=0;
    Gun->Tick(.06f);
    TestEqual(TEXT("Real rocket consumed"),Gun->Rockets,3);
    TestEqual(TEXT("Empty gun does no instant damage"),Target->Health,100);
    Mode->TickCores(.06f);
    TestEqual(TEXT("Rocket still flying"),Target->Health,100);
    Gun->ApplyDamage(500,nullptr);
    for(int32 I=0;I<10;++I) Mode->TickCores(.06f);
    TestEqual(TEXT("Direct impact after gun loss"),Target->Health,35);
    TestTrue(TEXT("Separate radial falloff"),Nearby->Health<100 && Nearby->Health>52);
    return true;
}
#endif
