#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaInstance.h"
#include "ArenaModBrowser.h"
#include "ArenaSlotArt.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

// Validate the actual server inventories, including each DM runner's own bag.
// The explicit parameter keeps this independent of the runtime filter under test.
bool UArenaGearPool::VerifyPack(const AArenaState& S,AArenaRunner& Hero,int32 Mask,bool FirstFrame,bool StageRival) const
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
    static TWeakObjectPtr<AArenaRunner> Staged;
    if(FirstFrame){
        TookAllowedItem=false;
        Staged.Reset();
    }
    // Watch both actual cooldown transitions, including a pickup consumed
    // by another player on the same frame it becomes available again.
    if(FParse::Param(FCommandLine::Get(),TEXT("PackResources")) && Mask==7){
        static float Collected[2]={},Last[2]={};
        for(int32 I=0;I<2;++I){
            if(FirstFrame){Collected[I]=-1; Last[I]=0;}
            const float Seconds=I?8.f:5.f;
            const bool Taken=!(Available&(2<<I));
            if(Collected[I]==-1 && Taken){
                if(!FMath::IsNearlyEqual(Refill[I],Seconds,.04f)) return false;
                Collected[I]=S.Elapsed;
            }else if(Collected[I]>=0 && (!Taken || Refill[I]>Last[I])){
                const float Delta=S.Elapsed-Collected[I];
                if(!FMath::IsNearlyEqual(Delta,Seconds,.055f)) return false;
                UE_LOG(LogTemp,Display,TEXT("PACK respawn slot=%d elapsed=%.3f"),I+1,Delta);
                Collected[I]=-2;
            }
            Last[I]=Refill[I];
        }
    }
    for(AArenaRunner* Pawn:Mode->Players){
        auto* Kit=Pawn?Pawn->FindComponentByClass<UArenaGear>():nullptr;
        if(!Kit || !Valid(Kit->Inventory) || Kit->Equipped!=Kit->Inventory.Selected) return false;
        if(Mask==7 && S.Playlist=="DM" && Pawn!=&Hero){
            if(FirstFrame && (Kit->Grant(8) || Kit->Charges(8)!=0)) return false;
            if(!TookAllowedItem && (Kit->Inventory.Owned&6) &&
               (!StageRival || (Pawn==Staged.Get() && (Kit->Inventory.Owned&2) && !(Available&2)))){
                TookAllowedItem=true;
                UE_LOG(LogTemp,Display,TEXT("PACK rival pickup id=%d owned=%d mask=7"),
                    Pawn->Scorecard()->GetPlayerId(),int32(Kit->Inventory.Owned));
            }
        }
    }
    if(S.Playlist=="DM" && Mask==7 && S.Elapsed>=36.f && !TookAllowedItem) return false;
    if(FirstFrame){
        int32 Expected=Mask&~1;
        // The stock solo return uses Foundry with four bots. Its Prism is
        // present but locked for the first 2.25 seconds of live play.
        if(Mask==511 && S.Layout=="Foundry" && S.Playlist=="DM" && S.BotSlots==4 && S.Elapsed<2.25f){
            Expected&=~(1<<7);
            if(!FMath::IsNearlyEqual(Refill[6]+S.Elapsed,2.25f,.04f)) return false;
        }
        if(Available!=Expected || !bArmorAvailable) return false;
        if(StageRival){
            // A wandering rival can miss both pads during the entire first
            // round. Stage only its position. The live pickup must change
            // that same rival's inventory and consume the allowed pad.
            if(Mask!=7 || S.Playlist!="DM" || !(Available&2)) return false;
            for(AArenaRunner* Pawn:Mode->Players){
                if(Pawn==&Hero || Pawn->Health<=0) continue;
                auto* Kit=Pawn->FindComponentByClass<UArenaGear>();
                if(Kit->Inventory.Owned&2) continue;
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation(ArenaGear::Point(S.Layout,0)+FVector(0,0,20),false,nullptr,ETeleportType::TeleportPhysics);
                Staged=Pawn;
                UE_LOG(LogTemp,Display,TEXT("PACK staged rival id=%d slot=1"),Pawn->Scorecard()->GetPlayerId());
                break;
            }
            if(!Staged.IsValid()) return false;
        }
        // A direct grant must obey the same policy as touching a pickup.
        if(Mask==7 && (Gear->Grant(8) || Gear->Charges(8)!=0)) return false;
    }
    return true;
}

