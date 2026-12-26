#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaCatalog.h"
#include "ArenaCadence.h"
#include "ArenaMechanismProof.h"
#include "Conversion/CircuitPlay.h"
#include "Audio.h"
#include "AudioDevice.h"
#include "Misc/FileHelper.h"
#include "ArenaGear.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

// Standalone, one map per process. Only reposition the character, never the items.
// All grants, selections and uses go through the live game. TestLoadout.ps1 also
// compares each acceptance with the server's ordered gear.use event stream.
namespace ArenaLoadoutProof
{
constexpr int32 Count=ArenaCatalog::Size;
const TCHAR* const Meshes[Count]={
    TEXT("SM_Pulse158"),TEXT("SM_Tide"),TEXT("SM_Nova"),TEXT("SM_Flux158"),TEXT("SM_Comet158"),
    TEXT("SM_Vortex158"),TEXT("SM_Arc158"),TEXT("SM_Prism158"),TEXT("SM_Eclipse158")
};

const TCHAR* Model(const AArenaState* State,int32 Slot)
{
    static const TCHAR* const CircuitMeshes[Count]={TEXT("SM_Duet158"),TEXT("SM_Loop"),TEXT("SM_Vault158"),TEXT("SM_Chorus158"),TEXT("SM_Needle"),TEXT("SM_Nexus"),TEXT("SM_Bloom"),TEXT("SM_Wisp158"),TEXT("SM_Crown")};
    return ArenaCatalog::IsCircuit(State)?CircuitMeshes[Slot]:Meshes[Slot];
}

bool HasModel(AArenaRunner* P,const UArenaGear* Gear,int32 Slot)
{
    if(Gear->DisplaySlot()!=Slot || Gear->ConfirmedSlot()!=Slot) return false;
    TInlineComponentArray<UStaticMeshComponent*> Parts(P);
    int32 Receivers=0,Actions=0;
    for(auto* Part:Parts){
        if(!Part->IsVisible() || !Part->IsAttachedTo(P->Eyes)) continue;
        if(!Part->GetStaticMesh() || Part->bHiddenInGame || !Part->bOnlyOwnerSee ||
           !ArenaMechanismProof::Complete(Part->GetAttachParent()) || !Part->GetAttachParent()->IsVisible()) return false;
        if(Part->ComponentHasTag(TEXT("ArenaMechanism"))){
            ++Actions;
            continue;
        }
        if(!Part->ComponentHasTag(TEXT("ArenaCollector")) || Part->GetMaterialIndex(TEXT("Ion"))==INDEX_NONE ||
           Part->GetStaticMesh()->GetName()!=Model(P->GetWorld()->GetGameState<AArenaState>(),Slot)) return false;
        ++Receivers;
    }
    const FString Body=Model(P->GetWorld()->GetGameState<AArenaState>(),Slot);
    return Receivers==1 && Actions==ArenaActionCount(TEXT("/Game/Pickups/Armory/")+Body);
}

bool FloorModel(AArenaState& S,int32 Slot,bool Available)
{
    TInlineComponentArray<UStaticMeshComponent*> Parts(&S);
    int32 CountFound=0;
    const FVector Point=ArenaGear::Point(S.Layout,Slot-1,ArenaCatalog::IsCircuit(&S));
    const auto Form=ArenaCatalog::View(&S,Slot,0).Form;
    using F=ArenaCatalog::EForm;
    for(auto* Part:Parts){
        if(!Part->ComponentHasTag(TEXT("ArenaCollector")) || !Part->GetStaticMesh() ||
           Part->GetStaticMesh()->GetName()!=Model(&S,Slot)) continue;
        auto* Parent=Part->GetAttachParent();
        // Grant location follows the bobbing root. Handheld pivots on the
        // recentered Circuit meshes are deliberately behind that point.
        FVector Anchor=FVector::ZeroVector;
        if(Form==F::Vault || Form==F::Chorus || Form==F::Wisp){
            Anchor=Part->GetStaticMesh()->GetBoundingBox().GetCenter();
            if(Form==F::Vault) Anchor.Z=0.; // Vault retains its authored height.
        }
        const FVector Center=Part->GetComponentTransform().TransformPosition(Anchor);
        const double Hover=Parent?FVector::Dist(Parent->GetComponentLocation(),Point):-1.;
        const double Offset=Parent?FVector::Dist(Center,Parent->GetComponentLocation()):-1.;
        if(!Part->IsRegistered() || !Parent || !Parent->IsRegistered() || Part->bOwnerNoSee || Part->bOnlyOwnerSee ||
           Part->IsVisible()!=Available || Parent->IsVisible()!=Available ||
           Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision ||
           Part->GetGenerateOverlapEvents() || Part->GetMaterialIndex(TEXT("Ion"))==INDEX_NONE ||
           !FMath::IsFinite(Hover) || !FMath::IsFinite(Offset) || Hover>6.1 || Offset>.1){
            UE_LOG(LogTemp,Error,TEXT("LOADOUT pickup map=%s key=%d mesh=%s want=%d visible=%d root=%d hover=%.3f offset=%.3f ion=%d"),
                *S.Layout,Slot+1,Model(&S,Slot),int32(Available),int32(Part->IsVisible()),int32(Parent && Parent->IsVisible()),
                Hover,Offset,Part->GetMaterialIndex(TEXT("Ion")));
            return false;
        }
        ++CountFound;
    }
    if(CountFound!=1)
        UE_LOG(LogTemp,Error,TEXT("LOADOUT pickup map=%s key=%d mesh=%s count=%d"),*S.Layout,Slot+1,Model(&S,Slot),CountFound);
    return CountFound==1;
}

bool CheckPoints(AArenaState& S,AArenaRunner* P,FVector* Positions)
{
    const auto* Capsule=P->GetCapsuleComponent();
    const float Half=Capsule->GetScaledCapsuleHalfHeight();
    const auto Shape=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Half);
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(LoadoutPickup),false,P);
    bool Clear=true;
    for(int32 I=1;I<Count;++I){
        if(!FloorModel(S,I,true)) return false;
        const FVector Center=ArenaGear::Point(S.Layout,I-1,ArenaCatalog::IsCircuit(&S));
        FHitResult Floor;
        const bool Walkable=S.GetWorld()->LineTraceSingleByChannel(Floor,Center+FVector(0,0,16),
            Center-FVector(0,0,160),ECC_Pawn,Query) && P->GetCharacterMovement()->IsWalkable(Floor);
        Positions[I]=Floor.ImpactPoint+FVector(0,0,Half+2.f);
        const bool Blocked=S.GetWorld()->OverlapBlockingTestByChannel(Positions[I],FQuat::Identity,ECC_Pawn,Shape,Query);
        if(!Walkable || Blocked || FVector::Dist(Positions[I],Center)>106.){
            UE_LOG(LogTemp,Error,TEXT("LOADOUT blocked map=%s key=%d center=%s floor=%s walkable=%d overlap=%d"),
                *S.Layout,I+1,*Center.ToString(),*Positions[I].ToString(),Walkable,Blocked);
            Clear=false;
        }
    }
    return Clear;
}

