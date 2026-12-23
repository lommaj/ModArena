#include "ArenaMode.h"

#if WITH_EDITOR
#include "GoreLab.h"
#include "UI/ArenaBuildLabel.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "PhysicsEngine/BodyInstance.h"

// Opt-in editor telemetry. Sample after physics and include retired falls,
// whose owner may be running around again. Never record player names.
namespace ArenaMotionLog
{
struct FMonitor
{
    FDelegateHandle Tick;
    TWeakObjectPtr<UWorld> Scene;
    double Next=0.;
    int32 Seconds=0;
    void Update(UWorld* World,ELevelTick,float)
    {
        if(!World || !World->IsGameWorld() || World->bIsTearingDown || World->GetNetMode()==NM_DedicatedServer) return;
        auto* State=World->GetGameState<AArenaState>();
        if(!State || !State->Ready) return;
        const double Now=World->GetTimeSeconds();
        if(Scene.Get()!=World){
            Scene=World;
            Next=0.;
            UE_LOG(LogTemp,Display,TEXT("MOTION mode=%s map=%s lobby=%d build=%s"),*State->Playlist,*State->Layout,int32(State->bLobbyOpen),*ArenaBuildLabel::Full());
        }
        if(Now<Next) return;
        Next=Now+.2;
        if(Seconds>0 && Now>Seconds){
            UE_LOG(LogTemp,Display,TEXT("MOTION finished seconds=%.2f"),Now);
            FPlatformMisc::RequestExit(false);
        }
        if(State->bLobbyOpen) return;
        auto Inspect=[&](USkeletalMeshComponent* Mesh,const TCHAR* Kind,bool Dead,double Age,int Cuts,int Hits,double Speed){
            if(!Mesh || !Mesh->GetSkeletalMeshAsset() || !Mesh->IsVisible() || Mesh->bHiddenInGame ||
                Mesh->GetBoneIndex("pelvis")==INDEX_NONE) return;
            const FVector Hip=Mesh->GetBoneLocation("pelvis");
            const FVector Chest=Mesh->GetBoneLocation("spine_03");
            double Raised=-999.,Gap=0.;
            for(FName Foot:{FName("foot_l"),FName("foot_r")}){
                if(Mesh->GetBoneIndex(Foot)==INDEX_NONE || Mesh->IsBoneHiddenByName(Foot)) continue;
                const FVector Location=Mesh->GetBoneLocation(Foot);
                Raised=FMath::Max(Raised,Location.Z-Hip.Z);
                Gap=FMath::Max(Gap,FVector::Dist(Hip,Location));
            }
            const bool Active=Mesh->IsSimulatingPhysics("pelvis");
            if(!Dead && !Active && Raised<10. && Gap<145. && Chest.Z>=Hip.Z-5. && Speed<1450.) return;
            if(Dead && !Mesh->IsComponentTickEnabled() && Age>7.) return;
            FHitResult Floor;
            FCollisionQueryParams Q(SCENE_QUERY_STAT(ArenaMotionLog),false,Mesh->GetOwner());
            const bool Ground=World->LineTraceSingleByChannel(Floor,Hip+FVector(0,0,8),Hip-FVector(0,0,1200),
                ECC_Visibility,Q);
            const double V=Active?Mesh->GetPhysicsLinearVelocity("pelvis").Size():Speed;
            UE_LOG(LogTemp,Display,TEXT("MOTION t=%.2f id=%u kind=%s skin=%s age=%.2f cuts=%d hits=%d sim=%d tick=%d speed=%.1f x=%.0f y=%.0f z=%.0f floorGap=%.1f footAbove=%.1f legSpan=%.1f chestAbove=%.1f"),
                Now,Mesh->GetUniqueID(),Kind,*Mesh->GetSkeletalMeshAsset()->GetName(),Age,Cuts,Hits,int32(Active),
                int32(Mesh->IsComponentTickEnabled()),V,Hip.X,Hip.Y,Hip.Z,Ground?Hip.Z-Floor.ImpactPoint.Z:-999.,
                Raised,Gap,Chest.Z-Hip.Z);
        };
        for(TActorIterator<AArenaRunner> I(World);I;++I)
            if(I->Health>0 && !I->Frozen && !I->IsHidden())
                Inspect(I->GetMesh(),TEXT("runner"),false,0.,I->VisibleWounds,0,I->GetVelocity().Size());
        for(TActorIterator<AImpactRig> I(World);I;++I){
            auto* R=*I;
            if(!R->Body || R->LabMode || R->IsHidden()) continue;
            const double Age=R->bIntactFall?Now-R->FallStartedAt:R->SoftPieces.IsEmpty()?-1.:R->SoftPieces[0].Age;
            Inspect(R->Body,R->bIntactFall?TEXT("fall"):R->Fallen?TEXT("burst"):TEXT("guide"),
                R->Fallen,Age,R->Removed.Num(),R->RemainsHits,R->Body->GetComponentVelocity().Size());
        }
    }
};
static FDelayedAutoRegisterHelper Register(EDelayedRegisterRunPhase::EndOfEngineInit,[]{
    const auto* Args=FCommandLine::Get();
    if(!FParse::Param(Args,TEXT("game")) || !FParse::Param(Args,TEXT("ArenaMotionLog"))) return;
    static FMonitor Monitor;
    if(FParse::Param(Args,TEXT("unattended")) && FParse::Param(Args,TEXT("RenderOffscreen")))
        FParse::Value(Args,TEXT("ArenaMotionSeconds="),Monitor.Seconds);
    Monitor.Tick=FWorldDelegates::OnWorldPostActorTick.AddRaw(&Monitor,&FMonitor::Update);
    FCoreDelegates::OnEnginePreExit.AddLambda([]{FWorldDelegates::OnWorldPostActorTick.Remove(Monitor.Tick);});
});
}
#endif
