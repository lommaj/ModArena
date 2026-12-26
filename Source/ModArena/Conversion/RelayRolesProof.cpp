#include "RelayMode.h"
#include "../ArenaMechanismProof.h"

#if WITH_EDITOR
#include "../Fortress.h"
#include "RelayBuildables.h"
#include "RelayGrenades.h"
#include "RHI.h"
#include "Components/CapsuleComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "ProceduralMeshComponent.h"

namespace RelayRolesProof
{
// Keep expectations separate from the live catalog. The two peers use
// different orders so an observer using the local player's role will fail.
struct FItem { const TCHAR* Action; const TCHAR* Path; };
static constexpr FItem Items[]={
    {TEXT("swift"),TEXT("/Game/Pickups/Armory/SM_Swift158")},
    {TEXT("bastion"),TEXT("/Game/Pickups/Armory/SM_Bastion158")},
    {TEXT("mender"),TEXT("/Game/Pickups/Armory/SM_Mender158")},
    {TEXT("anchor"),TEXT("/Game/Pickups/Armory/SM_Anchor158")},
    {TEXT("kite"),TEXT("/Game/Pickups/Armory/SM_Kite158")},
    {TEXT("weaver"),TEXT("/Game/Pickups/Armory/SM_Weaver158")},
    {TEXT("flamethrower"),TEXT("/Game/Pickups/Armory/SM_Flamethrower158")},
    {TEXT("tranquilizer"),TEXT("/Game/Pickups/Armory/SM_Tranquilizer158")},
    {TEXT("railpistol"),TEXT("/Game/Pickups/Armory/SM_RailPistol158")}
};
static_assert(UE_ARRAY_COUNT(Items)==Relay::Count);
struct FKit {int32 HP,Armor,Primary,Backup;};
static constexpr FKit Kits[]={
    {100,0,36,8},{100,35,6,8},{100,15,32,0},{125,55,4,8},{90,10,6,0},
    {150,100,100,8},{115,40,80,4},{95,10,12,0},{100,25,16,0}
};
static_assert(UE_ARRAY_COUNT(Kits)==Relay::Count);
enum EStep : int32 { Start,Switch1,Switch2,Switch3,Switch4,Switch5,Switch6,Switch7,Switch8,Switch9,
    Invalid,Away,Wounded,Take,Carrier,Rearm,Reset,Done };
struct FStep { const TCHAR* Label; uint8 Red,Blue; };
static constexpr FStep Steps[]={
    {TEXT("start"),0,0},{TEXT("switch1"),1,5},{TEXT("switch2"),2,4},
    {TEXT("switch3"),3,3},{TEXT("switch4"),4,2},{TEXT("switch5"),5,1},{TEXT("switch6"),6,8},
    {TEXT("switch7"),7,6},{TEXT("switch8"),8,7},{TEXT("switch9"),0,0},
    {TEXT("invalid"),0,0},{TEXT("away"),0,0},{TEXT("wounded"),0,0},
    {TEXT("take"),0,0},{TEXT("carrier"),0,0},{TEXT("rearm"),5,4},{TEXT("reset"),0,0}
};
static_assert(UE_ARRAY_COUNT(Steps)==Done);

static bool Models(ARelayRunner* P,uint8 Expected,bool Owner,bool Tool=false,FLinearColor* Signal=nullptr)
{
    static constexpr FItem Injector={TEXT("injector"),TEXT("/Game/Pickups/Armory/SM_Injector158")};
    static constexpr FItem Wrench={TEXT("wrench"),TEXT("/Game/Pickups/Armory/SM_Wrench158")};
    const auto& Item=Tool?(Expected==Relay::Mender?Injector:Wrench):Items[Expected];
    const FName Form(*(FString(TEXT("ArenaForm."))+Item.Action));
    const UProceduralMeshComponent* Hand=nullptr;
    TInlineComponentArray<UProceduralMeshComponent*> Parts(P);
    for(const auto* Part:Parts){
        if(!Part->IsRegistered() || Part->GetAttachSocketName()!="hand_r") continue;
        if(Hand || Part->GetAttachParent()!=P->GetMesh() || !Part->ComponentHasTag(Form) ||
           !Part->IsVisible() || !Part->bOwnerNoSee || !ArenaMechanismProof::Complete(Part) ||
           Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return false;
        Hand=Part;
    }
    if(!Hand) return false;
    int32 Held=0,View=0;
    TInlineComponentArray<UStaticMeshComponent*> Meshes(P);
    for(const auto* Shell:Meshes){
        if(!Shell->IsRegistered()) continue;
        const UStaticMesh* Mesh=Shell->GetStaticMesh();
        const bool Tagged=Shell->ComponentHasTag(TEXT("ArenaCollector"));
        const FString Path=Mesh?Mesh->GetOutermost()->GetName():FString();
        if(Shell->ComponentHasTag(TEXT("RelayPack"))) continue;
        if(!Tagged && !Path.StartsWith(TEXT("/Game/Pickups/"))) continue;
        if(!ArenaMechanismProof::Complete(Shell->GetAttachParent())) return false;
        if(Shell->ComponentHasTag(TEXT("ArenaMechanism"))) continue;
        if(!Tagged || !Path.Equals(Item.Path,ESearchCase::CaseSensitive) || !Shell->IsVisible() ||
           Shell->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
           Shell->GetMaterialIndex(TEXT("Ion"))==INDEX_NONE) return false;
        // Both collectors are tagged. The attachment tree identifies the view.
        if(!Shell->IsAttachedTo(P->Eyes)){
            if(Shell->GetAttachParent()!=Hand || !Shell->bOwnerNoSee || Shell->bOnlyOwnerSee) return false;
            ++Held;
        }else{
            if(!Owner || Shell->bOwnerNoSee || !Shell->bOnlyOwnerSee) return false;
            if(Signal){
                auto* Panel=Cast<UMaterialInstanceDynamic>(Shell->GetMaterial(Shell->GetMaterialIndex(TEXT("Ion"))));
                if(!Panel) return false;
                *Signal=Panel->K2_GetVectorParameterValue(TEXT("Signal"));
            }
            ++View;
        }
    }
    return Held==1 && View==int32(Owner);
}

struct FRun
{
    FFortressMap Map;
    int32 Step=Start,RedId=-1,BlueId=-1;
    float Age=0,PriorDenial=0;
    int32 BuildStep=0;
    float BuildTime=0;
    int32 KiteInput=0,KitAcknowledged=INDEX_NONE;
    double KiteTriggerTime=0.,KiteShotTime=0.;
    bool Loaded=false,First=false,Voted=false,Active=false,Finished=false;
    FKey Held;
    int32 PrimeStep=0;
    float PrimeClock=-1.f;
    bool PrimeKey=false;
    TWeakObjectPtr<ARelayGrenade> PrimeWorld;

    // Each route starts in a clear lane. Step outside the home supply
    // radius so a real debit remains observable even with packet delay.
    FVector PrimeSeat(int32 Side) const
    {
        return Map.Spawns[Side][0]+FVector(0.,610.,0.);
    }

    static bool PrimeParts(ARelayRunner* Pawn,int32& Props,int32& Hands,int32& Supports,UStaticMeshComponent*& Prop)
    {
        for(auto* Part:TInlineComponentArray<UPrimitiveComponent*>(Pawn)){
            if(!Part->IsRegistered() || !Part->IsVisible() || Part->bHiddenInGame) continue;
            if(Part->ComponentHasTag(TEXT("ArenaSupportGrip"))) ++Supports;
            const bool IsProp=Part->ComponentHasTag(TEXT("ArenaPrimeProp"));
            if(!IsProp && !Part->ComponentHasTag(TEXT("ArenaPrimeHand"))) continue;
            if(!Part->bOnlyOwnerSee || Part->bOwnerNoSee || Part->IsCollisionEnabled() ||
               !Part->IsAttachedTo(Pawn->Eyes) || Part->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson)
                return false;
            if(IsProp){
                ++Props;
                Prop=Cast<UStaticMeshComponent>(Part);
            }else ++Hands;
        }
        return true;
    }

    static bool ConcSignal(UStaticMeshComponent* Mesh,bool Owner,float Elapsed,bool Reduced)
    {
        if(!Mesh || !Mesh->IsRegistered() || Mesh->bHiddenInGame || !Mesh->IsVisible() ||
           Mesh->IsCollisionEnabled() || bool(Mesh->bOnlyOwnerSee)!=Owner || Mesh->bOwnerNoSee ||
           !Mesh->GetStaticMesh() || Mesh->GetStaticMesh()->GetFName()!=TEXT("SM_CrewConc158")) return false;
        const int32 Slot=Mesh->GetMaterialIndex(TEXT("Ion"));
        auto* Light=Slot!=INDEX_NONE?Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Slot)):nullptr;
        if(!Light) return false;
        const auto Value=Light->K2_GetVectorParameterValue(TEXT("Signal"));
        return Value.Equals(RelayBlast::PrimeSignal(ERelayGrenadeKind::Conc,Elapsed,Reduced),.045f);
    }

