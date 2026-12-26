#if WITH_EDITOR
#include "Core/ArenaGameState.h"
#include "Core/ArenaPlayerState.h"
#include "Core/ArenaRunner.h"
#include "ArenaCatalog.h"
#include "ArenaGear.h"
#include "ArenaMechanismProof.h"
#include "ArenaViewModel.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

// Two separate game processes. The host supplies input and the joining peer
// films its own copy of the host. No actor is moved, hidden or reparented.
namespace ArenaRemoteReel
{
struct FTake
{
    FDelegateHandle Pre,Post;
    FString Dir;
    TUniquePtr<FArchive> Film;
    TWeakObjectPtr<ASceneCapture2D> Camera;
    TWeakObjectPtr<AArenaRunner> Shooter,Other;
    FRotator Aim;
    FVector Eye,Look;
    uint32 Life=0,InitialSequence=0;
    int32 Id=INDEX_NONE,Frame=0,Accepted=0,Goal=0,Health=0;
    float Deadline=0;
    double Start=0.,ReadyAt=0.,Launch=FPlatformTime::Seconds();
    bool Host=false,Reduced=false,Done=false,Voted=false,Selected=false,Pressed=false,Released=false;

    void Stop(const TCHAR* Reason)
    {
        if(Done) return;
        Done=true;
        if(Film){
            if(!Film->Close()) Reason=TEXT("write failure");
            Film.Reset();
        }
        if(!Host && !FCString::Strcmp(Reason,TEXT("complete")) && !Mark(TEXT("done")))
            Reason=TEXT("finish signal");
        UE_LOG(LogTemp,Display,TEXT("REMOTE finish role=%s frames=%d accepted=%d reason=%s"),
            Host?TEXT("host"):TEXT("observer"),Frame,Accepted,Reason);
        FPlatformMisc::RequestExit(false);
    }

    bool Mark(const TCHAR* Name) const
    {
        return FFileHelper::SaveStringToFile(FString::Printf(TEXT("%d %u"),Id,Life),*(Dir/Name));
    }

    bool Seen(const TCHAR* Name) const
    {
        FString Token;
        return FPaths::FileExists(Dir/Name) && FFileHelper::LoadFileToString(Token,*(Dir/Name)) &&
            Token==FString::Printf(TEXT("%d %u"),Id,Life);
    }

    static void Key(APlayerController& PC,FKey K,bool Down)
    {
        PC.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    }

    bool Wall(UWorld& W,AArenaRunner& Hero,AArenaRunner& Guest)
    {
        const FVector Origin=Hero.Eyes->GetComponentLocation();
        // Leave ample clearance on both sides of the host for the observer.
        double Best=0.;
        int32 Walls=0,Choices=0;
        FHitResult SelectedHit;
        const auto* State=W.GetGameState<AArenaState>();
        FCollisionQueryParams Q(SCENE_QUERY_STAT(RemoteWall),false,&Hero);
        for(int32 I=0;I<48;++I){
            const FRotator R(-3.,I*7.5,0.);
            const FVector D=R.Vector();
            FHitResult Hit;
            // Foundry builds its solid wall panels on AArenaState with
            // BlockAllDynamic. Never accept arbitrary dynamic props or pawns.
            if(!W.LineTraceSingleByChannel(Hit,Origin,Origin+D*4000.,ECC_Visibility,Q) ||
               Hit.Distance<500.f || !Hit.GetComponent() ||
               (Hit.GetActor()!=State && Hit.GetComponent()->GetCollisionObjectType()!=ECC_WorldStatic) ||
               FMath::Abs(Hit.ImpactNormal.Z)>.5 || FVector::DotProduct(D,Hit.ImpactNormal)>-.65 ||
               FVector::DotProduct(D,(Guest.GetActorLocation()-Origin).GetSafeNormal())>.65) continue;
            ++Walls;
            int32 ClearSides=0;
            for(double Angle:{-66.,66.,-78.,78.}){
                const FVector Side=Origin+D*25.+D.RotateAngleAxis(Angle,FVector::UpVector)*240.;
                if(W.LineTraceTestByChannel(Origin,Side,ECC_Visibility,Q) ||
                   W.LineTraceTestByChannel(Side,Origin+D*95.-FVector::UpVector*32.,ECC_Visibility,Q)) continue;
                ++ClearSides;
            }
            if(!ClearSides) continue;
            ++Choices;
            const double Score=FMath::Min(1500.,double(Hit.Distance))+ClearSides*350.;
            if(Score>Best){Best=Score;Aim=R;SelectedHit=Hit;}
        }
        UE_LOG(LogTemp,Display,TEXT("REMOTE wall walls=%d choices=%d component=%s range=%.2f"),
            Walls,Choices,*GetNameSafe(SelectedHit.GetComponent()),SelectedHit.Distance);
        return Best>0.;
    }