namespace ArenaPackProof
{
static bool Artwork(const FArenaRules& Rules,bool Art,bool Alternate)
{
    if(!Art) return Rules.CatalogArt.IsEmpty();
    const FString Expected=FString::Printf(TEXT("Beacon:59D9DA:183C7E1818183C0%d|Swell:89ACFF:000E1F393163FE7C|Flare:FFB862:18245A3C3C5A2418"),int32(Alternate));
    return Rules.CatalogArt.Equals(Expected,ESearchCase::CaseSensitive) &&
        ArenaSlotArt::Valid(Rules.CatalogArt,Rules.CatalogMask);
}

static bool Timed(){return FParse::Param(FCommandLine::Get(),TEXT("PackIntervals"));}

static bool Policy(const FArenaRules& Rules,bool Custom,bool Alternate=false)
{
    const auto& R=Rules.Resources;
    if(!Custom) return !R.Mask && Rules.IntervalsMS.IsEmpty();
    if(Timed()){
        TArray<int32> Expected;
        if(!ArenaIntervals::Parse(Alternate?TEXT("700:920|851:1200|125:240"):TEXT("700:920|850:1200|125:240"),7,Expected)
            || Rules.IntervalsMS!=Expected) return false;
    }else if(!Rules.IntervalsMS.IsEmpty()) return false;
    return R.Mask==7 && R.Charges[1]==(Alternate && !Timed()?5:4) && R.Charges[2]==16 &&
        R.Seconds[1]==5 && R.Seconds[2]==8 && !R.Charges[0] && !R.Seconds[0];
}

static bool Reviewed(const FModBrowser& Browser,bool Alternate,bool Custom)
{
    const TCHAR* Expected[]={
        Timed()?TEXT("API 5   /   Art, resources and intervals"):Custom?TEXT("API 4   /   HUD artwork and resources"):TEXT("API 3   /   HUD artwork"),TEXT("Slot 1   CARBINE   /   pulse"),TEXT("Beacon   #59D9DA"),
        Alternate && !Custom?TEXT("8 x 8   /   183C7E1818183C01"):TEXT("8 x 8   /   183C7E1818183C00"),
        TEXT("Slot 2   SHOTGUN   /   fan"),TEXT("Swell   #89ACFF"),TEXT("8 x 8   /   000E1F393163FE7C"),
        TEXT("Slot 3   MACHINE GUN   /   burst"),TEXT("Flare   #FFB862"),TEXT("8 x 8   /   18245A3C3C5A2418")
    };
    const int32 Start=Browser.Details.IndexOfByKey(FString(Expected[0]));
    if(Start<0) return false;
    int32 I=Start;
    const TCHAR* Values[]={TEXT("Unlimited   /   Starter"),Alternate && !Timed()?TEXT("5 charges   /   Respawn 5s"):
        TEXT("4 charges   /   Respawn 5s"),TEXT("16 charges   /   Respawn 8s")};
    int32 Row=0;
    for(const TCHAR* Line:Expected){
        if(!Browser.Details.IsValidIndex(I) || !Browser.Details[I++].Equals(Line,ESearchCase::CaseSensitive)) return false;
        if(Timed() && FCString::Strncmp(Line,TEXT("8 x 8"),5)==0){
            const TCHAR* Timing[]={TEXT("Primary 700 ms   /   Alternate 920 ms"),
                Alternate?TEXT("Primary 851 ms   /   Alternate 1200 ms"):TEXT("Primary 850 ms   /   Alternate 1200 ms"),
                TEXT("Primary 125 ms   /   Alternate 240 ms")};
            if(!Browser.Details.IsValidIndex(I) || Browser.Details[I++]!=Timing[Row]) return false;
        }
        if(Custom && FCString::Strncmp(Line,TEXT("8 x 8"),5)==0 &&
           (!Browser.Details.IsValidIndex(I) || Browser.Details[I++]!=Values[Row++])) return false;
    }
    return true;
}

// Only the fixture's position is controlled. Pickups, switching, the one
// frame primary input and the resulting balance use the ordinary game path.
struct FActions
{
    int32 Phase=0,Slot=0,Frames=0;
    float Before=-1;
    bool Ready=false;
    const TCHAR* Tick(AArenaState& S,AArenaRunner& P,bool Render,int32 Round,TFunctionRef<void(FKey)> Tap)
    {
        if(S.Elapsed>10 || P.Health<=0) return TEXT("actions timeout or eliminated");
        auto* Gear=P.FindComponentByClass<UArenaGear>();
        if(!Gear) return TEXT("no player inventory");
        auto Place=[&](FVector Point){
            P.GetCharacterMovement()->StopMovementImmediately();
            P.GetCharacterMovement()->DisableMovement();
            P.SetActorLocation(Point,false,nullptr,ETeleportType::TeleportPhysics);
        };
        const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three};
        const bool Custom=FParse::Param(FCommandLine::Get(),TEXT("PackResources"));
        const bool Alt=Timed() && (Round==2 || Round==0);
        const int32 Initial[]={-1,Custom?4:16,Custom?16:80};
        const TCHAR* Names[]={TEXT("Beacon"),TEXT("Swell"),TEXT("Flare")};
        ++Frames;
        auto Next=[&](int32 Step){Phase=Step;Frames=0;};
        switch(Phase){
        case 0:
            Place(ArenaGear::Point(S.Layout,0)+FVector(0,0,20));
            Next(1); break;
        case 1:
            if(Gear->Charges(1)!=Initial[1]) break;
            Place(ArenaGear::Point(S.Layout,1)+FVector(0,0,20));
            Next(2); break;
        case 2:
            if(Gear->Charges(2)!=Initial[2]) break;
            Place(FVector(0,0,4200));
            Tap(EKeys::Nine);
            Next(3); break;
        case 3:
            if(Frames<5) break;
            if(Gear->DisplaySlot() || Gear->ConfirmedSlot()) return TEXT("outside selection");
            Tap(Keys[Slot]); Next(4); break;
        case 4:{
            if(Frames<5 || P.NextPulse>0 || P.LastAccepted>S.GetWorld()->GetTimeSeconds()) break;
            const auto* Row=ArenaSlotArt::Resolve(S).Find(Slot);
            if(!Row || !Row->Name.Equals(Names[Slot],ESearchCase::CaseSensitive) ||
               Gear->DisplaySlot()!=Slot || Gear->ConfirmedSlot()!=Slot || Gear->Charges(Slot)!=Initial[Slot])
                return TEXT("equipped action and artwork");
            Before=P.LastAccepted;
            Tap(Alt?EKeys::RightMouseButton:EKeys::LeftMouseButton); Next(5); break;}
        case 5:
            if(P.LastAccepted<=Before) break;
            if(Gear->Charges(Slot)!=(Slot?Initial[Slot]-1:-1) || Gear->ConfirmedSlot()!=Slot)
                return TEXT("action balance");
            if(Timed()){
                const int32 Expected[]={700,920,850,1200,125,240};
                const int32 Ms=Expected[2*Slot+int32(Alt)];
                const float Deadline=P.LastAccepted;
                // The tap was processed one frame before this observation.
                // A continuous input can keep the previous cadence anchor.
                const float T=S.GetWorld()->GetTimeSeconds()-S.GetWorld()->GetDeltaSeconds();
                const float Nominal=Ms*.001f;
                const float ExpectedEnd=ArenaCadence::Deadline(T,Before,Nominal);
                if(!FMath::IsNearlyEqual(P.LocalPulsePeriod,Nominal,.0001f) ||
                   !FMath::IsNearlyEqual(Deadline,ExpectedEnd,.0001f)){
                    UE_LOG(LogTemp,Error,TEXT("PACK timing slot=%d local=%.5f actual=%.5f expected=%.5f before=%.5f tap=%.5f"),
                        Slot,P.LocalPulsePeriod,Deadline,ExpectedEnd,Before,T);
                    return TEXT("authority or local interval");
                }
                P.ServerPulse(!Alt);
                if(P.LastAccepted!=Deadline || Gear->Charges(Slot)!=(Slot?Initial[Slot]-1:-1))
                    return TEXT("early alternate accepted");
                UE_LOG(LogTemp,Display,TEXT("PACK interval run=%d slot=%d alt=%d ms=%d rejected=1"),Round,Slot,Alt,Ms);
            }
            UE_LOG(LogTemp,Display,TEXT("PACK use run=%d mode=%s slot=%d name=%s remaining=%d actor=%d"),
                Round,*S.Playlist,Slot,Names[Slot],Gear->Charges(Slot),P.Scorecard()->GetPlayerId());
            Next(Render?6:8); break;
        case 6: case 7:{
            // Leave 2.1 s for the acquisition caption to clear before
            // judging the selected icon. No preference is written to disk.
            if(Frames<5 || S.Elapsed<2.7f || FScreenshotRequest::IsScreenshotRequested()) break;
            const bool High=Phase==7;
            if(P.bContrast!=High){P.bContrast=High;Frames=0;break;}
            if(Gear->DisplaySlot()!=Slot || P.bCleanView || !S.GetWorld()->GetFirstPlayerController()->GetHUD())
                return TEXT("active HUD");
            const FString File=FString::Printf(TEXT("%s-%d.png"),Names[Slot],int32(High));
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/File),false,false);
            Next(Phase+1); break;}
        case 8:
            if(Render && (Frames<5 || FScreenshotRequest::IsScreenshotRequested())) break;
            if(Render) P.bContrast=false;
            if(++Slot==3){Ready=true;break;}
            Tap(Keys[Slot]); Next(4); break;
        }
        return nullptr;
    }
};

