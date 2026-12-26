// Included only by the editor GearProof. Each isolated process owns one world.
#include "Components/LightComponent.h"
#include "ArenaViewModel.h"

namespace ArenaGearFollow
{
enum EPhase { Ready, Follow, Switch, Handoff, Departed, Respawn, Done };
static constexpr const TCHAR* Stages[]={TEXT("ready"),TEXT("follow"),TEXT("switch"),
    TEXT("handoff"),TEXT("departed"),TEXT("respawn")};
static constexpr const TCHAR* Names[]={TEXT("Aster"),TEXT("Birch"),TEXT("Cedar")};

struct FJourney
{
    FString Sync;
    int32 Role=-1,Stage=Ready;
    float Age=0,Stable=0;
    bool Issued=false,Recorded=false,Placed=false;
    FKey Held;
    TWeakObjectPtr<AArenaRunner> Leaving;
    TArray<TWeakObjectPtr<USceneComponent>> Retire;
    FTransform FirstPose;
    bool MotionSeen=false;
    int32 Id[3]={-1,-1,-1};

    void Fail(const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("GEARFOLLOW failed role=%d stage=%d reason=%s"),Role,Stage,Why);
        Stage=Done;
        FPlatformMisc::RequestExit(false);
    }

    // Check the cached crystal, ring and light as well as CheckHand's shell
    // and right-hand collector. A hidden shell alone cannot pass cleanup.
    bool Optics(AArenaRunner& P,bool Visible,bool Remember)
    {
        int32 Parts=0,Lights=0,Gloves=0;
        TInlineComponentArray<USceneComponent*> All(&P);
        for(auto* C:All){
            // CameraComponent attaches editor-only preview geometry to every pawn.
            if(!C->IsRegistered() || C->IsVisualizationComponent()) continue;
            const bool Eye=C->IsAttachedTo(P.Eyes);
            if(Remember && (Eye || C->ComponentHasTag(TEXT("ArenaCollector")) || C->GetAttachSocketName()==TEXT("hand_r")))
                Retire.AddUnique(C);
            if(const auto* Light=Cast<ULightComponent>(C)){
                if(!P.IsLocallyControlled() || !Eye || Light->IsVisible()!=Visible || Light->LightingChannels.bChannel0 ||
                   !Light->LightingChannels.bChannel2 || Light->CastShadows) return false;
                ++Lights;
            }else if(const auto* Mesh=Cast<UPrimitiveComponent>(C)){
                if(!Eye && Mesh->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson) continue;
                if(!Eye || Mesh->IsVisible()!=Visible || !Mesh->bOnlyOwnerSee ||
                   Mesh->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return false;
                if(Visible && Mesh->GetAttachParent()==P.Eyes){
                    const auto& Pose=Mesh->GetRelativeTransform();
                    if(Stable==0){ FirstPose=Pose; MotionSeen=false; }
                    else MotionSeen|=!FirstPose.Equals(Pose,.00001);
                    if(Role==1){
                        const auto* Gear=P.FindComponentByClass<UArenaGear>();
                        if(!Gear || Gear->ConfirmedSlot()>=ArenaCatalog::Size) return false;
                        const auto& Item=ArenaCatalog::Base[Gear->ConfirmedSlot()];
                        const auto Profile=ArenaView::Framing(Item.Form,16./9.,ArenaView::IsInjector(Item.Collector));
                        const auto Rest=ArenaView::FViewMotion{}.Advance(0,1.,0,0,0,true,true,false,0,0,0,0);
                        if(MotionSeen || !Pose.Rotator().Equals(Profile.Apply(Rest.Body,1.).Rotator(),.01f)) return false;
                    }
                }
                if(Mesh->ComponentHasTag(TEXT("ArenaGrip")) && !Mesh->bHiddenInGame) ++Gloves;
                ++Parts;
            }
        }
        if(!Role) return !Parts && !Lights;
        return (Parts==5 && Gloves==1 && Lights==int32(P.IsLocallyControlled())) || (!Visible && !Parts && !Lights);
    }

    void Tick(AArenaState& S,float Dt,TFunctionRef<bool(AArenaRunner*,int32,bool)> Hand)
    {
        if(Stage==Done) return;
        auto* World=S.GetWorld();
        auto* Mode=World->GetAuthGameMode<AArenaMode>();
        if(Role<0){
            if(!FParse::Value(FCommandLine::Get(),TEXT("FollowRole="),Role) || Role<0 || Role>3 ||
               !FParse::Value(FCommandLine::Get(),TEXT("FollowSync="),Sync) || !FPaths::DirectoryExists(Sync) ||
               (Role==0)!=(Mode!=nullptr) || World->GetNetMode()!=(Role?NM_Client:NM_DedicatedServer) ||
               !S.bHumansOnly || S.Playlist!="DM" || S.Layout!="PumpHouse" || S.FreeRun)
                return Fail(TEXT("configuration"));
        }
        if((Age+=Dt)>(Stage==Ready?120.f:32.f)) return Fail(TEXT("timeout"));
        auto* PC=Role?World->GetFirstPlayerController():nullptr;
        auto* Me=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        if(Role && !Me) return;
        auto Key=[&](FKey K,bool Down){
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
                Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        if(Held.IsValid()){ Key(Held,false); Held=FKey(); }
        // Hold only the server respawn countdown until every peer has sampled
        // the preceding transition. The normal mode performs both respawns.
        if(Mode && Stage<Respawn) for(AArenaRunner* Member:Mode->Players)
            if(IsValid(Member) && Member->Health<=0) Member->Respawn=1.2f;
        if(Recorded){
            if(!FPaths::FileExists(Sync/(FString(Stages[Stage])+TEXT(".ok")))) return;
            ++Stage;
            if(Stage==Done || (Stage==Departed && Role==3)){
                UE_LOG(LogTemp,Display,TEXT("GEARFOLLOW passed role=%d stages=%d"),Role,Stage);
                Stage=Done;
                FPlatformMisc::RequestExit(false);
            }
            Age=Stable=0;
            Recorded=Issued=false;
            return;
        }
        auto Pending=[&](const TCHAR* Why){
            Stable=0;
            if(Age>(Stage==Ready?110.f:Stage==Departed?30.f:10.f)) Fail(Why);
        };
        const int32 Count=Stage>=Departed?2:3;
        AArenaRunner* P[3]={};
        for(const auto& Entry:S.PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Entry.Get());
            if(!Card || Card->IsABot() || Card->IsOnlyASpectator()) return Fail(TEXT("unexpected participant"));
            for(int32 I=0;I<Count;++I) if(Card->GetPlayerName()==Names[I]){
                auto* Pawn=Cast<AArenaRunner>(Card->GetPawn());
                if(!Pawn || Pawn->Scorecard()!=Card) continue;
                if(Id[I]!=-1 && Id[I]!=Card->GetPlayerId()) return Fail(TEXT("changed player ID"));
                Id[I]=Card->GetPlayerId();
                P[I]=Pawn;
            }
        }
        if(S.PlayerArray.Num()!=Count || !P[0] || !P[1] || (Count==3 && !P[2]) ||
           (Role && P[Role-1]!=Me) || (Mode && Mode->Players.Num()!=Count)) return Pending(TEXT("roster"));
        // Only Aster chooses Stable. Birch's item moves for Birch but stays
        // fixed for Aster's camera, including through a live item change.
        if(Me) Me->bStableView=Role==1;
        if(Stage==Ready && Mode && !Placed){
            for(int32 I=1;I<=2;++I) P[I]->SetActorLocation(ArenaGear::Point(S.Layout,I-1)+FVector(0,0,16),
                false,nullptr,ETeleportType::TeleportPhysics);
            Placed=true;
        }
        if(!Issued && Mode && (Stage==Follow || Stage==Handoff)){
            const int32 Victim=Stage==Follow?0:1;
            if(P[Victim]->ProtectedNow()) return Pending(TEXT("spawn protection"));
            Mode->HurtPlayer(P[Victim],100,P[Victim+1]);
            if(P[Victim]->Health || P[Victim]->RespawnFocus!=P[Victim+1]) return Fail(TEXT("authority focus"));
            Issued=true;
        }
        if(!Issued && ((Stage==Ready && Role>=2) || (Stage==Switch && Role==2))){
            auto* Gear=Me->FindComponentByClass<UArenaGear>();
            if(!Gear || Gear->Charges(Role-1)<=0 || PC->GetViewTarget()!=Me || Me->bFrontFocus)
                return Pending(TEXT("owner pickup"));
            Held=Stage==Switch?EKeys::One:Role==2?EKeys::Two:EKeys::Three;
            Key(Held,true);
            Issued=true;
            UE_LOG(LogTemp,Display,TEXT("GEARFOLLOW key role=%d key=%s"),Role,*Held.ToString());
        }
        if(Stage>=Departed){
            if(Leaving.IsValid()) return Pending(TEXT("departed pawn"));
            for(const auto& Part:Retire) if(Part.IsValid() && Part->IsRegistered()) return Pending(TEXT("departed component"));
        }
        // Only the current owner receives RespawnFocus. Aster loses permission
        // as soon as Birch is defeated. Birch follows Cedar until Cedar leaves.
        const int32 Watch=Role==1 && (Stage==Follow || Stage==Switch)?2:Role==2 && Stage==Handoff?3:0;
        auto* Target=Watch?P[Watch-1]:Me;
        if(Me && (Me->bFollowingFrag!=(Watch!=0) || PC->GetViewTarget()!=Target ||
           !PC->PlayerCameraManager || !PC->PlayerCameraManager->GetCameraLocation().Equals(Target->Eyes->GetComponentLocation(),6.)))
            return Pending(TEXT("camera"));
        int32 Visible=0;
        for(int32 I=0;I<Count;++I){
            auto& Pawn=*P[I];
            const bool Down=Stage<Respawn && ((I==0 && Stage>=Follow) || (I==1 && Stage>=Handoff));
            const int32 Slot=Down?INDEX_NONE:I==1 && Stage<Switch?1:I==2?2:0;
            const auto* Card=Pawn.Scorecard();
            if((Pawn.Health<=0)!=Down || Card->Deaths!=int32((I==0 && Stage>=Follow) || (I==1 && Stage>=Handoff)) ||
               Card->Frags!=int32((I==1 && Stage>=Follow) || (I==2 && Stage>=Handoff))) return Pending(TEXT("score"));
            if(Me && Me->CanFollowFrag(&Pawn,&S)!=(I+1==Watch)) return Pending(TEXT("permission"));
            if(Me && &Pawn!=Me && IsValid(Pawn.RespawnFocus.Get())) return Fail(TEXT("private target"));
            if(!Down && (Pawn.RespawnFocus || Pawn.bHiddenForFall || Pawn.FallRig || Pawn.FallExpires))
                return Pending(TEXT("live cleanup"));
            if(Stage==Departed && I==1 && IsValid(Pawn.RespawnFocus.Get())) return Pending(TEXT("stale focus"));
            if(!Hand(&Pawn,Slot,I+1==Watch)) return Pending(TEXT("inventory or collector"));
            const bool Camera=&Pawn==Target && !Down;
            if(!Optics(Pawn,Camera,I==2 && Stage==Handoff)) return Pending(TEXT("camera model or fill"));
            Visible+=int32(Camera);
        }
        if(Stage==Handoff){
            Leaving=P[2];
            if(Role && Retire.Num()<(Role==3?7:Role==2?6:2)) return Pending(TEXT("missing retirement references"));
        }
        Stable+=Dt;
        if(Stable<.18f) return;
        if(Visible){
            if(MotionSeen!=(Role!=1)) return Fail(TEXT("motion differs from observer preference"));
            UE_LOG(LogTemp,Display,TEXT("GEARFOLLOW motion role=%d phase=%s moving=%d"),Role,Stages[Stage],MotionSeen);
        }
        UE_LOG(LogTemp,Display,TEXT("GEARFOLLOW check role=%d phase=%s ids=%d,%d,%d watch=%d visible=%d slots=%d,%d,%d retired=%d"),
            Role,Stages[Stage],Id[0],Id[1],Id[2],Watch,Visible,Stage==Ready || Stage==Respawn?0:-1,
            Stage<Switch?1:Stage==Switch || Stage==Respawn?0:-1,Count==3?2:-1,Stage>=Departed?Retire.Num():0);
        Recorded=true;
    }
};
}
