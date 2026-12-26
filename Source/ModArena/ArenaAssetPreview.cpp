#include "ArenaAssetPreview.h"
#include "ArenaAssetInventory.h"
#include "ArenaAnnouncer.h"
#include "LabRigProfile.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "Components/DecalComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/BlendSpace.h"
#include "Animation/Skeleton.h"
#include "CanvasTypes.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Misc/App.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PreviewScene.h"
#include "RHI.h"
#include "Sound/SoundWaveProcedural.h"
#include "Styling/SlateBrush.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

namespace ArenaPreview
{
template<class T> T* Temporary()
{
    return NewObject<T>(GetTransientPackage(),NAME_None,RF_Transient);
}

// Cooked skeletons do not retain the editor's preview mesh.
USkeletalMesh* FindRig(USkeleton* Skeleton,UPhysicsAsset* Bodies)
{
    if (!Skeleton && !Bodies) return nullptr;
    const TCHAR* Paths[]={RelayRig::Primary,RelayRig::Alternate,TEXT("/Game/Rigs/Grip/SK_Glove_R"),RelayRig::CourierPackage};
    for (const TCHAR* Path:Paths)
    {
        auto* Mesh=LoadObject<USkeletalMesh>(nullptr,Path);
        if (!Mesh) continue;
        if (Bodies && Mesh->GetPhysicsAsset()==Bodies) return Mesh;
        if (Skeleton && Mesh->GetSkeleton()==Skeleton) return Mesh;
    }
    return nullptr;
}

// BC5 stores only X/Y. Decode the sampled channels once into a bounded
// display copy, without reading platform-specific bulk data or editing the asset.
UTexture2D* NormalPreview(UTexture2D* Source,UWorld* World)
{
    if (!Source->GetResource()) return Source;
    const float Scale=FMath::Min(1.f,1024.f/FMath::Max(Source->GetSizeX(),Source->GetSizeY()));
    const int32 W=FMath::Max(1,FMath::RoundToInt(Source->GetSizeX()*Scale));
    const int32 H=FMath::Max(1,FMath::RoundToInt(Source->GetSizeY()*Scale));
    auto* Scratch=Temporary<UTextureRenderTarget2D>();
    Scratch->InitCustomFormat(W,H,PF_B8G8R8A8,true);
    Scratch->UpdateResourceImmediate();
    auto* Surface=Scratch->GameThread_GetRenderTargetResource();
    FCanvas Canvas(Surface,nullptr,World,World->GetFeatureLevel());
    Canvas.DrawTile(0,0,W,H,0,0,1,1,FLinearColor::White,Source->GetResource(),false);
    Canvas.Flush_GameThread();
    TArray<FColor> Data;
    FReadSurfaceDataFlags Read(RCM_UNorm);
    Read.SetLinearToGamma(false);
    if (!Surface->ReadPixels(Data,Read) || Data.Num()!=W*H) return Source;
    for (FColor& P:Data)
    {
        const float X=P.R/127.5f-1.f,Y=P.G/127.5f-1.f;
        P.B=uint8(127.5f*(1.f+FMath::Sqrt(FMath::Max(0.f,1.f-X*X-Y*Y))));
        P.A=255;
    }
    auto* Copy=UTexture2D::CreateTransient(W,H,PF_B8G8R8A8,NAME_None,
        TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Data.GetData()),Data.Num()*sizeof(FColor)));
    if (!Copy) return Source;
    Copy->SRGB=true;
    Copy->UpdateResource();
    return Copy;
}
}

struct FArenaAssetPreview::FState
{
    explicit FState(UWorld* World):Host(World) {}
    ~FState() { StopAudio(); }

    TWeakObjectPtr<UWorld> Host;
    TWeakObjectPtr<UAudioComponent> Audio;
    TStrongObjectPtr<UObject> Selected;
    TStrongObjectPtr<UTexture> Display;
    TStrongObjectPtr<UAnimSequence> BaseClip;
    UDecalComponent* Decal=nullptr;
    FSlateBrush Visual;
    FString Note,Path;
    TArray<int16> Samples;
    int32 SampleRate=0;

    // FPreviewScene tracks its registered components through FGCObject. Reuse
    // the lights and capture between rows, releasing the subject each time.
    TUniquePtr<FPreviewScene> Stage;
    USceneCaptureComponent2D* Capture=nullptr;
    UPrimitiveComponent* Subject=nullptr;
    float Yaw=90,Pitch=7,Magnification=1,Distance=360;
    float Elapsed=0;
    bool bRunning=false;
    int32 FramesDue=0;

    void StopAudio()
    {
        if (auto* Player=Audio.Get()) Player->Stop();
        Audio.Reset();
    }

    void Clear()
    {
        StopAudio();
        Samples.Empty();
        SampleRate=0;
        Visual=FSlateBrush();
        Display.Reset();
        BaseClip.Reset();
        if (Decal)
        {
            Stage->RemoveComponent(Decal);
            Decal->DestroyComponent();
            Decal=nullptr;
        }
        if (Subject)
        {
            if (auto* FX=Cast<UNiagaraComponent>(Subject)) FX->DeactivateImmediate();
            Capture->ClearShowOnlyComponents();
            Stage->RemoveComponent(Subject);
            Subject->DestroyComponent();
            Subject=nullptr;
        }
        Selected.Reset();
        Path.Reset();
        Note.Reset();
        Elapsed=0;
        bRunning=false;
        FramesDue=0;
    }

    void Show(UTexture* Texture,int32 Width,int32 Height)
    {
        Display.Reset(Texture);
        Visual.DrawAs=ESlateBrushDrawType::Image;
        Visual.SetResourceObject(Texture);
        Visual.SetImageSize(FVector2f(Width,Height));
    }

    void AddLight(FVector Position,FLinearColor Color,float Strength)
    {
        auto* Lamp=ArenaPreview::Temporary<UPointLightComponent>();
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetCastShadows(false);
        Lamp->SetUseInverseSquaredFalloff(false);
        Lamp->SetAttenuationRadius(520);
        Lamp->SetLightFalloffExponent(2);
        Lamp->SetSourceRadius(38);
        Lamp->SetLightColor(Color);
        Lamp->SetIntensity(Strength);
        Stage->AddComponent(Lamp,FTransform(Position));
        Lamp->SetComponentTickEnabled(false);
    }

