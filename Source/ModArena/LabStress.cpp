#include "GoreLab.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"

namespace LabLoad
{
constexpr int32 CycleFrames=150;
constexpr int32 ShatterAt=8;
constexpr int32 RunAt=28;
constexpr int32 WaveAt=56;

struct FSample
{
    int32 Cycle,Model,Frame,Effects,Drops,Stains,Soft,Shards,Embedded,MovingHits,Loose,Cuts;
    double WallMs;
};
}

struct FLabStress
{
    TArray<LabLoad::FSample> Samples;
    FString Destination;
    int32 Cycles=6,TickIndex=0,Baseline=0,MovingHits=0,FollowBefore=0;
    double PreviousTime=0;
    double FirstY=0,Travel=0;
    bool Failed=false;
    bool PeaksValid=true;

    void Check(bool Good,const TCHAR* Message){
        if(Good) return;
        Failed=true;
        UE_LOG(LogTemp,Error,TEXT("LABSTRESS %s tick=%d"),Message,TickIndex);
    }

    void Save(){
        FString Csv=TEXT("cycle,model,frame,wall_ms,effects,drops,stains,soft,shards,embedded,moving_hits,loose,cuts\n");
        Csv.Reserve(Samples.Num()*80+150);
        TArray<double> Times;
        Times.Reserve(Samples.Num());
        for(const auto& S:Samples){
            Times.Add(S.WallMs);
            Csv+=FString::Printf(TEXT("%d,%d,%d,%.6f,%d,%d,%d,%d,%d,%d,%d,%d,%d\n"),
                S.Cycle,S.Model,S.Frame,S.WallMs,S.Effects,S.Drops,S.Stains,S.Soft,S.Shards,S.Embedded,S.MovingHits,S.Loose,S.Cuts);
        }
        Times.Sort();
        Check(Times.Num()==Cycles*LabLoad::CycleFrames && Times.Num()>0 && Times[0]>0,TEXT("timing samples"));
        Check(FFileHelper::SaveStringToFile(Csv,*Destination,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM),TEXT("CSV save"));
        if(!Failed){
            const int32 Rank=FMath::CeilToInt(.99*Times.Num())-1;
            UE_LOG(LogTemp,Display,TEXT("LABSTRESS complete cycles=%d frames=%d wall_p99_ms=%.6f"),Cycles,Times.Num(),Times[Rank]);
        }
        FPlatformMisc::RequestExit(false);
    }
};

void AGoreLab::StartLabStress()
{
    Stress=MakeShared<FLabStress>();
    auto& S=*Stress;
    FParse::Value(FCommandLine::Get(),TEXT("LabStressCycles="),S.Cycles);
    S.Cycles=FMath::Clamp(S.Cycles,1,60);
    FString Run;
    FParse::Value(FCommandLine::Get(),TEXT("LabStressRun="),Run);
    bool ValidRun=Run.Len()>0 && Run.Len()<=24;
    for(const TCHAR Ch:Run) ValidRun&=FChar::IsDigit(Ch);
    if(!ValidRun) Run=TEXT("Standalone");
    const FString Directory=FPaths::ProjectSavedDir()/TEXT("LabStress")/Run;
    IFileManager::Get().MakeDirectory(*Directory,true);
    S.Destination=Directory/TEXT("Frames.csv");
    S.Samples.Reserve(S.Cycles*LabLoad::CycleFrames);
    Rig->SetLabPreset(2);
    Rig->SetWaveSize(3);
    Rig->Pattern=0;
    Rig->Model=0;
    Rig->Rebuild();
    S.Baseline=Rig->GetComponents().Num();
    UE_LOG(LogTemp,Display,TEXT("LABSTRESS start cycles=%d models=%d baseline=%d"),S.Cycles,Rig->Models.Num(),S.Baseline);
}