void Check(AArenaState& S,float Dt)
{
    static int32 Step=0,Round=0,Checks=0,Total=0;
    static float Age=0,Delay=0;
    static FKey Held;
    const bool Export=FParse::Param(FCommandLine::Get(),TEXT("PackExport"));
    const bool LocalFiles=FParse::Param(FCommandLine::Get(),TEXT("PackLocalFiles"));
    const bool Recovery=FParse::Param(FCommandLine::Get(),TEXT("PackRecovery"));
    static bool Recovered=false;
    const bool Alternate=FParse::Param(FCommandLine::Get(),TEXT("PackAlternate"));
    static const bool Art=FParse::Param(FCommandLine::Get(),TEXT("PackArt"));
    static const bool Restart=FParse::Param(FCommandLine::Get(),TEXT("PackRestart"));
    static const bool Render=FParse::Param(FCommandLine::Get(),TEXT("PackIcons"));
    static const bool Custom=FParse::Param(FCommandLine::Get(),TEXT("PackResources"));
    static const FString Id=Timed()?TEXT("CadenceDuel"):Custom?TEXT("TempoDuel"):Art?TEXT("GlyphDuel"):TEXT("CrestDuel");
    static const FString Profile=TEXT("Community_")+Id;
    static FActions Actions;
    static TWeakObjectPtr<AArenaState> Old;
    auto* World=S.GetWorld();
    auto* PC=World->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* G=World->GetGameInstance<UArenaInstance>();
    auto Stop=[&](const TCHAR* Reason){
        if(Reason){
            UE_LOG(LogTemp,Error,TEXT("PACK failed step=%d run=%d elapsed=%.3f mask=%d page=%d row=%d reason=%s"),Step,Round,
                S.Elapsed,S.Rules.CatalogMask,P?P->FrontPage:-1,P?P->FrontRow:-1,Reason);
        }else if(Restart){
            UE_LOG(LogTemp,Display,TEXT("PACK restart passed id=%s art=1 actions=3 icons=%d"),*Id,Render?6:0);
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
        if(Restart){
            if(!Art || !P->ModBrowser || !G->LobbyProfile.IsEmpty() || P->ModBrowser->Installed.Num()!=1 ||
               P->ModBrowser->Installed[0]!=Id || !P->ModBrowser->Inactive.IsEmpty()) return Stop(TEXT("cold profile discovery"));
            Key(EKeys::Left,4);
            break;
        }
        if(LocalFiles){
            if(Export || Alternate || !P->ModBrowser || !P->ModBrowser->Installed.IsEmpty()) return Stop(TEXT("initial files"));
            Key(EKeys::Up,60);
            break;
        }
        const FString Path=FPaths::ProjectDir()/TEXT("Mods/Fixtures")/(Id+TEXT(".profile.json"));
        TArray<uint8> Bytes;
        if(!P->ModBrowser || !P->ModBrowser->Installed.IsEmpty() ||
           !FFileHelper::LoadFileToArray(Bytes,*Path)) return Stop(TEXT("fixture"));
        if(Alternate){
            FString Fixture;
            if(!Export || !FFileHelper::LoadFileToString(Fixture,*Path) ||
                Fixture.ReplaceInline(Timed()?TEXT("\"primaryMs\": 850"):Custom?TEXT("\"charges\": 4"):Art?TEXT("183C7E1818183C00"):TEXT("\"burst\""),
                    Timed()?TEXT("\"primaryMs\": 851"):Custom?TEXT("\"charges\": 5"):Art?TEXT("183C7E1818183C01"):TEXT("\"orbit\""),ESearchCase::CaseSensitive)!=1)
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
        if(P->ModBrowser->PendingId!=Id || P->ModBrowser->ReviewReady || (Art && !Reviewed(*P->ModBrowser,Alternate,Custom)))
            return Stop(TEXT("review"));
        UE_LOG(LogTemp,Display,TEXT("PACK pending id=%s source=%s art=%d"),*Id,Export?TEXT("download"):TEXT("paste"),int32(Art));
        Key(EKeys::Enter,2);break;}
    case 60: Key(EKeys::Up,61);break;
    case 61: Key(EKeys::Enter,62);break;
    case 62:{
        if(!P->ModBrowser || !P->ModBrowser->BrowsingFiles || !P->ModBrowser->SelectedFile()) return Stop(TEXT("opening files"));
        if(P->ModBrowser->SelectedFile()->Id!=Id){Key(EKeys::Right,62);break;}
        Key(EKeys::Down,63);break;}
    case 63: Key(EKeys::Enter,64);break;
    case 64:
        if(P->ModBrowser->PendingId!=Id || P->ModBrowser->ReviewReady || P->ModBrowser->CanConfirm()) return Stop(TEXT("premature file confirmation"));
        Key(EKeys::Escape,65);break;
    case 65:
        if(!P->ModBrowser->BrowsingFiles || !P->ModBrowser->Installed.IsEmpty() ||
           !P->ModBrowser->PendingId.IsEmpty() || !FModBrowser::NetworkPin(Id).IsEmpty()) return Stop(TEXT("declined file"));
        Key(EKeys::Down,66);break;
    case 66: Key(EKeys::Enter,67);break;
    case 67:
        if(P->ModBrowser->PendingId!=Id || P->ModBrowser->ReviewReady || (Art && !Reviewed(*P->ModBrowser,false,Custom)))
            return Stop(TEXT("review file"));
        UE_LOG(LogTemp,Display,TEXT("PACK pending id=%s source=file art=%d"),*Id,int32(Art));
        Key(EKeys::Enter,2);break;
    case 2:
        if(!P->ModBrowser->ReviewReady || !P->ModBrowser->Installed.IsEmpty()) return Stop(TEXT("consent"));
        if((Art || LocalFiles) && (P->ModBrowser->Page+1)*16<P->ModBrowser->Details.Num()){Key(EKeys::Right,2);break;}
        UE_LOG(LogTemp,Display,TEXT("PACK reviewed id=%s pages=%d"),*Id,P->ModBrowser->Page+1);
        Key(EKeys::Down,3);break;
    case 3: Key(EKeys::Enter,4);break;
    case 4:
        if(P->ModBrowser->Installed.Num()!=1 || P->ModBrowser->Installed[0]!=Id) return Stop(TEXT("install"));
        if(Recovery && !Recovered){
            if(!Export || Alternate || !P->ModBrowser->ReplayCatalogUpdate()) return Stop(TEXT("catalog update"));
            // The selected position now contains the only inactive entry.
            Key(EKeys::Down,20); break;
        }
        if(Export){
            FArenaRules Rules;
            if(!Rules.Load(Profile) || Rules.CatalogMask!=(!Art && Alternate?11:7) || !Artwork(Rules,Art,Alternate && !Custom) || !Policy(Rules,Custom,Alternate))
                return Stop(TEXT("managed installation"));
            UE_LOG(LogTemp,Display,TEXT("PACK export mask=%d art=%d"),Rules.CatalogMask,int32(Art));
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
        if(!S.bLobbyOpen || P->FrontPage || (Round==4?!G->LobbyProfile.IsEmpty():G->LobbyProfile!=Id))
            return Stop(TEXT("profile"));
        if(Round==0) P->FrontAction(4,-1); // ordinary 30-frag limit for the 36s refill observation
        Old=&S;
        Key(EKeys::Enter,7);break;
    case 7:{
        if(Old.Get()==&S || S.bLobbyOpen || S.Warmup>0 || S.Elapsed<.16f) return;
        const TCHAR* Expected[]={TEXT("DM"),TEXT("DM"),TEXT("TDM"),TEXT("CTF"),TEXT("DM")};
        const bool Base=Round==4;
        if(S.Playlist!=Expected[Round] || S.FreeRun || S.Winner>=0 ||
           (Base?S.Rules.Title!="FOUNDRY":(S.Rules.Title!=Profile.ToUpper() || S.Rules.Speed!=950)) ||
           !Artwork(S.Rules,Art && !Base,false) || !Policy(S.Rules,Custom && !Base))
            return Stop(TEXT("mode or effective rules"));
        const auto* Pool=S.FindComponentByClass<UArenaGearPool>();
        if(!Pool || !Pool->VerifyPack(S,*P,Base?511:7,Checks==0,!Round && !Restart)) return Stop(TEXT("pickup pool or inventory"));
        if(!Checks){
            if(Base && ArenaSlotArt::Resolve(S).Find(0)) return Stop(TEXT("art leaked into base game"));
            Actions=FActions();
        }
        ++Checks; ++Total;
        if(Art && !Base && (Round || Restart) && !Actions.Ready){
            if(const auto* Problem=Actions.Tick(S,*P,Render,Round,[&](FKey K){Send(K,true); Held=K;})) return Stop(Problem);
            return;
        }
        if(Restart) return Stop(nullptr);
        if(S.Elapsed<(Round==0?36.f:(Custom && Round==1?8.8f:Base?2.6f:1.1f))) return;
        if(Base && (!FMath::IsNearlyEqual(UArenaGear::Delay(P,false),.10f) ||
            !FMath::IsNearlyEqual(UArenaGear::Delay(P,true),.67f))) return Stop(TEXT("base intervals"));
        UE_LOG(LogTemp,Display,TEXT("PACK run=%d mode=%s mask=%d elapsed=%.2f checks=%d art=%d"),Round,*S.Playlist,S.Rules.CatalogMask,S.Elapsed,Checks,int32(!S.Rules.CatalogArt.IsEmpty()));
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
        if(G->LobbyProfile!=Id) return Stop(TEXT("lost profile on return"));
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
