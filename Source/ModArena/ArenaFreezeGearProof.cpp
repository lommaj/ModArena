#include "ArenaMode.h"
#include "ArenaMechanismProof.h"

#if WITH_EDITOR
#include "GoreLab.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "UObject/Package.h"

namespace ArenaFreezeGearProof
{
// Each process sees the same three contestants. Check the entire pawn so a
// second model left behind by a previous attachment cannot pass unnoticed.
struct FPresentation
{
    TWeakObjectPtr<UProceduralMeshComponent> Grip;
    TWeakObjectPtr<UStaticMeshComponent> Held;
    TWeakObjectPtr<UStaticMeshComponent> Camera;
    TArray<TWeakObjectPtr<USceneComponent>> Seen;

    bool Retired() const
    {
        for(const auto& Part:Seen) if(Part.IsValid() && Part->IsRegistered()) return false;
        return true;
    }

    const TCHAR* Check(AArenaRunner& P,bool Instant,bool Server,bool Local,bool Playing,int32 Shards)
    {
        const bool Hand=!Server && Playing;
        const bool View=Hand && Local && !P.Frozen;
        const FName Tag(Instant?TEXT("ArenaForm.glacier"):TEXT("ArenaForm.rime"));
        const TCHAR* Path=Instant?TEXT("/Game/Pickups/Armory/SM_Glacier158"):TEXT("/Game/Pickups/Armory/SM_Rime158");
        int32 Hands=0,Shells=0,Cameras=0,Parts=0,Lights=0;
        TInlineComponentArray<UProceduralMeshComponent*> Bodies(&P);
        for(auto* Part:Bodies){
            if(!Part->IsRegistered()) continue;
            if(Part->IsAttachedTo(P.Eyes)){
                if(!Local || !Part->bOnlyOwnerSee || Part->IsVisible()!=View ||
                   Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return TEXT("camera geometry");
                Seen.AddUnique(Part);
                ++Parts;
                continue;
            }
            if(Part->GetAttachSocketName()!=TEXT("hand_r") &&
               !Part->ComponentTags.ContainsByPredicate([](const FName& T){return T.ToString().StartsWith(TEXT("ArenaForm."));})) continue;
            if(!Hand || !Part->ComponentHasTag(Tag) || !Part->IsVisible() || !Part->bOwnerNoSee ||
               Part->bOnlyOwnerSee || Part->GetAttachParent()!=P.GetMesh() || Part->GetAttachSocketName()!=TEXT("hand_r") ||
               !ArenaMechanismProof::Complete(Part) || Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
               Part->GetGenerateOverlapEvents()) return TEXT("public grip");
            if(!Grip.IsExplicitlyNull() && Grip.Get()!=Part) return TEXT("grip replaced");
            const FTransform Expected=Part->GetRelativeTransform()*P.GetMesh()->GetSocketTransform(TEXT("hand_r"));
            if(!Part->GetComponentLocation().Equals(Expected.GetLocation(),1.) ||
               !Part->GetComponentQuat().Equals(Expected.GetRotation(),.02)) return TEXT("hand alignment");
            Grip=Part;
            Seen.AddUnique(Part);
            ++Hands;
        }
        TInlineComponentArray<UStaticMeshComponent*> Models(&P);
        for(auto* Part:Models){
            if(!Part->IsRegistered()) continue;
            const bool Tagged=Part->ComponentHasTag(TEXT("ArenaCollector"));
            const UStaticMesh* Mesh=Part->GetStaticMesh();
            const FString Asset=Mesh?Mesh->GetOutermost()->GetName():FString();
            if(!Tagged && !Asset.StartsWith(TEXT("/Game/Pickups/"))) continue;
            if(!ArenaMechanismProof::Complete(Part->GetAttachParent())) return TEXT("mechanical assembly");
            if(Part->ComponentHasTag(TEXT("ArenaMechanism"))) continue;
            if(!Tagged || Asset!=Path || Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
               Part->GetGenerateOverlapEvents()) return TEXT("collector mesh or collision");
            if(!Part->IsAttachedTo(P.Eyes)){
                if(!Hand || !Part->IsVisible() || !Part->bOwnerNoSee || Part->bOnlyOwnerSee ||
                   Part->GetAttachParent()!=Grip.Get() || (!Held.IsExplicitlyNull() && Held.Get()!=Part) ||
                   !Part->GetRelativeTransform().Equals(FTransform::Identity,.001)) return TEXT("public collector");
                Held=Part;
                ++Shells;
            }else{
                if(!Local || Part->bOwnerNoSee || !Part->bOnlyOwnerSee || Part->IsVisible()!=View ||
                   (!Camera.IsExplicitlyNull() && Camera.Get()!=Part)) return TEXT("private collector");
                Camera=Part;
                ++Cameras;
            }
            Seen.AddUnique(Part);
        }
        TInlineComponentArray<UPointLightComponent*> Fills(&P);
        for(auto* Fill:Fills) if(Fill->IsRegistered() && Fill->IsAttachedTo(P.Eyes)){
            if(!Local || Fill->IsVisible()!=View) return TEXT("private light");
            Seen.AddUnique(Fill);
            ++Lights;
        }
        // The owner's view is cached while frozen or in results. The public
        // model survives freeze/thaw, but must be removed on round end.
        const int32 Cached=Local && (Playing || Camera.IsValid())?1:0;
        if(Hands!=int32(Hand) || Shells!=int32(Hand)) return TEXT("public count");
        if(Parts!=Cached*3 || Cameras!=Cached || Lights!=Cached) return TEXT("private count");
        if(P.Frost.Num()!=(Server?0:Shards)) return TEXT("ice count");
        TSet<UStaticMeshComponent*> Unique;
        for(auto& Shard:P.Frost){
            if(!IsValid(Shard.Get()) || !Shard->IsRegistered() || Shard->GetAttachParent()!=P.GetRootComponent() ||
               Shard->GetCollisionEnabled()!=ECollisionEnabled::NoCollision || Shard->IsVisible()!=(P.Frozen && !P.IceBroken) ||
               Shard->bOwnerNoSee || Shard->bOnlyOwnerSee || Unique.Contains(Shard.Get())) return TEXT("ice attachment");
            Unique.Add(Shard.Get());
            Seen.AddUnique(Shard.Get());
        }
        if(P.FallRig || P.bHiddenForFall || P.bFollowingFrag || P.RespawnFocus || P.IsHidden()) return TEXT("fall or spectator");
        if(Local){
            auto* PC=Cast<APlayerController>(P.GetController());
            if(!PC || PC->GetViewTarget()!=&P) return TEXT("camera target");
        }
        return nullptr;
    }
};

// Exercise the solo blue player in room two. Both red spawns already face
// that player across the open lane. Only the owner supplies game input.
struct FMotion
{
    float Age=0;
    int32 Frames=0,Advance=0,Strafe=0,Rise=0,Fall=0,Land=0,Turn=0,PoseFrames=0;
    double Forward=0,Side=0,Height=0,Yaw=0,WorldSpan=0,PoseSpan=0,Error=0,Angle=0;
    FVector Initial[3]={},FirstHand={},FirstPose={},LastPose={};
    FTransform Mount;
    double StartYaw=0;
    bool W=false,D=false,Jump=false,Finished=false;

