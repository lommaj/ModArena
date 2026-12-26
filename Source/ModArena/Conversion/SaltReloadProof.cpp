#if !UE_BUILD_SHIPPING
#include "SaltRun.h"
#include "../ArenaCatalog.h"
#include "SaltBallistics.h"
#include "Misc/Paths.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"
#if WITH_EDITOR
#include "UnrealClient.h"
#endif

namespace SaltReloadProof
{
constexpr int32 Wave=1;
constexpr int32 Firearms[]={0,1,2,3,4,5,6,8,SaltShop::M4A1S,SaltShop::Deagle};
constexpr int32 Trials=2*UE_ARRAY_COUNT(Firearms);
constexpr int32 First=5;
constexpr int32 Watch=First+Trials;
constexpr int32 Done=Watch+1;

// The local pawn also has a hidden world gun. Do not let that copy stand
// in for the camera mesh or accept a procedural fallback in a cooked build.
bool MagazineParts(ASaltRunner* Hero,bool Camera,bool Detached)
{
    TInlineComponentArray<UStaticMeshComponent*> Meshes(Hero);
    const USceneComponent* Root=nullptr;
    int32 Parts=0,Magazines=0,Stocks=0;
    for(auto* Part:Meshes){
        if(!Part->IsRegistered() || Part->bOnlyOwnerSee!=Camera || Part->bOwnerNoSee==Camera) continue;
        const bool Stock=Part->ComponentHasTag(TEXT("ArenaCollector"));
        if(!Stock && !Part->ComponentHasTag(TEXT("ArenaReloadPart"))) continue;
        if(!Part->GetStaticMesh() || Part->bHiddenInGame || Part->IsVisible()!=(Stock?!Detached:Detached)) return false;
        const FString Base=FPaths::GetCleanFilename(ArenaCatalog::Rows(TEXT("salt"))[Hero->Kit].Collector);
        const FString Suffix=Stock?TEXT(""):Part->ComponentHasTag(TEXT("ArenaReloadMag"))?TEXT("_Mag"):TEXT("_Open");
        if(Part->GetStaticMesh()->GetName()!=Base+Suffix) return false;
        if(!Root) Root=Part->GetAttachParent();
        if(!Root || Root!=Part->GetAttachParent() || !Root->IsVisible()) return false;
        if(Stock){++Stocks;continue;}
        ++Parts;
        if(Part->ComponentHasTag(TEXT("ArenaReloadMag"))){
            ++Magazines;
            if(Detached && Part->GetRelativeLocation().Size()<5.) return false;
        }
    }
    return Parts==2 && Magazines==1 && Stocks==1;
}

bool Shell(ASaltRunner* Hero,bool Camera,bool Visible)
{
    TInlineComponentArray<UProceduralMeshComponent*> Parts(Hero);
    for(auto* Part:Parts){
        if(!Part->ComponentHasTag(Camera?TEXT("ArenaViewInsert"):TEXT("ArenaHeldInsert"))) continue;
        return Part->IsRegistered() && Part->GetNumSections()>0 && Part->bOnlyOwnerSee==Camera &&
            Part->bOwnerNoSee!=Camera && Part->IsVisible()==Visible && !Part->bHiddenInGame;
    }
    return false;
}
}