    int32 ToolStep=0;
    bool SawSignal=false;
    TWeakObjectPtr<ARelayRunner> Patient;
    TWeakObjectPtr<AArenaPlayer> PatientCard;
    TWeakObjectPtr<ARelayBuildable> Device;

    FRotator ToolAim(bool Blue) const
    {
        return FRotator(-16.,(Map.Spawns[!Blue][0]-Map.Spawns[Blue][0]).Rotation().Yaw,0.);
    }

    // Unpossessed, stationary trace targets only. Never register either as a
    // participant or put the patient in the server's active player roster.
    bool StageTools(AArenaState& S,ARelayRunner* Medic,ARelayRunner* Engineer,bool Swap)
    {
        auto* World=S.GetWorld();
        auto Position=[&](ARelayRunner* Hero,bool Blue){
            return Hero->Eyes->GetComponentLocation()+ToolAim(Blue).Vector()*125.;
        };
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        PatientCard=World->SpawnActor<AArenaPlayer>();
        if(!PatientCard.IsValid()) return false;
        PatientCard->SetReplicates(false);
        S.RemovePlayerState(PatientCard.Get());
        PatientCard->Team=Medic->Scorecard()->Team;
        PatientCard->SetPlayerId(19001+int32(Swap));
        Patient=World->SpawnActor<ARelayRunner>(Position(Medic,Swap),FRotator::ZeroRotator,Params);
        Device=World->SpawnActor<ARelayBuildable>(Position(Engineer,!Swap),FRotator::ZeroRotator,Params);
        if(!Patient.IsValid() || !Device.IsValid()) return false;
        Patient->SetReplicates(false);
        Patient->SetActorTickEnabled(false);
        Patient->GetCharacterMovement()->DisableMovement();
        Patient->SetPlayerState(PatientCard.Get());
        Patient->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Patient->Health=30;
        Device->SetReplicates(false);
        Device->SetActorTickEnabled(false);
        Device->Team=Engineer->Scorecard()->Team;
        Device->OwnerPlayerId=Engineer->Scorecard()->GetPlayerId();
        Device->Health=70;
        Engineer->Metal=200;
        for(auto* Hero:{Medic,Engineer}){
            Hero->RelayRole=Hero==Medic?Relay::Mender:Relay::Engineer;
            Hero->ResetKit();
            Hero->ServerSelectWeaponSlot(1);
            Hero->ForceNetUpdate();
        }
        return S.PlayerArray.Num()==2;
    }

