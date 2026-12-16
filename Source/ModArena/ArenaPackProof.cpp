#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaInstance.h"
#include "ArenaModBrowser.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"

// Validate the actual server inventories, including each DM runner's own bag.
// The explicit parameter keeps this independent of the runtime filter under test.
bool UArenaGearPool::VerifyPack(const AArenaState& S,AArenaRunner& Hero,int32 Mask,bool FirstFrame) const
{
    auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>();
    auto* Gear=Hero.FindComponentByClass<UArenaGear>();
    if(!Mode || !Gear || !Active || S.Rules.CatalogMask!=Mask || (Available&~Mask) ||
       Items.Num()!=8 || !ArmorItem || ArmorItem->IsVisible()!=bArmorAvailable) return false;
    for(int32 I=0;I<Items.Num();++I){
        const int32 Bit=2<<I;
        if(bool(Items[I])!=bool(Mask&Bit)) return false;
        if(Items[I] && Items[I]->IsVisible()!=bool(Available&Bit)) return false;
    }
    auto Valid=[Mask](const FArenaGearState& Bag){
        if(!(Bag.Owned&1) || (Bag.Owned&~Mask) || Bag.Selected>8 || !(Bag.Owned&(1<<Bag.Selected))) return false;
        for(int32 I=1;I<9;++I) if(!(Mask&(1<<I)) && Bag.Charge[I]) return false;
        return true;
    };
    if(S.Playlist=="DM" && (!Mode->Stats.IsEmpty() || !S.BotCards.IsEmpty() || Mode->Players.Num()!=5 ||
        Mode->Players.ContainsByPredicate([&Hero](const auto& Pawn){
            return !Pawn || !Pawn->Scorecard() || Pawn->Scorecard()->IsABot()!=(Pawn.Get()!=&Hero);
        }))) return false;
    static bool TookAllowedItem=false;
    if(FirstFrame) TookAllowedItem=false;
    for(AArenaRunner* Pawn:Mode->Players){
        auto* Kit=Pawn?Pawn->FindComponentByClass<UArenaGear>():nullptr;
        if(!Kit || !Valid(Kit->Inventory) || Kit->Equipped!=Kit->Inventory.Selected) return false;
        if(Mask==7 && S.Playlist=="DM" && Pawn!=&Hero){
            if(FirstFrame && (Kit->Grant(8) || Kit->Charges(8)!=0)) return false;
            if(!TookAllowedItem && (Kit->Inventory.Owned&6)){
                TookAllowedItem=true;
                UE_LOG(LogTemp,Display,TEXT("PACK rival pickup id=%d owned=%d mask=7"),
                    Pawn->Scorecard()->GetPlayerId(),int32(Kit->Inventory.Owned));
            }
        }
    }
    if(S.Playlist=="DM" && Mask==7 && S.Elapsed>=36.f && !TookAllowedItem) return false;
    if(FirstFrame){
        if(Available!=(Mask&~1) || !bArmorAvailable) return false;
        // A direct grant must obey the same policy as touching a pickup.
        if(Mask==7 && (Gear->Grant(8) || Gear->Charges(8)!=0)) return false;
    }
    return true;
}