enum class EStep { Start, Locked, Collect, LastKey, Select, Ready, Use, Retry, Cooldown, LastCharge, Dry, Done, Portrait, AdvanceFilm, SoundFilm, FinishFilm, Scoped };

void Check(AArenaState& S,float Dt)
{
    static EStep Step=EStep::Start;
    if(Step==EStep::Done) return;
    static const bool SoundFilm=FParse::Param(FCommandLine::Get(),TEXT("ActionFilm"));
    static const bool Film=FParse::Param(FCommandLine::Get(),TEXT("LoadoutFilm"));
    static FVector Positions[Count]; // index zero is the original spawn
    static int32 Slot=0,Uses=0,Before=0;
    static float Age=0,Wait=0,Accepted=-1;
    static FKey Held;
    static bool Secondary=false;
    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,
        EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
    auto* PC=S.GetWorld()->GetFirstPlayerController();
    auto* P=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* Gear=P?P->FindComponentByClass<UArenaGear>():nullptr;
    auto Fail=[&](const TCHAR* Reason){
        UE_LOG(LogTemp,Error,TEXT("LOADOUT failed map=%s key=%d step=%d t=%.2f local=%d server=%d charges=%d reason=%s"),
            *S.Layout,Slot+1,int32(Step),Age,Gear?Gear->DisplaySlot():-1,Gear?Gear->ConfirmedSlot():-1,
            Gear?Gear->Charges(Slot):0,Reason);
        Step=EStep::Done;
        FPlatformMisc::RequestExit(false);
    };
    if((Age+=Dt)>215 || (Wait+=Dt)>5) return Fail(TEXT("timeout"));
    if(!Gear || !P->Scorecard() || Age<.5f) return;
    if(!S.FreeRun || !S.bFromLobby || S.bLobbyOpen || S.Winner>=0 || S.GetNetMode()!=NM_Standalone ||
       P->Health<=0 || P->bPractice || P->bMenu || PC->GetViewTarget()!=P) return Fail(TEXT("expected local free practice"));
    auto Key=[PC](FKey K,bool Down){
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    const bool Circuit=ArenaCatalog::IsCircuit(&S);
    const bool Volley=Circuit && ((Slot==CircuitPlay::Vault && Secondary) || (Slot==CircuitPlay::Wisp && !Secondary));
    // A volley records the accepted shot time, not a normal pulse deadline.
    constexpr float VolleyGuard=.32f;
    const float ServerReady=P->LastAccepted+(Volley?VolleyGuard:0.f);
    // Hold the second Needle alternate long enough for the local lens to
    // settle. Its normal cooldown prevents any additional accepted shot.
    const bool CheckScope=Step==EStep::Use && Secondary && Slot==CircuitPlay::Needle && Uses==1;
    // Needle zoom alone never shoots. Release its primary key after one input frame.
    static bool NeedlePrimary=false;
    if(NeedlePrimary){Key(EKeys::LeftMouseButton,false); NeedlePrimary=false;}
    // Vault auto-releases at five cells. Wisp uses a tap for a single rocket.
    const bool Charging=Step==EStep::Use && Volley && Slot==CircuitPlay::Vault && P->LastAccepted<=Accepted;
    if(Held.IsValid() && !CheckScope && !Charging && Step!=EStep::Scoped){Key(Held,false); Held=FKey();}
    auto Next=[](EStep To){Step=To; Wait=0;};
    auto Tap=[&](FKey K,EStep To){Key(K,true); Held=K; Next(To);};
    auto PressTrigger=[&](bool Alt){
        NeedlePrimary=Circuit && Slot==CircuitPlay::Needle && Alt;
        if(NeedlePrimary) Key(EKeys::LeftMouseButton,true);
        Held=Alt?EKeys::RightMouseButton:EKeys::LeftMouseButton;
        Key(Held,true);
    };
    auto Visit=[&](int32 Index){
        P->GetCharacterMovement()->StopMovementImmediately();
        P->SetActorLocation(Positions[Index],false,nullptr,ETeleportType::TeleportPhysics);
    };
    static const bool Alternate=FParse::Param(FCommandLine::Get(),TEXT("CircuitAlt"));
    const auto& Entry=ArenaCatalog::View(&S,Slot,0);
    const bool Infinite=Entry.MaxCharge==0;
    const auto Rule=CircuitPlay::Rule(Slot,Alternate);
    const int32 Cost=Secondary?int32(Rule.Cost):1;
    auto Complete=[&](){
        UE_LOG(LogTemp,Display,TEXT("LOADOUT verified key=%d mesh=%s uses=%d remaining=%d"),
            Slot+1,Model(&S,Slot),Uses,Gear->Charges(Slot));
        if(Slot==Count-1){
            UE_LOG(LogTemp,Display,TEXT("LOADOUT passed map=%s time=%.2f"),*S.Layout,Age);
            Step=EStep::Done;
            FPlatformMisc::RequestExit(false);
        }else{
            Uses=0; ++Slot;
            Tap(Keys[Slot],EStep::Select);
        }
    };

    switch(Step){
    case EStep::Start:
        if(!HasModel(P,Gear,0) || Gear->Charges(0)!=-1) return Fail(TEXT("starter"));
        Positions[0]=P->GetActorLocation();
        if(!CheckPoints(S,P,Positions)) return Fail(TEXT("pickup geometry"));
        Tap(EKeys::Nine,EStep::Locked);
        break;
    case EStep::Locked:
        if(Wait<.1f) return;
        if(!HasModel(P,Gear,0)) return Fail(TEXT("unowned selection accepted"));
        Slot=1; Visit(Slot); Next(EStep::Collect);
        break;
    case EStep::Collect:
        if(Wait<.1f) return;
        if(!HasModel(P,Gear,0)) return Fail(TEXT("unexpected automatic equip"));
        if(Gear->Charges(Slot)!=(Infinite?-1:int32(Entry.MaxCharge))) return Fail(TEXT("missing grant"));
        if(!FloorModel(S,Slot,false)) return Fail(TEXT("pickup mesh still visible"));
        UE_LOG(LogTemp,Display,TEXT("LOADOUT collected key=%d charges=%d"),Slot+1,Gear->Charges(Slot));
        if(Slot<Count-1){
            ++Slot; Visit(Slot); Next(EStep::Collect);
        }else{
            Visit(0);
            // Equip Nine first so testing One cannot pass by leaving the starter selected.
            Tap(EKeys::Nine,EStep::LastKey);
        }
        break;
    case EStep::LastKey:
    case EStep::Select:
        if(Wait<.1f) return;
        if(!HasModel(P,Gear,Slot)) return Fail(TEXT("selection or visible camera mesh"));
        if(Step==EStep::LastKey){
            Slot=0; Tap(Keys[Slot],EStep::Select);
        }else Next(SoundFilm?EStep::SoundFilm:Film?EStep::Portrait:EStep::Ready);
        break;
    case EStep::SoundFilm:{
        // The regular film gives each slot 1.1 seconds including its switch. Capture the
        // actual submix in the editor, with no hardware or microphone input.
        static int32 Frame=0;
        // -CircuitAlt with -ActionFilm captures the complementary triggers.
        // Leave time to shoot a live Nexus orb after the launch cooldown.
        const bool Complement=Circuit && Alternate;
        const int32 Hold=Complement?45:33,Frames=Hold*Count;
        auto Device=S.GetWorld()->GetAudioDevice();
        if(!Device.IsValid() || !Device->IsNonRealtime() ||
           Device->GetRenderMode()!=Audio::EDeviceRenderMode::Deterministic ||
           !FMath::IsNearlyEqual(Dt,1.f/30.f,.00001f)) return Fail(TEXT("offline film clock"));
        if(!Frame){
            if(Wait<2.25f) return;
            P->Volume=1;
            Device->StartRecording(nullptr,float(Frames)/30.f);
        }
        if(Frame==Frames){
            float Channels=0,Rate=0;
            const auto& Data=Device->StopRecording(nullptr,Channels,Rate);
            if(Channels!=2 || Rate!=48000 || FMath::Abs(Data.Num()-2*Frames*1600)>4096)
                return Fail(TEXT("submix duration"));
            TArray<int16> PCM;
            PCM.Reserve(Data.Num());
            for(float V:Data){
                if(!FMath::IsFinite(V) || FMath::Abs(V)>1) return Fail(TEXT("submix overload"));
                PCM.Add(int16(FMath::RoundToInt(V*32767)));
            }
            for(int32 I=0;I<Count;++I){
                int32 Peak=0;
                for(int32 J=(I*Hold+7)*3200;J<(I*Hold+26)*3200;++J) Peak=FMath::Max(Peak,FMath::Abs(int32(PCM[J])));
                if(Peak<300) return Fail(TEXT("silent item"));
            }
            TArray<uint8> Wave;
            SerializeWaveFile(Wave,reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*2,2,48000);
            if(!FFileHelper::SaveArrayToFile(Wave,*(FPaths::ProjectSavedDir()/TEXT("Actions.wav"))))
                return Fail(TEXT("write mix"));
            Next(EStep::FinishFilm);
            break;
        }
        const int32 Beat=Frame%Hold;
        if(!Beat){
            Slot=Frame/Hold;
            if(Slot){Key(Keys[Slot],true);Held=Keys[Slot];}
            Accepted=P->LastAccepted;
            Wait=0;
        }
        if(Beat>=6 && !HasModel(P,Gear,Slot)) return Fail(TEXT("film equipped item"));
        const bool Combo=Complement && Slot==CircuitPlay::Nexus;
        const double T=(Combo?Slot*Hold:Frame)/double(Frames);
        PC->SetControlRotation(FRotator(-3.+3.*FMath::Sin(UE_TWO_PI*T),-18.*FMath::Cos(UE_TWO_PI*T),0));
        if(Circuit){
            const bool DefaultAlt=Slot==CircuitPlay::Vault || Slot==CircuitPlay::Nexus ||
                Slot==CircuitPlay::Bloom || Slot==CircuitPlay::Wisp;
            const bool Burst=Complement && (Slot==CircuitPlay::Duet || Slot==CircuitPlay::Chorus);
            if(Beat==9 || (Burst && (Beat==14 || Beat==19)) || (Combo && Beat==27)){
                const bool Alt=Combo?Beat==9:DefaultAlt!=Complement;
                PressTrigger(Alt);
            }
            if(Combo && Beat==25) Accepted=P->LastAccepted;
            if(Combo && Beat==35 && P->LastAccepted<=Accepted) return Fail(TEXT("unconfirmed combo beam"));
        }else if(Beat==9 || (Slot==0 && Beat==17) || (Slot==2 && (Beat==13 || Beat==17)) ||
                 (Slot==6 && (Beat==12 || Beat==15 || Beat==18))){
            Key(EKeys::LeftMouseButton,true);
            Held=EKeys::LeftMouseButton;
        }
        if(Beat==22 && P->LastAccepted<=Accepted) return Fail(TEXT("film action unconfirmed"));
        if(FScreenshotRequest::IsScreenshotRequested()) return Fail(TEXT("missed film frame"));
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
            FPaths::ProjectSavedDir()/FString::Printf(TEXT("Action%04d.png"),Frame+1)),false,false);
        ++Frame;
        break;}
    case EStep::FinishFilm:
        if(Wait<.25f || FScreenshotRequest::IsScreenshotRequested()) return;
        Step=EStep::Done;
        FPlatformMisc::RequestExit(false);
        break;
    case EStep::Portrait:
        // Let the final pickup notice expire so the HUD names the equipped
        // item. Subsequent selections need only the first-person reveal.
        if(Wait<(Slot==0?2.25f:.45f) || FScreenshotRequest::IsScreenshotRequested()) return;
        if(P->bCleanView || !PC->GetHUD() || !HasModel(P,Gear,Slot)) return Fail(TEXT("film presentation"));
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
            FPaths::ProjectDir()/TEXT("Saved/LoadoutFilm")/FString::Printf(TEXT("Frame%02d.png"),Slot+1)),false,false);
        Next(EStep::AdvanceFilm);
        break;
    case EStep::AdvanceFilm:
        if(Wait<.25f || FScreenshotRequest::IsScreenshotRequested()) return;
        if(Slot==Count-1){
            Step=EStep::Done;
            FPlatformMisc::RequestExit(false);
        }else{
            ++Slot;
            Tap(Keys[Slot],EStep::Select);
        }
        break;
    case EStep::Ready:
        // Collecting the west pickup can also grant Overdrive. Let it expire
        // naturally before comparing the ordinary recovery times.
        if(!Slot && !Uses && P->HasteTime>0.f){
            if(Age>35.f) return Fail(TEXT("Overdrive did not expire"));
            Wait=0;
            return;
        }
        if(P->NextPulse>0 || P->LastAccepted>S.GetWorld()->GetTimeSeconds()) return;
        if(!HasModel(P,Gear,Slot)) return Fail(TEXT("selection changed"));
        Before=Gear->Charges(Slot);
        Accepted=P->LastAccepted;
        Secondary=Circuit && Alternate && (Infinite || Before>=Rule.Cost);
        if(Circuit && Alternate && Slot==CircuitPlay::Nexus){
            // Send a real primary input down the same clear lane after the first
            // orb's recovery. The last single charge also has to use primary.
            if(!Uses){
                const FVector Eye=P->Eyes->GetComponentLocation();
                FCollisionQueryParams Q(SCENE_QUERY_STAT(CircuitLane),false,P);
                bool Clear=false;
                for(int Yaw=0;Yaw<360 && !Clear;Yaw+=15){
                    const FRotator View(0,Yaw,0);
                    Clear=!S.GetWorld()->LineTraceTestByChannel(Eye,Eye+View.Vector()*800.,ECC_Visibility,Q);
                    if(Clear) PC->SetControlRotation(View);
                }
                if(!Clear) return Fail(TEXT("no clear Nexus lane"));
            }
            if(Uses==1) Secondary=false;
        }
        // Wisp's first rocket after a weapon change must also clear the
        // server volley guard measured from the previous pulse deadline.
        if(Circuit && Slot==CircuitPlay::Wisp && !Secondary && Before>0 &&
           S.GetWorld()->GetTimeSeconds()-Accepted<VolleyGuard) return;
        // Even one remaining Vault charge supports a short alternate hold.
        if(Circuit && Slot!=CircuitPlay::Vault && Before==1 && CircuitPlay::Rule(Slot,true).Cost>1){
            Tap(EKeys::RightMouseButton,EStep::LastCharge);
            break;
        }
        // An empty Wisp cannot load a rocket. Use its direct grenade trigger
        // to exercise the same empty-weapon fallback as the other slots.
        PressTrigger(Secondary || (Circuit && Slot==CircuitPlay::Wisp && Before==0));
        Next(Before==0?EStep::Dry:EStep::Use);
        break;
    case EStep::LastCharge:
        if(Wait<3*Dt) return;
        if(P->LastAccepted!=Accepted || P->NextPulse>0 || Gear->Charges(Slot)!=1 || !HasModel(P,Gear,Slot))
            return Fail(TEXT("insufficient alternate locked primary"));
        UE_LOG(LogTemp,Display,TEXT("CIRCUIT final primary slot=%d"),Slot);
        Tap(EKeys::LeftMouseButton,EStep::Use);
        break;
    case EStep::Use:{
        if(P->LastAccepted<=Accepted) return;
        // The shot was processed on the previous frame. After an early
        // retry a rapid weapon can already have reached its server deadline.
        const float Period=(Secondary?Rule.DelayMS:Entry.DelayMS)*.001f;
        const float Now=S.GetWorld()->GetTimeSeconds();
        const float Deadline=Volley?Now-Dt:ArenaCadence::Deadline(Now-Dt,Accepted,Period);
        if(Volley){
            const auto Cue=Gear->LoadCue();
            const int32 Cells=Slot==CircuitPlay::Vault?CircuitPlay::FTriggerState::MaxBioCharge:1;
            if(!Cue.Released || Cue.Grenades || Cue.Count!=Cells) return Fail(TEXT("incorrect volley release"));
            if(P->LastAccepted-Accepted<VolleyGuard || !FMath::IsNearlyEqual(P->NextPulse,Period,.0001f))
                return Fail(TEXT("volley recovery"));
        }
        if(P->NextPulse<=0 || !FMath::IsNearlyEqual(P->LastAccepted,Deadline,.0001f) ||
           !FMath::IsNearlyEqual(P->LocalPulsePeriod,Period,.0001f)){
            UE_LOG(LogTemp,Error,TEXT("LOADOUT timing key=%d alt=%d period=%.4f next=%.4f server=%.4f expected=%d haste=%.2f"),
                Slot+1,int32(Secondary),P->LocalPulsePeriod,P->NextPulse,P->LastAccepted-S.GetWorld()->GetTimeSeconds(),
                int32(Secondary?Rule.DelayMS:Entry.DelayMS),P->HasteTime);
            return Fail(TEXT("cooldown duration"));
        }
        if(Gear->Charges(Slot)!=(Infinite?-1:Before-Cost)) return Fail(TEXT("incorrect charge use"));
        ++Uses;
        Accepted=P->LastAccepted;
        if(Uses==1){
            // The second action must still be on cooldown when the next
            // input frame consumes it. At 30 Hz some short delays cannot fit
            // an extra blank frame between release and the second press.
            if(P->NextPulse<=Dt || ServerReady<=Now+Dt){
                // At 30 Hz, Arc and the Chorus beam permit another shot by
                // the next input frame. Challenge the server immediately.
                if(Volley || ServerReady<=Now) return Fail(TEXT("no retry frame"));
                P->ServerPulse(false);
                Next(EStep::Cooldown);
            }else if(P->NextPulse<=2*Dt || ServerReady<=Now+2*Dt){
                Tap(EKeys::LeftMouseButton,EStep::Cooldown);
            }else Next(EStep::Retry);
        }
        else if(CheckScope) Next(EStep::Scoped);
        else if(Infinite) Complete();
        else Next(EStep::Ready);
        break;}
    case EStep::Scoped:
        if(Wait<.18f) return;
        if(!FMath::IsNearlyEqual(P->Eyes->FieldOfView,35.f) || P->LastAccepted!=Accepted ||
           Gear->Charges(Slot)!=Before-Cost) return Fail(TEXT("Needle alternate zoom or charge"));
        Key(Held,false); Held=FKey();
        Next(EStep::Ready);
        break;
    case EStep::Retry:
        // Leave a released frame, then try again during both local and server cooldowns.
        if(P->NextPulse<=Dt || ServerReady<=S.GetWorld()->GetTimeSeconds()+Dt) return Fail(TEXT("early ready"));
        Tap(Volley && Secondary?EKeys::RightMouseButton:EKeys::LeftMouseButton,EStep::Cooldown);
        break;
    case EStep::Cooldown:
        if(Wait<3*Dt) return;
        if(P->LastAccepted!=Accepted || Gear->Charges(Slot)!=(Infinite?-1:Before-Cost))
            return Fail(TEXT("cooldown bypass"));
        UE_LOG(LogTemp,Display,TEXT("LOADOUT retry key=%d dt=%.9f denied=1"),Slot+1,Dt);
        Next(EStep::Ready);
        break;
    case EStep::Dry:
        if(Wait<(Circuit && Slot==CircuitPlay::Crown?2.f:.1f)) return;
        if(Gear->Charges(Slot)!=0 || P->LastAccepted!=Accepted || !HasModel(P,Gear,0)) return Fail(TEXT("empty fallback"));
        Complete();
        break;
    case EStep::Done: break;
    }
}
}
#endif
