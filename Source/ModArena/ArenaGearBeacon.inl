// Included by the editor-only gear probe. The server operates the real
// inventory, projectile simulation and player movement. Only the owner fires.
namespace ArenaBeaconProof
{
constexpr int32 Slot=CircuitPlay::Translocator;
constexpr const TCHAR* Phases[]={TEXT("ready"),TEXT("dock"),TEXT("flight"),TEXT("field"),
    TEXT("away"),TEXT("back"),TEXT("teleport")};

static bool IsDisc(const UStaticMeshComponent* Part)
{
    return Part->GetStaticMesh() && Part->GetStaticMesh()->GetFName()==TEXT("SM_Translocator158_Action");
}

// Count both mounted copies on the owner, but only the camera copy may be
// visible to that player. The observer must have just the world attachment.
static bool CheckMount(AArenaRunner* Pawn,UArenaGear* Gear,bool Owner,bool Equipped,bool Deployed,int32& Docked)
{
    const auto* Root=Gear->HeldFor(uint8(Equipped?ArenaCatalog::EForm::Translocator:ArenaCatalog::EForm::Duet));
    if(!Root || !Root->IsVisible() || Root->GetAttachParent()!=Pawn->GetMesh() ||
       Root->GetAttachSocketName()!=TEXT("hand_r")) return false;
    int32 Stocks[2]={},Discs[2]={};
    TInlineComponentArray<UStaticMeshComponent*> Models(Pawn);
    for(const auto* Part:Models){
        if(!Part->IsRegistered()) continue;
        const bool Disc=IsDisc(Part);
        if(!Disc && (!Part->GetStaticMesh() || Part->GetStaticMesh()->GetFName()!=TEXT("SM_Translocator158"))) continue;
        const bool Camera=Part->IsAttachedTo(Pawn->Eyes);
        if(!Equipped || !Part->GetAttachParent() || !Part->GetAttachParent()->IsVisible() ||
           (!Camera && Part->GetAttachParent()!=Root) || Part->bHiddenInGame ||
           bool(Part->bOnlyOwnerSee)!=Camera || bool(Part->bOwnerNoSee)==Camera ||
           Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return false;
        if(Disc){
            if(!Part->ComponentHasTag(TEXT("ArenaMechanism")) || Part->IsVisible()==Deployed) return false;
            ++Discs[int32(Camera)];
            if(Camera==Owner && Part->IsVisible()) ++Docked;
        }else{
            if(!Part->ComponentHasTag(TEXT("ArenaCollector")) || !Part->IsVisible()) return false;
            ++Stocks[int32(Camera)];
        }
    }
    return Stocks[0]==int32(Equipped) && Stocks[1]==int32(Equipped && Owner) &&
        Discs[0]==Stocks[0] && Discs[1]==Stocks[1];
}

struct FTrial
{
    int32 Step=0;
    bool First=false,Started=false,Issued=false,Sampled=false;
    uint32 OwnerAck=0,WatcherAck=0,Id=0;
    FVector Ground=FVector::ZeroVector;
    TWeakObjectPtr<UStaticMeshComponent> FreeDisc;
    float Age=0,Deadline=0;
    FKey Held;

    void Fail(const TCHAR* Reason){
        UE_LOG(LogTemp,Error,TEXT("GEAR failed beacon step=%d issued=%d sampled=%d reason=%s"),
            Step,int32(Issued),int32(Sampled),Reason);
        Step=-1;
    }

    bool CheckFlight(AArenaState& S,bool Free,bool Field,int32& Count){
        if(S.RemoteOrbs.Num()!=int32(Free)) return false;
        TInlineComponentArray<UStaticMeshComponent*> Models(&S);
        for(auto* Disc:Models){
            if(!Disc->IsRegistered() || (!IsDisc(Disc) && !Disc->ComponentHasTag(TEXT("ArenaBeaconDisc")))) continue;
            if(!Free || !IsDisc(Disc) || !Disc->ComponentHasTag(TEXT("ArenaBeaconDisc")) ||
               !Disc->IsVisible() || Disc->bHiddenInGame || Disc->bOnlyOwnerSee || Disc->bOwnerNoSee ||
               Disc->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return false;
            auto* Core=S.RemoteOrbs[0].Get();
            const auto* Pivot=Disc->GetAttachParent();
            if(!Core || !Core->IsRegistered() || !Pivot || !Pivot->IsRegistered() ||
               !Pivot->ComponentHasTag(TEXT("ArenaBeaconPivot")) || Pivot->GetAttachParent()!=Core) return false;
            const auto& View=S.OrbPositions[0];
            const FVector Up=Field?FVector(View.BeaconNormal):FVector::UpVector;
            const FVector Hub=Disc->GetComponentTransform().TransformPosition(FVector(20,0,.5));
            if(!Hub.Equals(FVector(View.Location)-Up*(Field?.5:0.),.02) ||
               !Disc->GetUpVector().Equals(Up,.001) || (Field && FreeDisc.Get()!=Disc)) return false;
            FreeDisc=Disc;
            ++Count;
        }
        return Count==int32(Free);
    }

    // Use the same harmless invalid-selection acknowledgement as Exhaustion.
    // The two clients can converge in either order; the next prompt waits for both.
    void Tick(AArenaState& S,float Dt,TFunctionRef<uint32(UArenaGear*)> AckCount,TFunctionRef<void(UArenaGear*)> Ack){
        if(Step<0) return;
        auto* World=S.GetWorld();
        auto* Mode=World->GetAuthGameMode<AArenaMode>();
        const bool Owner=!Mode && FParse::Param(FCommandLine::Get(),TEXT("GearFirst"));
        const TCHAR* Role=Mode?TEXT("server"):Owner?TEXT("owner"):TEXT("observer");
        if(!ArenaCatalog::IsCircuit(&S) || !S.bHumansOnly || S.Layout!="PumpHouse" || S.Playlist!="DM" ||
           World->GetNetMode()!=(Mode?NM_DedicatedServer:NM_Client)) return Fail(TEXT("configuration"));
        if((Age+=Dt)>(Step==0?70.f:10.f)) return Fail(TEXT("checkpoint timeout"));
        auto* PC=Mode?nullptr:World->GetFirstPlayerController();
        AArenaRunner* A=nullptr;
        AArenaRunner* B=nullptr;
        if(Mode){
            if(!First && Mode->Players.Num()==1){
                First=true;
                UE_LOG(LogTemp,Display,TEXT("GEAR first connected"));
            }
            if(Mode->Players.Num()<2) return;
            if(!First || Mode->Players.Num()!=2) return Fail(TEXT("peer count"));
            A=Mode->Players[0].Get();
            B=Mode->Players[1].Get();
        }else{
            auto* Me=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
            if(!Me || S.PlayerArray.Num()!=2) return;
            for(const auto& PS:S.PlayerArray){
                if(!PS || !PS->GetPawn()) return;
                auto* P=Cast<AArenaRunner>(PS->GetPawn());
                if((P==Me)==Owner) A=P; else B=P;
            }
        }
        if(!A || !B || !A->Scorecard() || !B->Scorecard()) return;
        const int32 Shooter=A->Scorecard()->GetPlayerId(),Watcher=B->Scorecard()->GetPlayerId();
        auto* GA=A->FindComponentByClass<UArenaGear>();
        auto* GB=B->FindComponentByClass<UArenaGear>();
        if(!GA || !GB || Shooter<0 || Watcher<0 || Shooter==Watcher ||
           ((Mode || Owner) && !GA->InventoryLife()) || ((Mode || !Owner) && !GB->InventoryLife())) return;
        if(!Mode && (Owner?GB:GA)->InventoryLife()) return Fail(TEXT("private inventory"));
        if(GB->ConfirmedSlot() || B->Health<=0 || A->Health<=0) return Fail(TEXT("unexpected pawn state"));
        const bool Key=Step==1 || Step==4 || Step==5;
        const bool Fire=Step==2 || Step==6;
        const bool Equipped=Step!=0 && Step!=4;
        const bool Deployed=Step>=2 && Step<=5;
        const bool Field=Deployed && Step>=3;
        const FString Prompt=FString::Printf(TEXT("beacon-%d"),Step);
        const FRotator Aim(-14,0,0);
        if(Mode && !Started){
            if(Fire && World->GetTimeSeconds()<A->LastAccepted+.05f) return;
            if(!Step){
                A->SetActorLocation(FVector(-1970,0,92),false,nullptr,ETeleportType::TeleportPhysics);
                B->SetActorLocation(FVector(1850,0,92),false,nullptr,ETeleportType::TeleportPhysics);
                auto* Controller=CastChecked<APlayerController>(A->GetController());
                Controller->SetControlRotation(Aim);
                Controller->ClientSetRotation(Aim,true);
            }
            Deadline=A->LastAccepted;
            OwnerAck=AckCount(GA)+(Key?2:1);
            WatcherAck=AckCount(GB)+1;
            S.Notice=Prompt;
            S.ForceNetUpdate();
            Started=true;
        }
        if(S.Notice!=Prompt) return;
        if(Owner){
            auto Input=[&](bool Down){
                PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Held,
                    Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
            };
            if(Held.IsValid()){Input(false);Held=FKey();}
            if(!Issued && (Key || Fire)){
                if(PC->GetViewTarget()!=A || A->bFrontFocus || A->bMenu) return;
                if(Key){
                    Held=Step==4?EKeys::One:EKeys::Equals;
                    Input(true);
                }else{
                    if(GA->DisplaySlot()!=Slot || GA->ConfirmedSlot()!=Slot) return Fail(TEXT("action source"));
                    PC->SetControlRotation(Aim);
                    A->ServerPulse(Step==6);
                }
                Issued=true;
                return;
            }
        }
        const int32 Active=Equipped?Slot:0;
        int32 Docked=0,Free=0;
        // Sample before waiting for client acknowledgements. A delayed ack may
        // arrive on the server after the airborne disc has already landed.
        if(!Sampled){
            if(GA->ConfirmedSlot()!=Active || (Owner && GA->DisplaySlot()!=Active)) return;
            if(S.OrbPositions.Num()>1 || S.RemoteOrbs.Num()>1 || S.HasDeployedBeacon(Watcher))
                return Fail(TEXT("duplicate or wrong owner"));
            if(S.HasDeployedBeacon(Shooter)!=Deployed || S.OrbPositions.Num()!=int32(Deployed)) return;
            if(Deployed){
                const auto& View=S.OrbPositions[0];
                if(!View.Id || View.Kind!=Slot || View.BeaconOwner!=Shooter || (Id && Id!=View.Id))
                    return Fail(TEXT("beacon identity"));
                if(!Field && View.Field) return Fail(TEXT("missed flight"));
                if(View.Field!=Field) return;
                if(Field){
                    if(!FVector(View.Velocity).IsNearlyZero() || !FVector(View.BeaconNormal).Equals(FVector::UpVector,.001))
                        return Fail(TEXT("floor contact"));
                    if(Step==3) Ground=FVector(View.Origin);
                    if(!Ground.Equals(View.Origin,.1) || (Mode && FVector::Dist2D(A->GetActorLocation(),Ground)<260.))
                        return Fail(TEXT("unstable landing"));
                }else if(FVector(View.Velocity).Size()<500.) return Fail(TEXT("no launch velocity"));
                Id=View.Id;
            }
            if(Step==6 && FVector::Dist2D(A->GetActorLocation(),Ground)>150.) return;
            if(Mode && Fire && A->LastAccepted<=Deadline) return;
            if(!Mode && !CheckMount(A,GA,Owner,Equipped,Deployed,Docked)) return;
            if(!CheckFlight(S,!Mode && Deployed,Field,Free)) return;
            if(Docked+Free!=int32(!Mode && (Equipped || Deployed))) return Fail(TEXT("visible disc count"));
            Sampled=true;
        }
        if(Mode){
            if(AckCount(GA)<OwnerAck || AckCount(GB)<WatcherAck) return;
            if(AckCount(GA)!=OwnerAck || AckCount(GB)!=WatcherAck) return Fail(TEXT("selection count"));
        }
        UE_LOG(LogTemp,Display,TEXT("BEACON %s n=%d state=%s owner=%d observer=%d slot=%d id=%u field=%d docked=%d world=%d"),
            Role,Step,Phases[Step],Shooter,Watcher,Active,Deployed?Id:0u,int32(Field),Docked,Free);
        if(!Mode) Ack(Owner?GA:GB);
        Started=Issued=Sampled=false;
        Age=0;
        if(++Step==UE_ARRAY_COUNT(Phases)){
            UE_LOG(LogTemp,Display,TEXT("GEAR %s passed"),Role);
            Step=-1;
        }
    }
};
}
