#include "GoreLab.h"
#if !UE_BUILD_SHIPPING
#include "ArenaAnimInstance.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"

// Event time is simulation time, measured after the warm-up. Camera and
// locomotion are identical on the legacy and current passes.
struct FLabReactionReplay
{
    struct FShot
    {
        FName Bone;
        float At, Strength;
        bool Planted=true;
    };
    struct FTake
    {
        TArray<FShot> Hits;
        bool Running=false;
        float Speed=1.f;
        int32 Frames=96;
    };
    TArray<FTake> Takes;
    int32 Index=0, Frame=-20, Cursor=0, Total=0, Seed=7919;
    float Elapsed=0.f, MaxKnee=0.f, MaxGuard=0.f, MaxBrace=0.f, MaxStep=0.f, MaxCollapse=0.f;
    double MinPelvis=999., MaxPelvis=-999.;
    bool Capture=false, Suite=false, HasPoint=false;
    FVector Direction=FVector(1,.21,.1), Point=FVector::ZeroVector;
    FRandomStream Random;
    FString Folder;

    static bool VectorOption(const TCHAR* Name,FVector& Out)
    {
        FString S;
        if(!FParse::Value(FCommandLine::Get(),Name,S,false)) return false;
        TArray<FString> Parts;
        S.ParseIntoArray(Parts,TEXT(","),false);
        FVector V;
        if(Parts.Num()!=3 || !LexTryParseString(V.X,*Parts[0]) || !LexTryParseString(V.Y,*Parts[1]) ||
           !LexTryParseString(V.Z,*Parts[2]) || V.ContainsNaN()) return false;
        Out=V;
        return true;
    }
    bool Configure()
    {
        const TCHAR* Cmd=FCommandLine::Get();
        FParse::Value(Cmd,TEXT("ReactionSeed="),Seed);
        Capture=FParse::Param(Cmd,TEXT("ReactionFilm"));
        Suite=FParse::Param(Cmd,TEXT("ReactionSuite"));
        if(Suite){
            Takes.Add(FTake{{{"lowerarm_l",.40f,.88f}},false,1.f,78});
            Takes.Add(FTake{{{"upperarm_r",.33f,.76f},{"lowerarm_l",.53f,.62f}},true,.5f,108});
            Takes.Add(FTake{{{"calf_r",.40f,.94f}},false,1.f,90});
            Takes.Add(FTake{{{"thigh_l",.32f,.95f},{"upperarm_r",.83f,.85f}},false,.5f,180});
            Takes.Add(FTake{{{"calf_r",.30f,.55f,false},{"thigh_l",.7f,.60f}},false,1.f,90});
            return true;
        }
        FString Bone=TEXT("lowerarm"),Side=TEXT("l"),Follow;
        FParse::Value(Cmd,TEXT("ReactionBone="),Bone);
        FParse::Value(Cmd,TEXT("ReactionSide="),Side);
        FParse::Value(Cmd,TEXT("ReactionFollow="),Follow);
        if(Side!=TEXT("l") && Side!=TEXT("r")) return false;
        if(Bone!=TEXT("spine_03") && !Bone.EndsWith(TEXT("_l")) && !Bone.EndsWith(TEXT("_r"))) Bone+=TEXT("_")+Side;
        if(FCString::Strifind(Cmd,TEXT("ReactionTravel=")) && !VectorOption(TEXT("ReactionTravel="),Direction)) return false;
        HasPoint=FCString::Strifind(Cmd,TEXT("ReactionPoint="))!=nullptr;
        if(HasPoint && !VectorOption(TEXT("ReactionPoint="),Point)) return false;
        if(!Direction.Normalize()) return false;
        float Impulse=.85f,Delay=.4f,Interval=.23f;
        int32 Count=1;
        FParse::Value(Cmd,TEXT("ReactionImpulse="),Impulse);
        FParse::Value(Cmd,TEXT("ReactionDelay="),Delay);
        FParse::Value(Cmd,TEXT("ReactionGap="),Interval);
        FParse::Value(Cmd,TEXT("ReactionCount="),Count);
        if(!(Impulse>0 && Impulse<=1 && Count>=1 && Count<=8 && Delay>=0 && Delay<=3 &&
             Interval>=.05f && Interval<=2)) return false;
        FTake Take;
        Take.Running=FParse::Param(Cmd,TEXT("ReactionRun"));
        Take.Speed=FParse::Param(Cmd,TEXT("ReactionSlow"))?.5f:1.f;
        for(int32 I=0;I<Count;I++){
            const FName Target(*(I%2 && !Follow.IsEmpty()?Follow:Bone));
            Take.Hits.Add({Target,Delay+Interval*I,Impulse,!FParse::Param(Cmd,TEXT("ReactionSwing"))});
        }
        Take.Frames=FMath::CeilToInt((Take.Hits.Last().At+2.6f)*30.f/Take.Speed);
        Takes.Add(MoveTemp(Take));
        return true;
    }
    void Start(AImpactRig& Rig,ACameraActor& Cam)
    {
        const auto& Take=Takes[Index];
        Cursor=0;
        Frame=-20;
        MinPelvis=999.;
        MaxPelvis=-999.;
        Elapsed=MaxKnee=MaxGuard=MaxBrace=MaxStep=MaxCollapse=0;
        Random.Initialize(Seed+Index);
        Rig.Rebuild();
        Rig.LastSequence=0;
        if(Rig.Glass.IsValid()) Rig.Glass->SetVisibility(false);
        Rig.SetMotion(Take.Running?1:0);
        // A distant blast must stop suppressing strikes once its wave has passed.
        if(Suite && !Capture && Index==2) Rig.BlastAt(Rig.Origin+FVector(0,1250,0));
        UGameplayStatics::SetGlobalTimeDilation(&Rig,Take.Speed);
        const FVector Focus(0,0,97);
        const FVector Eye(-368,Index==1 || Index==2?-138:138,117);
        Cam.SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
        auto* Lens=Cam.GetCameraComponent();
        Lens->SetFieldOfView(25);
        Lens->PostProcessSettings.bOverride_MotionBlurAmount=true;
        Lens->PostProcessSettings.MotionBlurAmount=0;
        UE_LOG(LogTemp,Display,TEXT("REACTION take=%d legacy=%d seed=%d speed=%.2f running=%d hits=%d"),
            Index,Rig.bLegacyImpulse,Seed+Index,Take.Speed,Take.Running,Take.Hits.Num());
    }
};

