#include "SaltRun.h"
#include "SaltShop.h"
#include "../ArenaCatalog.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

ASaltRunState::ASaltRunState()
{
#if WITH_EDITOR
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=FParse::Param(FCommandLine::Get(),TEXT("SaltTransferProof")) ||
        FParse::Param(FCommandLine::Get(),TEXT("SaltFollowProof")) ||
        FParse::Param(FCommandLine::Get(),TEXT("SaltRejoinProof")) ||
        FParse::Param(FCommandLine::Get(),TEXT("SaltSeriesNet"));
#endif
}

#if WITH_EDITOR
namespace SaltFollowProof {void Check(ASaltRunMode* Mode,ASaltRunState& State,float Dt);}
namespace SaltSeriesNet {void Check(ASaltRunMode* Mode,ASaltRunState& State,float Dt);}
namespace SaltRejoinProof {void Check(ASaltRunMode* Mode,ASaltRunState& State,float Dt);}
namespace SaltTransferProof {void Check(ASaltRunMode* Mode,ASaltRunState& State,float Dt);}
void ASaltRunState::Tick(float Dt)
{
    Super::Tick(Dt);
    if(FParse::Param(FCommandLine::Get(),TEXT("SaltFollowProof")))
        SaltFollowProof::Check(GetWorld()->GetAuthGameMode<ASaltRunMode>(),*this,Dt);
    if(FParse::Param(FCommandLine::Get(),TEXT("SaltSeriesNet")))
        SaltSeriesNet::Check(GetWorld()->GetAuthGameMode<ASaltRunMode>(),*this,Dt);
    if(FParse::Param(FCommandLine::Get(),TEXT("SaltRejoinProof")))
        SaltRejoinProof::Check(GetWorld()->GetAuthGameMode<ASaltRunMode>(),*this,Dt);
    if(FParse::Param(FCommandLine::Get(),TEXT("SaltTransferProof")))
        SaltTransferProof::Check(GetWorld()->GetAuthGameMode<ASaltRunMode>(),*this,Dt);
}
#endif

void ASaltRunState::OnRep_Drops()
{
    if(GetNetMode()==NM_DedicatedServer) return;
    for(auto It=FloorModels.CreateIterator();It;++It){
        if(Drops.ContainsByPredicate([&](const FSaltDrop& D){return D.Id==It.Key();})) continue;
        if(IsValid(It.Value())) It.Value()->DestroyComponent();
        It.RemoveCurrent();
    }
    const auto Kits=ArenaCatalog::Rows(TEXT("salt"));
    for(const auto& D:Drops){
        if(FloorModels.Contains(D.Id) || !Kits.IsValidIndex(D.Kit) || D.Kit<1) continue;
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,Kits[D.Kit].Collector);
        if(!Mesh) continue;
        SetActorHiddenInGame(false);
        auto* Model=NewObject<UStaticMeshComponent>(this);
        Model->ComponentTags.Add(TEXT("SaltDrop"));
        Model->SetMobility(EComponentMobility::Movable);
        Model->SetStaticMesh(Mesh);
        Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Model->SetGenerateOverlapEvents(false);
        Model->SetWorldLocation(D.Location);
        Model->SetWorldScale3D(FVector(1.75));
        Model->RegisterComponent();
        FloorModels.Add(D.Id,Model);
    }
}

void ASaltRunState::ClearDrops()
{
    if(Drops.IsEmpty()) return;
    Drops.Reset();
    OnRep_Drops();
    ForceNetUpdate();
}

namespace
{
static FCollisionQueryParams SaltTrace(const ASaltRunState& State,const ASaltRunner& P)
{
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SaltTransfer),false,&P);
    for(const auto& Card:State.PlayerArray) if(Card && Card->GetPawn()) Query.AddIgnoredActor(Card->GetPawn());
    return Query;
}

static double SaltDistanceSquared(const ASaltRunner& P,const FSaltDrop& D)
{
    const double Below=P.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()-SaltShop::Hover;
    return FVector::DistSquared(P.GetActorLocation()-FVector(0,0,Below),D.Location);
}

