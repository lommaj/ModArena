// Included by ArenaGearProbe.cpp in editor builds only. One process per peer.
// A shared sequence describes the expected end state, never inventory writes.
// Each side acknowledges a completed check by requesting an invalid selection
// on its own gear. ServerSelect still validates the request and its life.
namespace ArenaGearExhaustion
{
enum class EOp { Ready, Pickup, Direct, Up, Down, Main, Alt, Short, Empty, Death, Spawn };
constexpr const TCHAR* Names[]={TEXT("ready"),TEXT("pickup"),TEXT("direct"),TEXT("up"),TEXT("down"),
    TEXT("main"),TEXT("alt"),TEXT("short"),TEXT("empty"),TEXT("death"),TEXT("spawn")};

struct FCheck
{
    EOp Op;
    int32 Slot,Left,Selected;
    bool Key() const { return Op==EOp::Direct || Op==EOp::Up || Op==EOp::Down; }
    bool Accepted() const { return Op==EOp::Main || Op==EOp::Alt; }
    bool Action() const { return Accepted() || Op==EOp::Short || Op==EOp::Empty; }
    bool Reset() const { return Op==EOp::Death || Op==EOp::Spawn; }
};

struct FView
{
    const FArenaGearState& Bag;
    const FArenaGearState& Local;
    UProceduralMeshComponent* Hand;
};

#include "ArenaGearDuet.inl"

struct FTrial
{
    TArray<FCheck> Plan;
    int32 Step=0;
    bool First=false,Started=false,Issued=false,Placed=false;
    float Age=0,Wait=0,Deadline=0;
    uint32 OwnerAck=0,WatcherAck=0,Life=0;
    FKey Held;
    FVector Destination=FVector::ZeroVector;
    static constexpr uint16 CircuitStarterMask=1u|(1u<<CircuitPlay::ImpactHammer)|(1u<<CircuitPlay::Translocator);
    void Fail(const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("GEAR failed exhaustion step=%d reason=%s"),Step,Why);
        Step=-1;
    }

    void Prepare(bool Circuit,const ArenaCatalog::FRow* Table)
    {
        Plan.Add({EOp::Ready,0,-1,0});
        // A single Crown pays for one action. Take it early for primary and
        // last for alternate, respecting the real 35-second refill.
        auto Row=[&](int32 Slot,bool EarlyCrown=false){
            int32 Left=Table[Slot].MaxCharge;
            if(!Left) Left=-1;
            auto Add=[&](EOp Op,int32 Active=INDEX_NONE){
                Plan.Add({Op,Slot,Left,Active==INDEX_NONE?Slot:Active});
            };
            if(Slot){
                if(!Circuit || !(CircuitStarterMask&(1u<<Slot))) Add(EOp::Pickup,0);
                Add(EOp::Direct);
                // The extra Circuit starters are between the early guns and
                // the wrap to Duet. Check both wheel directions, not just ack.
                const int32 Next=!Circuit || Slot==CircuitPlay::Translocator?0:
                    Slot<CircuitPlay::ImpactHammer?CircuitPlay::ImpactHammer:CircuitPlay::Translocator;
                Add(EOp::Up,Next);
                Add(EOp::Down);
            }
            if(Left<0){
                Add(EOp::Main); Add(Circuit?EOp::Alt:EOp::Main);
                if(!Circuit || Slot!=CircuitPlay::Translocator) Add(EOp::Main);
            }else{
                if(Circuit && Slot==8){
                    --Left;
                    Add(EarlyCrown?EOp::Main:EOp::Alt);
                }else{
                    --Left; Add(EOp::Main);
                    if(Circuit){
                        // Leave at least one primary when the alternate costs
                        // one. For larger costs, prove refusal on the remainder.
                        const int32 Cost=CircuitPlay::Rule(Slot,true).Cost;
                        check(Cost>0);
                        while(Left>1 && Left>=Cost){ Left-=Cost; Add(EOp::Alt); }
                        if(Left>0 && Left<Cost) Add(EOp::Short);
                    }else{
                        --Left; Add(EOp::Main);
                    }
                    while(Left>0){ --Left; Add(EOp::Main); }
                }
                // The empty attempt returns to slot zero without a use event.
                // Both selection paths can still equip an owned empty item.
                Add(EOp::Empty,0);
                Add(EOp::Down,Circuit?int32(CircuitPlay::Translocator):Slot);
                Add(EOp::Up,0);
                Add(EOp::Direct);
            }
            const int32 ResetLeft=(!Slot || (Circuit && (CircuitStarterMask&(1u<<Slot))))?-1:0;
            Plan.Add({EOp::Death,Slot,ResetLeft,0});
            Plan.Add({EOp::Spawn,Slot,ResetLeft,0});
        };
        Row(0);
        if(Circuit) Row(8,true);
        for(int32 Slot=1;Slot<(Circuit?int32(CircuitPlay::Count):ArenaGearProbe::Count);++Slot) Row(Slot);
    }