void AGoreLab::StartReactionReplay()
{
    auto Replay=MakeShared<FLabReactionReplay>();
    auto* Cam=Cast<ACameraActor>(PC->GetViewTarget());
    if(!Cam || !Replay->Configure()){
        UE_LOG(LogTemp,Error,TEXT("REACTION invalid command options"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    PC->bShowMouseCursor=false;
    Preview=true;
    Rig->Intensity=.3f;
    Replay->Folder=FPaths::ProjectSavedDir()/TEXT("Reactions")/FString::FromInt(FPlatformProcess::GetCurrentProcessId());
    if(Replay->Capture) IFileManager::Get().MakeDirectory(*Replay->Folder,true);
    Replay->Start(*Rig,*Cam);
    ReactionReplay=Replay;
}

void AGoreLab::TickReactionReplay(float Delta)
{
    auto& R=*ReactionReplay;
    auto Fail=[&](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("REACTION failed take=%d frame=%d reason=%s"),R.Index,R.Frame,Why);
        FPlatformMisc::RequestExit(false);
    };
    if(!R.Takes.IsValidIndex(R.Index)) return;
    auto& T=R.Takes[R.Index];
    auto* Body=Rig->Body.Get();
    auto* Anim=Cast<UArenaLocomotionAnimInstance>(Body->GetAnimInstance());
    if(!Anim) return Fail(TEXT("animation instance"));
    if(R.Frame<0){++R.Frame;return;}
    if(R.Frame>=T.Frames){
        if(R.Cursor!=T.Hits.Num() || Rig->Hits!=R.Cursor || Rig->Fallen || Rig->ReactionTime>0)
            return Fail(TEXT("event count or physics reset"));
        UE_LOG(LogTemp,Display,TEXT("REACTION result=%d frames=%d hits=%d guard=%.3f knee=%.3f collapse=%.3f step=%.3f brace=%.3f pelvisTravel=%.2f"),
            R.Index,T.Frames,R.Cursor,R.MaxGuard,R.MaxKnee,R.MaxCollapse,R.MaxStep,R.MaxBrace,R.MaxPelvis-R.MinPelvis);
        if(R.Suite && !Rig->bLegacyImpulse){
            if((R.Index<=1 && R.MaxGuard<.1f) || ((R.Index==2 || R.Index==3) && (R.MaxKnee<.4f || R.MaxPelvis-R.MinPelvis<10)) ||
               (R.Index==3 && R.MaxCollapse<.1f) || (R.Index==4 && (R.MaxStep<.1f || R.MaxBrace<.1f)))
                return Fail(TEXT("insufficient response"));
        }
        if(++R.Index<R.Takes.Num()){
            R.Start(*Rig,*CastChecked<ACameraActor>(PC->GetViewTarget()));
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("REACTION complete takes=%d frames=%d legacy=%d folder=%s"),
            R.Index,R.Total,Rig->bLegacyImpulse,*R.Folder);
        FPlatformMisc::RequestExit(false);
        return;
    }
    while(T.Hits.IsValidIndex(R.Cursor) && R.Elapsed+.0001f>=T.Hits[R.Cursor].At){
        const auto& Shot=T.Hits[R.Cursor++];
        if(Body->GetBoneIndex(Shot.Bone)==INDEX_NONE) return Fail(TEXT("unknown bone"));
        const FVector Travel=R.Direction.GetSafeNormal();
        FHitResult H;
        H.BoneName=Shot.Bone;
        H.ImpactNormal=-Travel;
        H.ImpactPoint=R.HasPoint?R.Point:Body->GetBoneLocation(Shot.Bone)-Travel*4.+
            FVector(0,R.Random.FRandRange(-1.f,1.f),R.Random.FRandRange(-1.f,1.f));
        if(R.Suite && !R.Capture && R.Index==2 && (!Rig->Blasted || Rig->RingTime>0.f))
            return Fail(TEXT("blast warmup"));
        Rig->ImpactAt(H,false,Travel,Shot.Strength,Shot.Planted);
        UE_LOG(LogTemp,Display,TEXT("REACTION contact=%s time=%.3f point=%s travel=%s strength=%.2f planted=%d legacyBlend=%.2f"),
            *Shot.Bone.ToString(),R.Elapsed,*H.ImpactPoint.ToString(),*Travel.ToString(),Shot.Strength,Shot.Planted,
            Rig->ReactionTime>0?.8:0.);
    }
    const auto& State=Anim->GetReaction();
    R.MaxKnee=FMath::Max(R.MaxKnee,State.Knee);
    R.MaxGuard=FMath::Max3(R.MaxGuard,State.Guard[0],State.Guard[1]);
    R.MaxCollapse=FMath::Max(R.MaxCollapse,State.Collapse);
    R.MaxStep=FMath::Max(R.MaxStep,State.Step);
    R.MaxBrace=FMath::Max(R.MaxBrace,State.Brace);
    const FVector Pelvis=Body->GetBoneLocation("pelvis");
    if(Pelvis.ContainsNaN() || !Body->GetComponentLocation().Equals(Rig->Origin,.1)) return Fail(TEXT("root drift"));
    R.MinPelvis=FMath::Min(R.MinPelvis,Pelvis.Z);
    R.MaxPelvis=FMath::Max(R.MaxPelvis,Pelvis.Z);
    if(R.Capture) FScreenshotRequest::RequestScreenshot(R.Folder/FString::Printf(TEXT("Frame%04d.png"),R.Total),false,false);
    ++R.Total;
    ++R.Frame;
    R.Elapsed+=Delta;
}
#endif