    void PrepareStage()
    {
        if (Stage) return;
        Stage=MakeUnique<FPreviewScene>(FPreviewScene::ConstructionValues()
            .SetEditor(false).SetTransactional(false).SetCreateDefaultLighting(false).SetForceMipsResident(false));
        AddLight({-144,187,190},{1.f,.88f,.74f},5.6f);
        AddLight({173,138,20},{.58f,.79f,1.f},2.8f);
        AddLight({90,-190,150},{.38f,.74f,1.f},7.4f);
        AddLight({-142,-100,-160},{.7f,.79f,1.f},1.6f);

        auto* Target=ArenaPreview::Temporary<UTextureRenderTarget2D>();
        Target->ClearColor=FLinearColor(.005f,.009f,.015f,1.f);
        Target->InitCustomFormat(1200,900,PF_B8G8R8A8,false);
        Target->UpdateResourceImmediate();
        Capture=ArenaPreview::Temporary<USceneCaptureComponent2D>();
        Capture->TextureTarget=Target;
        Capture->CaptureSource=SCS_FinalColorLDR;
        Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        Capture->bCaptureEveryFrame=false;
        Capture->bCaptureOnMovement=false;
        Capture->bAlwaysPersistRenderingState=false;
        Capture->bExcludeFromSceneTextureExtents=true;
        Capture->FOVAngle=35;
        auto& Flags=Capture->ShowFlags;
        Flags.SetFog(false);
        Flags.SetAtmosphere(false);
        Flags.SetSkyLighting(false);
        Flags.SetGlobalIllumination(false);
        Flags.SetReflectionEnvironment(false);
        Flags.SetScreenSpaceReflections(false);
        Flags.SetMotionBlur(false);
        Flags.SetTemporalAA(false);
        Flags.SetDepthOfField(false);
        Flags.SetBloom(false);
        Flags.SetLocalExposure(false);
        Capture->PostProcessBlendWeight=1;
        auto& PP=Capture->PostProcessSettings;
        PP.bOverride_AutoExposureMethod=true;
        PP.AutoExposureMethod=AEM_Manual;
        PP.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
        PP.AutoExposureApplyPhysicalCameraExposure=false;
        PP.bOverride_AutoExposureBias=true;
        PP.AutoExposureBias=0;
        PP.bOverride_ColorOffset=true;
        PP.ColorOffset=FVector4(.008,.014,.025,0);
        PP.bOverride_VignetteIntensity=true;
        PP.VignetteIntensity=.48f;
        Stage->AddComponent(Capture,FTransform::Identity);
        Capture->SetComponentTickEnabled(false);
    }

    void Frame(UPrimitiveComponent* Part,FBoxSphereBounds Bounds)
    {
        PrepareStage();
        Subject=Part;
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(false);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        const double Scale=80.0/FMath::Max(0.01,Bounds.SphereRadius);
        const FTransform Transform(FQuat::Identity,-Bounds.Origin*Scale,FVector(Scale));
        Stage->AddComponent(Part,Transform);
        Part->SetComponentTickEnabled(false);
        Capture->ShowOnlyComponent(Part);
        // Fit the longest horizontal dimension, leaving room to orbit.
        const FVector Extent=Bounds.BoxExtent*Scale;
        const double Span=FMath::Max(FMath::Max(Extent.X,Extent.Y),Extent.Z/.75);
        Distance=float(FMath::Clamp(Span*3.65+Extent.Y*.42,245.,395.));
        Show(Capture->TextureTarget,1200,900);
        FramesDue=2;
    }

    void Render()
    {
        const FVector Eye=FRotator(Pitch,Yaw,0).Vector()*(Distance/Magnification);
        Capture->SetWorldLocationAndRotation(Eye,(-Eye).Rotation());
        Capture->CaptureScene();
        --FramesDue;
    }

    void PreviewMesh(UStaticMesh* Mesh,UMaterialInterface* Surface=nullptr)
    {
        auto* Model=ArenaPreview::Temporary<UStaticMeshComponent>();
        Model->SetStaticMesh(Mesh);
        if (Surface) Model->SetMaterial(0,Surface);
        Frame(Model,Mesh->GetBounds());
        Note=Surface ? TEXT("Material on sphere") : TEXT("Static mesh");
    }

    void PreviewDecal(UMaterialInterface* Material)
    {
        auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
        if (!Cube) { Note=TEXT("Decal surface unavailable"); return; }
        PreviewMesh(Cube);
        Subject->SetWorldScale3D(FVector(1.67,.05,1.22));
        Distance=310;
        Decal=ArenaPreview::Temporary<UDecalComponent>();
        Decal->DecalSize=FVector(10,55,55);
        Decal->SetDecalMaterial(Material);
        Stage->AddComponent(Decal,FTransform(FRotator(0,-90,0),FVector(0,3,0)));
        Decal->SetComponentTickEnabled(false);
        Note=TEXT("Decal projected on card");
    }

    // Cooked aim offsets omit the editor preview pose. Sample their authored
    // ADS base and apply the mesh-space offsets on a local poseable mesh.
    void PoseAdditive(UPoseableMeshComponent* Model)
    {
        FMemMark Mark(FMemStack::Get());
        FCompactPose Base,Offset;
        Base.SetBoneContainer(&Model->RequiredBones);
        Offset.SetBoneContainer(&Model->RequiredBones);
        FBlendedCurve BaseCurve,OffsetCurve;
        BaseCurve.InitFrom(Model->RequiredBones);
        OffsetCurve.InitFrom(Model->RequiredBones);
        UE::Anim::FStackAttributeContainer BaseAttributes,OffsetAttributes;
        FAnimationPoseData BaseData(Base,BaseCurve,BaseAttributes);
        FAnimationPoseData OffsetData(Offset,OffsetCurve,OffsetAttributes);
        BaseClip->GetAnimationPose(BaseData,FAnimExtractContext(0.0));
        EAdditiveAnimationType Mode=AAT_RotationOffsetMeshSpace;
        if (auto* Space=Cast<UBlendSpace>(Selected.Get()))
        {
            FVector Low(0),High(0);
            for (const FBlendSample& Sample:Space->GetBlendSamples())
            {
                Low=Low.ComponentMin(Sample.SampleValue);
                High=High.ComponentMax(Sample.SampleValue);
            }
            const FVector Input=FMath::Lerp(Low,High,.5f+.48f*FMath::Sin(Elapsed*UE_HALF_PI));
            TArray<FBlendSampleData> Weights;
            int32 Cell=INDEX_NONE;
            Space->GetSamplesFromBlendInput(Input,Weights,Cell,true);
            if (Weights.IsEmpty()) return;
            Space->GetAnimationPose(Weights,FAnimExtractContext(0.0),OffsetData);
        }
        else if (auto* Montage=Cast<UAnimMontage>(Selected.Get()))
        {
            if (Montage->SlotAnimTracks.IsEmpty()) return;
            const auto& Track=Montage->SlotAnimTracks[0].AnimTrack;
            const FAnimSegment* Segment=Track.GetSegmentAtTime(Elapsed);
            if (!Segment || !Segment->GetAnimReference()) return;
            Mode=Segment->GetAnimReference()->GetAdditiveAnimType();
            Track.GetAnimationPose(OffsetData,FAnimExtractContext(double(Elapsed)));
        }
        else
        {
            auto* Seq=CastChecked<UAnimSequenceBase>(Selected.Get());
            Mode=Seq->GetAdditiveAnimType();
            Seq->GetAnimationPose(OffsetData,FAnimExtractContext(double(Elapsed)));
        }

        FAnimationRuntime::AccumulateAdditivePose(BaseData,OffsetData,1.f,Mode);
        for (FCompactPoseBoneIndex Bone:Base.ForEachBoneIndex())
            Model->BoneSpaceTransforms[Bone.GetInt()]=Base[Bone];
        Model->RefreshBoneTransforms();
    }

