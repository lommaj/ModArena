// Dedicated editor loopback. Input enters through PlayerController on one
// client. The server only stages initial positions and judges the live state.
#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaGear.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

namespace ArenaHookNet
{
enum EStep : int32 { Join=1, Start, Pull, Release, Restart, Reel, Vault, Pickup, Select, Previous, Done };
static const FVector Home(-580,-142,92), Watch(870,-255,92), Face(1665,375,110), Pad(0,-525,92);
static const FVector Socket=Face-FVector(4,0,0);

static bool Clear(const AArenaRunner& P)
{
    return !P.bGrappling && !P.GrappleBeam && !P.GrappleAnchorNode && P.GrappleShoes.IsEmpty();
}
static bool Latched(const AArenaRunner& P)
{
    return P.bGrappling && FVector(P.GrappleAnchor).Equals(Socket,4.) &&
        FVector(P.GrappleNormal).Equals(-FVector::ForwardVector,.001);
}
static bool Art(AArenaRunner& P)
{
    const auto* Hub=P.GrappleAnchorNode.Get();
    const auto* Cable=Cast<UInstancedStaticMeshComponent>(P.GrappleBeam.Get());
    auto Drawn=[](const UStaticMeshComponent* Part,const TCHAR* Asset){
        return IsValid(Part) && Part->IsVisible() && !Part->IsCollisionEnabled() &&
            Part->GetStaticMesh() && Part->GetStaticMesh()->GetName()==Asset && Part->WasRecentlyRendered(.2f);
    };
    const FVector At=P.GrappleAnchor;
    if(!Latched(P) || !Drawn(Hub,TEXT("SM_Grapple158")) || !Drawn(Cable,TEXT("SM_Grapple158_Cable")) ||
       !Hub->GetComponentLocation().Equals(At,.2) || !Hub->GetForwardVector().Equals(-FVector::ForwardVector,.001) ||
       Cable->GetInstanceCount()<1 || P.GrappleShoes.Num()!=3) return false;
    FTransform Last;
    if(!Cable->GetInstanceTransform(Cable->GetInstanceCount()-1,Last,true) ||
       !Last.TransformPosition(FVector(50,0,0)).Equals(At+Hub->GetForwardVector()*4.10,.15)) return false;
    for(const auto& Shoe:P.GrappleShoes){
        if(!Drawn(Shoe.Get(),TEXT("SM_Grapple158_Shoe")) ||
           FVector::DotProduct(Hub->GetForwardVector(),Shoe->GetForwardVector())<.999) return false;
    }
    return true;
}

void Host(AArenaMode& Mode)
{
    auto* State=Mode.Match.Get();
    if(Mode.ProofPhase==Done){
        if(Mode.Players.IsEmpty()){
            UE_LOG(LogTemp,Display,TEXT("HOOKNET server complete"));
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(!State || !State->Ready || State->bLobbyOpen || State->Warmup>0 || State->Layout!="PumpHouse" ||
       Mode.Players.Num()!=2 || Mode.GetNetMode()!=NM_DedicatedServer) return;
    auto* Hero=Mode.Players[0].Get();
    auto* Peer=Mode.Players[1].Get();
    if(!Hero->Scorecard() || !Peer->Scorecard() || !Hero->GetController() || !Peer->GetController()) return;
    auto* Kit=Hero->FindComponentByClass<UArenaGear>();
    if(!Kit || Hero->Health<1 || Peer->Health<1 || Peer->bGrappling || Hero->GrappleBeam) return;
    auto Stage=[](AArenaRunner& P,FVector Origin){
        const FRotator Look=(Face-Origin-FVector(0,0,66)).Rotation();
        P.GetCharacterMovement()->StopMovementImmediately();
        P.SetActorLocation(Origin,false,nullptr,ETeleportType::TeleportPhysics);
        P.GetController()->SetControlRotation(Look);
        P.GetController()->ClientSetLocation(Origin,Look);
        P.ForceNetUpdate();
    };
    // One dedicated process per fixture. Record the authority high point
    // before the delayed acknowledgement or the next staged teleport.
    static double VaultPeak=0.;
    if(Mode.ProofPhase!=Vault) VaultPeak=0.;
    else if(!Hero->bGrappling) VaultPeak=FMath::Max(VaultPeak,Hero->GetActorLocation().Z);
    if(!Mode.ProofPhase){
        if(State->Rules.Switches!=FArenaRules::OffhandGrapple || Hero->LastAccepted>=0) return;
    }else{
        if(!Hero->bProofAck || !Peer->bProofAck) return;
        switch(Mode.ProofPhase){
        case Join: Stage(*Hero,Home); Stage(*Peer,Watch); break;
        case Start: case Restart:
            if(!Clear(*Hero) || FVector::Dist2D(Home,Hero->GetActorLocation())>15. || Kit->ConfirmedSlot()!=0) return;
            break;
        case Pull: case Reel:
            if(!Latched(*Hero) || Hero->GetActorLocation().X<Home.X+300. || Kit->ConfirmedSlot()!=0 ||
               Hero->LastAccepted<0) return;
            break;
        case Release:
            if(!Clear(*Hero)) return;
            Stage(*Hero,Home);
            break;
        case Vault:
            if(!Clear(*Hero) || VaultPeak<130.) return;
            UE_LOG(LogTemp,Display,TEXT("HOOKNET authority vault peak=%.1f"),VaultPeak);
            // Disable the replicated switch only after the active pulls.
            // Use the real weapon pad for a non-trivial previous-weapon check.
            State->Rules.Switches=0;
            Stage(*Hero,Pad);
            break;
        case Pickup: if(Kit->Charges(1)==0 || Kit->ConfirmedSlot()) return; break;
        case Select: if(Kit->ConfirmedSlot()!=1 || !Clear(*Hero)) return; break;
        case Previous: if(Kit->ConfirmedSlot()!=0 || !Clear(*Hero)) return; break;
        default: return;
        }
        UE_LOG(LogTemp,Display,TEXT("HOOKNET verified step=%d x=%.1f z=%.1f armed=%d slot=%d"),
            Mode.ProofPhase,Hero->GetActorLocation().X,Hero->GetActorLocation().Z,int(Hero->bGrappling),int(Kit->ConfirmedSlot()));
    }
    Hero->bProofAck=Peer->bProofAck=false;
    ++Mode.ProofPhase;
    State->Notice=FString::Printf(TEXT("hook/%d/%d"),Mode.ProofPhase,Hero->Scorecard()->GetPlayerId());
    State->ForceNetUpdate();
}

void Client(AArenaRunner& Me,AArenaState& State,APlayerController& PC)
{
    if(!State.Ready || !Me.Scorecard() || !State.Notice.StartsWith(TEXT("hook/"))) return;
    TArray<FString> Fields;
    State.Notice.ParseIntoArray(Fields,TEXT("/"));
    if(Fields.Num()!=3) return;
    const int32 Step=FCString::Atoi(*Fields[1]);
    const int32 Id=FCString::Atoi(*Fields[2]);
    const bool Owner=Me.Scorecard()->GetPlayerId()==Id;
    if(Step==Done){
        if(Me.ProofPresses==Previous && Me.bProofAck){
            UE_LOG(LogTemp,Display,TEXT("HOOKNET client complete owner=%d requests=%d"),int(Owner),int(Me.GrappleRequest));
            PC.ConsoleCommand(TEXT("quit"));
        }
        return;
    }
    if(State.PlayerArray.Num()!=2 || PC.GetViewTarget()!=&Me || !Me.Eyes ||
       State.Rules.Switches!=(Step<Pickup?16:0) || GUsingNullRHI) return;
    AArenaRunner* Hero=nullptr;
    for(const auto& Card:State.PlayerArray)
        if(Card && Card->GetPlayerId()==Id) Hero=Cast<AArenaRunner>(Card->GetPawn());
    if(!Hero || (Hero==&Me)!=Owner || (!Owner && !Clear(Me))) return;
    const auto* Kit=Hero->FindComponentByClass<UArenaGear>();
    if(!Kit) return;
    auto Button=[&](FKey K,bool Down){
        PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if(Step!=Me.ProofPresses){
        Me.ProofPresses=Step;
        Me.bProofAck=false;
        Me.ProofJumps=0;
        Me.JumpTestTime=Me.GetWorld()->GetTimeSeconds();
        Me.bReduced=!Owner;
        Me.bStableView=false;
        Me.EffectsPreset=Owner?1:0;
    }
    const double Age=Me.GetWorld()->GetTimeSeconds()-Me.JumpTestTime;
    if(Step<=Reel) PC.SetControlRotation((Face-Me.Eyes->GetComponentLocation()).Rotation());
    if(Me.bProofAck) return;
    const int32 Tick=++Me.ProofJumps;
    if(Owner){
        if(Step==Pull || Step==Reel){
            if(Tick==1) Button(EKeys::Q,true);
            if(Step==Pull && Tick==4) Button(EKeys::LeftMouseButton,true);
            if(Step==Pull && Tick==5) Button(EKeys::LeftMouseButton,false);
        }else if(Step==Release && Tick==1) Button(EKeys::Q,false);
        else if(Step==Vault){
            if(Tick==1) Button(EKeys::SpaceBar,true);
            if(Tick==3){ Button(EKeys::SpaceBar,false); Button(EKeys::Q,false); }
        }else if((Step==Select || Step==Previous) && Tick<=2)
            Button(Step==Select?EKeys::Two:EKeys::Q,Tick==1);
    }
    if(Tick<6 || Age<.15 || Me.bReduced==Owner) return;
    const FVector Where=Hero->GetActorLocation();
    if(Step==Pull || Step==Reel){
        if(!Art(*Hero) || Where.X<Home.X+300. || Kit->ConfirmedSlot()!=0 ||
           (Owner && (!Hero->bLocalGrappleWanted || Hero->GrappleRequest!=(Step==Pull?1:2)))) return;
    }else{
        if(!Clear(*Hero) || (Owner && Hero->bLocalGrappleWanted)) return;
        if((Step==Start || Step==Restart) && (FVector::Dist2D(Home,Where)>15. ||
           (!Owner && FVector::Dist2D(Watch,Me.GetActorLocation())>15.))) return;
        if(Step==Vault && Owner && Where.Z<134.) return;
        if(Step>=Pickup && (Kit->ConfirmedSlot()!=(Step==Select?1:0) ||
           (Owner && (Hero->GrappleRequest!=2 || Kit->Charges(1)==0 || Kit->DisplaySlot()!=Kit->ConfirmedSlot())))) return;
    }
    UE_LOG(LogTemp,Display,TEXT("HOOKNET peer step=%d owner=%d reduced=%d pads=%d x=%.1f z=%.1f slot=%d"),
        Step,int(Owner),int(Me.bReduced),Hero->GrappleShoes.Num(),Where.X,Where.Z,int(Kit->ConfirmedSlot()));
    Me.bProofAck=true;
    Me.ServerProofAck();
}
}
#endif
