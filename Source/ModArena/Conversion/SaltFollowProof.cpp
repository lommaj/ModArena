#include "SaltRun.h"
#include "../ArenaMechanismProof.h"
#if WITH_EDITOR
#include "../GoreLab.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/LightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "ProceduralMeshComponent.h"

namespace SaltFollowProof
{
// Roles are sorted by the three server-assigned player IDs. Two players
// share team zero. Their opponent keeps Prism through the first side swap.
enum ERole : int32 { Viewer, Enemy, Mate };
enum EStep : int32 { Buy, Armor, Live, Follow, Swap, Late, Alone, Reset, Rearm, Again, Depart, Clean, Done };
struct FStage { const TCHAR* Name; int32 Kits[3],Wallet[3],Plate[3]; int32 Floor; };
constexpr FStage Plan[]={
    {TEXT("buy"),    {1,2,3}, {2,0,3}, { 0, 0, 0},0},
    {TEXT("armor"),  {1,2,3}, {0,0,1}, {25, 0,25},0},
    {TEXT("live"),   {1,2,3}, {0,0,1}, {25, 0,25},0},
    {TEXT("follow"), {0,2,3}, {0,0,1}, { 0, 0,25},1},
    {TEXT("swap"),   {0,2,1}, {0,0,1}, { 0, 0,25},3},
    {TEXT("late"),   {0,2,1}, {0,0,1}, { 0, 0,25},3},
    {TEXT("alone"),  {0,2,0}, {2,4,3}, { 0, 0, 0},0},
    {TEXT("reset"),  {0,2,0}, {2,4,3}, { 0, 0, 0},0},
    {TEXT("rearm"),  {0,2,1}, {0,2,1}, {25,25, 0},0},
    {TEXT("again"),  {0,2,1}, {0,2,1}, { 0,25, 0},0},
    {TEXT("depart"), {0,2,1}, {0,2,1}, { 0,25, 0},0},
    {TEXT("clean"),  {0,2,0}, {2,6,0}, { 0,25, 0},0}
};
static_assert(UE_ARRAY_COUNT(Plan)==Done);
constexpr const TCHAR* Roles[]={TEXT("viewer"),TEXT("enemy"),TEXT("mate"),TEXT("server")};
constexpr const TCHAR* Actions[]={TEXT("spark"),TEXT("wave"),TEXT("saltprism"),TEXT("skip")};
constexpr const TCHAR* Assets[]={TEXT("/Game/Pickups/Armory/SM_Spark"),TEXT("/Game/Pickups/Armory/SM_Wave"),
    TEXT("/Game/Pickups/Armory/SM_SaltPrism"),TEXT("/Game/Pickups/Armory/SM_Skip158")};

struct FRun
{
    int32 Step=Buy,Role=-1,Ids[3]={-1,-1,-1},Reported=0;
    bool Voted=false,Issued=false,Finished=false;
    float Age=0,Stable=0;
    FKey Held;
    TWeakObjectPtr<ASaltRunner> Departing;
    TArray<TWeakObjectPtr<USceneComponent>> Retire;