namespace ArenaPackProof
{
void Check(AArenaState& S,float Dt)
{
    static int32 Step=0,Round=0,Checks=0,Total=0;
    static float Age=0,Delay=0;
    static FKey Held;
    const bool Export=FParse::Param(FCommandLine::Get(),TEXT("PackExport"));
    const bool Recovery=FParse::Param(FCommandLine::Get(),TEXT("PackRecovery"));
    static bool Recovered=false;
    const bool Alternate=FParse::Param(FCommandLine::Get(),TEXT("PackAlternate"));
    static TWeakObjectPtr<AArenaState> Old;
    auto* World=S.GetWorld();
    auto* PC=World->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* G=World->GetGameInstance<UArenaInstance>();
    auto Stop=[&](const TCHAR* Reason){
        if(Reason){
            UE_LOG(LogTemp,Error,TEXT("PACK failed step=%d run=%d elapsed=%.3f mask=%d page=%d row=%d reason=%s"),Step,Round,
                S.Elapsed,S.Rules.CatalogMask,P?P->FrontPage:-1,P?P->FrontRow:-1,Reason);
        }else{
            UE_LOG(LogTemp,Display,TEXT("PACK passed install=1 runs=5 refill=36 restore=511 checks=%d"),Total);
        }
        Step=-1;
        FPlatformMisc::RequestExit(false);
    };
    if(Step<0) return;
    if((Age+=Dt)>135) return Stop(TEXT("timeout"));
    if(!P || P->bFrontTravel || !P->Scorecard() || !G || Age<.5f || (Delay-=Dt)>0) return;
    auto Send=[PC](FKey K,bool Press){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if(Held.IsValid()){Send(Held,false);Held=FKey();}
    auto Key=[&](FKey K,int32 Next){Send(K,true); Held=K; Delay=.16f;Step=Next;};
    switch(Step){
    case 0:
        if(World->GetNetMode()!=NM_Standalone || !S.bLobbyOpen ||
           !FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()).Contains(TEXT("/PackReview/"))) return Stop(TEXT("isolated setup"));
        if(P->bFrontFocus) Key(EKeys::M,1);
        break;
    case 1:{
        TArray<uint8> Bytes;
        if(!P->ModBrowser || !P->ModBrowser->Installed.IsEmpty() ||
           !FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectDir()/TEXT("Mods/Fixtures/CrestDuel.profile.json")))) return Stop(TEXT("fixture"));
        if(Alternate){
            FString Fixture;
            if(!Export || !FFileHelper::LoadFileToString(Fixture,*(FPaths::ProjectDir()/TEXT("Mods/Fixtures/CrestDuel.profile.json"))) ||
                Fixture.ReplaceInline(TEXT("\"burst\""),TEXT("\"orbit\""),ESearchCase::CaseSensitive)!=1)
                return Stop(TEXT("alternate selection"));
            const FTCHARToUTF8 Payload(*Fixture);
            Bytes.Reset();
            Bytes.Append(reinterpret_cast<const uint8*>(Payload.Get()),Payload.Length());
        }
        if(Export) P->ModBrowser->ReplayDownload(Bytes);
        else{
            FString Text;
            FFileHelper::BufferToString(Text,Bytes.GetData(),Bytes.Num());
            P->ModBrowser->Fetch(Text.TrimStartAndEnd());
        }
        if(P->ModBrowser->PendingId!="CrestDuel" || P->ModBrowser->ReviewReady) return Stop(TEXT("review"));
        Key(EKeys::Enter,2);break;}
    case 2:
        if(!P->ModBrowser->ReviewReady || !P->ModBrowser->Installed.IsEmpty()) return Stop(TEXT("consent"));
        Key(EKeys::Down,3);break;
    case 3: Key(EKeys::Enter,4);break;
    case 4:
        if(P->ModBrowser->Installed.Num()!=1 || P->ModBrowser->Installed[0]!="CrestDuel") return Stop(TEXT("install"));
        if(Recovery && !Recovered){
            if(!Export || Alternate || !P->ModBrowser->ReplayCatalogUpdate()) return Stop(TEXT("catalog update"));
            // The selected position now contains the only inactive entry.
            Key(EKeys::Down,20); break;
        }
        if(Export){
            FArenaRules Rules;
            if(!Rules.Load(TEXT("Community_CrestDuel")) || Rules.CatalogMask!=(Alternate?11:7))
                return Stop(TEXT("managed installation"));
            UE_LOG(LogTemp,Display,TEXT("PACK export mask=%d"),Rules.CatalogMask);
            Step=-1;
            FPlatformMisc::RequestExit(false);
            return;
        }
        Key(EKeys::Down,5);break;
    case 20: Key(EKeys::Enter,21);break;
    case 21:
        if(!P->ModBrowser->Recovering || P->ModBrowser->ReviewReady) return Stop(TEXT("inactive review"));
        Key(EKeys::Enter,22);break;
    case 22:
        if(!P->ModBrowser->ReviewReady || !P->ModBrowser->Recovering) return Stop(TEXT("recovery details"));
        if((P->ModBrowser->Page+1)*16 < P->ModBrowser->Details.Num()) Key(EKeys::Right,22);
        else Key(EKeys::Down,23);
        break;
    case 23:
        UE_LOG(LogTemp,Display,TEXT("PACK recovery pages=%d"),P->ModBrowser->Page+1);
        Recovered=true;
        Key(EKeys::Enter,4);break;
    case 5: Key(EKeys::Enter,6);break;
    case 6:
        if(!S.bLobbyOpen || P->FrontPage || (Round==4?!G->LobbyProfile.IsEmpty():G->LobbyProfile!="CrestDuel"))
            return Stop(TEXT("profile"));
        if(Round==0) P->FrontAction(4,-1); // ordinary 30-frag limit for the 36s refill observation
        Old=&S;
        Key(EKeys::Enter,7);break;
    case 7:{
        if(Old.Get()==&S || S.bLobbyOpen || S.Warmup>0 || S.Elapsed<.16f) return;
        const TCHAR* Expected[]={TEXT("DM"),TEXT("DM"),TEXT("TDM"),TEXT("CTF"),TEXT("DM")};
        const bool Base=Round==4;
        if(S.Playlist!=Expected[Round] || S.FreeRun || S.Winner>=0 ||
           (Base?S.Rules.Title!="FOUNDRY":(S.Rules.Title!="COMMUNITY_CRESTDUEL" || S.Rules.Speed!=950)))
            return Stop(TEXT("mode or effective rules"));
        const auto* Pool=S.FindComponentByClass<UArenaGearPool>();
        if(!Pool || !Pool->VerifyPack(S,*P,Base?511:7,Checks==0)) return Stop(TEXT("pickup pool or inventory"));
        ++Checks; ++Total;
        if(S.Elapsed<(Round==0?36.f:1.1f)) return;
        UE_LOG(LogTemp,Display,TEXT("PACK run=%d mode=%s mask=%d elapsed=%.2f checks=%d"),Round,*S.Playlist,S.Rules.CatalogMask,S.Elapsed,Checks);
        Checks=0;
        if(Base) return Stop(nullptr);
        Old=&S;
        if(++Round==1){Key(EKeys::R,7);break;}
        Key(EKeys::Escape,8);break;}
    case 8:
        if(!P->bMenu || P->FrontPage!=3) return Stop(TEXT("match menu"));
        if(P->FrontRow<2){Key(EKeys::Down,8);break;}
        Key(EKeys::Enter,9);break;
    case 9:
        if(!P->bFrontFocus || !S.bLobbyOpen) return;
        if(G->LobbyProfile!="CrestDuel") return Stop(TEXT("lost profile on return"));
        if(Round==4){Key(EKeys::M,10);break;}
        P->FrontAction(1,1);
        Step=6;break;
    case 10:
        if(P->FrontPage!=6) return Stop(TEXT("restore"));
        if(P->FrontRow<2){Key(EKeys::Down,10);break;}
        Key(EKeys::Enter,6);break;
    default: return Stop(TEXT("unexpected state"));
    }
}
}
#endif