void ASaltRunner::ObserveReloadProof(ASaltRunState* State,float Dt)
{
    using namespace SaltReloadProof;
    if(ReloadProofAck==Done || !State->bFromLobby || !Scorecard()) return;
    // NetProof bypasses normal client input and the first-person tick.
    UpdateViewModel(State,Dt);
    if(ReloadProofAck==First && Kit==SaltShop::Knot){
        if(bBladeVerified) return;
        // Both views must have the cooked blade mounted before either attacks.
        const double Now=GetWorld()->GetTimeSeconds();
        int32 Ready=0,Recovered=0;
        for(TActorIterator<ASaltRunner> It(GetWorld());It;++It){
            ASaltRunner* Hero=*It;
            if(!Hero->Scorecard() || Hero->Kit!=Kit || Hero->Ammo.Kit!=Kit) continue;
            const bool Camera=Hero==this;
            TInlineComponentArray<UStaticMeshComponent*> Parts(Hero);
            for(auto* Part:Parts){
                if(!Part->ComponentHasTag(TEXT("ArenaCollector")) || !Part->IsVisible() ||
                   Part->bOnlyOwnerSee!=Camera || !Part->GetStaticMesh() ||
                   Part->GetStaticMesh()->GetFName()!=FName(TEXT("SM_Knot158"))) continue;
                // Opponents at opposite spawn points can be outside the viewport.
                if(!Camera && !Hero->BladeTickOption.IsSet()){
                    Hero->BladeTickOption=Hero->GetMesh()->VisibilityBasedAnimTickOption;
                    Hero->GetMesh()->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
                }
                const FVector At=Camera?Part->GetAttachParent()->GetRelativeLocation():
                    Hero->GetActorTransform().InverseTransformPosition(Part->GetComponentLocation());
                ++Ready;
                if(Hero->BladeStartedAt<0.) Hero->BladeRest=At;
                else{
                    const double Travel=FVector::Distance(At,Hero->BladeRest);
                    Hero->BladeTravel=FMath::Max(Hero->BladeTravel,Travel);
                    if(Now-Hero->BladeStartedAt>.30 && Hero->BladeTravel>8. && Travel<5. &&
                       !Hero->Ammo.Loaded && !Hero->Ammo.Reserve && !Hero->Ammo.Reloading() && Hero->Flash==0.f) ++Recovered;
                }
                break;
            }
        }
        if(Ready!=2) return;
        if(BladeReadyAt<0.) BladeReadyAt=Now;
        if(!bReloadProofSent && Now-BladeReadyAt>.55){
            bReloadProofSent=true;
            ServerProofAck();
        }
        if(State->Notice==TEXT("blade-ready") && BladeStartedAt<0.){
            StartBladeThrust();
            ServerPulse(false);
        }
        if(BladeStartedAt>=0. && Now-BladeStartedAt>1.5 && Recovered!=2){
            for(TActorIterator<ASaltRunner> It(GetWorld());It;++It)
                UE_LOG(LogTemp,Error,TEXT("SESSION blade failed owner=%d travel=%.2f start=%.3f"),int32(*It==this),It->BladeTravel,It->BladeStartedAt);
            FPlatformMisc::RequestExit(false);
            return;
        }
        if(Recovered==2){
            UE_LOG(LogTemp,Display,TEXT("SESSION blade owner=extended remote=extended recovered=2 flash=0 ammo=0/0"));
            for(TActorIterator<ASaltRunner> It(GetWorld());It;++It){
                if(It->BladeTickOption.IsSet()) It->GetMesh()->VisibilityBasedAnimTickOption=It->BladeTickOption.GetValue();
                UE_LOG(LogTemp,Display,TEXT("SESSION blade view=%s travel=%.2f"),*It==this?TEXT("owner"):TEXT("remote"),It->BladeTravel);
            }
            bBladeVerified=true;
            bReloadProofSent=false;
            ServerProofAck();
        }
        return;
    }
    if(ReloadProofAck==Watch){
        auto* PC=CastChecked<APlayerController>(GetController());
        auto* Focus=Cast<ASaltRunner>(PC->GetViewTarget());
        if(!Focus || Focus->Kit!=Wave || Focus->Ammo.Kit!=Wave ||
           (Focus!=this && !CanFollowSalt(Focus,State))) return;
        if(Focus!=this) Focus->UpdateViewModel(State,Dt);
        const auto& Gun=Focus->Ammo;
        if(!bReloadProofSent && Gun.Reloading() && MagazineParts(Focus,true,true)){
            bReloadProofSent=true;
            UE_LOG(LogTemp,Display,TEXT("SESSION follow reload view=%s detached"),Focus==this?TEXT("owner"):TEXT("spectator"));
        }else if(bReloadProofSent && !Gun.Reloading() && Gun.Loaded==30 && Gun.Reserve==89 && MagazineParts(Focus,true,false)){
            UE_LOG(LogTemp,Display,TEXT("SESSION follow reload view=%s seated ammo=30/89"),Focus==this?TEXT("owner"):TEXT("spectator"));
            ReloadProofAck=Done;
            ServerProofAck();
        }
        return;
    }
    if(ReloadProofAck>=First){
        const int32 Trial=ReloadProofAck-First;
        const int32 Index=Firearms[Trial/2];
        const bool Empty=(Trial%2)!=0;
        const auto& Rule=SaltAmmo::Rule(Index);
        const int32 Spent=Empty?Rule.Capacity:1;
        int32 Complete=0;
        for(TActorIterator<ASaltRunner> It(GetWorld());It;++It){
            auto* Hero=*It;
            const auto& Gun=Hero->Ammo;
            if(!Hero->Scorecard() || Hero->Kit!=Index || Gun.Kit!=Index) continue;
            const bool Camera=Hero==this;
            auto& Step=Hero->ReloadProofStep;
            const int32 Begin=First+2*Trial;
#if WITH_EDITOR
            // Collect the owner's live partial reload while the fixture is
            // moving. Never pause the client or alter the proof's clock.
            if(Camera && !Empty && Gun.Reloading()){
                static const FString Folder=[](){
                    FString Path;
                    FParse::Value(FCommandLine::Get(),TEXT("SaltFrameDir="),Path);
                    return Path;
                }();
                if(!Folder.IsEmpty() && !FScreenshotRequest::IsScreenshotRequested()){
                    constexpr float Marks[]={.09f,.25f,.40f,.57f,.73f,.79f,.90f};
                    const float T=Gun.Progress(State->GetServerWorldTimeSeconds());
                    static int32 LastTrial=INDEX_NONE,LastMark=INDEX_NONE;
                    if(LastTrial!=Trial){ LastTrial=Trial; LastMark=INDEX_NONE; }
                    // Sample the owner at live match speed. Save actual server
                    // times so a slow readback never stretches a reload in post.
                    static const bool Film=FParse::Param(FCommandLine::Get(),TEXT("SaltReloadFilm"));
                    if(Film){
                        const double Now=State->GetServerWorldTimeSeconds();
                        static double Next=0.;
                        if(LastMark==INDEX_NONE || Now>=Next){
                            const FString File=FString::Printf(TEXT("Live%02d-%03d.png"),Index,++LastMark);
                            FScreenshotRequest::RequestScreenshot(Folder/File,true,false);
                            UE_LOG(LogTemp,Display,TEXT("SALT_LIVE %s phase=%.4f server=%.6f"),*File,T,Now);
                            Next=Now+1./30.;
                        }
                    }else
                    for(int32 N=UE_ARRAY_COUNT(Marks)-1;N>LastMark;--N){
                        if(T<Marks[N]) continue;
                        const FString File=FString::Printf(TEXT("Kit%02d-%02d.png"),Index,N);
                        FScreenshotRequest::RequestScreenshot(Folder/File,false,false);
                        UE_LOG(LogTemp,Display,TEXT("SALT_FRAME %s phase=%.4f"),*File,T);
                        LastMark=N;
                        break;
                    }
                }
            }
#endif
            if(Camera && !Empty && !bReloadProofSent && Gun.Loaded==Rule.Capacity-1 &&
               Gun.Reserve==Rule.Reserve && !Gun.Reloading()){
#if WITH_EDITOR
                if(FCString::Strifind(FCommandLine::Get(),TEXT("-SaltFrameDir="))){
                    if(auto* ControllerPC=Cast<APlayerController>(GetController()))
                        ControllerPC->SetControlRotation(FRotator(-4.,174.,0.));
                }
#endif
                ServerReload(State->Flow.Serial,Index);
                bReloadProofSent=true;
            }
            if(Camera && Gun.Reloading() && !Empty && Gun.Progress(State->GetServerWorldTimeSeconds())<.5f){
                AddMovementInput(FVector::RightVector,(Trial/2)%2?-1.f:1.f,true);
                bReloadProofMoving|=GetVelocity().Size2D()>10.;
            }
            if(Step==Begin && Gun.Reloading() && Gun.Reserve==Rule.Reserve &&
               Gun.Loaded==Rule.Capacity-Spent &&
               (Index==SaltShop::Fold?Shell(Hero,Camera,true):MagazineParts(Hero,Camera,true))){
                ++Step;
            }
            if(Step==Begin+1 && !Gun.Reloading() && Gun.Loaded==Rule.Capacity &&
               Gun.Reserve==Rule.Reserve-Spent &&
               (Index==SaltShop::Fold?Shell(Hero,Camera,false):MagazineParts(Hero,Camera,false))){
                UE_LOG(LogTemp,Display,TEXT("SESSION matrix kit=%d view=%s start=%s cycle=complete ammo=%d/%d moving=%d"),
                    Index,Camera?TEXT("owner"):TEXT("remote"),Empty?TEXT("empty"):TEXT("partial"),
                    Gun.Loaded,Gun.Reserve,int32(Camera && bReloadProofMoving));
                ++Step;
            }
            if(Step==Begin+2) ++Complete;
        }
        if(Complete==2){
            ++ReloadProofAck;
            bReloadProofSent=bReloadProofMoving=false;
            ServerProofAck();
        }
        return;
    }
    if(!bReloadProofSent && State->Flow.Phase=="Live" && Kit==SaltReloadProof::Wave &&
       Ammo.Kit==Kit && Ammo.Loaded==29 && Ammo.Reserve==90 && !Ammo.Reloading()){
        ServerReload(State->Flow.Serial,Kit);
        bReloadProofSent=true;
    }
    int32 Observed=0;
    uint8 Common=5;
    for(TActorIterator<ASaltRunner> It(GetWorld());It;++It){
        auto* Hero=*It;
        if(!Hero->Scorecard() || Hero->Kit!=Hero->Ammo.Kit) continue;
        const bool Camera=Hero==this;
        const TCHAR* View=Camera?TEXT("owner"):TEXT("remote");
        const auto& Gun=Hero->Ammo;
        auto& Step=Hero->ReloadProofStep;
        if(Gun.Kit==SaltReloadProof::Wave){
            if(Step==0 && Gun.Loaded==30 && Gun.Reserve==90 && !Gun.Reloading() &&
               SaltReloadProof::MagazineParts(Hero,Camera,false)){
                UE_LOG(LogTemp,Display,TEXT("SESSION reload view=%s wave=ready"),View);
                ++Step;
            }else if(Step==1 && Gun.Reloading() && Gun.Loaded==29 && Gun.Reserve==90 &&
                     SaltReloadProof::MagazineParts(Hero,Camera,true)){
                UE_LOG(LogTemp,Display,TEXT("SESSION reload view=%s wave=detached ammo=29/90"),View);
                ++Step;
            }else if(Step==2 && !Gun.Reloading() && Gun.Loaded==30 && Gun.Reserve==89 &&
                     SaltReloadProof::MagazineParts(Hero,Camera,false)){
                UE_LOG(LogTemp,Display,TEXT("SESSION reload view=%s wave=seated ammo=30/89"),View);
                ++Step;
            }
        }else if(Gun.Kit==SaltShop::Fold){
            if(Step==3 && Gun.Reloading() && Gun.Loaded==6 && Gun.Reserve==32 &&
               SaltReloadProof::Shell(Hero,Camera,true)){
                UE_LOG(LogTemp,Display,TEXT("SESSION reload view=%s fold=inserting ammo=6/32"),View);
                ++Step;
            }else if(Step==4 && !Gun.Reloading() && Gun.Loaded==6 && Gun.Reserve==31 &&
                     SaltReloadProof::Shell(Hero,Camera,false)){
                UE_LOG(LogTemp,Display,TEXT("SESSION reload view=%s fold=interrupted ammo=6/31"),View);
                ++Step;
            }
        }
        Common=FMath::Min(Common,Step);
        ++Observed;
    }
    if(Observed==2 && Common>ReloadProofAck && (Common==1 || Common==3 || Common==5)){
        ReloadProofAck=Common;
        if(Common==First) bReloadProofSent=false;
        ServerProofAck();
    }
}