    bool PreviewAdditive(USkeletalMesh* Mesh,UAnimationAsset* Clip)
    {
        if (!Clip || !Clip->IsValidAdditive()) return false;
        const FString ClipPath=Clip->GetPathName();
        const TCHAR* BasePath=ClipPath.Contains(TEXT("Pistol")) ?
            TEXT("/Game/Characters/Mannequins/Anims/Pistol/MF_Pistol_Idle_ADS") :
            ClipPath.Contains(TEXT("Rifle")) ? TEXT("/Game/Characters/Mannequins/Anims/Rifle/MF_Rifle_Idle_ADS") :
            TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle");
        BaseClip.Reset(LoadObject<UAnimSequence>(nullptr,BasePath));
        if (!BaseClip.IsValid()) return false;
        auto* Model=ArenaPreview::Temporary<UPoseableMeshComponent>();
        Model->SetSkinnedAssetAndUpdate(Mesh);
        Frame(Model,Mesh->GetBounds());
        PoseAdditive(Model);
        bRunning=Clip->IsA<UBlendSpace>() || !ClipPath.Contains(TEXT("/Aim/"));
        Note=FString::Printf(TEXT("Additive on %s"),*BaseClip->GetName());
        return true;
    }

    void Pose()
    {
        if (auto* Additive=Cast<UPoseableMeshComponent>(Subject)) return PoseAdditive(Additive);
        auto* Model=CastChecked<USkeletalMeshComponent>(Subject);
        // Scrub the single node explicitly. Never play gameplay notifies,
        // advance the host world, or instantiate an animation blueprint.
        Model->SetPosition(Elapsed,false);
        Model->TickAnimation(0.f,false);
        Model->RefreshBoneTransforms();
        Model->MarkRenderDynamicDataDirty();
    }

    void PreviewRig(USkeletalMesh* Mesh,UAnimationAsset* Clip)
    {
        if (PreviewAdditive(Mesh,Clip)) return;
        auto* Model=ArenaPreview::Temporary<USkeletalMeshComponent>();
        Model->SetSkeletalMesh(Mesh);
        Model->SetAnimationMode(EAnimationMode::AnimationSingleNode);
        Model->SetDisablePostProcessBlueprint(true);
        Model->SetForcedLOD(1);
        Frame(Model,Mesh->GetBounds());
        if (!Clip)
        {
            Note=FString::Printf(TEXT("%s  /  Reference pose"),*Mesh->GetName());
            return;
        }
        Model->SetAnimation(Clip);
        if (auto* Blend=Cast<UBlendSpace>(Clip))
        {
            if (auto* Node=Model->GetSingleNodeInstance())
            {
                const FBlendParameter& Axis=Blend->GetBlendParameter(0);
                const FVector Input((Axis.Max+Axis.Min)*.5f,0,0);
                Node->SetBlendSpacePosition(Input);
                Node->UpdateBlendspaceSamples(Input);
            }
        }
        Model->SetPlayRate(0);
        Pose();
        bRunning=true;
        Note=FString::Printf(TEXT("Animation on %s"),*Mesh->GetName());
    }

    void StartBurst(UNiagaraComponent* FX)
    {
        FX->Activate(true);
        FX->SetComponentTickEnabled(false);
        FX->AdvanceSimulation(3,1.f/60.f);
        Elapsed=.05f;
    }

    void PreviewEffect(UNiagaraSystem* Effect)
    {
        auto* FX=ArenaPreview::Temporary<UNiagaraComponent>();
        FX->SetAutoActivate(false);
        FX->SetAutoDestroy(false);
        FX->SetForceSolo(true);
        FX->SetAsset(Effect);
        FX->SetVariableLinearColor(TEXT("User.Color"),{1.f,.58f,.22f,1.f});
        FX->SetVariableFloat(TEXT("Scale"),1.f);
        Frame(FX,FBoxSphereBounds(FVector::ZeroVector,FVector(80),80));
        StartBurst(FX);
        Note=TEXT("Particle system");
        bRunning=true;
    }

    void Animate(float Delta)
    {
        Elapsed+=Delta;
        if (auto* Clip=Cast<UAnimationAsset>(Selected.Get()))
        {
            const float Period=BaseClip.IsValid() && Clip->IsA<UBlendSpace>() ? 4.f : Clip->GetPlayLength();
            Elapsed=FMath::Fmod(Elapsed,FMath::Max(.01f,Period));
            Pose();
        }
        else if (auto* FX=Cast<UNiagaraComponent>(Subject))
        {
            if (Elapsed>=1.35f)
            {
                FX->DeactivateImmediate();
                StartBurst(FX);
            }
            else if (!FX->IsComplete()) FX->AdvanceSimulation(1,Delta);
        }
        FramesDue=FMath::Max(FramesDue,1);
    }

    bool HasAudio() const
    {
        return !Samples.IsEmpty() || Cast<USoundBase>(Selected.Get())!=nullptr;
    }

    void PlayAudio()
    {
        if (!Host.IsValid() || Host->bIsTearingDown) return;
        USoundBase* Sound=Cast<USoundBase>(Selected.Get());
        if (!Samples.IsEmpty())
        {
            auto* Wave=ArenaPreview::Temporary<USoundWaveProcedural>();
            Wave->SetSampleRate(SampleRate);
            Wave->NumChannels=1;
            Wave->Duration=float(Samples.Num())/SampleRate;
            Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
            Sound=Wave;
        }
        if (!Sound) return;
        Audio=UGameplayStatics::SpawnSound2D(Host.Get(),Sound,.7f);
        if (!Audio.IsValid()) Note=TEXT("Audio output unavailable");
        else if (!Samples.IsEmpty()) Audio->StopDelayed(Sound->Duration+.08f);
    }