    static bool Clean(const FArenaGearState& Bag,uint16 Expected=1)
    {
        if(Bag.Owned!=Expected || Bag.Selected || Bag.Previous || Bag.Armor || Bag.bDualDuet) return false;
        for(uint8 N:Bag.Charge) if(N) return false;
        return true;
    }

    void Tick(AArenaState& S,float Dt,uint16 Available,bool NoModels,
              TFunctionRef<FView(UArenaGear*)> Read,TFunctionRef<void(UArenaGear*)> Ack)
    {
        if(Step<0) return;
        auto* World=S.GetWorld();
        auto* Mode=World->GetAuthGameMode<AArenaMode>();
        const bool Owner=!Mode && FParse::Param(FCommandLine::Get(),TEXT("GearFirst"));
        const bool Circuit=ArenaCatalog::IsCircuit(&S);
        const auto* Table=Circuit?ArenaCatalog::Circuit:ArenaCatalog::Base;
        const TCHAR* Role=Mode?TEXT("server"):Owner?TEXT("owner"):TEXT("observer");
        if(Plan.IsEmpty()){
            if(Circuit!=FParse::Param(FCommandLine::Get(),TEXT("GearCircuit")) ||
               World->GetNetMode()!=(Mode?NM_DedicatedServer:NM_Client) || !S.bHumansOnly ||
               S.Layout!="PumpHouse" || S.Playlist!=(Circuit?TEXT("DM"):TEXT("TDM")))
                return Fail(TEXT("configuration"));
            Prepare(Circuit,Table);
            UE_LOG(LogTemp,Display,TEXT("GEAR ready catalog=%s"),*ArenaCatalog::Profile(&S));
        }
        const auto& C=Plan[Step];
        if((Age+=Dt)>(Step==0?70.f:C.Op==EOp::Pickup?45.f:12.f)){
            UE_LOG(LogTemp,Error,TEXT("GEAR timeout role=%s op=%s slot=%d expected=%d notice=%s issued=%d"),
                Role,Names[int32(C.Op)],C.Slot,C.Left,*S.Notice,int32(Issued));
            return Fail(TEXT("checkpoint timeout"));
        }
        auto* PC=Mode?nullptr:World->GetFirstPlayerController();
        auto* Me=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        AArenaRunner* A=nullptr;
        AArenaRunner* B=nullptr;
        if(Mode){
            if(!First && Mode->Players.Num()==1){
                First=true;
                UE_LOG(LogTemp,Display,TEXT("GEAR first connected"));
            }
            if(Mode->Players.Num()<2) return;
            if(!First || Mode->Players.Num()!=2 || !NoModels) return Fail(TEXT("authority peers or models"));
            A=Mode->Players[0].Get();
            B=Mode->Players[1].Get();
        }else{
            if(!Me || !Me->Scorecard() || S.PlayerArray.Num()!=2) return;
            for(const auto& PS:S.PlayerArray){
                if(!PS || !PS->GetPawn()) return;
                auto* P=Cast<AArenaRunner>(PS->GetPawn());
                if((P==Me)==Owner) A=P; else B=P;
            }
        }
        if(!A || !B || !A->Scorecard() || !B->Scorecard()) return;
        auto* GA=A->FindComponentByClass<UArenaGear>();
        auto* GB=B->FindComponentByClass<UArenaGear>();
        if(!GA || !GB) return;
        const auto V=Read(GA), W=Read(GB);
        const auto& Bag=V.Bag;
        if(Mode && (V.Hand || W.Hand)) return Fail(TEXT("dedicated hand"));
        if(!Mode){
            if(!(Owner?V.Bag.Life:W.Bag.Life)) return;
            const auto& Private=Owner?W.Bag:V.Bag;
            if(!Clean(Private) || Private.Life || Private.Ack) return Fail(TEXT("peer inventory exposed"));
        }
        if(Mode && (!Bag.Life || !W.Bag.Life)) return;
        if(FParse::Param(FCommandLine::Get(),TEXT("GearDuet"))){
            static FDuetTake Pair;
            Age=0.f; // The paired trial has its own per-phase timeout.
            if(Pair.Tick(S,Dt,Mode,PC,Owner,A,B,GA,GB,V,W,Ack)){
                Step=-1;
                if(Pair.Phase==13) UE_LOG(LogTemp,Display,TEXT("GEAR %s passed"),Role);
            }
            return;
        }
        const uint16 Starters=Circuit?CircuitStarterMask:1;
        // A remote client's private bag is still the unreplicated default.
        if(!Clean(W.Bag,Owner?1:Starters) || GB->ConfirmedSlot() || B->Health<=0 || GB->IsDualWielding())
            return Fail(TEXT("observer state changed"));
        if(GA->IsDualWielding()) return Fail(TEXT("unexpected dropped Enforcer pickup"));
        const bool Beacon=Circuit && C.Slot==CircuitPlay::Translocator;
        // Use the long lane. Firing Comet vertically drops live grenades
        // back onto the owner and resets the inventory under test.
        const FRotator Aim(Beacon?-14.:3.,0.,0.);
        const FString Prompt=FString::Printf(TEXT("exhaust-%d"),Step);
        if(Mode && !Started){
            if(!Bag.Life || !W.Bag.Life) return;
            if(C.Op==EOp::Spawn && (A->Health<=0 || Bag.Life==Life)) return;
            if(C.Action() && World->GetTimeSeconds()<A->LastAccepted+.02f) return;
            if(C.Op==EOp::Pickup){
                if(!(Available&(1u<<C.Slot))) return;
                FVector At=ArenaGear::Point(S.Layout,C.Slot-1,Circuit)+FVector(0,0,16);
                // The two central Pump House pads overlap Mega Health and
                // Haste in both catalogs. Approach within the 106 cm pickup
                // radius from the inside, beyond the 112 cm power-up radius.
                if(S.Layout=="PumpHouse" && (C.Slot==7 || C.Slot==8))
                    At.X+=At.X<0.?82.:-82.;
                A->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
            }
            if(C.Op==EOp::Death){
                // Every Circuit death leaves a real Enforcer. Keep drops away
                // from both spawns, active firing positions and pickup pads.
                if(Circuit) A->SetActorLocation(FVector(-1550,0,92),false,nullptr,ETeleportType::TeleportPhysics);
                Mode->HurtPlayer(A,100,nullptr);
                if(A->Health || Bag.Life==Life || Bag.Ack || !Clean(Bag,Starters)) return Fail(TEXT("death reset"));
            }
            if(C.Op==EOp::Spawn && (A->LastAccepted>=0 || Bag.Ack || !Clean(Bag,Starters))) return Fail(TEXT("stale respawn"));
            // Set the beacon lane on both peers before firing. The previous
            // spawn used the Minigun pitch and ServerPulse carries no aim.
            if(C.Op==EOp::Ready || C.Op==EOp::Spawn || (Beacon && C.Op==EOp::Direct)){
                auto* Controller=CastChecked<APlayerController>(A->GetController());
                A->SetActorLocation(FVector(-1970,0,92),false,nullptr,ETeleportType::TeleportPhysics);
                B->SetActorLocation(FVector(-1970,-1390,92),false,nullptr,ETeleportType::TeleportPhysics);
                Controller->SetControlRotation(Aim);
                Controller->ClientSetRotation(Aim,true);
            }
            Deadline=A->LastAccepted;
            OwnerAck=Bag.Ack+(C.Key()?2:1);
            WatcherAck=W.Bag.Ack+1;
            S.Notice=Prompt;
            S.ForceNetUpdate();
            Started=true;
        }
        if(S.Notice!=Prompt) return;
        const int32 Active=C.Selected;
        const int32 Reserve=C.Left;
        const int32 Owned=C.Reset()?Starters:(Starters|(1<<C.Slot));
        if(Mode){
            if(C.Op==EOp::Pickup && !Placed && Bag.Owned==Owned){
                if(Available&(1u<<C.Slot)) return Fail(TEXT("grant did not consume pickup"));
                A->SetActorLocation(FVector(-1970,0,92),false,nullptr,ETeleportType::TeleportPhysics);
                Placed=true;
            }
            if(Bag.Ack<OwnerAck || W.Bag.Ack<WatcherAck) return;
            if(Bag.Ack!=OwnerAck || W.Bag.Ack!=WatcherAck) return Fail(TEXT("extra selection"));
            if(C.Action() && (C.Accepted()?(A->LastAccepted<=Deadline):(A->LastAccepted!=Deadline)))
                return Fail(TEXT("unexpected action deadline"));
        }else if(Owner){
            auto Input=[&](bool Down){
                PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Held,
                    Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
            };
            if(Held.IsValid()){ Input(false); Held=FKey(); }
            if(!Issued && (C.Key() || C.Action())){
                if(PC->GetViewTarget()!=A || A->Health<=0 || A->bFrontFocus || A->bMenu) return;
                if(C.Key()){
                    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,
                        EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero,EKeys::Hyphen,EKeys::Equals};
                    Held=A->Bindings.Key(C.Op==EOp::Direct?Keys[C.Slot]:C.Op==EOp::Up?EKeys::MouseScrollUp:EKeys::MouseScrollDown);
                    Input(true);
                }else{
                    if(Bag.Selected!=C.Slot || GA->DisplaySlot()!=C.Slot) return Fail(TEXT("wrong action source"));
                    PC->SetControlRotation(Aim);
                    A->ServerPulse(C.Op==EOp::Alt || C.Op==EOp::Short);
                }
                Issued=true;
                return;
            }
            // A denied alternate and unlimited uses have no reserve delta.
            if((C.Op==EOp::Short || (C.Accepted() && C.Left<0)) && (Wait+=Dt)<.12f) return;
        }
        if(Mode || Owner){
            if(!Bag.Life || Bag.Owned!=Owned || Bag.Selected!=Active || GA->Charges(C.Slot)!=Reserve ||
               (C.Op!=EOp::Ready && !C.Reset() && Bag.Life!=Life) ||
               (C.Reset() && (Bag.Life==Life || !Clean(Bag,Starters))) ||
               (Owner && (V.Local.Life!=Bag.Life || V.Local.Owned!=Owned || V.Local.Selected!=Active ||
                 V.Local.Charge[C.Slot]!=Bag.Charge[C.Slot] || (C.Reset() && !Clean(V.Local,Starters))))){
                if(Mode) return Fail(TEXT("authority inventory"));
                return;
            }
        }
        const bool Dead=C.Op==EOp::Death;
        if((A->Health<=0)!=Dead || GA->ConfirmedSlot()!=Active) return;
        if(Beacon && C.Accepted()){
            const bool Deployed=C.Op==EOp::Main;
            if(S.HasDeployedBeacon(A->Scorecard()->GetPlayerId())!=Deployed) return;
            if(Deployed){
                const auto* Disc=S.OrbPositions.Items.FindByPredicate([&](const auto& Orb){
                    return Orb.Kind==CircuitPlay::Translocator && Orb.BeaconOwner==A->Scorecard()->GetPlayerId();
                });
                if(!Disc || !Disc->Field) return;
                Destination=FVector(Disc->Origin);
                if(FVector::Dist2D(Destination,A->GetActorLocation())<200.) return;
            }else if(FVector::Dist2D(Destination,A->GetActorLocation())>150.) return;
            int32 Docked=0;
            if(!Mode && (!ArenaBeaconProof::CheckMount(A,GA,Owner,true,Deployed,Docked) ||
               Docked!=int32(!Deployed))) return;
        }else if(!Mode && !ArenaGearProbe::CheckHand(A,V.Hand,Dead?INDEX_NONE:Active,Table)) return;
        if(Mode || Owner) Life=Bag.Life;
        UE_LOG(LogTemp,Display,TEXT("EXHAUST %s n=%d op=%s slot=%d active=%d reserve=%d actor=%d"),
            Role,Step,Names[int32(C.Op)],C.Slot,Active,Mode||Owner?Reserve:-2,A->Scorecard()->GetPlayerId());
        if(!Mode) Ack(Owner?GA:GB);
        Started=Issued=Placed=false;
        Age=Wait=0;
        if(++Step==Plan.Num()){
            UE_LOG(LogTemp,Display,TEXT("GEAR %s passed"),Role);
            Step=-1;
        }
    }
};
}