bool ASaltRunMode::RunReloadProof()
{
    auto Fail=[this](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("SESSION reload proof failed phase=%d reason=%s"),ProofPhase,Why);
        FPlatformMisc::RequestExit(false);
        return false;
    };
    if(!bNetProof || GetNetMode()!=NM_DedicatedServer || !Board()->bFromLobby) return Fail(TEXT("fixture"));
    ASaltRunner* Pair[]={CastChecked<ASaltRunner>(Players[0].Get()),CastChecked<ASaltRunner>(Players[1].Get())};
    auto Ready=[&](){
        if(!Pair[0]->bProofAck || !Pair[1]->bProofAck) return false;
        for(auto* P:Pair) P->bProofAck=false;
        return true;
    };
    auto Reset=[this](){return SignalPhase("RosterLost") && SignalPhase("StartGame");};
    auto BuyPrimary=[](ASaltRunner& P,int32 Index){
        // Each fresh match starts with pistol-round cash. Fund exactly one
        // primary in this dedicated reload fixture and use the real shop.
        const int32 Price=SaltShop::DollarCost(Index);
        if(P.Credits!=SaltShop::StartingCash || P.PrimaryKit!=INDEX_NONE ||
           P.PrimaryPaidThisRound!=0 || Price<=0 || Price>SaltShop::MaxCash) return false;
        P.Credits=Price;
        P.ChooseKit(Index);
        return P.Kit==Index && P.PrimaryKit==Index && P.ActiveSlot==0 &&
            P.Ammo.Kit==Index && P.PrimaryPaidThisRound==Price && P.Credits==0;
    };
    auto StartTrial=[&](int32 Trial){
        const int32 Index=SaltReloadProof::Firearms[Trial/2];
#if WITH_EDITOR
        // Optional photo run only. Start on the surveyed east route out of
        // the shaded buy room. The clients still walk and reload normally.
        if(Trial==0 && FParse::Param(FCommandLine::Get(),TEXT("SaltFrameLane"))){
            for(auto* P:Pair){
                const FVector Start(2690.,P==Pair[0]?-1640.:120.,92.);
                if(!P->TeleportTo(Start,FRotator(0.,174.,0.))) return false;
                P->ForceNetUpdate();
            }
        }
#endif
        for(auto* P:Pair){
            // Both clients inspect both perspectives. Issue the same test gun
            // to both sides without changing either team's purchase rules.
            P->Kit=Index;
            P->Ammo.Equip(Index);
            const int32 Count=(Trial%2)?P->Ammo.Capacity():1;
            for(int32 Shot=0;Shot<Count;++Shot) if(!P->TrySpendAmmo()) return false;
            if(P->Ammo.Reloading()!=(Trial%2!=0)) return false;
        }
        ProofPhase=-6-Trial;
        return true;
    };
    if(ProofPhase==0){
        // Front=Match starts its lifecycle only after the dedicated warmup.
        if(!Board()->Flow.Serial || Board()->Warmup>0) return false;
        if(Board()->Flow.Phase!="Buy") return Fail(TEXT("buy"));
        for(auto* P:Pair){
            if(!BuyPrimary(*P,SaltReloadProof::Wave)) return Fail(TEXT("Wave purchase"));
        }
        const auto Rows=ArenaCatalog::Rows(TEXT("salt"));
        for(int32 Index=0;Index<Rows.Num();++Index){
            const auto& Entry=Rows[Index];
            const auto& Rule=SaltAmmo::Rule(Index);
            const auto& Profile=SaltBallistics::Profile(Index);
            UE_LOG(LogTemp,Display,TEXT("SESSION kit %d %s damage=%d critical=%d cadence=%d cost=%d range=%d depth=%d single=%d ammo=%d/%d reload=%d"),
                Index,Entry.Action,int32(Entry.Primary),Profile.Critical,int32(Entry.DelayMS),int32(Entry.Cost),
                int32(Entry.BotRange),Profile.Depth,int32(Profile.SinglePress),Rule.Capacity,Rule.Reserve,Rule.ReloadMS);
        }
        ProofPhase=-1;
    }else if(ProofPhase==-1 && Ready()){
        AdvanceLifecycle(Board()->Flow.Deadline);
        for(auto* P:Pair) if(!P->TrySpendAmmo()) return Fail(TEXT("Wave spend"));
        ProofPhase=-2;
    }else if(ProofPhase==-2 && Ready()){
        for(auto* P:Pair) if(P->Ammo.Reloading() || P->Ammo.Loaded!=30 || P->Ammo.Reserve!=89)
            return Fail(TEXT("Wave ammo"));
        if(!Reset()) return Fail(TEXT("Fold round"));
        for(auto* P:Pair){
            if(!BuyPrimary(*P,SaltShop::Fold)) return Fail(TEXT("Fold purchase"));
        }
        ProofStart=ProofTime;
        ProofPhase=-3;
    }else if(ProofPhase==-3 && ProofTime-ProofStart>1.5f){
        AdvanceLifecycle(Board()->Flow.Deadline);
        for(auto* P:Pair){
            if(!P->TrySpendAmmo() || !P->TrySpendAmmo()) return Fail(TEXT("Fold spend"));
            P->ServerReload(Board()->Flow.Serial,P->Kit);
            if(!P->Ammo.Reloading()) return Fail(TEXT("Fold start"));
        }
        ProofPhase=-4;
    }else if(ProofPhase==-4 && Pair[0]->Ammo.Loaded==7 && Pair[1]->Ammo.Loaded==7){
        for(auto* P:Pair) if(!P->Ammo.Reloading() || !P->TrySpendAmmo() || P->Ammo.Reloading())
            return Fail(TEXT("Fold interrupt"));
        ProofStart=ProofTime;
        ProofPhase=-5;
    }else if(ProofPhase==-5 && ProofTime-ProofStart>.7f && Ready()){
        for(auto* P:Pair) if(P->Ammo.Reloading() || P->Ammo.Loaded!=6 || P->Ammo.Reserve!=31)
            return Fail(TEXT("Fold ammo"));
        for(auto* P:Pair){
            P->Kit=SaltShop::Knot;
            P->Ammo.Equip(P->Kit);
            P->ForceNetUpdate();
        }
        ProofPhase=-30;
    }else if(ProofPhase==-30 && Ready()){
        Board()->Notice=TEXT("blade-ready");
        Board()->ForceNetUpdate();
        ProofPhase=-31;
    }else if(ProofPhase==-31 && Ready()){
        Board()->Notice.Reset();
        for(auto* P:Pair) if(P->Ammo.Loaded || P->Ammo.Reserve || P->Ammo.Reloading())
            return Fail(TEXT("blade inventory"));
        UE_LOG(LogTemp,Display,TEXT("SESSION blade verified both clients"));
        if(!StartTrial(0)) return Fail(TEXT("first magazine"));
    }else if(ProofPhase<=-6 && ProofPhase>-6-SaltReloadProof::Trials && Ready()){
        const int32 Trial=-6-ProofPhase;
        const int32 Index=SaltReloadProof::Firearms[Trial/2];
        const auto& Rule=SaltAmmo::Rule(Index);
        const int32 Reserve=Rule.Reserve-((Trial%2)?Rule.Capacity:1);
        for(auto* P:Pair) if(P->Kit!=Index || P->Ammo.Reloading() || P->Ammo.Loaded!=Rule.Capacity || P->Ammo.Reserve!=Reserve)
            return Fail(TEXT("matrix ammunition"));
        UE_LOG(LogTemp,Display,TEXT("SESSION matrix kit=%d start=%s verified ammo=%d/%d"),
            Index,(Trial%2)?TEXT("empty"):TEXT("partial"),Rule.Capacity,Reserve);
        if(Trial+1<SaltReloadProof::Trials){
            if(!StartTrial(Trial+1)) return Fail(TEXT("matrix spend"));
            return false;
        }
        // Drop during a reload, then eliminate the second actor mid-reload
        // and let its actual local controller follow a surviving teammate.
        auto* Viewer=Pair[1];
        const int32 Serial=Board()->Flow.Serial;
        for(auto* P:Pair){
            P->Kit=SaltReloadProof::Wave;
            P->Ammo.Equip(P->Kit);
            if(!P->TrySpendAmmo()) return Fail(TEXT("interrupt spend"));
            P->ServerReload(Serial,P->Kit);
            if(!P->Ammo.Reloading()) return Fail(TEXT("interrupt start"));
        }
        Viewer->ServerTransfer(0,Serial);
        if(Viewer->Kit || Viewer->Ammo.Reloading() || Board()->Drops.Num()!=1 ||
           Board()->Drops[0].Ammo.Loaded!=29 || Board()->Drops[0].Ammo.Reloading()) return Fail(TEXT("reload drop"));
        if(!Viewer->TrySpendAmmo()) return Fail(TEXT("starter spend"));
        Viewer->ServerReload(Serial,0);
        if(!Viewer->Ammo.Reloading()) return Fail(TEXT("starter reload"));
        bInspectReloadFollow=true;
        Viewer->Health=0;
        ResetModeEffects(Viewer,false);
        if(Viewer->Ammo.Reloading() || Viewer->Ammo.Loaded!=12) return Fail(TEXT("death cancellation"));
        Viewer->Scorecard()->Team=Pair[0]->Scorecard()->Team;
        Viewer->Scorecard()->ForceNetUpdate();
        Viewer->ForceNetUpdate();
        --ProofPhase;
    }else if(ProofPhase==-6-SaltReloadProof::Trials && Ready()){
        bInspectReloadFollow=false;
        Pair[1]->Scorecard()->Team=1-Pair[0]->Scorecard()->Team;
        Pair[1]->Scorecard()->ForceNetUpdate();
        if(!Reset()) return Fail(TEXT("reset"));
        for(auto* P:Pair) if(P->Health!=100 || P->Kit || P->Ammo.Reloading() || P->Ammo.Loaded!=12 || P->Ammo.Reserve!=36)
            return Fail(TEXT("reset inventory"));
        UE_LOG(LogTemp,Display,TEXT("SESSION reload interrupted drop=29/90 death=cancelled respawn=12/36"));
        UE_LOG(LogTemp,Display,TEXT("SESSION reload verified wave=30/89 fold=6/31"));
        ProofPhase=0;
        return true;
    }
    return false;
}
#endif
