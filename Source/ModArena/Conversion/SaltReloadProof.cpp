#if !UE_BUILD_SHIPPING
#include "SaltRun.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

namespace SaltReloadProof
{
constexpr int32 Wave=1;

// The local pawn also has a hidden world gun. Do not let that copy stand
// in for the camera mesh or accept a procedural fallback in a cooked build.
bool WaveParts(ASaltRunner* Hero,bool Camera,bool Detached)
{
    TInlineComponentArray<UStaticMeshComponent*> Meshes(Hero);
    const USceneComponent* Root=nullptr;
    int32 Parts=0,Magazines=0,Stocks=0;
    for(auto* Part:Meshes){
        if(!Part->IsRegistered() || Part->bOnlyOwnerSee!=Camera || Part->bOwnerNoSee==Camera) continue;
        const bool Stock=Part->ComponentHasTag(TEXT("ArenaCollector"));
        if(!Stock && !Part->ComponentHasTag(TEXT("ArenaReloadPart"))) continue;
        if(!Part->GetStaticMesh() || Part->bHiddenInGame || Part->IsVisible()!=(Stock?!Detached:Detached)) return false;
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
    if(ReloadProofAck==5 || !State->bFromLobby || !Scorecard()) return;
    // NetProof bypasses normal client input and the first-person tick.
    UpdateViewModel(State,Dt);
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
               SaltReloadProof::WaveParts(Hero,Camera,false)){
                UE_LOG(LogTemp,Display,TEXT("SESSION reload view=%s wave=ready"),View);
                ++Step;
            }else if(Step==1 && Gun.Reloading() && Gun.Loaded==29 && Gun.Reserve==90 &&
                     SaltReloadProof::WaveParts(Hero,Camera,true)){
                UE_LOG(LogTemp,Display,TEXT("SESSION reload view=%s wave=detached ammo=29/90"),View);
                ++Step;
            }else if(Step==2 && !Gun.Reloading() && Gun.Loaded==30 && Gun.Reserve==89 &&
                     SaltReloadProof::WaveParts(Hero,Camera,false)){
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
    if(ProofPhase==0){
        // Front=Match starts its lifecycle only after the dedicated warmup.
        if(!Board()->Flow.Serial || Board()->Warmup>0) return false;
        if(Board()->Flow.Phase!="Buy") return Fail(TEXT("buy"));
        for(auto* P:Pair){
            P->ChooseKit(SaltReloadProof::Wave);
            if(P->Kit!=SaltReloadProof::Wave) return Fail(TEXT("Wave purchase"));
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
            P->ChooseKit(SaltShop::Fold);
            if(P->Kit!=SaltShop::Fold) return Fail(TEXT("Fold purchase"));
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
        if(!Reset()) return Fail(TEXT("reset"));
        UE_LOG(LogTemp,Display,TEXT("SESSION reload verified wave=30/89 fold=6/31"));
        ProofPhase=0;
        return true;
    }
    return false;
}
#endif