void AGoreLab::TickLabStress()
{
    using namespace LabLoad;
    auto& S=*Stress;
    const double Now=FPlatformTime::Seconds();
    // Measure start-to-start wall intervals. The final sample includes the
    // cost of rebuilding the rig. No CSV work occurs in the measured loop.
    if(!S.Samples.IsEmpty()) S.Samples.Last().WallMs=(Now-S.PreviousTime)*1000.;
    S.PreviousTime=Now;
    const int32 Cycle=S.TickIndex/CycleFrames-1; // -1 is an entire warmup pass.
    const int32 Frame=S.TickIndex%CycleFrames;
    if(Cycle>=S.Cycles){ S.Save(); return; }
    if(Frame==0){
        if(Cycle>=0) S.Check(FMath::IsNearlyEqual(GetWorld()->GetDeltaSeconds(),1.f/60,.00005f),TEXT("expected fixed 60 Hz"));
        S.MovingHits=0;
        S.Travel=0;
        S.PeaksValid=true;
    }
    if(Frame==ShatterAt) Rig->Shatter();
    if(Frame==RunAt){
        S.Check(Rig->Released==80 && Rig->Embedded>0 && Rig->GlassCuts>0,TEXT("missing glass contact"));
        S.FollowBefore=Rig->FollowUpdates;
        Rig->SetMotion(1);
    }
    if(Frame>=RunAt && Frame<WaveAt){
        const FVector Offset(0,(Frame-RunAt)*.55,0);
        Rig->Body->SetWorldLocation(Rig->Origin+Offset);
        if(Frame==33 || Frame==42 || Frame==51){
            const FVector P=Rig->Body->GetBoneLocation("spine_03");
            FHitResult Hit;
            const int32 Before=Rig->Hits;
            if(GetWorld()->LineTraceSingleByChannel(Hit,P-FVector(165,0,0),P+FVector(80,0,0),ECC_Visibility)
                && Hit.GetComponent()==Rig->Body && !Hit.BoneName.IsNone()){
                Rig->ImpactAt(Hit,false);
                if(Rig->Hits==Before+1 && Rig->Contact.Equals(Hit.ImpactPoint,.01)){
                    if(!S.MovingHits) S.FirstY=Hit.ImpactPoint.Y;
                    ++S.MovingHits;
                    S.Travel=FMath::Max(S.Travel,FMath::Abs(Hit.ImpactPoint.Y-S.FirstY));
                }
            }
        }
    }
    if(Frame==WaveAt){
        S.Check(S.MovingHits==3 && S.Travel>3,TEXT("moving impact coverage"));
        S.Check(Rig->Embedded>0 && Rig->FollowUpdates>S.FollowBefore,TEXT("embedded shard tracking"));
        Rig->Blast();
    }
    S.PeaksValid&=Rig->Effects.Num()<=AImpactRig::MaxEffects &&
        Rig->Drops.Num()<=Rig->DropMeshes.Num() && Rig->DropMeshes.Num()<=AImpactRig::DropLimit &&
        Rig->Stains.Num()<=AImpactRig::StainLimit && Rig->SoftMeshes.Num()<=AImpactRig::SoftLimit &&
        Rig->SoftPieces.Num()==Rig->SoftMeshes.Num() && Rig->Embedded<=8 && Rig->GlassCuts<=12 && Rig->Shards.Num()<=80;
    if(Cycle>=0){
        S.Samples.Add({Cycle,Rig->Model,Frame,Rig->Effects.Num(),Rig->DropMeshes.Num(),Rig->Stains.Num(),
            Rig->SoftMeshes.Num(),Rig->Shards.Num(),Rig->Embedded,S.MovingHits,Rig->LooseCount(),Rig->Removed.Num(),0.});
    }
    if(Frame==CycleFrames-1){
        S.Check(S.PeaksValid,TEXT("pool limit"));
        S.Check(Rig->SoftMeshes.Num()==AImpactRig::SoftLimit && Rig->DropMeshes.Num()==AImpactRig::DropLimit &&
            !Rig->Stains.IsEmpty(),TEXT("pool exercise"));
        S.Check(Rig->Removed.Num()==5 && Rig->Fallen && !Rig->Health && Rig->LooseCount()>=20 &&
            Rig->WaveBody && !Rig->Sparks.Num() && !Rig->Flare.IsValid(),TEXT("shockwave outcome"));
        UE_LOG(LogTemp,Display,TEXT("LABSTRESS pass=%d model=%d glass=%d embedded=%d moving=%d travel=%.2f loose=%d drops=%d stains=%d soft=%d"),
            Cycle,Rig->Model,Rig->Released,Rig->Embedded,S.MovingHits,S.Travel,Rig->LooseCount(),
            Rig->DropMeshes.Num(),Rig->Stains.Num(),Rig->SoftMeshes.Num());

        // Check old registrations as well as the new arrays. The wall, lights
        // and floor stay in place while all transient components are retired.
        TArray<TWeakObjectPtr<USceneComponent>> Retired;
        Retired.Add(Rig->Body.Get());
        for(const auto& C:Rig->Effects) Retired.Add(C.Get());
        for(const auto& C:Rig->DropMeshes) Retired.Add(C.Get());
        for(const auto& C:Rig->Stains) Retired.Add(C.Get());
        for(const auto& C:Rig->SoftMeshes) Retired.Add(C.Get());
        Rig->Model=(Cycle+1)%Rig->Models.Num();
        Rig->Rebuild();
        S.Check(!Retired.ContainsByPredicate([](const auto& C){return C.IsValid() && C->IsRegistered();}),
            TEXT("registered effects survived a restart"));
        S.Check(Rig->GetComponents().Num()==S.Baseline && Rig->Health==100 && Rig->Glass.IsValid() &&
            Rig->Flying.IsEmpty() && Rig->Shards.IsEmpty() && Rig->Anchors.IsEmpty() && !Rig->Embedded &&
            Rig->Stains.IsEmpty() && Rig->Drops.IsEmpty() && Rig->DropMeshes.IsEmpty() && Rig->Leaks.IsEmpty() &&
            Rig->SoftMeshes.IsEmpty() && Rig->SoftPieces.IsEmpty() && Rig->Removed.IsEmpty() && !Rig->Hits &&
            !Rig->Fallen && !Rig->Blasted,TEXT("restart baseline"));
    }
    ++S.TickIndex;
}