    const TCHAR* Sample(float Dt,int32 Role,AArenaRunner* Me,AArenaRunner* const* Runners,FPresentation* Visual,bool Instant)
    {
        if(Finished) return nullptr;
        int32 Mover=INDEX_NONE;
        for(int32 I=0;I<3;++I) if(Runners[I]->Scorecard()->Team==1){
            if(Mover!=INDEX_NONE) return TEXT("multiple blue contestants");
            Mover=I;
        }
        if(Mover==INDEX_NONE) return TEXT("missing blue contestant");
        auto* P=Runners[Mover];
        const bool Local=Me==P;
        const int32 Id=P->Scorecard()->GetPlayerId();
        auto* Rig=P->GetMesh();
        auto& Model=Visual[Mover];
        if(!Frames){
            for(int32 I=0;I<3;++I) Initial[I]=Runners[I]->GetActorLocation();
            StartYaw=P->GetActorRotation().Yaw;
            if(Me){
                if(!Model.Grip.IsValid()) return TEXT("initial grip");
                Mount=Model.Grip->GetRelativeTransform();
                const bool Refresh=!Local && FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
                // Headless clients never submit a mesh to the renderer.
                // Only keep their remote animation evaluation running.
                if(Refresh) Rig->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
                UE_LOG(LogTemp,Display,TEXT("ICEMOVE start role=%d actor=%d owner=%d refresh=%d"),Role,Id,int32(Local),int32(Refresh));
            }
        }
        Age+=Dt;
        ++Frames;
        for(int32 I=0;I<3;++I){
            if(I!=Mover && FVector::Dist2D(Runners[I]->GetActorLocation(),Initial[I])>3.) return TEXT("observer moved");
            if(const auto* Why=Visual[I].Check(*Runners[I],Instant,!Me,Me==Runners[I],true,0)) return Why;
        }
        const FVector At=P->GetActorLocation(),Delta=At-Initial[Mover],V=P->GetVelocity();
        const double Facing=FMath::Abs(FMath::FindDeltaAngleDegrees(StartYaw,P->GetActorRotation().Yaw));
        Forward=FMath::Max(Forward,-Delta.X);
        Side=FMath::Max(Side,FMath::Abs(Delta.Y));
        Height=FMath::Max(Height,Delta.Z);
        Yaw=FMath::Max(Yaw,Facing);
        if(Local){
            auto* PC=CastChecked<APlayerController>(Me->GetController());
            const auto Device=FInputDeviceId::CreateFromInternalId(0);
            auto Key=[&](FKey K,bool& Down,float Begin,float End){
                const bool Active=Age>=Begin && Age<End;
                if(Down==Active) return;
                Down=Active;
                PC->InputKey(FInputKeyEventArgs(nullptr,Device,K,Down?IE_Pressed:IE_Released,
                    Down?1.f:0.f,false,FPlatformTime::Cycles64()));
            };
            Key(EKeys::W,W,.35f,.76f);
            Key(EKeys::D,D,1.25f,1.54f);
            Key(EKeys::SpaceBar,Jump,2.05f,2.17f);
            if(Age>=2.95f && Age<3.95f && Facing<38.)
                PC->InputKey(FInputKeyEventArgs(nullptr,Device,EKeys::MouseX,6.f,Dt,1,FPlatformTime::Cycles64()));
        }
        const TCHAR* Stage=Frames==1?TEXT("idle"):nullptr;
        if(V.X < -200 && ++Advance==3) Stage=TEXT("forward");
        if(FMath::Abs(V.Y)>200 && ++Strafe==3) Stage=TEXT("lateral");
        if(Delta.Z>10 && V.Z>60 && ++Rise==2) Stage=TEXT("rise");
        if(Rise && Delta.Z>10 && V.Z < -60 && ++Fall==2) Stage=TEXT("fall");
        if(Fall && Delta.Z<4 && FMath::Abs(V.Z)<5 && ++Land==3) Stage=TEXT("landed");
        if(Facing>25 && ++Turn==3) Stage=TEXT("turn");
        if(Me){
            // Compare against the original grip offset, not an offset read back
            // from the moving part. Also measure the collector itself.
            const FTransform Hand=Rig->GetSocketTransform(TEXT("hand_r"));
            const FVector Pose=Rig->GetSocketTransform(TEXT("hand_r"),RTS_Component).GetLocation();
            const FTransform Expected=Mount*Hand;
            const FTransform Item=Model.Held->GetComponentTransform();
            if(!Expected.IsValid() || !Item.IsValid() || Pose.ContainsNaN()) return TEXT("invalid moving transform");
            if(Frames==1){FirstHand=Hand.GetLocation();FirstPose=LastPose=Pose;}
            WorldSpan=FMath::Max(WorldSpan,FVector::Dist(FirstHand,Hand.GetLocation()));
            PoseSpan=FMath::Max(PoseSpan,FVector::Dist(FirstPose,Pose));
            if(FVector::Dist(LastPose,Pose)>.05) ++PoseFrames;
            LastPose=Pose;
            Error=FMath::Max(Error,FVector::Dist(Expected.GetLocation(),Item.GetLocation()));
            Angle=FMath::Max(Angle,FMath::RadiansToDegrees(Expected.GetRotation().AngularDistance(Item.GetRotation())));
            if(Stage) UE_LOG(LogTemp,Display,TEXT("ICEMOVE sample role=%d actor=%d stage=%s frame=%d hand=%s pose=%s expected=%s actual=%s"),
                Role,Id,Stage,Frames,*Hand.GetLocation().ToString(),*Pose.ToString(),*Expected.GetLocation().ToString(),*Item.GetLocation().ToString());
        }
        if(Age<4.55f) return nullptr;
        UE_LOG(LogTemp,Display,TEXT("ICEMOVE summary role=%d actor=%d owner=%d frames=%d forward=%.2f lateral=%.2f height=%.2f yaw=%.2f world=%.2f pose=%.2f changes=%d error=%.4f angle=%.4f phases=%d,%d,%d,%d,%d,%d"),
            Role,Id,int32(Local),Frames,Forward,Side,Height,Yaw,WorldSpan,PoseSpan,PoseFrames,Error,Angle,Advance,Strafe,Rise,Fall,Land,Turn);
        if(Advance<3 || Strafe<3 || Rise<2 || Fall<2 || Land<3 || Turn<3 ||
           Forward<150 || Side<85 || Height<60 || Yaw<25) return TEXT("incomplete movement");
        if(Me && (WorldSpan<150 || Error>1. || Angle>1.)) return TEXT("moving alignment");
        // The owner's hidden mannequin has a fixed rest pose. The observers
        // see the animated Rook, so world-space translation alone is not enough.
        if(Me && !Local && (PoseFrames<8 || PoseSpan<2.)) return TEXT("static observer hand");
        UE_LOG(LogTemp,Display,TEXT("ICEGEAR motion room=2 role=%d actor=%d"),Role,Id);
        Finished=true;
        return nullptr;
    }
};

enum EStep { Lobby, Start, Playing, Frozen, Rescuing, Thawed, Finished, Travel, Done };
struct FProof
{
    TWeakObjectPtr<AArenaState> World;
    FPresentation Visual[3];
    FMotion Motion;
    bool CheckMotion=false;
    FString Sync;
    int32 Role=-1,Room=0;
    EStep Step=Lobby;
    float Age=0,Stable=0,Arrival=0;
    bool Voted=false;
    int32 LastBreak=1;
    FVector IceLocation=FVector::ZeroVector;