    void Direct(UWorld* W,ELevelTick,float)
    {
        if(Done || !W || W->WorldType!=EWorldType::Game ||
           (W->GetNetMode()!=NM_ListenServer && W->GetNetMode()!=NM_Client)) return;
        Host=W->GetNetMode()==NM_ListenServer;
        if(Host && Released && Seen(TEXT("done"))) return Stop(TEXT("complete"));
        if(FPlatformTime::Seconds()-Launch>120.) return Stop(TEXT("timeout"));
        auto* S=W->GetGameState<AArenaState>();
        auto* PC=W->GetFirstPlayerController();
        auto* Me=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
        if(!S || !S->Ready || !Me || !Me->Scorecard() || !Me->IsLocallyControlled()) return;
        if(!Host) Me->bReduced=Reduced;
        AArenaRunner* Peer=nullptr;
        for(const auto& Card:S->PlayerArray)
            if(Card && Card!=Me->Scorecard()) Peer=Cast<AArenaRunner>(Card->GetPawn());
        if(!Peer || !Peer->Scorecard() || Peer->IsLocallyControlled() || S->PlayerArray.Num()!=2) return;
        if(S->bLobbyOpen){
            if(!Voted && (!Host || Peer->Scorecard()->bLobbyReady)){
                Me->FrontAction(0,1);
                Voted=true;
            }
            return;
        }
        if(!S->bFromLobby || !S->bHumansOnly || S->Warmup>0 || Me->bMenu || Me->bFrontFocus ||
           PC->GetViewTarget()!=Me || !S->Playlist.Len()) return;
        if(S->Playlist!="DM" && S->Playlist!="INSTAGIB" && S->Playlist!="INSTAFREEZE")
            return Stop(TEXT("wrong match"));
        auto* Hero=Host?Me:Peer;
        auto* Guest=Host?Peer:Me;
        auto* Gear=Hero->FindComponentByClass<UArenaGear>();
        if(!Gear || !Hero->Eyes || !Hero->Wounds.Life) return;
        if(Id==INDEX_NONE){
            if(Hero->Health<=0 || Guest->Health<=0 || Hero->Frozen || Guest->Frozen) return;
            Id=Hero->Scorecard()->GetPlayerId();
            Life=Hero->Wounds.Life;
            if(!Host && !Seen(TEXT("aim"))){ Id=INDEX_NONE; return; }
            Shooter=Hero; Other=Guest; Health=Guest->Health;
            Goal=S->Playlist=="DM"?3:1;
            Deadline=Hero->LastAccepted;
            ReadyAt=W->GetTimeSeconds()+.55;
            InitialSequence=Gear->ShotSequence();
            UE_LOG(LogTemp,Display,TEXT("REMOTE ready role=%s mode=%s id=%d life=%u guest=%d"),
                Host?TEXT("host"):TEXT("observer"),*S->Playlist,Id,Life,Guest->Scorecard()->GetPlayerId());
            if(Host){
                if(!Wall(*W,*Hero,*Guest)) return Stop(TEXT("no safe wall"));
                PC->SetControlRotation(Aim);
                Key(*PC,EKeys::One,true);
                return;
            }
        }
        if(Hero!=Shooter.Get() || Guest!=Other.Get() || Hero->Scorecard()->GetPlayerId()!=Id ||
           Hero->Wounds.Life!=Life || Hero->Health<=0 || Guest->Health<Health || Guest->Frozen ||
           Hero->Frozen || S->Winner>=0) return Stop(TEXT("life or target changed"));
        if(!Host) return;
        PC->SetControlRotation(Aim);
        if(!Selected){ Key(*PC,EKeys::One,false); Selected=true; }
        if(W->GetTimeSeconds()<ReadyAt) return;
        if(Gear->ConfirmedSlot()!=0 || Gear->DisplaySlot()!=0) return Stop(TEXT("slot"));
        if(ReadyAt>0.){
            ReadyAt=0.;
            if(!Mark(TEXT("aim"))) return Stop(TEXT("aim signal"));
            UE_LOG(LogTemp,Display,TEXT("REMOTE aim id=%d life=%u yaw=%.3f pitch=%.3f"),Id,Life,Aim.Yaw,Aim.Pitch);
        }
        if(Hero->LastAccepted!=Deadline){
            if(!Pressed || Released) return Stop(TEXT("unexpected shot"));
            Deadline=Hero->LastAccepted;
            ++Accepted;
            UE_LOG(LogTemp,Display,TEXT("REMOTE accepted n=%d id=%d life=%u slot=0 deadline=%.6f"),Accepted,Id,Life,Deadline);
        }
        if(!Pressed && Seen(TEXT("fire"))){
            Key(*PC,EKeys::LeftMouseButton,true);
            Pressed=true;
            UE_LOG(LogTemp,Display,TEXT("REMOTE input LMB down"));
        }else if(Pressed && !Released && Accepted==Goal){
            Key(*PC,EKeys::LeftMouseButton,false);
            Released=true;
            UE_LOG(LogTemp,Display,TEXT("REMOTE input LMB up"));
        }
    }

