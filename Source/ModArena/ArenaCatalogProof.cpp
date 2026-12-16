#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Conversion/SaltRun.h"
#include "Conversion/RelayMode.h"
#include "Engine/World.h"
#include "InputKeyEventArgs.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

namespace ArenaCatalogProof
{
// Follow ordinary commands in one process, including a shop replacement,
// a class change and a return from a conversion to the original catalog.
struct FCase { int32 Mode; const TCHAR* Pack; const TCHAR* First; const TCHAR* Second; };
static const FCase Route[]={
    {6,TEXT("salt"),TEXT("spark"),TEXT("wave")},
    {8,TEXT("relay"),TEXT("swift"),TEXT("bastion")},
    {3,TEXT("beam"),TEXT("lance"),nullptr},
    {4,TEXT("freeze"),TEXT("rime"),nullptr},
    {5,TEXT("instafreeze"),TEXT("glacier"),nullptr},
    {7,TEXT("surge"),TEXT("surge"),nullptr},
    {9,TEXT("circuit"),TEXT("duet"),nullptr},
    {0,TEXT("arena"),TEXT("pulse"),nullptr}
};
enum class EStep { Setup, Browse, Activate, Launch, Inspect, Cycle, Switch, Upgrade, Support, LiveSalt, Pause, Leave, Return, Done };

void Tick(AArenaState& S,float Dt)
{
    static EStep Step=EStep::Setup;
    static int32 Index=0,ShopIndex=0;
    static FString ExpectedMap;
    static const bool SoundRun=FParse::Param(FCommandLine::Get(),TEXT("ActionJourney"));
    static float Age=0,Delay=0;
    static FKey Held;
    static TWeakObjectPtr<AArenaState> Previous;
    static TWeakObjectPtr<UProceduralMeshComponent> Last;
    if(Step==EStep::Done) return;
    auto* PC=S.GetWorld()->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const FCase& Item=Route[Index];
    auto Fail=[&](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("PACK failed reason=%s index=%d step=%d age=%.2f mode=%d page=%d row=%d state=%s"),
            Why,Index,int(Step),Age,P?P->ChoiceMode:-1,P?P->FrontPage:-1,P?P->FrontRow:-1,*ArenaCatalog::Profile(&S));
        Step=EStep::Done;
        FPlatformMisc::RequestExit(false);
    };
    if((Age+=Dt)>(Step==EStep::LiveSalt?28.f:14.f)) return Fail(TEXT("timeout"));
    if(!P || P->bFrontTravel || !P->Scorecard()) return;
    auto Input=[&](FKey Key,bool Press){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
            Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if(Held.IsValid()){Input(Held,false);Held=FKey();}
    if((Delay-=Dt)>0) return;
    auto Go=[&](EStep Next){Step=Next;Age=0;};
    auto Press=[&](FKey Key){Input(Key,true);Held=Key;Delay=.1f;};
    auto CheckItem=[&](const TCHAR* Action){
        const auto* Gear=P->FindComponentByClass<UArenaGear>();
        if(!Gear || Gear->ConfirmedSlot()!=0 || Gear->DisplaySlot()!=0) return false;
        TInlineComponentArray<UProceduralMeshComponent*> Parts(P);
        UProceduralMeshComponent* Hand=nullptr;
        for(auto* Part:Parts){
            if(Part->GetAttachSocketName()!=TEXT("hand_r")) continue;
            if(Hand || !Part->IsRegistered() || Part->GetNumSections()==0 || !Part->bOwnerNoSee ||
                Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return false;
            Hand=Part;
        }
        if(!Hand || !Hand->ComponentHasTag(FName(*(FString(TEXT("ArenaForm."))+Action)))) return false;
        const auto& Entry=ArenaCatalog::View(&S,0,ArenaCatalog::Kit(P));
        TInlineComponentArray<UStaticMeshComponent*> Shells(P);
        int32 HeldCount=0,ViewCount=0;
        for(auto* Shell:Shells){
            if(!Shell->IsRegistered() || !Shell->GetStaticMesh()) continue;
            const bool HeldItem=Shell->ComponentHasTag(TEXT("ArenaCollector"));
            // Unreal also attaches a hidden editor camera mesh to Eyes.
            if(!HeldItem && (!Shell->IsAttachedTo(P->Eyes) ||
               !Shell->GetStaticMesh()->GetOutermost()->GetName().StartsWith(TEXT("/Game/Pickups/")))) continue;
            if(!Entry.Collector || Shell->GetStaticMesh()->GetOutermost()->GetName()!=Entry.Collector ||
               !Shell->IsVisible() || Shell->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
               Shell->GetMaterialIndex(TEXT("Ion"))==INDEX_NONE) return false;
            if(HeldItem){
                if(Shell->GetAttachParent()!=Hand || !Shell->bOwnerNoSee) return false;
                ++HeldCount;
            }else{
                if(!Shell->bOnlyOwnerSee) return false;
                ++ViewCount;
            }
        }
        if(HeldCount!=int32(Entry.Collector!=nullptr) || HeldCount!=ViewCount) return false;
        if(Last.IsValid() && Last->IsRegistered()) return false;
        Last=Hand;
        UE_LOG(LogTemp,Display,TEXT("PACK checked id=%s action=%s form=1 private=1"),Item.Pack,Action);
        return true;
    };
    auto ActivateSound=[&](){
        // The server must reject another action on the very same tick.
        PC->SetControlRotation(FRotator(80,0,0));
        const float Prior=P->LastAccepted;
        P->ServerPulse(false);
        const float Stamp=P->LastAccepted;
        P->ServerPulse(false);
        return Stamp>Prior && P->LastAccepted==Stamp;
    };
    switch(Step){
    case EStep::Setup:
        if(!S.bLobbyOpen || !P->bFrontFocus || Age<.45f) return;
        if(P->FrontPage || P->FrontRow || S.GetNetMode()!=NM_Standalone) return Fail(TEXT("setup"));
        Press(EKeys::M);Go(EStep::Browse);break;
    case EStep::Browse:
        if(P->FrontPage!=6 || P->FrontRow) return Fail(TEXT("mods menu"));
        if(Item.Mode && P->ModIndex!=Item.Mode-3){Press(EKeys::Right);break;}
        Press(EKeys::Down);Go(EStep::Activate);break;
    case EStep::Activate:
        if(!Item.Mode && P->FrontRow==1){Press(EKeys::Down);break;}
        if(P->FrontRow!=(Item.Mode?1:2)) return Fail(TEXT("activate row"));
        Press(EKeys::Enter);Go(EStep::Launch);break;
    case EStep::Launch:
        if(P->FrontPage || P->FrontRow || P->ChoiceMode!=Item.Mode) return Fail(TEXT("mode"));
        Previous=&S;Press(EKeys::Enter);Go(EStep::Inspect);break;
    case EStep::Inspect:
        if(Previous.Get()==&S || S.bLobbyOpen || S.Warmup>0 || S.Elapsed<.18f) return;
        if(!S.bFromLobby || S.Winner>=0 || ArenaCatalog::Profile(&S)!=Item.Pack || !CheckItem(Item.First))
            return Fail(TEXT("first form"));
        if(SoundRun){
            if(Cast<ASaltRunner>(P)){
                if(S.Flow.Phase!="Buy" || ActivateSound()) return Fail(TEXT("audio during shop"));
                if(ShopIndex==0){Go(EStep::LiveSalt);break;}
            }else if(!ActivateSound()) return Fail(TEXT("first activation"));
        }
        if(Item.Mode==9 && !SoundRun){
            ExpectedMap=S.Layout=="Foundry"?TEXT("PumpHouse"):S.Layout=="PumpHouse"?TEXT("Spillway"):TEXT("Foundry");
            Previous=&S;
            Press(EKeys::F4);
            Go(EStep::Cycle);
            break;
        }
        if(Item.Second){Press(EKeys::Two);Go(EStep::Switch);break;}
        Press(EKeys::Escape);Go(EStep::Pause);break;
    case EStep::Cycle:
        if(Previous.Get()==&S || S.bLobbyOpen || S.Warmup>0 || S.Elapsed<.18f) return;
        if(S.Layout!=ExpectedMap || !S.bFromLobby || ArenaCatalog::Profile(&S)!="circuit" || !CheckItem(TEXT("duet")))
            return Fail(TEXT("Circuit F4 travel"));
        UE_LOG(LogTemp,Display,TEXT("PACK Circuit F4 retained Duet on %s"),*S.Layout);
        Press(EKeys::Escape);Go(EStep::Pause);break;
    case EStep::Switch:
        if(Age<.22f) return;
        if(ArenaCatalog::Kit(P)!=1 || !CheckItem(Item.Second)) return Fail(TEXT("replacement form"));
        if(const auto* Salt=Cast<ASaltRunner>(P)){
            if(Salt->Credits!=2) return Fail(TEXT("trade balance"));
            if(SoundRun && ShopIndex==1){Go(EStep::LiveSalt);break;}
            Press(EKeys::Three);Go(EStep::Upgrade);break;
        }
        if(Cast<ARelayRunner>(P)){Press(EKeys::E);Go(EStep::Support);break;}
        Press(EKeys::Escape);Go(EStep::Pause);break;
    case EStep::Support:{
        if(Age<.20f) return;
        auto* Ward=CastChecked<ARelayRunner>(P);
        if(!Ward->bWarden || Ward->Barrier!=25 || Ward->BarrierUntil<S.Elapsed+4.f ||
           Ward->ReadyAt<S.Elapsed+13.f || Ward->SupportReady()) return Fail(TEXT("warden support input"));
        if(SoundRun && !ActivateSound()) return Fail(TEXT("warden activation"));
        UE_LOG(LogTemp,Display,TEXT("PACK relay key E confirmed barrier=25"));
        Press(EKeys::Escape);Go(EStep::Pause);break;
    }
    case EStep::Upgrade:
        if(Age<.22f) return;
        if(ArenaCatalog::Kit(P)!=2 || CastChecked<ASaltRunner>(P)->Credits || !CheckItem(TEXT("saltprism")))
            return Fail(TEXT("final trade"));
        if(SoundRun){Go(EStep::LiveSalt);break;}
        Press(EKeys::Escape);Go(EStep::Pause);break;
    case EStep::LiveSalt:
        if(S.Flow.Phase!="Live") return;
        if(ArenaCatalog::Kit(P)!=ShopIndex || !ActivateSound()) return Fail(TEXT("live shop kit"));
        Press(EKeys::Escape);Go(EStep::Pause);break;
    case EStep::Pause:
        if(!P->bMenu || P->FrontPage!=3) return Fail(TEXT("pause"));
        Press(EKeys::Down);Go(EStep::Leave);break;
    case EStep::Leave:
        if(P->FrontRow==1){Press(EKeys::Down);break;}
        if(P->FrontRow!=2) return Fail(TEXT("leave"));
        Previous=&S;Press(EKeys::Enter);Go(EStep::Return);break;
    case EStep::Return:
        if(Previous.Get()==&S || !S.bLobbyOpen || !P->bFrontFocus) return;
        if((Last.IsValid() && Last->IsRegistered()) || S.PlayerArray.Num()!=1 || S.Winner>=0 ||
           !S.BotCards.IsEmpty() || !S.Snapshot.IsEmpty() || !S.OrbPositions.IsEmpty()) return Fail(TEXT("old room"));
        if(SoundRun && !Index && ShopIndex++<2){Go(EStep::Setup);break;}
        if(++Index<UE_ARRAY_COUNT(Route)){Go(EStep::Setup);break;}
        UE_LOG(LogTemp,Display,TEXT("PACK passed rooms=8 forms=11"));
        Go(EStep::Done);
        FPlatformMisc::RequestExit(false);
        break;
    default: break;
    }
}
}
#endif