static bool SaltVisible(const ASaltRunState& State,const ASaltRunner& P,const FSaltDrop& D)
{
    return !P.GetWorld()->LineTraceTestByChannel(P.GetActorLocation(),D.Location,ECC_Visibility,SaltTrace(State,P));
}
}

const FSaltDrop* ASaltRunState::Nearest(const ASaltRunner& Player) const
{
    const FSaltDrop* Best=nullptr;
    double Limit=FMath::Square(double(SaltShop::PickupRadius));
    for(const auto& D:Drops){
        const double Dist=SaltDistanceSquared(Player,D);
        if(Dist>Limit || (Best && Dist==Limit && D.Id>Best->Id) || !SaltVisible(*this,Player,D)) continue;
        Best=&D;
        Limit=Dist;
    }
    return Best;
}

// A swap reuses the floor position, never the identity. A second request
// for the original item must fail even if it arrives in the same tick.
bool ASaltRunState::Publish(ASaltRunner& P,const FSaltDrop* Taken)
{
    auto* Mode=GetWorld()->GetAuthGameMode<ASaltRunMode>();
    if(!Mode || !HasAuthority() || (!Taken && !P.Kit)) return false;
    const int32 Old=P.Kit;
    const int32 Next=Taken?Taken->Kit:0;
    FSaltDrop Replacement;
    if(Old){
        if(LastDrop==MAX_int32) return false;
        if(Taken) Replacement.Location=Taken->Location;
        else{
            if(Drops.Num()>=SaltShop::MaxDrops) return false;
            FHitResult Floor;
            const FVector Start=P.GetActorLocation();
            if(!GetWorld()->LineTraceSingleByChannel(Floor,Start,Start-FVector(0,0,3000),ECC_Visibility,SaltTrace(*this,P))
               || Floor.ImpactNormal.Z<.5f) return false;
            Replacement.Location=Floor.ImpactPoint+FVector(0,0,SaltShop::Hover);
        }
        Replacement.Kit=Old;
        Replacement.Id=++LastDrop;
    }
    if(Taken){
        const int32 Slot=int32(Taken-Drops.GetData());
        if(Old) Drops[Slot]=Replacement;
        else Drops.RemoveAt(Slot);
    }else Drops.Add(Replacement);
    P.Kit=Next;
    P.bCarriedKit=Next!=0;
    if(Old) Mode->Record(TEXT("salt.drop"),&P,Old);
    if(Next) Mode->Record(TEXT("salt.take"),&P,Next);
    P.ForceNetUpdate();
    OnRep_Drops();
    ForceNetUpdate();
    return true;
}

void ASaltRunner::ServerTransfer_Implementation(int32 DropId,int32 Phase)
{
    auto* Mode=GetWorld()->GetAuthGameMode<ASaltRunMode>();
    auto* State=GetWorld()->GetGameState<ASaltRunState>();
    if(!Mode || !State || !Mode->Players.Contains(this) || !Scorecard()) return;
    if(Phase!=State->Flow.Serial || State->Winner>=0 || !Mode->AllowContact(this))
        return ShopReply(TEXT("Round changed"));
    if(Health<=0 || !bPlayedRound || Scorecard()->IsOnlyASpectator() || !FMath::IsWithinInclusive(Scorecard()->Team,0,1))
        return ShopReply(TEXT("Active players only"));
    if(!DropId){
        if(!Kit) return ShopReply(TEXT("Keep your starter"));
        return ShopReply(State->Publish(*this)?TEXT("Dropped"):TEXT("Cannot drop here"));
    }
    const auto* Item=State->Drops.FindByPredicate([DropId](const FSaltDrop& D){return D.Id==DropId;});
    if(!Item) return ShopReply(TEXT("Item gone"));
    if(SaltDistanceSquared(*this,*Item)>FMath::Square(double(SaltShop::PickupRadius))) return ShopReply(TEXT("Too far away"));
    if(!SaltVisible(*State,*this,*Item)) return ShopReply(TEXT("Path blocked"));
    if(State->Nearest(*this)!=Item) return ShopReply(TEXT("Closer item first"));
    const bool Swap=Kit!=0;
    if(!State->Publish(*this,Item)) return ShopReply(TEXT("Cannot swap here"));
    ShopReply(Swap?TEXT("Swapped"):TEXT("Collected"));
}