    bool Models(ASaltRunner& P,bool Dead,bool View,bool Owner,bool Server,bool Remember)
    {
        const bool Worn=!Dead && !Server;
        int32 Hands=0,HeldModels=0,Optics=0,Cameras=0,Lights=0;
        UProceduralMeshComponent* Hand=nullptr;
        TInlineComponentArray<UProceduralMeshComponent*> Parts(&P);
        for(auto* Part:Parts){
            if(!Part->IsRegistered() || Part->IsVisualizationComponent()) continue;
            if(Part->IsAttachedTo(P.Eyes)){
                if(Part->IsVisible()!=View || !Part->bOnlyOwnerSee ||
                   Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return false;
                if(View) ++Optics;
            }else if(Part->GetAttachSocketName()==TEXT("hand_r") ||
                Part->ComponentTags.ContainsByPredicate([](FName Tag){return Tag.ToString().StartsWith(TEXT("ArenaForm."));})){
                if(!Worn || Part->GetAttachParent()!=P.GetMesh() || Part->GetAttachSocketName()!=TEXT("hand_r") ||
                   !Part->IsVisible() || !Part->bOwnerNoSee || Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
                   !Part->ComponentHasTag(FName(*(FString(TEXT("ArenaForm."))+Actions[P.Kit])))) return false;
                ++Hands;Hand=Part;
            }
        }
        TInlineComponentArray<USceneComponent*> Components(&P);
        for(auto* Part:Components){
            if(!Part->IsRegistered() || Part->IsVisualizationComponent()) continue;
            const bool Eye=Part->IsAttachedTo(P.Eyes);
            if(Remember && (Eye || Part==Hand || Part->ComponentHasTag(TEXT("ArenaCollector")) ||
                Part->ComponentHasTag(TEXT("ArenaReloadPart")))) Retire.AddUnique(Part);
            if(auto* Light=Cast<ULightComponent>(Part);Light && Eye && Light->IsVisible()) ++Lights;
            auto* Mesh=Cast<UStaticMeshComponent>(Part);
            if(!Mesh) continue;
            const bool Tagged=Mesh->ComponentHasTag(TEXT("ArenaCollector"));
            const FString Asset=Mesh->GetStaticMesh()?Mesh->GetStaticMesh()->GetOutermost()->GetName():FString();
            if(Mesh->ComponentHasTag(TEXT("ArenaReloadPart"))){
                if(Server || Tagged || Mesh->IsVisible() || !Asset.StartsWith(TEXT("/Game/Pickups/Armory/Reloads/")) ||
                   Mesh->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Mesh->GetGenerateOverlapEvents() ||
                   Mesh->bOnlyOwnerSee!=Eye || Mesh->bOwnerNoSee==Eye ||
                   (!Eye && (!Worn || !Hand || Mesh->GetAttachParent()!=Hand))) return false;
                continue;
            }
            if(!Tagged && !Asset.StartsWith(TEXT("/Game/Pickups/"))) continue;
            if(!ArenaMechanismProof::Complete(Mesh->GetAttachParent())) return false;
            if(Mesh->ComponentHasTag(TEXT("ArenaMechanism"))) continue;
            if(Server || !Tagged || Mesh->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Mesh->GetGenerateOverlapEvents()) return false;
            if(!Eye){
                if(!Worn || !Hand || Mesh->GetAttachParent()!=Hand || !Mesh->bOwnerNoSee ||
                   Mesh->bOnlyOwnerSee || !Mesh->IsVisible() || Asset!=Assets[P.Kit]) return false;
                ++HeldModels;
            }else{
                // The previous camera may remain cached, but must be hidden.
                if(!Mesh->bOnlyOwnerSee || Mesh->bOwnerNoSee || Mesh->IsVisible()!=View) return false;
                if(View){ if(Asset!=Assets[P.Kit]) return false; ++Cameras; }
            }
        }
        if(Hands!=int32(Worn) || HeldModels!=Hands || Optics!=(View?3:0) ||
           Cameras!=int32(View) || Lights!=int32(View && Owner)) return false;
        if(!Server){
            if(Dead!=P.bHiddenForFall || Dead==P.GetCapsuleComponent()->IsCollisionEnabled()) return false;
            if(!Dead && (P.FallRig || P.FallExpires)) return false;
            if(Dead && P.FallRig){
                TInlineComponentArray<USceneComponent*> Body(P.FallRig.Get());
                for(auto* Part:Body) if(Part->IsRegistered() && (Part->GetAttachSocketName()==TEXT("hand_r") ||
                    Part->ComponentHasTag(TEXT("ArenaCollector")) || Part->ComponentHasTag(TEXT("ArenaReloadPart")))) return false;
            }
        }
        return true;
    }

    bool Floor(ASaltRunState& State,int32 Expected)
    {
        if(State.Drops.Num()!=int32(Expected!=0) || (Expected && State.Drops[0].Kit!=Expected)) return false;
        TInlineComponentArray<UStaticMeshComponent*> Parts(&State);
        int32 Count=0;
        for(auto* Part:Parts){
            if(!Part->IsRegistered() || !Part->ComponentHasTag(TEXT("SaltDrop"))) continue;
            if(!Expected || State.HasAuthority() || !Part->IsVisible() || !Part->GetStaticMesh() ||
               Part->GetStaticMesh()->GetOutermost()->GetName()!=Assets[Expected] ||
               Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
               !Part->GetComponentLocation().Equals(State.Drops[0].Location,3.)) return false;
            ++Count;
        }
        return Count==int32(Expected && !State.HasAuthority());
    }

    void Tick(ASaltRunMode* Mode,ASaltRunState& S,float Dt)
    {
        if(Finished || !S.Ready) return;
        auto* World=S.GetWorld();
        auto* PC=Mode?nullptr:World->GetFirstPlayerController();
        auto* Me=PC?Cast<ASaltRunner>(PC->GetPawn()):nullptr;
        auto Fail=[&](const TCHAR* Why){
            UE_LOG(LogTemp,Error,TEXT("SALT_FOLLOW failed reason=%s role=%d step=%d round=%d phase=%s notice=%s age=%.2f"),
                Why,Role,Step,S.Round,*S.Flow.Phase.ToString(),*S.Notice,Age);
            Finished=true;
        };
        int32 Limit=0;
        if(Mode && (S.GetNetMode()!=NM_DedicatedServer || Mode->bNetProof || !S.bFromLobby || !S.bHumansOnly ||
            S.Playlist!="SALTRUN" || S.Layout!="Saltworks" ||
            !FParse::Value(FCommandLine::Get(),TEXT("ArenaMaxPlayers="),Limit) || Limit!=3))
            return Fail(TEXT("dedicated human fixture required"));
        if(!Mode && (!Me || S.GetNetMode()!=NM_Client)) return;
        auto Key=[&](FKey K,bool Down){
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
                Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        if(Held.IsValid()){Key(Held,false);Held=FKey();}
        if(S.bLobbyOpen){
            if(Mode && Mode->Players.Num()>Reported){
                Reported=Mode->Players.Num();
                UE_LOG(LogTemp,Display,TEXT("SALT_FOLLOW joined=%d"),Reported);
            }
            if(Me && !Voted && Me->Scorecard() && Me->bFrontFocus && Me->FrontPage==4 &&
               !Me->Scorecard()->bLobbyReady && S.PlayerArray.Num()==3){
                Me->FrontAction(0,1); Voted=true;
            }
            return;
        }
        if(!S.Flow.Serial || S.Warmup>0) return;
        Age+=Dt;
        auto Wait=[&](const TCHAR* Why){
            Stable=0;
            if(Age>((Step==Live || Step==Again)?30.f:12.f)) Fail(Why);
        };
        if(Step==Done){
            if(Mode){ S.Notice=TEXT("salt-follow-done"); S.ForceNetUpdate(); }
            if(S.Notice!="salt-follow-done") return Wait(TEXT("end marker"));
            UE_LOG(LogTemp,Display,TEXT("SALT_FOLLOW passed role=%s ids=%d,%d,%d"),Roles[Role],Ids[0],Ids[1],Ids[2]);
            Finished=true;return;
        }
        // The departure and the notice use independent replication channels.
        // An observer can lose the teammate before reading the depart marker.
        if(Step==Depart && Role!=Mate && S.PlayerArray.Num()==2){
            Step=Clean; Issued=false; Age=Stable=0;
        }
        const auto& Expected=Plan[Step];
        const FString Marker=FString(TEXT("salt-follow-"))+Expected.Name;
        const int32 Count=Step==Clean?2:3;
        if(S.PlayerArray.Num()!=Count || (Mode && Mode->Players.Num()!=Count)) return Wait(TEXT("roster size"));
        ASaltRunner* P[3]={};
        for(const auto& Base:S.PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Base.Get());
            auto* Pawn=Card?Cast<ASaltRunner>(Card->GetPawn()):nullptr;
            if(!Pawn || Pawn->Scorecard()!=Card || Card->IsABot() || Card->IsOnlyASpectator() ||
               Card->GetPlayerId()<0 || !FMath::IsWithinInclusive(Card->Team,0,1)) return Wait(TEXT("player links"));
            if(Card->Team==1) P[Enemy]=Pawn;
            else if(!P[Viewer]) P[Viewer]=Pawn;
            else if(Card->GetPlayerId()<P[Viewer]->Scorecard()->GetPlayerId()){P[Mate]=P[Viewer]; P[Viewer]=Pawn;}
            else P[Mate]=Pawn;
        }
        for(int32 I=0;I<Count;++I){
            if(!P[I]) return Wait(TEXT("team balance"));
            const int32 Id=P[I]->Scorecard()->GetPlayerId();
            if(Ids[I]>=0 && Ids[I]!=Id) return Fail(TEXT("identity changed"));
            Ids[I]=Id;
        }
        Role=Mode?3:Me==P[Viewer]?Viewer:Me==P[Enemy]?Enemy:Mate;
        if(Me && (Role>=Count || Me!=P[Role])) return Wait(TEXT("owner"));
        if(Mode && !Issued){
            if((Step==Live || Step==Again) && (S.Flow.Phase!="Live" || P[Viewer]->ProtectedNow()))
                return Wait(TEXT("Live"));
            if(Step==Reset && S.Flow.Phase!="Buy") return Wait(TEXT("next Buy"));
            if(Step==Live){
                auto Place=[](ASaltRunner* Who,FVector At){
                    Who->GetCharacterMovement()->StopMovementImmediately();
                    Who->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
                    Who->ForceNetUpdate();
                };
                // Two clear points on one aisle, within the real swap range.
                Place(P[Viewer],FVector(-3418,-460,92));
                Place(P[Mate],FVector(-3520,-460,92));
            }
            if(Step==Follow || Step==Again) Mode->HurtPlayer(P[Viewer],150,P[Enemy]);
            if(Step==Alone) Mode->HurtPlayer(P[Mate],150,P[Enemy]);
            for(int32 I=0;I<Count;++I) P[I]->bProofAck=false;
            S.Notice=Marker; S.ForceNetUpdate(); Issued=true;
            return;
        }
        if(S.Notice!=Marker) return Wait(TEXT("sync marker"));
        if(!Mode && !Issued){
            if(!PC->PlayerInput || PC->AcknowledgedPawn!=Me || Me->bFrontFocus || Me->bMenu) return Wait(TEXT("local input"));
            if((Step==Buy || Step==Armor || Step==Rearm) && S.Flow.Phase!="Buy") return Wait(TEXT("shop"));
            if(Step==Buy) Held=Role==Viewer?EKeys::Two:Role==Enemy?EKeys::Three:EKeys::Five;
            if(Step==Armor && Role!=Enemy) Held=EKeys::Four;
            if(Step==Swap && Role==Mate){
                if(!S.Nearest(*Me)) return Wait(TEXT("floor within reach"));
                Held=EKeys::E;
            }
            if(Step==Late && Role==Mate) Me->ServerOrder(2,false,S.Flow.Serial);
            if(Step==Rearm) Held=Role==Mate?EKeys::Two:EKeys::Four;
            if(Held.IsValid()) Key(Held,true);
            Issued=true;
            return;
        }
        if(Step==Depart){
            if(Mode || Role==Mate){UE_LOG(LogTemp,Display,TEXT("SALT_FOLLOW depart role=%s"),Roles[Role]);}
            if(Role==Mate){
                Finished=true;
                PC->ClientTravel(TEXT("/Engine/Maps/Entry?game=/Script/ModArena.ArenaMode?Arena=PumpHouse?Front=Setup"),TRAVEL_Absolute);
                return;
            }
            ++Step; Issued=false; Stable=Age=0; return;
        }
        const FName Phase=Step<=Armor || Step==Reset || Step==Rearm?FName("Buy"):
            Step==Alone || Step==Clean?FName("RoundEnd"):FName("Live");
        if(S.Flow.Phase!=Phase || S.Round!=(Step<Reset?1:2) || S.Attacking!=(Step<Reset?0:1))
            return Wait(TEXT("round lifecycle"));
        if(Step==Clean){
            if(Departing.IsValid()) return Wait(TEXT("disconnected pawn"));
            for(const auto& C:Retire) if(C.IsValid() && C->IsRegistered()) return Wait(TEXT("disconnected model"));
        }
        const bool Watching=Step==Follow || Step==Swap || Step==Late || Step==Again;
        auto* Focus=Role==Viewer && Watching?P[Mate]:Me;
        if(Me && (PC->GetViewTarget()!=Focus || !PC->PlayerCameraManager ||
           !PC->PlayerCameraManager->GetCameraLocation().Equals(Focus->Eyes->GetComponentLocation(),8.)))
            return Wait(TEXT("camera"));
        if(Me && Step==Late && Role==Mate && !Me->ShopNotice.StartsWith(TEXT("Shop closed"))) return Wait(TEXT("late rejection"));
        if(Me && Step==Swap && Role==Mate && Me->ShopNotice!="Swapped") return Wait(TEXT("swap acknowledgement"));
        if(!Floor(S,Expected.Floor)) return Wait(TEXT("floor model"));
        int32 Cameras=0;
        for(int32 I=0;I<Count;++I){
            auto& Pawn=*P[I];
            const bool Dead=(I==Viewer && ((Step>=Follow && Step<=Alone) || Step>=Again)) || (I==Mate && Step==Alone);
            if((Pawn.Health<=0)!=Dead || Pawn.Kit!=Expected.Kits[I] || Pawn.RespawnFocus)
                return Wait(TEXT("public kit, life or frag focus"));
            if(Me && Me->CanFollowSalt(&Pawn,&S)!=(Role==Viewer && Watching && I==Mate))
                return Wait(TEXT("teammate permission"));
            const bool Private=Mode || &Pawn==Me;
            const bool Carry=(I==Mate && (Step==Swap || Step==Late)) || (I==Enemy && Step>=Reset);
            if(Pawn.Armor!=(Private?Expected.Plate[I]:0) ||
               Pawn.bCarriedKit!=(Private && Carry) || Pawn.bUtilitySpent)
                return Wait(TEXT("wallet, armor or carry privacy"));
            const bool Camera=&Pawn==Focus && !Dead;
            if(!Models(Pawn,Dead,Camera,&Pawn==Me,Mode!=nullptr,I==Mate && Step==Again))
                return Wait(TEXT("attachment, camera, light or fall cleanup"));
            Cameras+=int32(Camera);
        }
        if(Step==Again){
            Departing=P[Mate];
            if(Me && Retire.Num()<(Role==Enemy?2:6)) return Wait(TEXT("retirement samples"));
        }
        if((Stable+=Dt)<.15f) return;
        if(Mode){
            for(int32 I=0;I<Count;++I) if(!P[I]->bProofAck){
                if(Age>30.f) Fail(TEXT("client acknowledgement"));
                return;
            }
        }else Me->ServerProofAck();
        UE_LOG(LogTemp,Display,TEXT("SALT_FOLLOW step=%s role=%s kits=%d%d%d floor=%d view=%d watching=%d retired=%d"),
            Expected.Name,Roles[Role],Expected.Kits[0],Expected.Kits[1],Expected.Kits[2],Expected.Floor,
            Cameras,int32(Role==Viewer && Watching),Step==Clean?Retire.Num():0);
        ++Step; Issued=false; Age=Stable=0;
    }
};

void Check(ASaltRunMode* Mode,ASaltRunState& S,float Dt)
{
    static FRun Run;
    Run.Tick(Mode,S,Dt);
}
}
#endif