    bool Released(const TCHAR* Phase) const
    {
        return FPaths::FileExists(Sync/FString::Printf(TEXT("%s-%d.ok"),Phase,Room));
    }
    void Tick(float Dt,AArenaState& S,AArenaMode* Mode,AArenaRunner* Me)
    {
        if(Step==Done) return;
        auto Fail=[&](const TCHAR* Why,int32 Pawn=-1){
            UE_LOG(LogTemp,Error,TEXT("ICEGEAR failed room=%d role=%d step=%d pawn=%d elapsed=%.2f players=%d reason=%s"),
                Room,Role,int32(Step),Pawn,S.Elapsed,S.PlayerArray.Num(),Why);
            Step=Done;
            FPlatformMisc::RequestExit(false);
        };
        if(World.Get()!=&S){
            if(!Room){
                CheckMotion=FParse::Param(FCommandLine::Get(),TEXT("FreezeGearMotion"));
                if(!FParse::Value(FCommandLine::Get(),TEXT("ReplayRole="),Role) || Role<0 || Role>3 ||
                   (Role==0)!=(Mode!=nullptr) || !FParse::Value(FCommandLine::Get(),TEXT("ReplaySync="),Sync) ||
                   !FPaths::DirectoryExists(Sync)) return Fail(TEXT("arguments"));
            }else{
                if(Room!=1 || Step!=Travel) return Fail(TEXT("unexpected travel"));
                for(auto& Model:Visual){
                    if(!Model.Retired()) return Fail(TEXT("registered old components"));
                    Model=FPresentation();
                }
            }
            ++Room;
            World=&S;
            Voted=false;
            Step=Lobby;
            Age=Stable=Arrival=0;
        }
        if((Age+=Dt)>65.f) return Fail(TEXT("timeout"));
        if(Step==Travel) return;
        if(Room==2 && Step==Playing && (CheckMotion?Released(TEXT("motion")):Released(TEXT("live")))){
            if(Mode && (Stable+=Dt)<1.f) return;
            UE_LOG(LogTemp,Display,TEXT("ICEGEAR passed role=%d rounds=2"),Role);
            Step=Done;
            FPlatformMisc::RequestExit(false);
            return;
        }
        if(!S.bFromLobby || !S.bHumansOnly || !S.FreezeGame() || S.Rules.Goal!=3 || S.Layout!="Foundry" ||
           S.FreeRun || !S.BotCards.IsEmpty() || !S.RemoteBots.IsEmpty()) return Fail(TEXT("unexpected mode"));
        AArenaRunner* Runners[3]={};
        static const TCHAR* Names[]={TEXT("Frost"),TEXT("Ocean"),TEXT("Ember")};
        for(const auto& Base:S.PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Base.Get());
            if(!Card || Card->IsABot() || Card->IsOnlyASpectator()) return Fail(TEXT("unexpected participant"));
            if(Card->Frags || Card->Deaths) return Fail(TEXT("frag or death awarded"));
            for(int32 I=0;I<3;++I) if(Card->GetPlayerName()==Names[I]){
                auto* Pawn=Cast<AArenaRunner>(Card->GetPawn());
                if(Pawn && Pawn->Scorecard()==Card && Card->Team>=0) Runners[I]=Pawn;
            }
        }
        auto* A=Runners[0]; auto* B=Runners[1]; auto* C=Runners[2];
        if(!A || !B || !C || S.PlayerArray.Num()!=3 || (Me && Me!=Runners[Role-1])){
            if(Step!=Lobby) return Fail(TEXT("lost roster"));
            return;
        }
        if(Room==1 && (A->Scorecard()->Team!=0 || B->Scorecard()->Team!=1 || C->Scorecard()->Team!=0))
            return Fail(TEXT("unexpected sides"));
        const bool Instant=S.BeamGame();
        const int32 Ready=int32(A->Scorecard()->bLobbyReady)+int32(B->Scorecard()->bLobbyReady)+int32(C->Scorecard()->bLobbyReady);
        auto Record=[&](const TCHAR* Name,EStep Next,bool Equipped){
            for(int32 I=0;I<3;++I){
                auto* P=Runners[I];
                const int32 Shards=(P->Frozen || (I==0 && Next==Finished))?9:0;
                if(const auto* Why=Visual[I].Check(*P,Instant,Mode!=nullptr,Me==P,Equipped,Shards)) return Fail(Why,I);
            }
            UE_LOG(LogTemp,Display,TEXT("ICEGEAR %s room=%d role=%d mode=%s ids=%d,%d,%d hands=%d camera=%d frost=%d thaw=%d"),
                Name,Room,Role,*S.Playlist,A->Scorecard()->GetPlayerId(),B->Scorecard()->GetPlayerId(),C->Scorecard()->GetPlayerId(),
                Equipped && !Mode?3:0,int32(Equipped && Me && !Me->Frozen),Mode?0:A->Frost.Num(),int32(A->Thaw));
            Step=Next;
            Stable=Age=0;
        };
        const bool Clean=!A->Frozen && !B->Frozen && !C->Frozen && !A->Thaw && !B->Thaw && !C->Thaw &&
            A->Health==100 && B->Health==100 && C->Health==100 && S.Winner<0 && S.TeamScores==FIntPoint::ZeroValue;
        if(Step==Lobby){
            if(!S.bLobbyOpen || S.Elapsed!=0 || Ready || !Clean) return Fail(TEXT("stale waiting room"));
            if(Me && (!Me->bFrontFocus || Me->FrontPage!=4)) return;
            if(Me){
                // On travel the menu and PlayerArray can arrive one tick
                // earlier than ClientRestart. Never redirect the camera here.
                auto* PC=Cast<APlayerController>(Me->GetController());
                auto* Target=PC?PC->GetViewTarget():nullptr;
                if(!Arrival) UE_LOG(LogTemp,Display,TEXT("ICEGEAR arrival room=%d role=%d target=%s pawn=%s"),
                    Room,Role,*GetNameSafe(Target),*GetNameSafe(Me));
                Arrival+=Dt;
                if(Arrival>3.f) return Fail(TEXT("possession or camera never settled"));
                if(!PC || PC->GetPawn()!=Me || Target!=Me){
                    if(Target!=Me && Cast<AArenaRunner>(Target)) return Fail(TEXT("wrong pawn in lobby"));
                    Stable=0;
                    return;
                }
                if((Stable+=Dt)<.2f) return;
                UE_LOG(LogTemp,Display,TEXT("ICEGEAR possessed room=%d role=%d target=%s elapsed=%.3f"),
                    Room,Role,*GetNameSafe(Me),Arrival);
            }
            return Record(TEXT("waiting"),Start,false);
        }
        if(Step==Start){
            if(!Clean) return Fail(TEXT("dirty start"));
            if(S.bLobbyOpen){
                if(Me && !Voted && Released(TEXT("waiting"))){Me->FrontAction(0,1);Voted=true;}
                return;
            }
            if(S.Warmup>0 || S.Elapsed<.5f) return;
            if(Ready!=3 || (Me && (!Voted || Me->bFrontFocus))) return Fail(TEXT("missing ready votes"));
            return Record(TEXT("live"),Playing,true);
        }
        if(Room==2){
            if(CheckMotion && Released(TEXT("live"))){
                if(!Clean) return Fail(TEXT("unexpected match change during motion"));
                if(const auto* Why=Motion.Sample(Dt,Role,Me,Runners,Visual,Instant)) return Fail(Why);
            }
            return;
        }
        if(S.bLobbyOpen) return;
        if(Step==Playing){
            if(Mode && Released(TEXT("live")) && S.Elapsed>=1.6f && !A->Frozen){
                // Same clear lane as TestIceRound. Isolate the rescuer until
                // every process has observed the stationary frozen pose.
                C->SetActorLocation({-950,450,92});
                A->SetActorLocation({-950,0,92});
                B->SetActorLocation({-450,0,92});
                if(!B->GetController()) return Fail(TEXT("missing opponent controller"));
                B->GetController()->SetControlRotation(FRotator(0,180,0));
                for(int32 I=0;I<(Instant?1:3);++I) Mode->Pulse(B,false);
                if(!A->Frozen) return Fail(TEXT("fixed primary did not freeze"));
            }
            if(!A->Frozen || A->Health || (Stable+=Dt)<.25f) return;
            if(B->Frozen || C->Frozen || A->Thaw) return Fail(TEXT("early thaw"));
            IceLocation=A->GetActorLocation();
            return Record(TEXT("frozen"),Frozen,true);
        }
        if(Step==Frozen){
            if(Mode && Released(TEXT("frozen"))){
                // A direct enemy shot on a frozen victim must have no effect.
                B->GetController()->SetControlRotation((A->GetActorLocation()-B->Eyes->GetComponentLocation()).Rotation());
                Mode->Pulse(B,false);
                if(!A->Frozen || A->IceBroken || A->IceSequence) return Fail(TEXT("enemy shattered frozen player"));
                C->SetActorLocation(A->GetActorLocation()+FVector(0,120,0));
                Step=Rescuing;
            }else if(!Mode && A->Thaw>0) Step=Rescuing;
            return;
        }
        if(Step==Rescuing){
            if(!A->Frozen || A->Health) return Fail(TEXT("skipped thaw progress"));
            if(A->Thaw<20 || A->Thaw>90) return;
            if(A->IceBroken || A->LocalShatters || A->IceSequence) return Fail(TEXT("premature shatter"));
            return Record(TEXT("rescue"),Thawed,true);
        }
        if(Step==Thawed){
            if(!Clean || (Stable+=Dt)<.25f) return;
            if(A->IceBroken || (Mode?A->IceSequence!=1:A->LocalShatters!=1 || A->GetMesh()->bHiddenInGame))
                return Fail(TEXT("missing thaw burst or restored player"));
            const FVector Spot=A->GetActorLocation();
            if(Spot.X>=0 || FVector::Dist2D(Spot,IceLocation)<499. ||
                FVector::Dist2D(Spot,C->GetActorLocation())<109. || FVector::Dist2D(Spot,B->GetActorLocation())<109.)
                return Fail(TEXT("missing distant thaw respawn"));
            UE_LOG(LogTemp,Display,TEXT("ICEGEAR respawn role=%d x=%.0f y=%.0f distance=%.0f"),Role,Spot.X,Spot.Y,FVector::Dist2D(Spot,IceLocation));
            return Record(TEXT("thawed"),Finished,true);
        }
        if(S.Winner<0 && S.RoundNumber>LastBreak){
            if(S.Warmup<=0 || S.RoundNumber!=LastBreak+1) return Fail(TEXT("missed point countdown"));
            if(S.TeamScores!=FIntPoint(0,LastBreak) || A->Frozen || B->Frozen || C->Frozen ||
                A->Health!=100 || B->Health!=100 || C->Health!=100 || A->Thaw || B->Thaw || C->Thaw) return;
            for(const auto* P:Runners) for(auto& Part:P->Frost) if(Part && Part->IsVisible()) return;
            LastBreak=S.RoundNumber;
            UE_LOG(LogTemp,Display,TEXT("ICEGEAR reset role=%d round=%d blue=%d cleaned=3"),Role,LastBreak,S.TeamScores.Y);
        }
        if(Mode && S.Winner<0 && S.Warmup<=0 && Released(TEXT("thawed")) && !A->ProtectedNow()){
            // End by freezing an entire team. UpdateFrozen determines the
            // winner and the regular dedicated results timer reloads the map.
            Mode->HurtPlayer(A,100,B);
            Mode->HurtPlayer(C,100,B);
        }
        if(S.Winner<0 || !A->Frozen || !C->Frozen || (Me && !Me->bResultsFocus) || (Stable+=Dt)<.25f) return;
        if(S.Winner!=1 || S.TeamScores!=FIntPoint(0,3) || LastBreak!=3 || B->Frozen || A->Health || C->Health)
            return Fail(TEXT("incorrect results"));
        if(!A->IceBroken || !C->IceBroken ||
           A->LocalShatters!=(Mode?0:4) || C->LocalShatters!=(Mode?0:3) || B->LocalShatters)
            return Fail(TEXT("duplicate or missing shatter"));
        Record(TEXT("results"),Travel,false);
    }
};

void Check(float Dt,AArenaState& State,AArenaMode* Mode,AArenaRunner* Me)
{
    static FProof Proof;
    Proof.Tick(Dt,State,Mode,Me);
}
}
#endif
