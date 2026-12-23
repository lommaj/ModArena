#include "ArenaMode.h"
#if WITH_EDITOR
#include "ArenaTeamBots.h"
#include "GoreLab.h"
#include "ProceduralMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"

namespace ArenaTrauma { uint8 Region(const AArenaRunner* Target,const FHitResult& Hit); }

// Standalone only. The fixture positions ordinary possessed pawns outside the AI
// roster. Use fixed injury amounts for the wound thresholds. Production
// weapon damage is exercised separately by ModArena.Gear.BaseCombat.
namespace ArenaWoundsProof
{
static AArenaRunner* AddRunner(AArenaMode& Mode,int32 Slot,int32 Team)
{
    auto* Bot=Mode.GetWorld()->SpawnActor<AArenaTeamController>();
    if(!Bot || !Bot->Prepare(10000+Slot,Team,Slot==1?TEXT("Rival"):TEXT("Ally"))) return nullptr;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* P=Mode.GetWorld()->SpawnActor<AArenaRunner>(Mode.RunnerClass,Mode.Spawn,FRotator::ZeroRotator,Params);
    if(!P) return nullptr;
    Bot->Possess(P);
    if(Bot->GetPawn()!=P || !P->Scorecard()) return nullptr;
    P->Slot=Slot;
    Mode.Players.Add(P);
    Mode.Record(TEXT("participant.join"),P,Team);
    Mode.ResetRunner(P);
    return P;
}

static void Place(AArenaRunner* P,double X,double Y)
{
    P->GetCharacterMovement()->StopMovementImmediately();
    P->GetCharacterMovement()->DisableMovement();
    P->GetController()->SetControlRotation(FRotator::ZeroRotator);
    P->SetActorLocationAndRotation(FVector(X,Y,500),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
}

static bool Aim(AArenaMode& Mode,AArenaRunner* From,AArenaRunner* To,double Lateral,bool Heavy)
{
    const FVector Start=From->Eyes->GetComponentLocation();
    const FVector Target=To->GetActorLocation()+To->GetActorRightVector()*Lateral+FVector(0,0,16);
    FHitResult Contact;
    auto Sight=[&](FVector Point){
        From->GetController()->SetControlRotation((Point-Start).Rotation());
        Mode.TraceArenaPulse(Start,Start+From->GetControlRotation().Vector()*8000,From,Contact);
        const bool Friendly=From->Scorecard() && To->Scorecard() && From->Scorecard()->Team==To->Scorecard()->Team;
        // The teammate fires from an oblique angle. Any real contact must
        // be denied regardless of the side it intersects.
        return Contact.GetActor()==To && (Friendly || Heavy || Mode.Match->FreezeGame() ||
            ArenaTrauma::Region(To,Contact)==(Lateral==0.?5:0));
    };
    // A guarding arm may now intersect the original center line. Find a
    // visible point on the posed torso without substituting a synthetic hit.
    if(!Sight(Target)){
        const auto* Mesh=To->GetMesh();
        if(!Mesh) return false;
        if(Lateral!=0.){
            if(!Sight(Mesh->GetBoneLocation(TEXT("upperarm_l"))) &&
               !Sight(Mesh->GetBoneLocation(TEXT("lowerarm_l")))) return false;
        }else if(!Sight(Mesh->GetBoneLocation(TEXT("spine_02"))) &&
                 !Sight(Mesh->GetBoneLocation(TEXT("spine_03"))) &&
                 !Sight(Mesh->GetBoneLocation(TEXT("spine_01")))) return false;
    }
    if(Mode.Match->FreezeGame()) Mode.Pulse(From,Heavy);
    else{
        // The 36-point limb fixture is a high-energy strike. Torso hits
        // retain ordinary energy, including both cumulative-cut contacts.
        const bool HighEnergyLimb=Lateral!=0. && !Heavy;
        Mode.ResolveCore(From,Heavy || HighEnergyLimb,Start,From->GetControlRotation().Vector(),
            Contact,Heavy?105:36,true,255,false,true,false,
            Heavy?EArenaFatalSource::Rail:EArenaFatalSource::Ordinary);
    }
    return true;
}

static bool MatchesMesh(AArenaRunner* P,uint8 Expected)
{
    if(P->VisibleWounds!=Expected || !P->GetMesh()->GetSkeletalMeshAsset()) return false;
    const FName Branches[]={"lowerarm_l","lowerarm_r","calf_l","calf_r"};
    for(int I=0;I<4;++I){
        const bool Hidden=(Expected&(1<<I))!=0;
        if(P->GetMesh()->GetBoneIndex(Branches[I])==INDEX_NONE ||
           P->GetMesh()->IsBoneHiddenByName(Branches[I])!=Hidden) return false;
        if(Hidden && (!P->WoundRig.IsValid() || !P->WoundRig->Removed.Contains(Branches[I]))) return false;
    }
    return true;
}

#include "ArenaWoundFilm.inl"

enum class EStep { Start, Position, Ready, Contact, Inspect, Respawn, Expire, Done };

void Check(AArenaMode& Mode,float Dt)
{
    if(FParse::Param(FCommandLine::Get(),TEXT("WoundFilm"))){ Film(Mode); return; }
    static EStep Step=EStep::Start;
    static int Pass=0,Hits=0,Deaths=0,Frags=0;
    static float Age=0;
    static uint16 Life=0;
    static TWeakObjectPtr<AArenaRunner> Rival,Ally;
    static TWeakObjectPtr<AImpactRig> OldFall,OldLive,FirstFall;
    auto& S=*Mode.Match;
    if(Step==EStep::Done || S.Warmup>0) return;
    // Include both incoming and outgoing contacts, then compare all four
    // effects presets on ordinary and alternate eliminations.
    constexpr int Presets[]={1,1,3,0,2,1,2,0,3};
    const int Preset=Presets[Pass];
    const bool Ice=S.Playlist=="FREEZE",Center=Pass==1,Heavy=Pass>=5;
    auto* PC=Mode.GetWorld()->GetFirstPlayerController();
    auto* Hero=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    auto* Victim=Pass?Rival.Get():Hero;
    auto* Source=Pass?Hero:Rival.Get();
    auto Next=[](EStep To){ Age=0; Step=To; };
    auto Fail=[&](const TCHAR* Reason){
        auto* Rig=Victim?Victim->FallRig.Get():nullptr;
        UE_LOG(LogTemp,Error,TEXT("WOUNDS failed mode=%s pass=%d step=%d hit=%d t=%.2f hp=%d serial=%d missing=%d visible=%d region=%d detached=%d flying=%d soft=%d reason=%s"),
            *S.Playlist,Pass,int(Step),Hits,S.Elapsed,Victim?Victim->Health:-1,Victim?int(Victim->Wounds.Serial):-1,
            Victim?int(Victim->Wounds.Missing):-1,Victim?int(Victim->VisibleWounds):-1,Victim?int(Victim->Wounds.Region):-1,
            Rig?Rig->Removed.Num():-1,Rig?Rig->Flying.Num():-1,Rig?Rig->SoftPieces.Num():-1,Reason);
        Next(EStep::Done);
        FPlatformMisc::RequestExit(false);
    };
    auto Finish=[&](){
        UE_LOG(LogTemp,Display,TEXT("WOUNDS passed mode=%s"),*S.Playlist);
        Next(EStep::Done);
        FPlatformMisc::RequestExit(false);
    };
    Age+=Dt;
    if(Step==EStep::Expire){
        if(Age<AArenaState::RemainsSeconds+.25f) return;
        for(const auto& Item:S.Remains) if(Item.IsValid()) return Fail(TEXT("expired death pile"));
        for(const auto& Item:S.LooseCuts) if(Item.IsValid()) return Fail(TEXT("expired live limb"));
        return Finish();
    }
    if(Mode.GetNetMode()!=NM_Standalone || !S.bFromLobby || S.bLobbyOpen || S.FreeRun || (!Ice && S.Playlist!="CTF") ||
       S.Layout!="Foundry" || S.Winner>=0 || S.TeamScores!=FIntPoint::ZeroValue || Age>4 || S.Elapsed>40 ||
       !FParse::Param(FCommandLine::Get(),TEXT("NoTeamBots"))) return Fail(TEXT("scenario, score or timeout"));
    if(!Hero || !Hero->Scorecard() || !Hero->IsLocallyControlled()) return Fail(TEXT("local player"));
    if(Step==EStep::Start){
        if(Mode.Players.Num()!=1 || !FMath::IsWithinInclusive(Hero->Scorecard()->Team,0,1)) return Fail(TEXT("initial roster"));
        Rival=AddRunner(Mode,1,1-Hero->Scorecard()->Team);
        Ally=AddRunner(Mode,2,Hero->Scorecard()->Team);
        Next(EStep::Position);
        return;
    }
    if(!Source || !Victim || !Ally.IsValid() || !Victim->Scorecard() || !Source->Scorecard() ||
       !Ally->Scorecard() || Mode.Players.Num()!=3) return Fail(TEXT("missing participant"));
    auto& W=Victim->Wounds;
    auto* Card=Victim->Scorecard();
    auto* Scorer=Source->Scorecard();
    auto Clean=[&](){
        return Victim->Health==100 && !W.Serial && !W.Missing && !Victim->WoundRig.IsValid() && !Victim->FallRig &&
            !Victim->bHiddenForFall && !Victim->LiveCollision.IsSet() && MatchesMesh(Victim,0);
    };
    switch(Step){
    case EStep::Position:
        Hero->EffectsPreset=Preset;
        Hero->bReduced=Preset==0;
        OldLive.Reset();
        Hits=0;
        Deaths=Card->Deaths;
        Frags=Scorer->Frags;
        Life=W.Life;
        Place(Victim,-925,0);
        Place(Source,-425,0);
        Place(Ally.Get(),-560,310);
        Next(EStep::Ready);
        break;
    case EStep::Ready:
        if(Victim->ProtectedNow() || Source->ProtectedNow() || Ally->ProtectedNow() || Age<.1f) return;
        if(!Clean()) return Fail(TEXT("dirty start"));
        if(!Pass){
            if(!Aim(Mode,Ally.Get(),Victim,-18,false) || !Clean() || Ally->Scorecard()->Frags || Card->Deaths)
                return Fail(TEXT("friendly contact"));
            UE_LOG(LogTemp,Display,TEXT("WOUNDS friendly denied hp=100 serial=0 score=0"));
        }
        Next(EStep::Contact);
        break;
    case EStep::Contact:
        if(!Aim(Mode,Source,Victim,Center || Hits?0.:-18.,Heavy)) return Fail(TEXT("trace missed"));
        ++Hits;
        Next(EStep::Inspect);
        break;
    case EStep::Inspect:{
        if(Age<.17f) return;
        const bool Dead=Heavy || Hits==3;
        // Freeze suppresses visible wounds. Only its two nonlethal hits
        // advance the physical reaction, with no new event on freezing.
        const int ExpectedSerial=Ice && Dead?Hits-1:Hits;
        if(Victim->Health!=(Dead?0:100-36*Hits) || W.Life!=Life || W.Serial!=ExpectedSerial ||
            Scorer->Frags!=Frags+int(Dead && !Ice) || Card->Deaths!=Deaths+int(Dead && !Ice))
            return Fail(TEXT("health, serial or attribution"));
        if(Ice && (!MatchesMesh(Victim,0) || Victim->WoundRig.IsValid())) return Fail(TEXT("effects suppression"));
        if(!Dead){
            const bool Cut=!Ice && (!Center || Hits==2);
            if(!Ice && W.Region!=((Center || Hits==2)?5:0)) return Fail(TEXT("contact location"));
            if((!Cut && W.Missing) || (Cut && (Center?FMath::CountBits64(uint64(W.Missing))!=1:W.Missing!=1)))
                return Fail(TEXT("direct or cumulative cut"));
            if(!Ice && (!MatchesMesh(Victim,W.Missing) || !Victim->WoundRig.IsValid() ||
                (Cut && Victim->WoundRig->Flying.IsEmpty()))) return Fail(TEXT("live presentation"));
            if(Victim->FallRig || Victim->bHiddenForFall || Victim->LiveCollision.IsSet() ||
               Victim->GetCapsuleComponent()->GetCollisionEnabled()==ECollisionEnabled::NoCollision)
                return Fail(TEXT("living capsule or fall"));
            OldLive=Victim->WoundRig;
            UE_LOG(LogTemp,Display,TEXT("WOUNDS live pass=%d hit=%d hp=%d missing=%d visible=%d"),
                Pass,Hits,Victim->Health,int(W.Missing),int(Victim->VisibleWounds));
            Next(EStep::Contact);
            break;
        }
        if(Ice){
            if(!Victim->Frozen || Victim->Frost.IsEmpty() || Victim->FallRig || Victim->bHiddenForFall || W.Missing)
                return Fail(TEXT("freeze replacement"));
            UE_LOG(LogTemp,Display,TEXT("WOUNDS frozen serial=%d visible=0 fall=0"),int(W.Serial));
            return Finish();
        }
        auto* Rig=Victim->FallRig.Get();
        if(!Rig || !Victim->bHiddenForFall || Victim->GetCapsuleComponent()->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)
            return Fail(TEXT("missing fall or solid capsule"));
        const int Detached=Rig->Removed.Num(),Flying=Rig->Flying.Num(),Soft=Rig->SoftPieces.Num();
        if(W.bShatter!=Heavy || Rig->bIntactFall==Heavy ||
            (Heavy?(Detached!=5 || Flying!=33 || Soft!=24):
            (Detached!=1 || Flying!=2 || Soft!=0 || !Rig->Body->IsSimulatingPhysics())))
            return Fail(TEXT("fall budget"));
        UE_LOG(LogTemp,Display,TEXT("WOUNDS fall pass=%d preset=%d hits=%d detached=%d flying=%d soft=%d"),
            Pass,Preset,Hits,Detached,Flying,Soft);
        OldFall=Rig;
        if(!Pass) FirstFall=Rig;
        Next(EStep::Respawn);
        break;}
    case EStep::Respawn:
        if(Victim->Health<=0 || Age<1.15f) return;
        if(!Clean() || W.Life!=Life+1 ||
           Victim->GetCapsuleComponent()->GetCollisionEnabled()==ECollisionEnabled::NoCollision)
            return Fail(TEXT("respawn cleanup"));
        if(!OldFall.IsValid() || !S.Remains.Contains(OldFall) || OldFall->Flying.IsEmpty() ||
           OldFall->Body->GetCollisionResponseToChannel(ECC_Visibility)!=ECR_Ignore ||
           (!Heavy && (!OldLive.IsValid() || !S.LooseCuts.Contains(OldLive) || OldLive->Flying.IsEmpty())))
            return Fail(TEXT("debris lost or blocking shots"));
        if(S.Remains.Num()!=FMath::Min(Pass+1,AArenaState::RemainsLimit) ||
           FirstFall.IsValid()!=(Pass<AArenaState::RemainsLimit)) return Fail(TEXT("oldest pile eviction"));
        if(Pass==AArenaState::RemainsLimit-1){
            if(FirstFall->IsActorTickEnabled() || FirstFall->Flying.IsEmpty() ||
               !FirstFall->bIntactFall || !FirstFall->SoftMeshes.IsEmpty() ||
               FirstFall->Body->IsSimulatingPhysics() || !FirstFall->Body->IsVisible())
                return Fail(TEXT("settled pieces"));
            for(const auto& Part:FirstFall->Flying)
                if(Part.Rigid.IsValid() && Part.Rigid->IsSimulatingPhysics()) return Fail(TEXT("physics still active"));
        }
        UE_LOG(LogTemp,Display,TEXT("WOUNDS restored pass=%d hp=100"),Pass);
        if(Pass+1==UE_ARRAY_COUNT(Presets)){ Next(EStep::Expire); break; }
        ++Pass;
        Next(EStep::Position);
        break;
    default: break;
    }
}
}
#endif