    void Capture(UWorld* W,ELevelTick,float Dt)
    {
        auto* Pawn=Shooter.Get();
        auto* Guest=Other.Get();
        if(Done || Host || !W || !Pawn || W!=Pawn->GetWorld() || W->GetTimeSeconds()<ReadyAt) return;
        auto* S=W->GetGameState<AArenaState>();
        auto* G=Pawn->FindComponentByClass<UArenaGear>();
        if(!S || W->GetNetMode()!=NM_Client || !G || !Guest || !Guest->Eyes || !Guest->IsLocallyControlled() ||
           Guest->bReduced!=Reduced || !Pawn->Scorecard() || Pawn->Scorecard()->GetPlayerId()!=Id ||
           Pawn->IsLocallyControlled() || Pawn->Wounds.Life!=Life || S->Warmup>0 || S->bLobbyOpen ||
           S->Winner>=0 || Guest->Frozen || Guest->Health<Health || Pawn->Frozen || Pawn->Health<=0)
            return Stop(TEXT("invalid remote state"));
        auto& World=*W;
        auto& Hero=*Pawn;
        const auto& Gear=*G;
        const auto& Item=ArenaCatalog::View(S,0,ArenaCatalog::Kit(Pawn));
        constexpr int32 Width=1280,Height=720;
        if(!Frame){
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto* NewCam=W->SpawnActor<ASceneCapture2D>(FVector::ZeroVector,FRotator::ZeroRotator,Params);
            if(!NewCam) return Stop(TEXT("camera spawn"));
            auto* CaptureLens=NewCam->GetCaptureComponent2D();
            auto* Target=NewObject<UTextureRenderTarget2D>(NewCam);
            Target->RenderTargetFormat=RTF_RGBA8_SRGB;
            Target->ClearColor=FLinearColor::Black;
            Target->InitAutoFormat(Width,Height);
            Target->UpdateResourceImmediate(true);
            CaptureLens->TextureTarget=Target;
            CaptureLens->bCaptureEveryFrame=false;
            CaptureLens->bCaptureOnMovement=false;
            CaptureLens->bAlwaysPersistRenderingState=true;
            CaptureLens->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
            Camera=NewCam;
            Film.Reset(IFileManager::Get().CreateFileWriter(*(Dir/TEXT("observer.bgra"))));
            if(!Film) return Stop(TEXT("output"));
            Start=W->GetTimeSeconds();
        }
        auto* Cam=Camera.Get();
        auto* Lens=Cam?Cam->GetCaptureComponent2D():nullptr;
        const auto* Rig=Hero.GetMesh();
        const auto* Mount=Gear.HeldFor(uint8(Item.Form));
        auto Visible=[](const UPrimitiveComponent* Part){
            return IsValid(Part) && Part->IsRegistered() && Part->IsVisible() &&
                !Part->bOnlyOwnerSee && Part->bOwnerNoSee &&
                Part->FirstPersonPrimitiveType!=EFirstPersonPrimitiveType::FirstPerson;
        };
        if(!Lens || Lens->GetViewOwner() || Hero.IsHidden() ||
            !Visible(Rig) || !Rig->GetSkeletalMeshAsset() || Rig->GetBoneIndex(TEXT("head"))==INDEX_NONE ||
            !Visible(Mount) || Mount->GetAttachParent()!=Rig || Gear.ConfirmedSlot()!=0 ||
            !ArenaMechanismProof::Complete(Mount)) return Stop(TEXT("missing shooter assembly"));
        const auto Socket=Mount->GetAttachSocketName();
        if(Socket!=TEXT("hand_r") && Socket!=TEXT("lowerarm_r")) return Stop(TEXT("missing shooter grip"));
        const UStaticMeshComponent *Stock=nullptr,*Action=nullptr;
        for(const USceneComponent* Child:Mount->GetAttachChildren()){
            const auto* Mesh=Cast<UStaticMeshComponent>(Child);
            if(!Mesh) continue;
            if(Mesh->ComponentHasTag(TEXT("ArenaCollector"))) Stock=Mesh;
            if(Mesh->ComponentHasTag(TEXT("ArenaMechanism"))) Action=Mesh;
        }
        if(!Visible(Stock) || !Visible(Action) || !Stock->DoesSocketExist(TEXT("Muzzle")) ||
           Stock->GetStaticMesh()->GetOutermost()->GetName()!=Item.Collector)
            return Stop(TEXT("incorrect shooter stock or action"));
        const int32 Ion=Stock->GetMaterialIndex(TEXT("Ion"));
        auto* Meter=Ion==INDEX_NONE?nullptr:Cast<UMaterialInstanceDynamic>(Stock->GetMaterial(Ion));
        if(!Meter) return Stop(TEXT("missing shooter signal"));
        const FLinearColor Signal=Meter->K2_GetVectorParameterValue(TEXT("Signal"));
        const FVector Stroke=Action->GetRelativeLocation();
        const FVector Head=Rig->GetBoneLocation(TEXT("head"));
        const FVector Grip=Rig->GetBoneLocation(Socket);
        const FVector Tip=Item.Form==ArenaCatalog::EForm::Sleeve?
            Action->GetComponentTransform().TransformPosition(ArenaView::Muzzle(Item.Form)):
            Stock->GetSocketLocation(TEXT("Muzzle"));
        const FVector Center=Stock->Bounds.Origin;
        if(Item.Form==ArenaCatalog::EForm::Pulse){
            // Remaining time is decremented after the section is shown.
            // Probe the rendered card itself, even on a long frame.
            const int32 Section=Gear.RemoteFlashSection();
            if(Section<0 || Section>=Mount->GetNumSections()) return Stop(TEXT("no flash section"));
            const auto* Flash=const_cast<UProceduralMeshComponent*>(Mount)->GetProcMeshSection(Section);
            if(!Flash || Flash->ProcVertexBuffer.Num()!=12) return Stop(TEXT("no flash geometry"));
            const auto& Space=Mount->GetComponentTransform();
            const FVector Axis=Space.GetUnitAxis(EAxis::X);
            FVector Avg=FVector::ZeroVector;
            double Near=1.e6,Far=-1.e6;
            for(const auto& V:Flash->ProcVertexBuffer){
                const FVector Delta=Space.TransformPosition(V.Position)-Tip;
                const double Along=Delta|Axis;
                Avg+=Delta-Axis*Along;
                Near=FMath::Min(Near,Along);
                Far=FMath::Max(Far,Along);
            }
            UE_LOG(LogTemp,Display,TEXT("REMOTE flash f=%d visible=%d radial=%.4f near=%.4f far=%.4f"),
                Frame,int32(Flash->bSectionVisible),Avg.Size()/12.,Near,Far);
        }
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(RemoteCamera),false,&Hero);
        Lens->FOVAngle=48.f;
        const double Focal=Width*.5/FMath::Tan(FMath::DegreesToRadians(24.));
        auto Pixel=[&](const FVector& P){
            const FVector D=(Look-Eye).Rotation().UnrotateVector(P-Eye);
            return FVector2D(640,360)+FVector2D(D.Y,-D.Z)*(Focal/FMath::Max(1.,D.X));
        };
        double Span=0.;
        auto Clear=[&](){
            Span=(Pixel(Tip)-Pixel(Grip)).Size();
            if(!FMath::IsFinite(Span) || Span<170.) return false;
            for(const FVector& P:{Head,Grip,Tip,Center,Action->Bounds.Origin}){
                const FVector2D UV=Pixel(P);
                if(UV.X<48 || UV.X>Width-48 || UV.Y<64 || UV.Y>Height-64 ||
                   World.LineTraceTestByChannel(Eye,P,ECC_Visibility,Query)) return false;
            }
            return true;
        };
        if(!Frame){
            Look=FMath::Lerp(Head,Center,.6)-FVector::UpVector*4.;
            const FVector Forward=Hero.GetActorForwardVector().GetSafeNormal2D();
            auto Select=[&](){
                for(double Angle:{-66.,66.,-78.,78.,-53.,53.})
                    for(double Range:{216.,184.,255.}){
                        Eye=Look+Forward.RotateAngleAxis(Angle,FVector::UpVector)*Range+FVector::UpVector*24.;
                        if(Clear()) return true;
                    }
                return false;
            };
            if(!Select()) return Stop(TEXT("no clear camera"));
            Cam->SetActorLocationAndRotation(Eye,(Look-Eye).Rotation());
            Lens->PostProcessSettings=Guest->Eyes->PostProcessSettings;
            Lens->PostProcessBlendWeight=Guest->Eyes->PostProcessBlendWeight;
        }
        const auto& PP=Lens->PostProcessSettings;
        if(!Clear() || (PP.bOverride_AutoExposureMethod && PP.AutoExposureMethod==EAutoExposureMethod::AEM_Manual))
            return Stop(TEXT("framing or exposure"));
        UTextureRenderTarget2D* RT=Lens->TextureTarget;
        if(!RT) return Stop(TEXT("target"));
        Lens->CaptureScene();
        TArray<FColor> Pixels;
        auto* Resource=RT->GameThread_GetRenderTargetResource();
        if(!Resource || !Resource->ReadPixels(Pixels) || Pixels.Num()!=Width*Height)
            return Stop(TEXT("readback"));
        Film->Serialize(Pixels.GetData(),Pixels.Num()*sizeof(FColor));
        if(Film->IsError()) return Stop(TEXT("output full"));
        const FVector2D TipPx=Pixel(Tip),GripPx=Pixel(Grip);
        Accepted=int32(Gear.ShotSequence()-InitialSequence);
        UE_LOG(LogTemp,Display,TEXT("REMOTE frame f=%d t=%.6f dt=%.6f id=%d life=%u mesh=%s action=%s socket=%s stroke=%.5f,%.5f,%.5f signal=%.5f,%.5f,%.5f eye=%.6f,%.6f,%.6f look=%.6f,%.6f,%.6f fov=48 span=%.3f tip=%.6f,%.6f,%.6f tipPx=%.3f,%.3f gripPx=%.3f,%.3f seq=%u flash=%.5f reduced=%d clear=1 field=1 engine=%llu"),
            Frame,W->GetTimeSeconds()-Start,Dt,Id,Life,*Stock->GetStaticMesh()->GetName(),
            *Action->GetStaticMesh()->GetName(),*Socket.ToString(),Stroke.X,Stroke.Y,Stroke.Z,
            Signal.R,Signal.G,Signal.B,Eye.X,Eye.Y,Eye.Z,Look.X,Look.Y,Look.Z,Span,
            Tip.X,Tip.Y,Tip.Z,TipPx.X,TipPx.Y,GripPx.X,GripPx.Y,uint32(Accepted),Gear.RemoteFlashTime(),int32(Reduced),uint64(GFrameCounter));
        if(++Frame==30 && !Mark(TEXT("fire"))) return Stop(TEXT("trigger signal"));
        if(Frame==120) Stop(Accepted==(Reduced?0:Goal)?TEXT("complete"):TEXT("remote count"));
    }
};

static FDelayedAutoRegisterHelper Register(EDelayedRegisterRunPhase::EndOfEngineInit,[]{
    const TCHAR* Args=FCommandLine::Get();
    if(!FParse::Param(Args,TEXT("RemoteReel")) || !FParse::Param(Args,TEXT("game"))) return;
    static FTake Take;
    if(!FParse::Value(Args,TEXT("RemoteDir="),Take.Dir) || !FPaths::DirectoryExists(Take.Dir))
        return Take.Stop(TEXT("missing directory"));
    Take.Reduced=FParse::Param(Args,TEXT("RemoteReduced"));
    Take.Pre=FWorldDelegates::OnWorldPreActorTick.AddRaw(&Take,&FTake::Direct);
    Take.Post=FWorldDelegates::OnWorldPostActorTick.AddRaw(&Take,&FTake::Capture);
    FCoreDelegates::OnEnginePreExit.AddLambda([]{
        FWorldDelegates::OnWorldPreActorTick.Remove(Take.Pre);
        FWorldDelegates::OnWorldPostActorTick.Remove(Take.Post);
        Take.Film.Reset();
    });
});
}
#endif