    FVector Location(int32 Side) const
    {
        if(Step==Take) return Map.Flags[1-Side]+FVector(0,0,92);
        return Map.Spawns[Step==Away?1-Side:Side][0];
    }

    bool Conditions(const AArenaState& S,ARelayRunner* P,int32 Side) const
    {
        if(P->Health!=(Step==Wounded?72:P->MaxHP()) || P->Frozen ||
           FVector::Dist(P->GetActorLocation(),Location(Side))>12.) return false;
        const auto& Flag=S.Flags[1-Side];
        return (Step==Take || Step==Carrier)?Flag.Carrier==P->Scorecard()->GetPlayerId():Flag.Home();
    }

    void Tick(ARelayMode* Mode,AArenaState& S,float Dt)
    {
        if(Finished || !S.Ready) return;
        auto* PC=Mode?nullptr:S.GetWorld()->GetFirstPlayerController();
        auto* Me=PC?Cast<ARelayRunner>(PC->GetPawn()):nullptr;
        auto Input=[&](FKey Key,bool Press){
            PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
                Press?IE_Pressed:IE_Released,Press?1.f:0.f,false,FPlatformTime::Cycles64()));
        };
        if(Held.IsValid() && PC){Input(Held,false);Held=FKey();}
        ARelayRunner* Red=nullptr;
        ARelayRunner* Blue=nullptr;
        for(const auto& Base:S.PlayerArray){
            auto* Card=Cast<AArenaPlayer>(Base.Get());
            if(!Card || Card->IsABot() || Card->IsOnlyASpectator() || Card->Team<0 || Card->Team>1) continue;
            auto* P=Cast<ARelayRunner>(Card->GetPawn());
            if(!IsValid(P) || P->Scorecard()!=Card || (Mode && !Mode->Players.Contains(P))) continue;
            (Card->Team==0?Red:Blue)=P;
        }
        auto Fail=[&](const TCHAR* Why){
            UE_LOG(LogTemp,Error,TEXT("RELAY_ROLES failed reason=%s step=%d active=%d notice=%s red=%d blue=%d ack=%d,%d denied=%.2f prior=%.2f"),
                Why,Step,int32(Active),*S.Notice,Red?int32(Red->RelayRole):-1,Blue?int32(Blue->RelayRole):-1,
                Red?int32(Red->bProofAck):-1,Blue?int32(Blue->bProofAck):-1,Me?Me->DeniedUntil:0.f,PriorDenial);
            Finished=true;
        };
        if(!S.bFromLobby || !S.bHumansOnly || S.Playlist!="CTF" || S.FreeRun || S.BotSlots ||
           S.Winner>=0 || S.TeamScores!=FIntPoint::ZeroValue) return Fail(TEXT("unexpected room or score"));
        if(!Loaded){
            if(!FFortressMap::Load(S.Layout,Map)) return Fail(TEXT("fortress data"));
            Loaded=true;
        }
        if(Mode && !First && Red && !Blue && S.bLobbyOpen){
            First=true;
            UE_LOG(LogTemp,Display,TEXT("RELAY_ROLES first connected"));
        }
        if(!Red || !Blue || S.PlayerArray.Num()!=2 || (!Mode && Me!=Red && Me!=Blue)) return;
        if(S.bLobbyOpen){
            if(Me && Me->bFrontFocus && Me->FrontPage==4 && !Voted && !Me->Scorecard()->bLobbyReady){
                Me->FrontAction(0,1);
                Voted=true;
            }
            return;
        }
        if(S.Warmup>0 || S.Elapsed<.2f) return;
        if((Age+=Dt)>10.f) return Fail(TEXT("role, field or model acknowledgement timeout"));
        if(S.Flags.Num()!=2 || (Me && !Voted)) return Fail(TEXT("room start"));
        if(RedId<0){
            RedId=Red->Scorecard()->GetPlayerId();
            BlueId=Blue->Scorecard()->GetPlayerId();
        }
        if(RedId==BlueId || Red->Scorecard()->GetPlayerId()!=RedId || Blue->Scorecard()->GetPlayerId()!=BlueId)
            return Fail(TEXT("changed roster"));
        const TCHAR* Peer=Mode?TEXT("server"):Me==Red?TEXT("red"):TEXT("blue");
        if(Step==Done && FParse::Param(FCommandLine::Get(),TEXT("RelayPrimeNet")) && PrimeStep<8){
            using K=ERelayGrenadeKind;
            const int32 Phase=PrimeStep%4,Side=PrimeStep/4;
            auto* Thrower=Side?Blue:Red;
            auto* Observer=Side?Red:Blue;
            const bool Owner=Me==Thrower;
            const bool Reduced=Me && FParse::Param(FCommandLine::Get(),TEXT("RelayPrimeReduced"));
            const FString Cue=FString::Printf(TEXT("prime-%d"),PrimeStep);
            if(Mode && !Active){
                if(!PrimeStep) for(int32 Team=0;Team<2;++Team){
                    auto* Runner=Team?Blue:Red;
                    Runner->GetCharacterMovement()->StopMovementImmediately();
                    Runner->SetActorLocation(PrimeSeat(Team),false,nullptr,ETeleportType::TeleportPhysics);
                    Runner->ForceNetUpdate();
                }
                Red->bProofAck=Blue->bProofAck=false;
                S.Notice=Cue;
                S.ForceNetUpdate();
                Active=true;
                return;
            }
            if(S.Notice!=Cue) return;
            const float Now=float(S.GetServerWorldTimeSeconds());
            if(Thrower->RelayRole!=Relay::Courier || Observer->RelayRole!=Relay::Courier ||
               Thrower->Health<=0 || Observer->Health<=0 || Observer->PrimeStartedAt>=0.f)
                return Fail(TEXT("prime roles or unexpected hold"));
            if(Me){
                if(!GUsingNullRHI || Reduced!=(Me==Blue)) return Fail(TEXT("prime renderer or peer settings"));
                Me->bStableView=false;
                Me->bReduced=Reduced;
                Me->EffectsPreset=Reduced?0:1;
                if(Owner){
                    PC->SetControlRotation(FRotator(-9.,90.,0.));
                    if(Phase==1 && !PrimeKey){ Input(EKeys::G,true); PrimeKey=true; }
                    if(Phase==2 && PrimeKey){ Input(EKeys::G,false); PrimeKey=false; }
                }else{
                    // CTF has no frag camera. Target the actual remote pawn
                    // from the second client without granting spectator rights.
                    auto* View=Phase==1?Thrower:Me;
                    if(PC->GetViewTarget()!=View){ PC->SetViewTarget(View); return; }
                }
            }
            int32 Props=0,Hands=0,Supports=0;
            UStaticMeshComponent* Prop=nullptr;
            if(!PrimeParts(Thrower,Props,Hands,Supports,Prop) ||
               (!Owner && (Props || Hands))) return Fail(TEXT("private prime on wrong peer"));
            int32 ExtraProps=0,ExtraHands=0,ExtraSupports=0;
            UStaticMeshComponent* ExtraProp=nullptr;
            if(!PrimeParts(Observer,ExtraProps,ExtraHands,ExtraSupports,ExtraProp) || ExtraProps || ExtraHands)
                return Fail(TEXT("duplicate remote prime"));
            ARelayGrenade* Live=nullptr;
            for(TActorIterator<ARelayGrenade> It(S.GetWorld());It;++It){
                if(Live || It->Kind!=K::Conc || It->bSubmunition || (Mode && It->Thrower.Get()!=Thrower))
                    return Fail(TEXT("unexpected net projectile"));
                Live=*It;
            }
            if(!Phase){
                if(FVector::Dist(Thrower->GetActorLocation(),PrimeSeat(Side))>20. ||
                   FVector::Dist(Observer->GetActorLocation(),PrimeSeat(1-Side))>20.) return;
                if(Live || Hands || Props || Thrower->PrimeStartedAt>=0.f ||
                   Thrower->GrenadeStock!=4 || (Me && (Me->bLocalPriming || PC->GetViewTarget()!=Me)))
                    return Fail(TEXT("prime readiness"));
            }else if(Phase==1){
                if(Live || Thrower->GrenadeStock!=4) return Fail(TEXT("early release"));
                if(Thrower->PrimeStartedAt<0.f) return;
                if(PrimeClock<0.f) PrimeClock=Thrower->PrimeStartedAt;
                const float HeldFor=Now-PrimeClock;
                if(PrimeClock!=Thrower->PrimeStartedAt || HeldFor>3.5f) return Fail(TEXT("prime clock"));
                if(HeldFor<.6f || (Mode && HeldFor<1.8f)) return;
                if(Me && (Me->bLocalPriming!=Owner || PC->GetViewTarget()!=Thrower)) return;
                if(Owner && (Props!=1 || Hands!=1 || Supports || !ConcSignal(Prop,true,HeldFor,Reduced))) return;
            }else if(Phase==2){
                if(Thrower->PrimeStartedAt>=0.f || Props || Hands || !Live || Thrower->GrenadeStock!=3 ||
                   (Me && (Me->bLocalPriming || PC->GetViewTarget()!=Me)) || (Owner && Supports!=1)) return;
                if(FMath::Abs(Live->SignalEnd-PrimeClock-4.f)>.035f) return Fail(TEXT("net fuse discontinuity"));
                if(Me && !ConcSignal(Live->FindComponentByClass<UStaticMeshComponent>(),false,Now-PrimeClock,Reduced)) return;
                PrimeWorld=Live;
            }else{
                if(Live || PrimeWorld.IsValid() || Now<PrimeClock+4.f) return;
                if(Props || Hands || Thrower->PrimeStartedAt>=0.f || Thrower->GrenadeStock!=3 ||
                   (Me && (Me->bLocalPriming || PC->GetViewTarget()!=Me)))
                    return Fail(TEXT("net prime cleanup"));
                PrimeClock=-1.f;
                PrimeWorld.Reset();
            }
            if(Mode && (!Red->bProofAck || !Blue->bProofAck)) return;
            UE_LOG(LogTemp,Display,TEXT("RELAY_PRIME step=%d peer=%s owner=%d reduced=%d stock=%d hand=%d props=%d world=%d"),
                PrimeStep,Peer,int32(Owner),int32(Reduced),int32(Thrower->GrenadeStock),Hands,Props,int32(Live!=nullptr));
            if(Me) Me->ServerProofAck();
            ++PrimeStep;
            Active=false;
            Age=0;
            return;
        }
        if(Step==Done && FParse::Param(FCommandLine::Get(),TEXT("RelayToolNet")) && ToolStep<6){
            // Swap tools after an untagged call and a bound primary press each.
            // The peers have opposite roles, so crossing responses cannot pass.
            const int32 Phase=ToolStep%3;
            const bool Swap=ToolStep>=3;
            auto* Medic=Swap?Blue:Red;
            auto* Engineer=Swap?Red:Blue;
            const FString Cue=FString::Printf(TEXT("tools-%d"),ToolStep);
            if(Mode && !Active){
                if(!Phase && !StageTools(S,Medic,Engineer,Swap)) return Fail(TEXT("tool targets"));
                Red->bProofAck=Blue->bProofAck=false;
                S.Notice=Cue;
                S.ForceNetUpdate();
                Active=true;
                return;
            }
            if(S.Notice!=Cue) return;
            if(Mode){
                if(!Red->bProofAck || !Blue->bProofAck) return;
                if(!Patient.IsValid() || !Device.IsValid() || Patient->Health!=30+30*Phase ||
                   Device->Health!=70+35*Phase || Device->UpgradeProgress || Device->Ammo!=100 ||
                   Medic->RelayRole!=Relay::Mender || Engineer->RelayRole!=Relay::Engineer ||
                   !Medic->HasContactTool() || !Engineer->HasContactTool())
                    return Fail(TEXT("tool health or loadout"));
                // Spawn supply can refill metal independently of a paid repair.
                UE_LOG(LogTemp,Display,TEXT("RELAY_TOOLS step=%d peer=server patient=%d repair=%d"),ToolStep,Patient->Health,Device->Health);
                if(Phase==2){
                    Patient->Destroy();
                    PatientCard->Destroy();
                    Device->Destroy();
                }
            }else{
                using E=Relay::EToolOutcome;
                PC->SetControlRotation(ToolAim(Me==Blue));
                auto* Other=Me==Red?Blue:Red;
                const bool Heal=Me==Medic;
                const int32 Epoch=int32(Swap);
                const int32 Before=2*Epoch+int32(Phase==2);
                const auto Idle=Heal?FLinearColor::Red:FLinearColor(.82f,.34f,.042f);
                E Outcome;
                if(Other->ProofToolReplies || Other->ToolPulse(Outcome)>0.f || Outcome!=E::None)
                    return Fail(TEXT("owner tool result on observer"));
                FLinearColor Signal;
                if(Medic->RelayRole!=Relay::Mender || Engineer->RelayRole!=Relay::Engineer ||
                   !Medic->HasContactTool() || !Engineer->HasContactTool() ||
                   !Models(Me,Me->RelayRole,true,true,&Signal) || !Models(Other,Other->RelayRole,false,true)){
                    if(Phase) return Fail(TEXT("tool models changed"));
                    return;
                }
                const float Pulse=Me->ToolPulse(Outcome);
                const bool IdlePanel=Signal.Equals(Idle,.001f);
                if(Phase!=2 && (Pulse>0.f || Outcome!=E::None || (!IdlePanel && Phase)))
                    return Fail(TEXT("unpredicted tool signal"));
                if(!Active){
                    if(Me->ProofToolReplies!=Before || Me->ProofToolSequence()!=Epoch)
                        return Fail(TEXT("unexpected tool traffic"));
                    if(!IdlePanel || Me->NextPulse>0 || Age<.65f) return;
                    SawSignal=false;
                    if(Phase==1) Me->ServerPulse(false); // default zero still performs the work
                    if(Phase==2){
                        Held=Me->Bindings.Key(EKeys::LeftMouseButton);
                        Input(Held,true);
                    }
                    Active=true;
                    return;
                }
                if(Phase){
                    if(Me->ProofToolReplies==Before){
                        if(Pulse>0.f || !IdlePanel) return Fail(TEXT("tool lit before receipt"));
                        return;
                    }
                    const int32 Id=Phase==2?Epoch+1:0;
                    const auto Expected=Heal?E::Heal:E::Repair;
                    if(Me->ProofToolReplies!=Before+1 || Me->ProofToolEcho!=Id ||
                       Me->ProofToolResult!=uint8(Expected) || Me->ProofToolSequence()!=Epoch+int32(Phase==2))
                        return Fail(TEXT("wrong tool echo or delivery count"));
                    if(Phase==2){
                        const double Since=S.GetWorld()->GetTimeSeconds()-Me->LocalContactAt;
                        if(Pulse>0.f){
                            if(Outcome!=Expected || Since<0. || Since>=.28)
                                return Fail(TEXT("tool result outside local swing"));
                            const float Mix=(Signal.G-.34f)/2.06f;
                            if(Heal?(Signal.R==0.f && Signal.G==1.f && Signal.B>=0.f && Signal.B<=1.f):
                                (Mix>0.f && Mix<=1.001f && Signal.Equals(FMath::Lerp(Idle,FLinearColor(.09f,2.4f,.85f),Mix),.001f)))
                                SawSignal=true;
                            return;
                        }
                        if(Since<.28) return;
                        if(!SawSignal) return Fail(TEXT("missing confirmed tool display"));
                        if(Since<.36) return;
                    }
                }
                if(!IdlePanel || Pulse>0.f || Outcome!=E::None) return Fail(TEXT("tool signal did not settle"));
                UE_LOG(LogTemp,Display,TEXT("RELAY_TOOLS step=%d peer=%s tool=%s replies=%d id=%d lit=%d idle=1 private=1"),
                    ToolStep,Peer,Heal?TEXT("heal"):TEXT("repair"),Me->ProofToolReplies,
                    Phase?Me->ProofToolEcho:0,int32(SawSignal));
                Me->ServerProofAck();
            }
            ++ToolStep;
            Active=false;
            Age=0;
            return;
        }
        if(Step==Done && FParse::Param(FCommandLine::Get(),TEXT("WorkshopNet")) && BuildStep<6){
            BuildTime+=Dt;
            if(BuildStep==0){
                if(Mode){
                    Red->bProofAck=Blue->bProofAck=false;
                    S.Notice=TEXT("workshop");
                    S.ForceNetUpdate();
                }
                if(S.Notice!="workshop") return;
                if(Me==Red){Held=EKeys::Nine; Input(Held,true);}
                BuildStep=1;
                BuildTime=0;
                return;
            }
            if(Red->RelayRole!=Relay::Engineer) return;
            ARelayBuildable* Gun=nullptr;
            for(TActorIterator<ARelayBuildable> It(S.GetWorld());It;++It)
                if(It->OwnerPlayerId==RedId && It->Kind==ERelayBuildKind::Sentry) Gun=*It;
            if(Me==Red){
                PC->SetControlRotation(FRotator(-39,0,0));
                if(BuildStep==1 && BuildTime>.5f){
                    Input(EKeys::Z,true);
                    BuildStep=2;
                    BuildTime=0;
                }else if(BuildStep==2 && BuildTime>.25f){
                    if(Red->PendingBuild!=0 || Gun) return Fail(TEXT("premature placement"));
                    Input(EKeys::Z,false);
                    BuildStep=3;
                }else if(BuildStep==3 && Gun && Gun->Online(S)){
                    Held=EKeys::Q; Input(Held,true);
                    BuildStep=4;
                }else if(BuildStep==4 && Red->RelayWeaponSlot==1 && Gun){
                    PC->SetControlRotation((Gun->GetActorLocation()-Red->Eyes->GetComponentLocation()).Rotation());
                    Held=EKeys::LeftMouseButton; Input(Held,true);
                    BuildStep=5;
                }
            }
            if(!Gun || !Gun->Online(S) || Gun->Team!=0 || Gun->Health!=150 || Gun->UpgradeProgress!=25) return;
            if(Mode && (!Red->bProofAck || !Blue->bProofAck)) return;
            if(Me) Me->ServerProofAck();
            BuildStep=6;
            UE_LOG(LogTemp,Display,TEXT("WORKSHOP peer=%s replicated gun=150 upgrade=25"),Peer);
            return;
        }
        if(Step==Done){
            if(Mode){S.Notice=TEXT("role-done"); S.ForceNetUpdate();}
            if(S.Notice!="role-done") return;
            UE_LOG(LogTemp,Display,TEXT("RELAY_ROLES passed peer=%s map=%s red=%d blue=%d"),Peer,*S.Layout,RedId,BlueId);
            Finished=true;
            return;
        }
        const auto& Expected=Steps[Step];
        const FString Notice=FString(TEXT("role-"))+Expected.Label;
        if(Mode && !Active){
            for(auto* P:{Red,Blue}){
                // Physical setup only. Both real flags must be collected by
                // the objective tick. Both remain stolen when the players
                // return to full health at home for the carrier-only refusal.
                if(Step==Away || Step==Wounded || Step==Take || Step==Carrier){
                    P->Health=Step==Wounded?72:P->MaxHP();
                    P->GetCharacterMovement()->StopMovementImmediately();
                    P->SetActorLocation(Location(P==Red?0:1),false,nullptr,ETeleportType::TeleportPhysics);
                    P->ForceNetUpdate();
                }
                if(Step==Rearm) Mode->ReleaseFlags(P->Scorecard()->GetPlayerId(),true);
                P->bProofAck=false;
            }
            S.Notice=Notice;
            S.ForceNetUpdate();
            Active=true;
            return;
        }
        if(S.Notice!=Notice) return;
        const bool Reject=Step==Invalid || Step==Away || Step==Wounded || Step==Carrier;
        if(Mode && (!Red->bProofAck || !Blue->bProofAck)) return;
        if(!Conditions(S,Red,0) || !Conditions(S,Blue,1)){
            if(Mode) return Fail(TEXT("flag, spawn or health mismatch"));
            return;
        }
        if(Me && !Active){
            if(!PC->PlayerInput || PC->AcknowledgedPawn!=Me || !Me->IsLocallyControlled() || Me->bFrontFocus || Me->bMenu) return;
            PriorDenial=Me->DeniedUntil;
            // Only the out-of-range RPC bypasses normal role key handling.
            if(Step==Invalid) Me->SelectRole(255);
            else if(Step!=Start && Step!=Take){
                const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,
                    EKeys::Seven,EKeys::Eight,EKeys::Nine};
                static_assert(UE_ARRAY_COUNT(Keys)==Relay::Count);
                const int32 Choice=Step==Away?1:Step==Wounded?2:Step==Carrier?3:Me==Red?Expected.Red:Expected.Blue;
                Held=Keys[Choice];
                Input(Held,true);
            }
            Active=true;
            return;
        }
        if(Me && Reject && Me->DeniedUntil<=PriorDenial) return;
        if(Me && Reject){
            const uint8 Why=Step==Invalid?Relay::InvalidRole:Step==Away?Relay::ReturnToSpawn:
                Step==Wounded?Relay::NeedFullHealth:Relay::CarryingFlag;
            if(Me->DeniedReason!=Why || Me->DeniedRole!=Me->RelayRole) return Fail(TEXT("incorrect refusal reason"));
        }
        if(Me && !Reject && Me->DeniedUntil>PriorDenial) return Fail(TEXT("valid role denied"));
        if(Red->RelayRole!=Expected.Red || Blue->RelayRole!=Expected.Blue){
            if(Mode || Reject) return Fail(TEXT("wrong accepted role"));
            return;
        }
        // Validate the initial inventory before any local trigger can consume
        // ammunition. Observer identity and HP are public, inventory is private.
        if(Me && Step<=Switch8 && KitAcknowledged!=Step){
            const uint8 Role=Me==Red?Expected.Red:Expected.Blue;
            const auto* Other=Me==Red?Blue:Red;
            const auto& Kit=Kits[Role];
            if(Me->Health!=Kit.HP || Me->RelayArmor!=Kit.Armor || Me->Magazine!=Kit.Primary ||
               Me->Backup!=Kit.Backup || Me->RelayWeaponSlot!=0 || Other->Health!=Kits[Other->RelayRole].HP) return;
            KitAcknowledged=Step;
            UE_LOG(LogTemp,Display,TEXT("RELAY_ROLES kit peer=%s role=%d hp=%d armor=%d magazine=%d backup=%d observer=%d"),
                Peer,int32(Me->RelayRole),Me->Health,Me->RelayArmor,Me->Magazine,Me->Backup,int32(Other->RelayRole));
        }
        // Each peer has one turn on Kite. Exercise the bound gameplay input
        // through the ordinary controller and wait for release before ack.
        if(Step==Switch2 || Step==Switch4){
            auto* Shooter=Step==Switch2?Blue:Red;
            if(Mode){
                if(Shooter->LastAccepted<0 || Shooter->ServerKiteCharge.Active() || Shooter->bKitePending)
                    return Fail(TEXT("Kite server shot or release"));
                UE_LOG(LogTemp,Display,TEXT("RELAY_ROLES Kite server accepted side=%d released=1"),int32(Shooter==Blue));
            }else if(Me==Shooter){
                const FKey Trigger=Me->Bindings.Key(EKeys::LeftMouseButton);
                const double Now=S.GetWorld()->GetTimeSeconds();
                if(KiteInput==0){
                    // Fire into the floor to leave the other spawn untouched.
                    PC->SetControlRotation(FRotator(-65.,0.,0.));
                    Input(Trigger,true);
                    KiteInput=1;
                    return;
                }
                if(KiteInput==1){
                    if(!Me->LocalKiteCharge.Active() || Now-Me->LocalKiteCharge.Started<.08) return;
                    Input(Trigger,false);
                    KiteInput=2;
                    return;
                }
                if(KiteInput==2){
                    if(Me->LocalKiteCharge.Active()) return;
                    if(Me->NextPulse>0) return Fail(TEXT("Kite tap fired"));
                    Input(Trigger,true);
                    KiteTriggerTime=Now;
                    KiteInput=3;
                    return;
                }
                if(KiteInput==3){
                    if(Me->NextPulse<=0) return;
                    const double Hold=Now-KiteTriggerTime;
                    if(!Me->LocalKiteCharge.Active() || Hold<.479 || Hold>1.) return Fail(TEXT("Kite windup timing"));
                    KiteShotTime=Now;
                    UE_LOG(LogTemp,Display,TEXT("RELAY_ROLES Kite peer=%s tap=cancelled hold=%.3f"),Peer,Hold);
                    KiteInput=4;
                }
                if(KiteInput==4){
                    // Hold through the deliberate packet variation. Releasing
                    // before the authority finishes charging cancels the shot.
                    if(FParse::Param(FCommandLine::Get(),TEXT("RelayRolesJitter")) && Now-KiteShotTime<.08) return;
                    Input(Trigger,false);
                    KiteInput=5;
                    return;
                }
                if(Me->LocalKiteCharge.Active()) return;
            }
        }
        if(Me){
            if(!Models(Red,Expected.Red,Me==Red) || !Models(Blue,Expected.Blue,Me==Blue)) return;
            Me->ServerProofAck();
        }
        UE_LOG(LogTemp,Display,TEXT("RELAY_ROLES step=%s peer=%s red=%s blue=%s denied=%d"),
            Expected.Label,Peer,Items[Expected.Red].Action,Items[Expected.Blue].Action,int32(Reject));
        ++Step;
        Active=false;
        Age=0;
    }
};

void Check(ARelayMode* Mode,AArenaState& State,float Dt)
{
    if(State.GetNetMode()!=(Mode?NM_DedicatedServer:NM_Client)) return;
    static FRun Run;
    Run.Tick(Mode,State,Dt);
}
}
#endif