    void Open(const FArenaAssetEntry& Item)
    {
        if (!Host.IsValid() || Host->bIsTearingDown) { Note=TEXT("World unavailable"); return; }
        const FString& Type=Item.Type;
        if (Type==TEXT("WAV"))
        {
            if (Item.Folder==TEXT("Audio/Announcer") &&
                ArenaAnnouncer::LoadClipPCM(FPaths::GetBaseFilename(Item.Path),Samples,SampleRate) && SampleRate>0)
            {
                Path=Item.Path;
                Note=FString::Printf(TEXT("Mono  /  %d Hz  /  %.2f s"),SampleRate,float(Samples.Num())/SampleRate);
            }
            else
            {
                Samples.Empty();
                Note=TEXT("Unsupported audio format or missing clip");
            }
            return;
        }

        // The bundled mannequin blueprints use Manny, except Procedural
        // which specifies Quinn. Display their rig without executing the graph.
        if (Item.Folder.StartsWith(TEXT("Characters/Mannequins/")) &&
            (Type==TEXT("AnimBlueprint") || Type==TEXT("ControlRigBlueprint") ||
             Type==TEXT("AnimBlueprintGeneratedClass") || Type==TEXT("ControlRigBlueprintGeneratedClass")))
        {
            if (!FApp::CanEverRender() || GUsingNullRHI) { Note=TEXT("Rendering unavailable"); return; }
            const TCHAR* Rig=Item.Name.StartsWith(TEXT("CR_Mannequin_Procedural")) ? RelayRig::Alternate : RelayRig::Primary;
            if (auto* Mesh=LoadObject<USkeletalMesh>(nullptr,Rig))
            {
                PreviewRig(Mesh,nullptr);
                Note=FString::Printf(TEXT("%s  /  %s reference only"),*Type,*Mesh->GetName());
                Path=Item.Path;
            }
            else Note=TEXT("Reference rig unavailable");
            return;
        }
        static const TSet<FString> Supported={
            TEXT("AimOffsetBlendSpace"),TEXT("AimOffsetBlendSpace1D"),
            TEXT("Texture2D"),TEXT("StaticMesh"),TEXT("SkeletalMesh"),TEXT("Skeleton"),TEXT("PhysicsAsset"),
            TEXT("AnimSequence"),TEXT("AnimMontage"),TEXT("AnimComposite"),TEXT("BlendSpace"),TEXT("BlendSpace1D"),
            TEXT("NiagaraSystem"),TEXT("Material"),TEXT("MaterialInstanceConstant"),TEXT("SoundWave"),TEXT("SoundCue")
        };
        if (!Supported.Contains(Type))
        {
            Note=FString::Printf(TEXT("No runtime preview for %s"),*Type);
            return;
        }
        if (!FApp::CanEverRender() || GUsingNullRHI) { Note=TEXT("Rendering unavailable"); return; }
        UObject* Object=LoadObject<UObject>(nullptr,*Item.Path);
        if (!Object) { Note=TEXT("Asset could not be loaded"); return; }
        Selected.Reset(Object);
        if (auto* Texture=Cast<UTexture2D>(Object))
        {
            const bool bNormal=Texture->CompressionSettings==TC_Normalmap;
            const int32 W=Texture->GetSizeX(),H=Texture->GetSizeY();
            Note=FString::Printf(TEXT("%s  /  %d x %d"),bNormal ? TEXT("Normal map") : TEXT("Texture"),W,H);
            Show(bNormal ? ArenaPreview::NormalPreview(Texture,Host.Get()) : Texture,W,H);
        }
        else if (auto* Static=Cast<UStaticMesh>(Object)) PreviewMesh(Static);
        else if (auto* Rig=Cast<USkeletalMesh>(Object)) PreviewRig(Rig,nullptr);
        else if (auto* Material=Cast<UMaterialInterface>(Object))
        {
            Note=TEXT("Sphere preview requires a surface material");
            if (Material->GetMaterial() && Material->GetMaterial()->MaterialDomain==MD_DeferredDecal)
                PreviewDecal(Material);
            else if (Material->GetMaterial() && Material->GetMaterial()->MaterialDomain==MD_Surface)
            {
                if (auto* Sphere=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")))
                    PreviewMesh(Sphere,Material);
                else Note=TEXT("Preview sphere unavailable");
            }
        }
        else if (auto* Effect=Cast<UNiagaraSystem>(Object)) PreviewEffect(Effect);
        else if (auto* Sound=Cast<USoundBase>(Object))
            Note=FString::Printf(TEXT("Audio  /  %.2f s"),Sound->GetDuration());
        else
        {
            auto* Clip=Cast<UAnimationAsset>(Object);
            auto* Skeleton=Clip ? Clip->GetSkeleton() : Cast<USkeleton>(Object);
            auto* Bodies=Cast<UPhysicsAsset>(Object);
            if (auto* Mesh=ArenaPreview::FindRig(Skeleton,Bodies)) PreviewRig(Mesh,Clip);
            else Note=TEXT("No compatible preview mesh installed");
        }
        if (Display.IsValid() || HasAudio()) Path=Object->GetPathName();
        else Selected.Reset();
    }
};

FArenaAssetPreview::FArenaAssetPreview(UWorld* World):State(MakeUnique<FState>(World)) {}
FArenaAssetPreview::~FArenaAssetPreview()=default;

void FArenaAssetPreview::Select(const FArenaAssetEntry& Entry)
{
    State->Clear();
    State->Open(Entry);
    Reset();
    if (State->Subject) State->Render();
}

const FSlateBrush* FArenaAssetPreview::Brush() const { return State->Display.IsValid() ? &State->Visual : nullptr; }
TConstArrayView<int16> FArenaAssetPreview::AudioSamples() const { return State->Samples; }
FString FArenaAssetPreview::Status() const { return State->Note; }
FString FArenaAssetPreview::LoadedPath() const { return State->Path; }
bool FArenaAssetPreview::CanOrbit() const { return State->Subject!=nullptr; }
bool FArenaAssetPreview::CanPlay() const
{
    if (const auto* Clip=Cast<UAnimationAsset>(State->Selected.Get()))
        return Clip->IsA<UBlendSpace>() || !State->Path.Contains(TEXT("/Aim/"));
    return State->HasAudio() || Cast<UNiagaraComponent>(State->Subject);
}
bool FArenaAssetPreview::Playing() const
{
    return State->bRunning || (State->Audio.IsValid() && State->Audio->IsPlaying());
}

void FArenaAssetPreview::TogglePlay()
{
    if (!CanPlay()) return;
    if (!State->HasAudio()) State->bRunning=!State->bRunning;
    else if (Playing()) State->StopAudio();
    else State->PlayAudio();
}

void FArenaAssetPreview::Orbit(float YawDeltaDegrees,float PitchDeltaDegrees)
{
    if (!CanOrbit()) return;
    State->Yaw=FRotator::NormalizeAxis(State->Yaw+YawDeltaDegrees);
    State->Pitch=FMath::Clamp(State->Pitch+PitchDeltaDegrees,-85.f,85.f);
    State->FramesDue=1;
}

void FArenaAssetPreview::Zoom(float Multiplier)
{
    if (CanOrbit())
    {
        State->Magnification=FMath::Clamp(State->Magnification*Multiplier,.5f,3.f);
        State->FramesDue=FMath::Max(1,State->FramesDue);
    }
    else if (Brush())
    {
        State->Magnification=FMath::Clamp(State->Magnification*Multiplier,1.f,12.f);
        const float Border=.5f-.5f/State->Magnification;
        State->Visual.SetUVRegion(FBox2f(FVector2f(Border,Border),FVector2f(1-Border,1-Border)));
    }
}

void FArenaAssetPreview::Reset()
{
    State->Yaw=90;
    State->Pitch=7;
    State->Magnification=1;
    Zoom(1);
}

void FArenaAssetPreview::Tick(float DeltaSeconds)
{
    if (!CanOrbit() || !State->Host.IsValid() || State->Host->bIsTearingDown) return;
    if (State->bRunning && DeltaSeconds>0) State->Animate(FMath::Min(DeltaSeconds,.1f));
    if (State->FramesDue>0) State->Render();
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "AssetCompilingManager.h"
#include "Components/SkyLightComponent.h"
#include "ContentStreaming.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Conversion/SaltRun.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "ShaderCompiler.h"

#include "ArenaActionPath.h"
#include "ArenaMechanism.h"
#include "ArenaMechanismProof.h"
#include "Misc/ScopeExit.h"

namespace ArenaGallery
{
struct FPart
{
    UStaticMesh* Mesh;
    FTransform Rest;
};
using FAssembly=TArray<FPart>;

// The receiver is always first. Resolve every other mesh before creating
// a scene proxy so its complete material set participates in the warmup.
static bool Assemble(FAutomationTestBase& Test,FAssembly& Out,const FString& Stock,const TCHAR* ActionFolder=nullptr)
{
    Out.Reset();
    auto Add=[&](const FString& Path,const FTransform& Rest=FTransform::Identity){
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
        if(!Test.TestNotNull(*Path,Mesh)) return false;
        Out.Add(FPart{Mesh,Rest});
        return true;
    };
    if(!Add(Stock)) return false;
    if(ActionFolder && !*ActionFolder) return true;
    const FString Name=FPaths::GetCleanFilename(Stock);
    const FString Main=ActionFolder?FString::Printf(TEXT("%s/%s_Action"),ActionFolder,*Name):ArenaActionPath(Name);
    if(!Add(Main)) return false;
    if(Stock==ArenaArcStock){
        using ArenaView::FMechanism;
        if(!Add(Main,FMechanism::ArcPose(FMechanism::Right,0.)) || !Add(ArenaArcNeedle)) return false;
    }
    if(Stock==ArenaMenderStock && !Add(ArenaMenderLower)) return false;
    if(Stock==ArenaSwiftStock && !Add(ArenaSwiftRight)) return false;
    return Test.TestEqual(*FString::Printf(TEXT("%s gallery part count"),*Name),Out.Num()-1,ArenaActionCount(Stock));
}

static void Warm(UStaticMesh* Mesh)
{
    Mesh->WaitForPendingInitOrStreaming();
    for(const FStaticMaterial& Slot:Mesh->GetStaticMaterials()){
        if(!Slot.MaterialInterface) continue;
        Slot.MaterialInterface->EnsureIsComplete();
        TArray<UTexture*> Textures;
        Slot.MaterialInterface->GetUsedTextures(Textures);
        for(UTexture* Tex:Textures){
            if(auto* Tex2D=Cast<UTexture2D>(Tex)){
                Tex2D->SetForceMipLevelsToBeResident(120.f);
                Tex2D->WaitForStreaming();
            }
        }
    }
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaGalleryAssemblyTest,"ModArena.Art.GalleryAssembly",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FArenaGalleryAssemblyTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Gallery world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Owner=World->SpawnActor<AActor>();
    if(!TestNotNull(TEXT("Gallery actor"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    auto* Shell=NewObject<UStaticMeshComponent>(Owner);
    Shell->SetupAttachment(Root);
    Shell->ComponentTags.Add(TEXT("ArenaCollector"));
    Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Shell->RegisterComponent();
    ArenaGallery::FAssembly Parts;
    for(const TCHAR* Stock:{ArenaMenderStock,ArenaSwiftStock,ArenaArcStock,TEXT("/Game/Pickups/Armory/SM_Weaver158"),TEXT("/Game/Pickups/Armory/SM_Injector158")}){
        if(!ArenaGallery::Assemble(*this,Parts,Stock)) return false;
        Shell->SetStaticMesh(Parts[0].Mesh);
        if(!ArenaView::FMechanism::Mount(Root,Shell,false,false) ||
           !TestTrue(TEXT("Complete mounted reference"),ArenaMechanismProof::Complete(Root))) return false;
        // Remove one exact match per child. This catches two left forks
        // even though the two sides deliberately reuse the same mesh.
        for(USceneComponent* Child:Root->GetAttachChildren()){
            auto* Mesh=Cast<UStaticMeshComponent>(Child);
            if(!Mesh) continue;
            const int32 Match=Parts.IndexOfByPredicate([&](const ArenaGallery::FPart& Part){
                return Mesh->GetStaticMesh()==Part.Mesh && Mesh->GetRelativeTransform().Equals(Part.Rest,.001);
            });
            if(!TestTrue(Stock,Match!=INDEX_NONE)) return false;
            Parts.RemoveAtSwap(Match);
        }
        TestTrue(TEXT("No gallery extras"),Parts.IsEmpty());
    }
    for(const TCHAR* Key:{TEXT("Frag"),TEXT("MIRV"),TEXT("Napalm"),TEXT("Detpack")}){
        const FString Stock=FString::Printf(TEXT("/Game/Pickups/Relay/Crew/SM_Crew_%s"),Key);
        if(!ArenaGallery::Assemble(*this,Parts,Stock,TEXT(""))) return false;
        TestTrue(*Stock,Parts.Num()==1 && Parts[0].Mesh->GetOutermost()->GetName()==Stock);
    }
    for(const TCHAR* Key:{TEXT("CrewConc158"),TEXT("CrewEMP158"),TEXT("CrewMIRV158"),TEXT("CrewNapalm158"),
        TEXT("CrewDetpipe158"),TEXT("SaltSmoke158"),TEXT("SaltFlash158"),TEXT("SaltC4158")}){
        const FString Stock=FString::Printf(TEXT("/Game/Pickups/Armory/SM_%s"),Key);
        if(!ArenaGallery::Assemble(*this,Parts,Stock,TEXT(""))) return false;
        TestTrue(*Stock,Parts.Num()==1 && Parts[0].Mesh->GetOutermost()->GetName()==Stock &&
            Parts[0].Mesh->GetMaterialIndex(TEXT("Ion"))!=INDEX_NONE);
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaRenderWeaponGallery,"ModArena.Art.RenderWeaponGallery",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FArenaRenderWeaponGallery::RunTest(const FString&)
{
    FString OutDir;
    if (!FParse::Value(FCommandLine::Get(),TEXT("WeaponGalleryOut="),OutDir) || OutDir.IsEmpty())
    {
        AddInfo(TEXT("Pass -WeaponGalleryOut=<dir> to export studio renders of weapons and equipment."));
        return true;
    }
    IFileManager::Get().MakeDirectory(*OutDir,true);

    struct FWeaponShot { const TCHAR* Mesh; const TCHAR* OutName; const TCHAR* Folder; const TCHAR* ActionFolder; double YawDeg; double PitchDeg; };
    static const FWeaponShot Shots[]={
        // Base Arena (Q3A inspired + mode variants)
        {TEXT("SM_Pulse158"),     TEXT("q3_pulse"),        nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Tide"),         TEXT("q3_tide"),         nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Nova"),         TEXT("q3_nova"),         nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Flux158"),         TEXT("q3_flux"),         nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Comet158"),        TEXT("q3_comet"),        nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Vortex158"),       TEXT("q3_vortex"),       nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Arc158"),          TEXT("q3_arc"),          nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Prism158"),        TEXT("q3_prism"),        nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Eclipse158"),      TEXT("q3_eclipse"),      nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_BFG10K"),       TEXT("q3_bfg10k"),       nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_LanceSleeve"),  TEXT("q3_lance"),        nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Glacier158"),   TEXT("q3_glacier"),      nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Rime158"),         TEXT("q3_rime"),         nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Surge158"),        TEXT("q3_surge"),        nullptr, nullptr, 74.0, 10.0},
        // Unreal Shooter / Circuit (UT99 inspired)
        {TEXT("SM_Duet158"),         TEXT("ut99_duet"),       nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Loop"),         TEXT("ut99_loop"),       nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Vault158"),        TEXT("ut99_vault"),      nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Chorus158"),       TEXT("ut99_chorus"),     nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Needle"),       TEXT("ut99_needle"),     nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Nexus"),        TEXT("ut99_nexus"),      nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Bloom"),        TEXT("ut99_bloom"),      nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Wisp158"),         TEXT("ut99_wisp"),       nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Crown"),        TEXT("ut99_crown"),      nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_ImpactHammer158"), TEXT("ut99_impacthammer"), nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Minigun158"),      TEXT("ut99_minigun"),    nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Translocator158"), TEXT("ut99_translocator"), nullptr, nullptr, 74.0, 10.0},
        // Modern Strike / SaltRun (CS 1.6 inspired)
        {TEXT("SM_Spark"),        TEXT("cs_spark"),        nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Wave"),         TEXT("cs_wave"),         nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_SaltPrism"),    TEXT("cs_saltprism"),    nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Skip158"),         TEXT("cs_skip"),         nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Reach158"),        TEXT("cs_reach"),        nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Fold158"),         TEXT("cs_fold"),         nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Chime158"),        TEXT("cs_chime"),        nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Knot158"),         TEXT("cs_knot"),         nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Veil158"),         TEXT("cs_veil"),         nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_M4A1S158"),        TEXT("cs_m4a1s"),        nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Deagle158"),       TEXT("cs_deagle"),       nullptr, nullptr, 74.0, 10.0},
        // Squad Fortress / Relay (Q3F / TFC inspired)
        {TEXT("SM_Swift158"),        TEXT("q3f_swift"),       nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Bastion158"),      TEXT("q3f_bastion"),     nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Mender158"),       TEXT("q3f_mender"),      nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Anchor158"),       TEXT("q3f_anchor"),      nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Kite158"),         TEXT("q3f_kite"),        nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Weaver158"),       TEXT("q3f_weaver"),      nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Flamethrower158"), TEXT("q3f_flamethrower"), nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Incendiary158"),   TEXT("q3f_incendiary"),  nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Tranquilizer158"), TEXT("q3f_tranquilizer"), nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_Wrench158"),       TEXT("q3f_wrench"),      nullptr, nullptr, 74.0, 10.0},
        {TEXT("SM_RailPistol158"),   TEXT("q3f_railpistol"),  nullptr, nullptr, 74.0, 10.0},
        // Wave 1 Relay Crew hero assemblies (live UE5 D3D12 verification)
        {TEXT("SM_Injector158"), TEXT("crew_medic"), nullptr, nullptr,  74.0, 10.0},
        {TEXT("SM_Weaver158"),       TEXT("crew_weaver"),            nullptr, nullptr, -74.0, 10.0},
        {TEXT("SM_Crew_EngineerPack"), TEXT("crew_engineerpack"),      TEXT("/Game/Pickups/Relay/Crew"), TEXT(""),                            74.0, 10.0},
        {TEXT("SM_Crew_Frag"),         TEXT("crew_frag"),              TEXT("/Game/Pickups/Relay/Crew"), TEXT(""), 74.0, 18.0},
        {TEXT("SM_CrewConc158"),       TEXT("crew_conc"),              TEXT("/Game/Pickups/Armory"), TEXT(""), 74.0, 18.0},
        {TEXT("SM_CrewMIRV158"),       TEXT("crew_mirv"),              TEXT("/Game/Pickups/Armory"), TEXT(""), 74.0, 18.0},
        {TEXT("SM_CrewEMP158"),        TEXT("crew_emp"),               TEXT("/Game/Pickups/Armory"), TEXT(""), 74.0, 18.0},
        {TEXT("SM_CrewNapalm158"),     TEXT("crew_napalm"),            TEXT("/Game/Pickups/Armory"), TEXT(""), 74.0, 18.0},
        {TEXT("SM_CrewDetpipe158"),    TEXT("crew_detpipe"),           TEXT("/Game/Pickups/Armory"), TEXT(""), 74.0, 18.0},
        {TEXT("SM_Crew_Detpack"),      TEXT("crew_detpack"),           TEXT("/Game/Pickups/Relay/Crew"), TEXT(""),                            74.0, 10.0},
        // Round 3 decal-facing Crew views (Screen_ECG, Pressure_Gauge, Caution back panel, Timer_Dial top)
        {TEXT("SM_Injector158"), TEXT("crew_medic_rear"), nullptr, nullptr, 155.0, 18.0},
        {TEXT("SM_Weaver158"),       TEXT("crew_weaver_rear"),       nullptr, nullptr,-152.0, 14.0},
        {TEXT("SM_Crew_EngineerPack"), TEXT("crew_engineerpack_back"), TEXT("/Game/Pickups/Relay/Crew"), TEXT(""),                           158.0, 12.0},
        {TEXT("SM_Crew_Detpack"),      TEXT("crew_detpack_top"),       TEXT("/Game/Pickups/Relay/Crew"), TEXT(""),                            65.0, 52.0},
        // Wave 2 CS 1.6 / SaltProps157 (6 multi-material 2K PBR props on studio slate)
        {TEXT("SM_Salt_HE"),           TEXT("salt_he"),                TEXT("/Game/Pickups/Salt/Props"), TEXT(""),                            74.0, 14.0},
        {TEXT("SM_SaltSmoke158"),      TEXT("salt_smoke"),             TEXT("/Game/Pickups/Armory"), TEXT(""),                               74.0, 12.0},
        {TEXT("SM_SaltFlash158"),      TEXT("salt_flash"),             TEXT("/Game/Pickups/Armory"), TEXT(""),                               74.0, 14.0},
        {TEXT("SM_Salt_Molotov"),      TEXT("salt_molotov"),           TEXT("/Game/Pickups/Salt/Props"), TEXT(""),                            74.0, 12.0},
        {TEXT("SM_SaltC4158"),         TEXT("salt_c4"),                TEXT("/Game/Pickups/Armory"), TEXT(""), 68.0, 26.0},
        {TEXT("SM_SaltC4158"),         TEXT("salt_c4_top"),            TEXT("/Game/Pickups/Armory"), TEXT(""), 58.0, 58.0},
        {TEXT("SM_Salt_DefuseKit"),    TEXT("salt_defusekit"),         TEXT("/Game/Pickups/Salt/Props"), TEXT(""),                            70.0, 24.0},
    };

    // Preload all static meshes, force texture mips resident, and flush shader/asset compilation
    // so PBR materials never fall back to the grey WorldGridMaterial checkerboard.
    TArray<ArenaGallery::FAssembly> Assemblies;
    Assemblies.Reserve(UE_ARRAY_COUNT(Shots));
    TSet<UStaticMesh*> Warmed;
    for (const FWeaponShot& Shot : Shots)
    {
        const TCHAR* BaseDir=Shot.Folder?Shot.Folder:TEXT("/Game/Pickups/Armory");
        const FString Stock=FString::Printf(TEXT("%s/%s"),BaseDir,Shot.Mesh);
        auto& Parts=Assemblies.AddDefaulted_GetRef();
        if (!ArenaGallery::Assemble(*this,Parts,Stock,Shot.ActionFolder)) return false;
        for (const auto& Part:Parts)
        {
            if (Warmed.Contains(Part.Mesh)) continue;
            ArenaGallery::Warm(Part.Mesh);
            Warmed.Add(Part.Mesh);
        }
    }
    FAssetCompilingManager::Get().FinishAllCompilation();
    if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation();
    IStreamingManager::Get().StreamAllResources(15.0f);
    FlushRenderingCommands();

    constexpr int32 Width=1280, Height=720;
    FPreviewScene Stage(FPreviewScene::ConstructionValues()
        // EditorPreview suppresses scene primitives when launched with -game.
        .SetEditor(false).SetTransactional(false).SetCreateDefaultLighting(true).SetForceMipsResident(true));
    Stage.SetLightDirection(FRotator(-28.f,132.f,0.f));
    Stage.SetLightBrightness(2.9f);
    Stage.SetLightColor(FColor(255,248,238));
    Stage.SetSkyBrightness(2.1f);
    if (Stage.SkyLight)
    {
        Stage.SkyLight->SetLightColor(FLinearColor(0.86f,0.91f,1.0f));
        Stage.SkyLight->RecaptureSky();
    }

    auto AddSoftbox=[&](FVector Pos,FLinearColor Color,float Intensity,float Radius){
        auto* Lamp=ArenaPreview::Temporary<UPointLightComponent>();
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetCastShadows(false);
        Lamp->SetUseInverseSquaredFalloff(false);
        Lamp->SetAttenuationRadius(650.f);
        Lamp->SetLightFalloffExponent(1.6f);
        Lamp->SetSourceRadius(Radius);
        Lamp->SetLightColor(Color);
        Lamp->SetIntensity(Intensity);
        Stage.AddComponent(Lamp,FTransform(Pos));
        Lamp->SetComponentTickEnabled(false);
    };
    AddSoftbox({-120,210,175},{1.f,.95f,.88f},7.2f,120.f);
    AddSoftbox({185,160,55},{.80f,.90f,1.f},5.5f,120.f);
    AddSoftbox({80,-210,165},{.66f,.86f,1.f},7.8f,110.f);
    AddSoftbox({-110,110,-170},{.82f,.87f,.96f},4.2f,110.f);
    AddSoftbox({0,235,0},{.90f,.93f,.98f},5.0f,140.f);

    auto* Target=ArenaPreview::Temporary<UTextureRenderTarget2D>();
    Target->RenderTargetFormat=RTF_RGBA8_SRGB;
    Target->ClearColor=FLinearColor(.055f,.068f,.088f,1.f);
    Target->InitAutoFormat(Width,Height);
    Target->UpdateResourceImmediate(true);

    auto* Capture=ArenaPreview::Temporary<USceneCaptureComponent2D>();
    Capture->TextureTarget=Target;
    Capture->CaptureSource=SCS_FinalColorLDR;
    Capture->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->bCaptureEveryFrame=false;
    Capture->bCaptureOnMovement=false;
    Capture->bAlwaysPersistRenderingState=true;
    Capture->bExcludeFromSceneTextureExtents=true;
    Capture->FOVAngle=32.f;
    auto& Flags=Capture->ShowFlags;
    Flags.SetFog(false);
    Flags.SetAtmosphere(false);
    Flags.SetSkyLighting(true);
    Flags.SetGlobalIllumination(false);
    Flags.SetReflectionEnvironment(true);
    Flags.SetScreenSpaceReflections(false);
    Flags.SetMotionBlur(false);
    Flags.SetTemporalAA(false);
    Flags.SetDepthOfField(false);
    Flags.SetBloom(true);
    Flags.SetLocalExposure(false);
    Capture->PostProcessBlendWeight=1.f;
    auto& PP=Capture->PostProcessSettings;
    PP.bOverride_AutoExposureMethod=true;
    PP.AutoExposureMethod=AEM_Manual;
    PP.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
    PP.AutoExposureApplyPhysicalCameraExposure=false;
    PP.bOverride_AutoExposureBias=true;
    PP.AutoExposureBias=.15f;
    PP.bOverride_BloomIntensity=true;
    PP.BloomIntensity=.45f;
    PP.bOverride_ColorOffset=true;
    PP.ColorOffset=FVector4(0,0,0,0);
    PP.bOverride_VignetteIntensity=true;
    PP.VignetteIntensity=.38f;
    Stage.AddComponent(Capture,FTransform::Identity);
    Capture->SetComponentTickEnabled(false);

    const double TanHalfX=FMath::Tan(FMath::DegreesToRadians(16.0));
    const double TanHalfY=TanHalfX*(double(Height)/double(Width));

    // Neutral dark-slate studio backdrop plane in ShowOnlyList so SCS_FinalColorLDR
    // renders a smooth studio slate behind dark metallic silhouettes instead of #000000.
    UStaticMesh* BackdropMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    UMaterialInterface* BackdropBase=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Pickups/Armory/Atelier/M_AF_Coat.M_AF_Coat"));
    UMaterialInstanceDynamic* BackdropMat=BackdropBase?UMaterialInstanceDynamic::Create(BackdropBase,GetTransientPackage()):nullptr;
    if (BackdropMat)
    {
        BackdropMat->SetVectorParameterValue(TEXT("Tint"),FLinearColor(0.14f,0.17f,0.21f,1.f));
        BackdropMat->SetScalarParameterValue(TEXT("Rough"),0.88f);
        BackdropMat->SetScalarParameterValue(TEXT("Metal"),0.0f);
    }

    int32 Rendered=0;
    for (int32 Index=0; Index<UE_ARRAY_COUNT(Shots); ++Index)
    {
        const FWeaponShot& Shot=Shots[Index];
        const auto& Parts=Assemblies[Index];

        const FVector CamDir=FRotator(Shot.PitchDeg,Shot.YawDeg,0.).Vector().GetSafeNormal();
        const FVector CamRight=(FVector::UpVector^CamDir).GetSafeNormal();
        const FVector CamUp=(CamDir^CamRight).GetSafeNormal();

        FBoxSphereBounds Bounds=Parts[0].Mesh->GetBounds();
        for (int32 I=1; I<Parts.Num(); ++I)
            Bounds=Bounds+Parts[I].Mesh->GetBounds().TransformBy(Parts[I].Rest);
        const double Scale=80.0/FMath::Max(0.01,Bounds.SphereRadius);
        const FTransform Xform(FQuat::Identity,-Bounds.Origin*Scale,FVector(Scale));
        TArray<UStaticMeshComponent*> Models;
        for (const auto& Part:Parts)
        {
            auto* Model=ArenaPreview::Temporary<UStaticMeshComponent>();
            Model->SetStaticMesh(Part.Mesh);
            if(FCString::Strcmp(Shot.Mesh,TEXT("SM_SaltC4158"))==0){
                const bool Armed=FCString::Strcmp(Shot.OutName,TEXT("salt_c4_top"))==0;
                ASaltRunState::SetCoreMarker(*Model,Armed,Armed,false);
            }
            Model->SetMobility(EComponentMobility::Movable);
            Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Model->SetCastShadow(false);
            Stage.AddComponent(Model,Part.Rest*Xform);
            Model->SetComponentTickEnabled(false);
            Models.Add(Model);
        }

        UStaticMeshComponent* Backdrop=nullptr;
        if (BackdropMesh && BackdropMat)
        {
            Backdrop=ArenaPreview::Temporary<UStaticMeshComponent>();
            Backdrop->SetStaticMesh(BackdropMesh);
            Backdrop->SetMaterial(0,BackdropMat);
            Backdrop->SetMobility(EComponentMobility::Movable);
            Backdrop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Backdrop->SetCastShadow(false);
            const FTransform BackXform(FRotationMatrix::MakeFromZ(CamDir).Rotator(),-CamDir*320.0,FVector(16.0,16.0,1.0));
            Stage.AddComponent(Backdrop,BackXform);
            Backdrop->SetComponentTickEnabled(false);
        }

        // Compute exact projected half-width, half-height, and depth for tight 16:9 studio framing.
        const FVector E=Bounds.BoxExtent*Scale;
        const double HalfW=FMath::Abs(CamRight.X)*E.X+FMath::Abs(CamRight.Y)*E.Y+FMath::Abs(CamRight.Z)*E.Z;
        const double HalfH=FMath::Abs(CamUp.X)*E.X+FMath::Abs(CamUp.Y)*E.Y+FMath::Abs(CamUp.Z)*E.Z;
        const double HalfD=FMath::Abs(CamDir.X)*E.X+FMath::Abs(CamDir.Y)*E.Y+FMath::Abs(CamDir.Z)*E.Z;
        const double Dist=FMath::Max((HalfW/0.78)/TanHalfX,(HalfH/0.78)/TanHalfY)+HalfD;
        const FVector Eye=CamDir*Dist;

        Capture->ClearShowOnlyComponents();
        if (Backdrop) Capture->ShowOnlyComponent(Backdrop);
        for (auto* Model:Models) Capture->ShowOnlyComponent(Model);
        Capture->SetWorldLocationAndRotation(Eye,(-Eye).Rotation());
        // First capture triggers any lazy scene-proxy shader requests; flush all compilation before final shot.
        Capture->CaptureScene();
        if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
        {
            GShaderCompilingManager->FinishAllCompilation();
            FAssetCompilingManager::Get().FinishAllCompilation();
        }
        IStreamingManager::Get().StreamAllResources(3.0f);
        FlushRenderingCommands();
        for (auto* Model:Models) Model->MarkRenderStateDirty();
        Stage.GetWorld()->SendAllEndOfFrameUpdates();
        Capture->CaptureScene();
        FlushRenderingCommands();

        TArray<FColor> Pixels;
        auto* Resource=Target->GameThread_GetRenderTargetResource();
        if (Resource && Resource->ReadPixels(Pixels) && Pixels.Num()==Width*Height)
        {
            // A valid GPU readback may contain just tonemapper dither or
            // the smooth studio plane. Require light and local detail.
            int32 Lit=0,Edges=0;
            for (int32 Y=Height/8; Y<7*Height/8; ++Y)
            {
                for (int32 X=Width/8; X<7*Width/8; ++X)
                {
                    const int32 K=Y*Width+X;
                    const FColor P=Pixels[K];
                    if (FMath::Max3(P.R,P.G,P.B)>=32) ++Lit;
                    auto Contrast=[P](FColor Q)
                    {
                        return FMath::Max3(FMath::Abs(int32(P.R)-Q.R),
                            FMath::Abs(int32(P.G)-Q.G),FMath::Abs(int32(P.B)-Q.B));
                    };
                    if (Contrast(Pixels[K-4])>=24 || Contrast(Pixels[K-4*Width])>=24) ++Edges;
                }
            }
            if (Lit<Width*Height/200 || Edges<Width*Height/2000)
            {
                AddError(FString::Printf(TEXT("Empty gallery frame %s (lit=%d edges=%d)"),Shot.OutName,Lit,Edges));
                return false;
            }
            const FString FilePath=OutDir/FString::Printf(TEXT("%s.bgra"),Shot.OutName);
            if (TUniquePtr<FArchive> Writer{IFileManager::Get().CreateFileWriter(*FilePath)})
            {
                Writer->Serialize(Pixels.GetData(),Pixels.Num()*sizeof(FColor));
                ++Rendered;
            }
        }
        else
        {
            AddError(FString::Printf(TEXT("ReadPixels failed for %s"),Shot.Mesh));
        }

        Capture->ClearShowOnlyComponents();
        if (Backdrop)
        {
            Stage.RemoveComponent(Backdrop);
            Backdrop->DestroyComponent();
        }
        for (auto* Model:Models)
        {
            Stage.RemoveComponent(Model);
            Model->DestroyComponent();
        }
    }
    UE_LOG(LogTemp,Display,TEXT("WEAPON_GALLERY_RENDERED count=%d"),Rendered);
    return TestEqual(TEXT("Rendered all weapon and crew studio shots"),Rendered,int32(UE_ARRAY_COUNT(Shots)));
}
#endif
