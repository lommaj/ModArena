#include "ArenaGear.h"
#include "Conversion/SaltPresentation.h"
#include "StreetMarket.h"
#include "GoreLab.h"
#include "ArenaBeamTrails.h"
#include "ArenaViewModel.h"
#include "ProceduralMeshComponent.h"
#include "ArenaMode.h"
#include "ArenaCatalog.h"
#include "ArenaVFX.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#if WITH_EDITOR
namespace ArenaReactionReel { void ObserveKnifePulse(const ACharacter* Source); }
namespace ArenaReactionReel { void ObserveChorus(const AArenaRunner* Hero,int32 Segments,float Distance); }
#endif

namespace ArenaPulseArt
{
enum class EPath:uint8 { Pulse,Trace,Contact,Beam,Arc,Field,Utility };
static EPath Path(ArenaCatalog::EForm Form,bool Alternate,bool Bounce=false)
{
    using F=ArenaCatalog::EForm;
    switch(Form){
    case F::Beam: case F::Sleeve: case F::Prism: return EPath::Beam;
    // Nexus never bounces. Its spare contact flag marks beam-triggered
    // combos, distinct from an alternate orb reaching a wall by itself.
    case F::Nexus: return Alternate && !Bounce?EPath::Field:EPath::Beam;
    case F::Arc: return EPath::Arc;
    case F::Chorus: return Alternate?EPath::Arc:EPath::Field;
    case F::Flux: case F::Knot: case F::Wrench: case F::ImpactHammer: return EPath::Contact;
    case F::Translocator: return EPath::Utility;
    case F::Comet: case F::Vortex: case F::Eclipse: case F::BFG10K:
    case F::Loop: case F::Vault: case F::Bloom: case F::Wisp: case F::Crown:
    case F::Courier: case F::Warden: case F::Mender: case F::Anchor:
        return EPath::Field; // Flight is drawn from authoritative snapshots.
    case F::Chime: case F::Veil:
        return Alternate?EPath::Utility:EPath::Trace;
    case F::Pulse: case F::Nova: case F::Minigun:
    case F::Tide: case F::Spark: case F::Wave: case F::M4A1S: case F::Deagle: case F::SaltPrism: case F::Skip:
    case F::Reach: case F::Fold: case F::Needle: case F::Duet:
    case F::Kite: case F::Weaver:
        return EPath::Trace;
    default:return EPath::Pulse;
    }
}
static bool Direct(EPath Type)
{
    return Type==EPath::Trace || Type==EPath::Beam || Type==EPath::Arc || Type==EPath::Pulse;
}

// Prefer exported socket geometry. Legacy collectors use the same calibrated
// local coordinate as their barrel flash. Weaver fires from the top port.
static FVector Bore(const UStaticMeshComponent* Part,ArenaCatalog::EForm Form)
{
    static const FName Socket(TEXT("Muzzle"));
    if(Form==ArenaCatalog::EForm::Weaver)
        return Part->GetComponentTransform().TransformPosition(ArenaView::Muzzle(Form)+FVector(0,0,3.91));
    return Part->DoesSocketExist(Socket)?Part->GetSocketLocation(Socket):
        Part->GetComponentTransform().TransformPosition(ArenaView::Muzzle(Form));
}

static const UStaticMeshComponent* WorldBarrel(const UProceduralMeshComponent* Mount,ArenaCatalog::EForm Form)
{
    if(!IsValid(Mount) || Mount->ComponentHasTag(TEXT("ArenaCollectorFallback"))) return nullptr;
    const FName Tag(Form==ArenaCatalog::EForm::Sleeve?TEXT("ArenaMechanism"):TEXT("ArenaCollector"));
    for(const USceneComponent* Child:Mount->GetAttachChildren()){
        const auto* Part=Cast<UStaticMeshComponent>(Child);
        if(IsValid(Part) && Part->ComponentHasTag(Tag) && Part->GetStaticMesh()) return Part;
    }
    return nullptr;
}

// Sample the viewing machine's posed copy, never the listen host's camera.
// Snapshot bots use a separate impact rig, keyed by the same ID as their flash.
static TFunction<FVector()> WorldOrigin(const AArenaState* State,const APlayerController* PC,
    const UProceduralMeshComponent* BotMount,int32 SourceId,ArenaCatalog::EForm Form,FVector Wire,FVector Sight,FVector End,bool bDuetLeft)
{
    if(!PC || SourceId==INDEX_NONE || FVector::DistSquared(Sight,End)<1.) return {};
    const AArenaRunner* Shooter=nullptr;
    if(!BotMount){
        for(const auto& Card:State->PlayerArray){
            if(!Card || Card->GetPlayerId()!=SourceId) continue;
            Shooter=Cast<AArenaRunner>(Card->GetPawn());
            if(!IsValid(Shooter) || PC->GetPawn()==Shooter || PC->GetViewTarget()==Shooter ||
               Shooter->Scorecard()!=Card.Get()) return {};
            break;
        }
        if(!Shooter) return {};
    }
    return [Pawn=TWeakObjectPtr<const AArenaRunner>(Shooter),Life=Shooter?Shooter->Wounds.Life:0,
            Bot=TWeakObjectPtr<const UProceduralMeshComponent>(BotMount),Form,SourceId,Wire,Sight,End,bDuetLeft]{
        const auto* Mount=Bot.Get();
        const auto* P=Pawn.Get();
        if(P){
            if(P->IsHidden() || P->Health<=0 || P->Frozen || P->Wounds.Life!=Life ||
               !P->Scorecard() || P->Scorecard()->GetPlayerId()!=SourceId) return Wire;
            const auto* Gear=P->FindComponentByClass<UArenaGear>();
            if(!Gear) return Wire;
            Mount=Form==ArenaCatalog::EForm::Duet && bDuetLeft?
                Gear->HeldDuetLeft():Gear->HeldFor(uint8(Form));
            if(!IsValid(Mount) || !Mount->IsAttachedTo(P->GetMesh())) return Wire;
        }
        const auto* B=WorldBarrel(Mount,Form);
        if(!B || !B->IsRegistered() || !B->IsVisible() || B->bHiddenInGame || B->bOnlyOwnerSee) return Wire;
        const FVector Tip=Bore(B,Form);
        if(Tip.ContainsNaN() || FVector::DistSquared(Tip,Wire)>150.*150. ||
           FVector::DistSquared(End,Tip)<1. || FVector::DotProduct(End-Tip,End-Sight)<=0.) return Wire;
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("RemoteReel")))
            UE_LOG(LogTemp,Display,TEXT("REMOTE origin id=%d life=%u delta=%.3f engine=%llu"),
                SourceId,uint32(Life),FVector::Distance(Tip,Wire),GFrameCounter);
#endif
        return Tip;
    };
}

// Lance carries its lip on moving jaws. Glacier's sliding plate is behind
// the fixed barrel. Resolve the visible bore once so the trail stays behind.
static FVector OwnerOrigin(const APlayerController* PC,const AArenaRunner* Viewer,int32 SourcePlayerId,
                          ArenaCatalog::EForm Form,FVector From,FVector Sight,FVector End,bool bDuetLeft=false)
{
    if(SourcePlayerId==INDEX_NONE || !Viewer || !Viewer->Scorecard() ||
       Viewer->Scorecard()->GetPlayerId()!=SourcePlayerId || !PC || PC->GetViewTarget()!=Viewer ||
       !Viewer->Eyes || Viewer->bCleanView || Viewer->Frozen || Viewer->Health<=0 || Viewer->GuidedMissileId!=0 || FVector::DistSquared(End,Sight)<1.) return From;
    const auto* Eye=Viewer->Eyes.Get();
    const auto* Part=Viewer->FiringCollector(uint8(Form),bDuetLeft);
    if(IsValid(Part) && Part->IsRegistered() && Part->IsVisible() && !Part->bHiddenInGame && Part->bOnlyOwnerSee &&
       Part->IsAttachedTo(Eye) && Part->FirstPersonPrimitiveType==EFirstPersonPrimitiveType::FirstPerson &&
       Part->GetStaticMesh()){
        // The camera component can still carry last frame's rotation when
        // input fires. Apply the current control rotation in camera space.
        const FVector Tip=Bore(Part,Form);
        const FVector Local=Eye->GetComponentTransform().InverseTransformPosition(Tip);
        const FRotator Facing=Eye->bUsePawnControlRotation && PC->GetPawn()==Viewer?
            PC->GetControlRotation().GetNormalized():Eye->GetComponentRotation();
        FMinimalViewInfo View;
        View.Location=Eye->GetComponentLocation();
        View.Rotation=Facing;
        View.Rotation.Pitch=FMath::Clamp(Facing.Pitch+Viewer->RecoilPitch,-89.,89.);
        View.FOV=Eye->FieldOfView;
        View.FirstPersonFOV=Eye->FirstPersonFieldOfView;
        View.FirstPersonScale=Eye->FirstPersonScale;
        const FVector Muzzle=View.TransformWorldToFirstPerson(View.Location+Facing.RotateVector(Local),false);
        if(!Muzzle.ContainsNaN() && FVector::DistSquared(End,Muzzle)>=1. &&
           FVector::DotProduct(End-Muzzle,End-Sight)>0. && FVector::DotProduct(End-Muzzle,View.Rotation.Vector())>0.)
            return Muzzle;
    }
    return From;
}
// The wire flag also represents a heavy trigger or alternate bullet.
static bool IsBlast(EPath Type, bool Burst)
{
    return Type==EPath::Field || (Burst && Type!=EPath::Trace && Type!=EPath::Contact && Type!=EPath::Utility);
}

static float GlintVisibility(double CameraDistance)
{
    return float(FMath::SmoothStep(130.,250.,CameraDistance));
}
#if WITH_EDITOR
static bool Audit()
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("PulseProof")) ||
        FParse::Param(FCommandLine::Get(),TEXT("CheckFirefight"));
    return Enabled;
}
static const TCHAR* Label(EPath Type)
{
    const TCHAR* Names[]={TEXT("pulse"),TEXT("trace"),TEXT("contact"),TEXT("beam"),TEXT("arc"),TEXT("field"),TEXT("utility")};
    return Names[int32(Type)];
}
#endif

// Resolve against the authoritative hit. A client may have no pane left
// by the time it receives the event, or be looking at a different prop.
static EArenaImpactSurface SurfaceOf(const AArenaState& State,const FHitResult* Hit)
{
    using E=EArenaImpactSurface;
    if(!Hit) return E::Unknown;
    if(!Hit->bBlockingHit || Cast<APawn>(Hit->GetActor()) || Cast<AImpactRig>(Hit->GetActor())) return E::None;
    if(State.Window && Hit->GetActor()==State.Window) return E::Glass;
    const auto* Part=Hit->GetComponent();
    if(!Part) return E::Unknown;
    if(Part->ComponentHasTag(TEXT("Wood"))) return E::Wood;
    if(Part->ComponentHasTag(TEXT("Glass"))) return E::Glass;
    if(Part->ComponentHasTag(TEXT("Metal"))) return E::Metal;
    if(Part->ComponentHasTag(TEXT("Concrete"))) return E::Concrete;
    // Environment::Surface builds MIDs from the same parents for both
    // Saltworks and imported maps. Rust (1) and corrugated sheet (5) are metal.
    auto* Mat=Part->GetMaterial(0);
    if(Mat){
        for(int32 I=0;I<State.Surfaces.Num();++I){
            auto* Parent=State.Surfaces[I].Get();
            if(Parent && Mat->IsDependent(Parent))
                return (I==1 || I==5)?E::Metal:E::Concrete;
        }
    }
    return E::Unknown;
}

// Preserve the multicast's original Salt and Surge style numbers. The
// other catalogs use their local indices. Only the active pack interprets
// that byte, so Relay's second role does not inherit Tide's fan effect.
static int32 Offset(const FString& Pack)
{
    return Pack=="salt"?9:Pack=="surge"?12:0;
}

static uint8 Encode(const FString& Pack,uint8 Origin,uint8 Equipped,int32 Kit)
{
    if(Pack=="arena" || Pack=="circuit" || Pack=="none") return Origin!=255?Origin:Equipped;
    const auto Items=ArenaCatalog::Rows(Pack);
    if(Pack=="relay"){
        const int32 RelayMax=Items.Num()+5; // Incendiary, Wrench, Knot, shotgun, injector
        if(Origin<RelayMax) return Origin;
        return uint8(Kit>=0 && Kit<RelayMax?Kit:0);
    }
    return uint8(Offset(Pack)+(Items.IsValidIndex(Kit)?Kit:0));
}

static const ArenaCatalog::FRow* Resolve(const FString& Pack,uint8 Style)
{
    // Non-playlist practice scenes use the base appearance.
    const auto Items=Pack=="none"?ArenaCatalog::Rows(TEXT("arena")):ArenaCatalog::Rows(Pack);
    const int32 Index=int32(Style)-Offset(Pack);
    if(Pack=="relay" && Index>=Items.Num()){
        const int32 Sub=Index-Items.Num();
        const auto Sidearms=ArenaCatalog::RelaySidearms();
        if(Sub==4 && Sidearms.Num()>2) return &Sidearms[2];
        if(Sub==0 && Sidearms.Num()>0) return &Sidearms[0];
        if(Sub==1 && Sidearms.Num()>1) return &Sidearms[1];
        if(Sub==2) return &ArenaCatalog::Rows(TEXT("salt"))[7]; // Spy knife (Knot)
        if(Sub==3) return &ArenaCatalog::Base[1]; // Shared backup Shotgun (Tide)
        return nullptr;
    }
    return Items.IsValidIndex(Index)?&Items[Index]:nullptr;
}
}

bool FArenaHeldFlash::IsBullet(ArenaCatalog::EForm Form,bool Alternate)
{
    return ArenaPulseArt::Path(Form,Alternate)==ArenaPulseArt::EPath::Trace;
}

// A bounded pool of short-lived, non-colliding marks. Clients animate a visual
// event from the already resolved endpoints. This code never queries the world.
struct FArenaPulseCloud
{
    // Every segment of a Chorus or Nexus effect shares the first posed
    // displacement. Weight each end by its distance from the fixed impact.
    struct FLink
    {
        TFunction<FVector()> Sample;
        FVector Initial,Delta=FVector::ZeroVector;
    };
    struct FMark
    {
        TSharedPtr<FLink> Link;
        double BeginWeight=0.,EndWeight=0.;
#if WITH_EDITOR
        FVector AuditOrigin=FVector::ZeroVector;
#endif
        TWeakObjectPtr<UStaticMeshComponent> Shape;
        TWeakObjectPtr<UMaterialInstanceDynamic> Paint;
        TFunction<FVector()> FirstOrigin;
        FVector Begin,End,Bend;
        FVector Expansion=FVector::ZeroVector;
        float Age=1,Duration=0,Length=0,Width=0,Glow=0,Clearance=0;
        bool Puff=false,Span=false,Shown=false,Debris=false,Bullet=false,StartAtBore=false;
    };
    FArenaBeamTrails Beams;
    FVector LastFoldOrigin=FVector::ZeroVector;
    uint64 LastFoldFrame=MAX_uint64;
    TArray<FMark> Marks;
    int32 Cursor=0;
    int32 Active=0;
    static constexpr int32 Limit=256;

    FMark& Add(AArenaState* State,FLinearColor Color,FVector Start,FVector Finish,FVector Curve,
             float Length,float Width,float Intensity,float Seconds,float Delay,bool Puff,bool Span=false,bool Debris=false,
             FVector Expansion=FVector::ZeroVector,bool Bullet=false)
    {
        int32 Index=Marks.IndexOfByPredicate([](const FMark& M){return M.Age>=M.Duration;});
        if(Index==INDEX_NONE){
            if(Marks.Num()<Limit) Index=Marks.AddDefaulted();
            else {Index=Cursor;Cursor=(Cursor+1)%Limit;}
        }
        auto& M=Marks[Index];
        M.FirstOrigin=nullptr;
        M.Link.Reset();
        if(!M.Shape.IsValid()){
            auto* Shape=NewObject<UStaticMeshComponent>(State);
            Shape->SetStaticMesh(Debris?State->Block:State->Sphere);
            Shape->SetMobility(EComponentMobility::Movable);
            Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Shape->SetGenerateOverlapEvents(false);
            Shape->SetCanEverAffectNavigation(false);
            Shape->SetVisibleInRayTracing(false);
            Shape->SetAffectDynamicIndirectLighting(false);
            Shape->SetCastShadow(false);
            Shape->SetVisibility(false);
            auto* Paint=UMaterialInstanceDynamic::Create(State->Alloy,Shape);
            Paint->SetScalarParameterValue(TEXT("Metal"),0);
            Paint->SetScalarParameterValue(TEXT("Rough"),.85f);
            Shape->SetMaterial(0,Paint);
            Shape->RegisterComponent();
            M.Shape=Shape;
            M.Paint=Paint;
        }
        M.Shape->SetVisibility(false);
        if(M.Debris!=Debris) M.Shape->SetStaticMesh(Debris?State->Block:State->Sphere);
        M.Debris=Debris;
        M.Bullet=Bullet;
        M.StartAtBore=false;
        M.Clearance=0;
        M.Paint->SetVectorParameterValue(TEXT("Tint"),Color);
        M.Begin=Start; M.End=Finish; M.Bend=Curve; M.Expansion=Expansion;
        M.Length=Length; M.Width=Width; M.Glow=Intensity; M.Puff=Puff; M.Span=Span; M.Shown=false;
        if(M.Age>=M.Duration) ++Active;
        M.Duration=Seconds;
        M.Age=-Delay;
        return M;
    }

    void GelSplash(AArenaState* State,FVector At,FVector Normal,bool Charged,bool Reduced,double Range)
    {
        // Short wet arcs instead of a flash at the point of contact.
        // A local stream keeps cosmetic variation out of the match RNG.
        FVector A,B;
        Normal.FindBestAxisVectors(A,B);
        FRandomStream Rand(GetTypeHash(At));
        const int32 Count=Reduced?3:Charged?12:8;
        const double Radius=FMath::Clamp(Range/220.,.12,1.);
        const double Scale=Radius*(Charged?1.18:1.);
        for(int32 I=0;I<Count;++I){
            const FVector Across=A*Rand.FRandRange(-1.f,1.f)+B*Rand.FRandRange(-1.f,1.f);
            const float Life=Rand.FRandRange(.12f,.25f);
            const FVector Origin=At+Normal*2.;
            const FVector Speed=Across*160.+Normal*Rand.FRandRange(60.f,130.f);
            const FVector Fall=FVector::UpVector*(490.*Life*Life);
            const float Width=Scale*Rand.FRandRange(1.4f,4.f);
            const FLinearColor Color=I%3?FLinearColor(.24f,.69f,.023f):FLinearColor(.55f,.91f,.09f);
            Add(State,Color,Origin,Origin+(Speed*Life-Fall)*Scale,Fall*(Scale*.25),
                Width*Rand.FRandRange(1.1f,2.2f),Width,Reduced?.14f:.45f,Life,0,true);
        }
    }

    // Dry debris uses narrow, tumbling box fragments. Even a heavy rifle
    // emits only a few short hot streaks, and only against confirmed metal.
    void BallisticImpact(AArenaState* State,FArenaNiagaraPool& FX,EArenaImpactSurface Surface,
                    FVector At,FVector N,float Power,bool Fan,bool First,bool Reduced)
    {
        using E=EArenaImpactSurface;
        if(Surface==E::None || N.IsNearlyZero()) return;
        const bool Metal=Surface==E::Metal, Wood=Surface==E::Wood, Glass=Surface==E::Glass;
        if(First && !Glass){
            const auto Dust=Wood?FLinearColor(.54f,.31f,.13f):
                Metal?FLinearColor(.30f,.32f,.34f):FLinearColor(.51f,.46f,.39f);
            FX.SpawnSmokePuff(State,At+N*4.,N,Dust,Power*(Metal?.38f:.68f),Reduced);
        }
        if(!State->Block || Surface==E::Unknown || (Reduced && (!First || Metal)) || (Metal && !First)) return;
        FVector U,V;
        N.FindBestAxisVectors(U,V);
        const int32 Count=Reduced?1:Metal?(Power>1.f?3:2):Fan?1:Glass?6:Power>1.f?5:3;
        const float Scale=FMath::Clamp(Power,.54f,1.2f);
        for(int32 I=0;I<Count;++I){
            const double Angle=2.4*I+FMath::FRandRange(-.8f,.8f);
            const FVector Side=U*FMath::Cos(Angle)+V*FMath::Sin(Angle);
            const float Life=FMath::FRandRange(.74f,1.f)*(Metal?.104f:Glass?.255f:Wood?.225f:.18f);
            const FVector Flight=(N*FMath::FRandRange(.4f,1.15f)+Side).GetSafeNormal()
                *Scale*FMath::FRandRange(9.f,Metal?24.f:34.f);
            const FVector Drop=FVector::UpVector*(490.*Life*Life);
            const FVector Start=At+N*2.;
            const auto Tint=Metal?FLinearColor(1.f,.56f,.15f):Glass?FLinearColor(.6f,.86f,.96f):
                Wood?FLinearColor(.62f,.32f,.095f):FLinearColor(.61f,.55f,.47f);
            const float Width=Metal?.27f:Wood?.58f:Glass?1.22f:.93f;
            const float Length=FMath::FRandRange(.68f,1.f)*(Metal?3.8f:Wood?5.f:Glass?3.95f:2.1f);
            Add(State,Tint,Start,Start+Flight-Drop,Drop*.25,Scale*Length,Scale*Width,
                Metal?1.55f:Glass?.24f:.08f,Life,0.f,true,false,true);
        }
    }

    // Fragment flights use the surface normal and gravity. Random speeds,
    // delays and lifetimes keep the blast front broken up at every distance.
    void Fragments(AArenaState* State,FVector At,FVector Normal,bool Rocket)
    {
        if(!State->Block) return;
        const FVector Origin=At+Normal*5.;
        for(int32 I=0; I<(Rocket?30:24); ++I){
            const bool Hot=(I%3)==0;
            FVector Dir=FMath::VRand();
            if((Dir|Normal)<0.) Dir=Dir.MirrorByVector(Normal);
            const float Life=FMath::FRandRange(.24f,.5f)*(Rocket?1.16f:1.f);
            const FVector Velocity=Dir*FMath::FRandRange(360.f,Rocket?1060.f:865.f);
            const FVector Drop=FVector::UpVector*(490.*Life*Life);
            const auto Color=Hot?FLinearColor(1.f,.29f,.055f):FLinearColor(.19f,.15f,.12f);
            const float Width=Hot?.68f:FMath::FRandRange(1.1f,2.6f);
            Add(State,Color,Origin,Origin+Velocity*Life-Drop,Drop*.25,
                Hot?5.f:Width*1.8f,Width,Hot?2.2f:.22f,Life,FMath::FRandRange(0.f,.045f),false,false,true);
        }
    }

    void Variant(AArenaState* State,FArenaNiagaraPool* FX,const ArenaCatalog::FRow& Item,
                 FVector From,FVector End,FVector Normal,EArenaImpactSurface Surface,bool Reduced,
                 TFunction<FVector()> FirstOrigin={})
    {
        using F=ArenaCatalog::EForm;
        using E=FArenaBeamTrails::EStyle;
        const bool Frost=Item.Form==F::Frost, Surge=Item.Form==F::Surge;
        // Resolve the shooter's rail even when previewing another playlist.
        const bool Glacier=Item.Form==F::Beam && FCString::Strcmp(Item.Action,TEXT("glacier"))==0;
        const bool Ice=Frost || Glacier;
        const auto Tint=Ice?FLinearColor(.18f,.83f,1.f):Surge?FLinearColor(.34f,1.f,.07f):FLinearColor(.38f,.63f,1.f);
        const FVector Axis=End-From,Forward=Axis.GetSafeNormal(),N=Normal.GetSafeNormal();
        const float Distance=Axis.Size();
        const bool Wall=Surface!=EArenaImpactSurface::None && Surface!=EArenaImpactSurface::Glass && !N.IsNearlyZero();
        FVector A,B;
        Forward.FindBestAxisVectors(A,B);
        float Travel=0.f;
        if(Frost){
            Travel=FMath::Clamp(.038f+Distance*.000024f,.042f,.095f);
            for(int32 I=0;I<(Reduced?1:3);++I){
                const FVector Bend=Reduced?FVector::ZeroVector:A.RotateAngleAxis(120.*I,Forward)*FMath::Min(8.f,Distance*.03f);
                Add(State,I==1?FLinearColor(.8f,.96f,1.f):Tint,From,End,Bend,
                    FMath::Min(Distance*.22f,22.f),I?2.f:3.f,Reduced?1.3f:5.f,Travel,0,false,false,true).FirstOrigin=FirstOrigin;
            }
            if(FX && !Reduced && Distance>160.f){
                const int32 Puffs=FMath::Clamp(FMath::CeilToInt(Distance/300.f),1,5);
                for(int32 I=1;I<=Puffs;++I)
                    FX->SpawnSmokePuff(State,From+Axis*(double(I)/(Puffs+1)),-Forward,Tint,.53f,false);
            }
        }else if(Reduced){
            auto& Span=Add(State,Tint,From,End,FVector::ZeroVector,Distance,1.4f,2.f,Surge?.08f:.22f,0,false,true);
            Span.FirstOrigin=MoveTemp(FirstOrigin);
        }else{
            Beams.Fire(State,From,End,Wall?N:FVector::ZeroVector,Surge?E::Surge:Glacier?E::Glacier:E::Lance,MoveTemp(FirstOrigin));
        }
        if(N.IsNearlyZero()) return;
        if(FX){
            FX->SpawnImpact(State,End,N,Tint,Glacier?1.35f:.8f,Reduced);
            if(!Reduced && Wall && !Ice && !Surge) FX->StampScorch(State,End,N,22.f);
        }
        if(Reduced) return;
        N.FindBestAxisVectors(A,B);
        const int32 Count=Glacier?14:Surge?12:Frost?7:6;
        const FVector Start=End+N*2.;
        for(int32 I=0;I<Count;++I){
            const double Angle=I*2.4;
            const FVector Side=A*FMath::Cos(Angle)+B*FMath::Sin(Angle);
            const float Life=(Ice?.24f:.14f)*(.72f+.11f*(I%5));
            const FVector Drop=FVector::UpVector*(490.*Life*Life);
            const FVector Reach=(Side+N*(.25+.21*(I%4))).GetSafeNormal()*
                ((Glacier?72.:Surge?55.:34.)*(.68+.10*(I%6)));
            Add(State,I%3?Tint:FMath::Lerp(Tint,FLinearColor::White,.65f),Start,Start+Reach-Drop,Drop*.25,
                Ice?8.f:10.f,Ice?2.4f:.7f,Ice?4.f:6.f,Life,Travel,true,false,Ice);
        }
    }

    void Update(float Dt,bool Stop)
    {
        Beams.Update(Dt,Stop);
        if(!Active) return;
        TOptional<FVector> Eye;
        for(auto& M:Marks){
            if(M.Age>=M.Duration) continue;
            // Both Rail Pistol strands must first draw on the final posed
            // muzzle, including when a low frame rate exceeds their lifetime.
            // Resume normal flight on the next update, detached from the gun.
            M.Age=Stop?M.Duration:M.StartAtBore && !M.Shown?0.f:M.Age+Dt;
            // Even a single long frame may not swallow a new cosmetic event.
            if(!Stop && !M.Shown && M.Age>=M.Duration) M.Age=M.Duration*.5f;
            if(M.Age>=M.Duration || !M.Shape.IsValid() || !M.Paint.IsValid()){
                M.FirstOrigin=nullptr;
                M.Link.Reset();
                if(M.Shape.IsValid()) M.Shape->SetVisibility(false);
                M.Age=M.Duration;
                --Active;
                continue;
            }
            if(M.Link){
                auto& Link=*M.Link;
                if(Link.Sample){
                    Link.Delta=Link.Sample()-Link.Initial;
                    Link.Sample=nullptr;
                }
                M.Begin+=Link.Delta*M.BeginWeight;
                M.End+=Link.Delta*M.EndWeight;
                if(M.BeginWeight!=M.EndWeight) M.Length=FVector::Distance(M.Begin,M.End);
                M.Link.Reset();
            }
            if(M.Age<0) continue;
            // Reduced motion still kicks the camera rig. Rebase the simplified
            // span once after that pose update, then leave it in world space.
            if(M.FirstOrigin){
                const FVector From=M.FirstOrigin();
                M.FirstOrigin=nullptr;
                if(!From.ContainsNaN() && FVector::DistSquared(M.End,From)>=1.){
                    // Keep the short bullet glint short and preserve its
                    // downrange clearance while rotating about the real hit.
#if WITH_EDITOR
                    M.AuditOrigin=From;
#endif
                    const double Half=M.Bullet?M.Length*.5:0.;
                    const FVector Hit=M.End+(M.End-M.Begin).GetSafeNormal()*Half;
                    const FVector Direction=(Hit-From).GetSafeNormal();
                    if(FVector::Distance(Hit,From)>M.Clearance+2.*Half){
                        M.Begin=From+Direction*(M.Clearance+Half);
                        M.End=Hit-Direction*Half;
                        if(M.Span) M.Length=FVector::Distance(M.Begin,M.End);
                    }else{
                        M.Shape->SetVisibility(false);
                        M.Age=M.Duration;
                        --Active;
                        continue;
                    }
                }
            }
            const float T=M.Age/M.Duration;
            const float U=M.Puff?1-FMath::Square(1-T):T;
            const FVector Axis=M.End-M.Begin;
            const FVector Pos=M.Span?M.Begin+Axis*.5+M.Expansion*U:M.Begin+Axis*U+M.Bend*(4*U*(1-U));
            const float SpanLength=M.Expansion.IsZero()?M.Length:M.Length*(1.f+U);
            const FVector Tangent=Axis+M.Bend*(4-8*U);
            float Size=M.Puff?FMath::Sin(PI*(.12f+.88f*T)):(1-.42f*T);
            // Incoming fire can pass within centimetres of the camera. A short
            // glint there would cover the entire screen, especially in a fan.
            if(M.Bullet && FApp::CanEverRender() && !GUsingNullRHI){
                if(!Eye.IsSet()){
                    if(auto* PC=M.Shape->GetWorld()->GetFirstPlayerController()){
                        FVector View;
                        FRotator Facing;
                        PC->GetPlayerViewPoint(View,Facing);
                        Eye=View;
                    }
                }
                if(Eye.IsSet()){
                    const float Visibility=ArenaPulseArt::GlintVisibility(FVector::Dist(Eye.GetValue(),Pos));
                    if(Visibility<=0.f){
                        M.Shape->SetVisibility(false);
                        M.Shown=true;
                        continue;
                    }
                    Size*=Visibility;
                }
            }
            const float Fade=1-T;
            M.Paint->SetScalarParameterValue(TEXT("Glow"),M.Glow*Fade);
            FRotator Rotation=Tangent.Rotation();
            if(M.Debris && !M.Bullet && M.Glow<1.f) Rotation+=FRotator(185.*T,0.,520.*T);
            M.Shape->SetWorldTransform(FTransform(Rotation,Pos,
                FVector(M.Span?SpanLength:M.Length*Size,M.Width*Size,M.Width*Size*(M.Debris?.44:1.))*.01f));
            if(!M.Shape->IsVisible()) M.Shape->SetVisibility(true);
#if WITH_EDITOR
            if(!M.Shown && ArenaPulseArt::Audit() && !M.Puff){
                const float Extent=M.Shape->GetComponentScale().X*100;
                const bool Valid=M.Shape->IsRegistered() && M.Shape->IsVisible() &&
                    M.Shape->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                    (!M.Span || (FMath::Abs(Extent-Axis.Size())<.01 && M.Shape->GetComponentLocation().Equals((M.Begin+M.End)*.5,.01)));
                if(M.Bullet && M.Clearance>0.f){
                    const auto& O=M.AuditOrigin;
                    UE_LOG(LogTemp,Display,TEXT("PULSE_DRAW span=0 length=%.2f path=%.2f valid=%d origin=%.4f,%.4f,%.4f begin=%.4f,%.4f,%.4f end=%.4f,%.4f,%.4f"),
                        Extent,Axis.Size(),Valid,O.X,O.Y,O.Z,M.Begin.X,M.Begin.Y,M.Begin.Z,M.End.X,M.End.Y,M.End.Z);
                }else{
                    UE_LOG(LogTemp,Display,TEXT("PULSE_DRAW span=%d length=%.2f path=%.2f valid=%d"),M.Span,Extent,Axis.Size(),Valid);
                }
                if(M.Span && FParse::Param(FCommandLine::Get(),TEXT("RemoteReel"))){
                    const auto& Shape=M.Shape->GetComponentTransform();
                    const auto Head=Shape.TransformPosition(FVector(-50,0,0));
                    const auto Tail=Shape.TransformPosition(FVector(50,0,0));
                    UE_LOG(LogTemp,Display,TEXT("REMOTE draw span=1 start=%.5f,%.5f,%.5f end=%.5f,%.5f,%.5f engine=%llu"),
                        Head.X,Head.Y,Head.Z,Tail.X,Tail.Y,Tail.Z,GFrameCounter);
                }
            }
#endif
            M.Shown=true;
        }
    }
};

void UArenaGearPool::UpdatePulseArt(float Dt,bool Stop)
{
    // A fan emits several contacts within one simulation step. One RPC per
    // lane can exceed the engine's per-update multicast allowance. Send one
    // compact batch per tick, bounded to three batches at peak demand.
    if(Stop){
#if WITH_EDITOR
        if(PendingPulses.Num() && ArenaPulseArt::Audit())
            UE_LOG(LogTemp,Display,TEXT("PULSE_CANCEL count=%d"),PendingPulses.Num());
#endif
        PendingPulses.Reset();
    }
    if(!PendingPulses.IsEmpty()){
        constexpr int32 BatchLimit=16;
#if WITH_EDITOR
        if(ArenaPulseArt::Audit()) UE_LOG(LogTemp,Display,TEXT("PULSE_BATCH count=%d pending=%d"),
            FMath::Min(BatchLimit,PendingPulses.Num()),PendingPulses.Num());
#endif
        if(PendingPulses.Num()<=BatchLimit){
            ShowPulses(PendingPulses);
            PendingPulses.Reset();
        }else{
            const TArray<FArenaPulseEvent> Batch(PendingPulses.GetData(),BatchLimit);
            ShowPulses(Batch);
            PendingPulses.RemoveAt(0,BatchLimit,EAllowShrinking::No);
        }
        GetOwner()->ForceNetUpdate();
    }
    if(NiagaraFX) NiagaraFX->Update(Dt,Stop);
    FArenaNiagaraPool::UpdateSharedForState(Cast<AArenaState>(GetOwner()),Dt,Stop);
    if(!Pulses) return;
#if WITH_EDITOR
    const bool Had=Pulses->Active!=0;
#endif
    Pulses->Update(Dt,Stop);
#if WITH_EDITOR
    if(Had && !Pulses->Active && ArenaPulseArt::Audit()){
        int32 Visible=0;
        for(const auto& Mark:Pulses->Marks) if(Mark.Shape.IsValid() && Mark.Shape->IsVisible()) ++Visible;
        UE_LOG(LogTemp,Display,TEXT("PULSE_CLEAR visible=%d pool=%d stop=%d"),Visible,Pulses->Marks.Num(),Stop);
    }
#endif
}

void UArenaGearPool::PresentPulse(ACharacter* Source,FVector From,FVector End,FVector Normal,bool Burst,uint8 Origin,bool Bounce,const FHitResult* Contact)
{
    if(!Source || !Source->HasAuthority()) return;
#if WITH_EDITOR
    ArenaReactionReel::ObserveKnifePulse(Source);
#endif
    auto* S=Cast<AArenaState>(GetOwner());
    if(!S || S->bLobbyOpen || S->Winner>=0) return;
    const auto Surface=ArenaPulseArt::SurfaceOf(*S,Contact);
    const auto* Gear=Source->FindComponentByClass<UArenaGear>();
    // Capture the source's role at contact. The viewer can be another
    // player, and a delayed base effect may predate an equipment switch.
    const uint8 Style=ArenaPulseArt::Encode(ArenaCatalog::Profile(S),Origin,
        Gear?Gear->ConfirmedSlot():0,ArenaCatalog::Kit(Cast<AArenaRunner>(Source)));
    // Use the visible third-person barrel when the current attachment
    // matches this shot. Dedicated servers and first person retain the
    // resolved fallback. Never move the hit or re-run the trace.
    const auto* Row=ArenaPulseArt::Resolve(ArenaCatalog::Profile(S),Style);
    // Use the original sight line, even if a penetrating shot continued
    // from the far side of cover. A zero-length entry chip is not a shot.
    const FVector Sight=From;
    const auto Type=Row?ArenaPulseArt::Path(Row->Form,Burst,Bounce):ArenaPulseArt::EPath::Utility;
    if(ArenaPulseArt::Direct(Type) && !S->ActiveFalls.IsEmpty() && FVector::DistSquared(Sight,End)>=1.)
        S->TraceRemains(Sight,End);
    if((Type==ArenaPulseArt::EPath::Beam || Type==ArenaPulseArt::EPath::Arc || Type==ArenaPulseArt::EPath::Pulse) &&
       Source->IsA<AArenaRunner>() && (Origin==255 || Row->Form==ArenaCatalog::EForm::Prism))
        From+=Source->GetControlRotation().RotateVector({45,17,-16});
    if(Row && (Row->Form==ArenaCatalog::EForm::Arc || Row->Form==ArenaCatalog::EForm::Prism ||
       Row->Form==ArenaCatalog::EForm::Beam || Row->Form==ArenaCatalog::EForm::Sleeve ||
       Row->Form==ArenaCatalog::EForm::Frost || Row->Form==ArenaCatalog::EForm::Surge) &&
       Gear && Gear->Attachment.IsValid() && Gear->Worn==uint8(Row->Form) &&
       !Source->IsLocallyControlled() && !Gear->Attachment->ComponentHasTag(TEXT("ArenaCollectorFallback"))){
        const FVector Tip=Gear->Attachment->GetComponentTransform().TransformPosition(ArenaView::Muzzle(Row->Form));
        if(FVector::DistSquared(Tip,From)<150.*150. && FVector::DotProduct(End-Tip,End-From)>0) From=Tip;
    }
    // A close hit may be nearer than the fallback muzzle. Never render
    // a beam backwards or extend a zero-length entry mark into a shot.
    if(From!=Sight && (FVector::DistSquared(End,From)<1. || FVector::DotProduct(End-From,End-Sight)<=0.)) From=Sight;
    // Sentry fire originates at the turret. Unlike a player rail pistol
    // it has no shot contact record. Do not rebase it onto its builder.
    int32 SourcePlayerId=INDEX_NONE;
    if(ArenaPulseArt::Direct(Type) && FVector::DistSquared(Sight,End)>=1. &&
       (Row->Form!=ArenaCatalog::EForm::RailPistol || Contact)){
        if(const auto* Runner=Cast<AArenaRunner>(Source)){
            if(Runner->Scorecard()) SourcePlayerId=Runner->Scorecard()->GetPlayerId();
        }else if(const auto* Mode=GetWorld()->GetAuthGameMode<AArenaMode>()){
            const int32 Index=Mode->Guides.IndexOfByKey(Source);
            if(Index!=INDEX_NONE) SourcePlayerId=AArenaState::BotId(Index);
        }
    }
    // Capture once per shot. The audio multicast can be dropped, and several
    // glints can first become visible after a later wrist has already fired.
    const bool bDuetLeft=Row && Row->Form==ArenaCatalog::EForm::Duet && Gear && Gear->CommittedDuetLeft();
    if(PendingPulses.Num()>=48){
#if WITH_EDITOR
        if(ArenaPulseArt::Audit()) UE_LOG(LogTemp,Display,TEXT("PULSE_DROP full=48"));
#endif
        if(S->GetNetMode()==NM_ListenServer) ShowPulse(From,End,Normal,Style,Burst,nullptr,Bounce,Surface,Sight-From,SourcePlayerId,bDuetLeft);
        return;
    }
#if WITH_EDITOR
    if(ArenaPulseArt::Audit()) UE_LOG(LogTemp,Display,TEXT("PULSE_SEND style=%d alt=%d distance=%.1f contact=%d dedicated=%d cloud=%d xyz=%.2f,%.2f,%.2f,%.2f,%.2f,%.2f"),
        Style,Burst,FVector::Distance(From,End),!Normal.IsNearlyZero(),S->GetNetMode()==NM_DedicatedServer,Pulses.IsValid(),
        From.X,From.Y,From.Z,End.X,End.Y,End.Z);
#endif
    // Solo and listen-host feedback is immediate and is never replayed locally.
    if(S->GetNetMode()!=NM_DedicatedServer) ShowPulse(From,End,Normal,Style,Burst,nullptr,Bounce,Surface,Sight-From,SourcePlayerId,bDuetLeft);
    if(S->HasAuthority() && S->GetNetMode()!=NM_Standalone){
        auto& Event=PendingPulses.AddDefaulted_GetRef();
        Event.From=From;
        Event.SightOffset=Sight-From;
        Event.SourcePlayerId=SourcePlayerId;
        Event.bDuetLeft=bDuetLeft;
        Event.End=End;
        Event.Normal=Normal;
        Event.Style=Style;
        Event.Burst=Burst;
        Event.Bounce=Bounce;
        Event.Surface=Surface;
    }
}

void UArenaGearPool::ShowPulses_Implementation(const TArray<FArenaPulseEvent>& Events)
{
    if(GetOwner()->GetNetMode()!=NM_Client) return;
    for(const auto& E:Events) ShowPulse(E.From,E.End,E.Normal,E.Style,E.Burst,nullptr,E.Bounce,E.Surface,E.SightOffset,E.SourcePlayerId,E.bDuetLeft);
}

bool UArenaGearPool::EmitProjectileTrail(FVector At,FVector BackwardDir,FLinearColor Tint,float Scale)
{
    auto* State=Cast<AArenaState>(GetOwner());
    if(!State || State->GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender()) return false;
    const auto* PC=GetWorld()?GetWorld()->GetFirstPlayerController():nullptr;
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const bool Reduced=Viewer && (Viewer->bReduced || Viewer->EffectsPreset==0);
    if(Reduced) return false;
    // Bright orange-gold molten Flak embers use glowing streak marks instead of dull grey smoke puffs!
    if(Tint.R>0.9f && Tint.G>0.55f && Tint.B<0.35f){
        if(!Pulses) Pulses=MakeShared<FArenaPulseCloud>();
        const FVector Spread=BackwardDir*FMath::FRandRange(18.,44.)+FVector(FMath::FRandRange(-8.,8.),FMath::FRandRange(-8.,8.),FMath::FRandRange(-6.,10.));
        Pulses->Add(State,FLinearColor(1.f,FMath::FRandRange(.62f,.94f),.18f),At,At+Spread,FVector(0,0,-8.),4.8f*Scale,1.1f*Scale,22.f,FMath::FRandRange(.08f,.16f),0,true);
        return true;
    }
    if(!NiagaraFX) NiagaraFX=MakeShared<FArenaNiagaraPool>();
    return NiagaraFX->SpawnSmokePuff(State,At,BackwardDir,Tint,Scale,Reduced);
}

void UArenaGearPool::EmitGrenadeDebris(FVector At)
{
    auto* State=Cast<AArenaState>(GetOwner());
    if(!State || State->GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender() || GUsingNullRHI) return;
    if(!Pulses) Pulses=MakeShared<FArenaPulseCloud>();
    if(!NiagaraFX) NiagaraFX=MakeShared<FArenaNiagaraPool>();
    Pulses->Fragments(State,At,FVector::UpVector,false);
    NiagaraFX->SpawnBlastDust(State,At,FVector::UpVector,false);
}

void UArenaGearPool::EmitShockwave(FVector At,FLinearColor Tint,float MaxRadiusCm,float Duration,bool bDoubleRing)
{
    auto* State=Cast<AArenaState>(GetOwner());
    if(!State || State->GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender()) return;
    const auto* PC=GetWorld()?GetWorld()->GetFirstPlayerController():nullptr;
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const bool Reduced=Viewer && (Viewer->bReduced || Viewer->EffectsPreset==0);
    if(!NiagaraFX) NiagaraFX=MakeShared<FArenaNiagaraPool>();
    NiagaraFX->SpawnShockwave(State,At,Tint,MaxRadiusCm,Duration,bDoubleRing,Reduced);
}

#if WITH_EDITOR
void UArenaGearPool::PreviewPulse(FVector From,FVector End,FVector Normal,const TCHAR* PackName,uint8 Style,bool Burst,const FHitResult* Contact)
{
    if(const auto* State=Cast<AArenaState>(GetOwner()))
        ShowPulse(From,End,Normal,Style,Burst,PackName,false,ArenaPulseArt::SurfaceOf(*State,Contact));
}

#if WITH_DEV_AUTOMATION_TESTS
int32 UArenaGearPool::ActivePulseMarksForTest() const
{
    return Pulses?Pulses->Active:0;
}
#endif

void UArenaGearPool::ClearTransientFX()
{
    UpdatePulseArt(10.f,true);
}
#endif

void UArenaGearPool::ShowPulse(FVector From,FVector End,FVector Normal,uint8 Style,bool Burst,const TCHAR* OverridePack,bool Bounce,EArenaImpactSurface Surface,FVector SightOffset,int32 SourcePlayerId,bool bDuetLeft)
{
    auto* State=Cast<AArenaState>(GetOwner());
    if(!State || State->GetNetMode()==NM_DedicatedServer || !State->Sphere || !State->Alloy || State->bLobbyOpen || State->Winner>=0) return;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const bool Reduced=Viewer && (Viewer->bReduced || Viewer->EffectsPreset==0);
    const auto* Item=ArenaPulseArt::Resolve(OverridePack?OverridePack:ArenaCatalog::Profile(State),Style);
    // Blade and melee wrench motion belong to the hand. Ignore even an old or preview pulse
    // before allocating tracer geometry or spawning a firearm surface impact.
    if(!Item || Item->Form==ArenaCatalog::EForm::Knot || Item->Form==ArenaCatalog::EForm::Wrench) return;
    using ArenaCatalog::EForm;
    using ArenaPulseArt::EPath;
    const auto Type=ArenaPulseArt::Path(Item->Form,Burst,Bounce);
    const FVector Axis=FVector(End)-FVector(From);
    const float Distance=Axis.Size();
    if(!FMath::IsFinite(Distance) || (Distance<1 && Type!=EPath::Field && Surface==EArenaImpactSurface::Unknown)) return;
    // Use the same resolved segment on the host and clients. Entry chips
    // from penetration are zero length, utility pulses have Burst set.
    if(!OverridePack && !Burst && Distance>=1.f && Type==EPath::Trace && State->Layout==TEXT("DustII"))
        if(auto* Market=State->FindComponentByClass<UStreetMarket>()) Market->Strike(From,End);
    if(!OverridePack && State->GetNetMode()==NM_Client && ArenaPulseArt::Direct(Type)){
        const FVector Sight=From+SightOffset;
        if(FVector::DistSquared(Sight,End)>=1.) State->TraceRemains(Sight,End);
    }
    if(!Pulses) Pulses=MakeShared<FArenaPulseCloud>();
    if(!NiagaraFX) NiagaraFX=MakeShared<FArenaNiagaraPool>();
    const bool bCanRenderFX=FApp::CanEverRender() && !GUsingNullRHI;
    const bool bNiagaraLive=Type!=EPath::Trace && Type!=EPath::Contact && bCanRenderFX && NiagaraFX->EnsureAssets();
    FVector A,B;
    const FVector Forward=Axis.GetSafeNormal();
    Forward.FindBestAxisVectors(A,B);
    const bool Ordinary=Type==EPath::Trace;
    const bool Tactical=Item->Form==EForm::Spark || Item->Form==EForm::Wave || Item->Form==EForm::SaltPrism ||
        Item->Form==EForm::Skip || Item->Form==EForm::Reach || Item->Form==EForm::Fold ||
        Item->Form==EForm::Chime || Item->Form==EForm::Veil || Item->Form==EForm::M4A1S || Item->Form==EForm::Deagle;
    const bool Fan=Item->Form==EForm::Fold || Item->Form==EForm::Tide;
    const bool Sniper=Item->Form==EForm::SaltPrism || Item->Form==EForm::Needle || Item->Form==EForm::Kite || Item->Form==EForm::Reach;
    const bool Suppressed=(Item->Form==EForm::Veil && !Burst) ||
        (Item->Form==EForm::M4A1S && SaltPresentation::QuietCarbine(State,SourcePlayerId));
    const FLinearColor Tint=
        Item->Form==EForm::Nexus ? FLinearColor(.74f,.18f,1.f) :
        Item->Form==EForm::Vault ? FLinearColor(.32f,1.f,.06f) :
        Item->Form==EForm::Chorus ? FLinearColor(.08f,1.f,.36f) :
        Item->Form==EForm::Arc ? FLinearColor(.26f,.76f,1.f) :
        Item->Form==EForm::Prism ? FLinearColor(.10f,.84f,1.f) :
        Suppressed ? FLinearColor(.46f,.49f,.52f) :
        Item->Form==EForm::Wave ? FLinearColor(1.f,.52f,.12f) :
        Item->Form==EForm::Skip ? FLinearColor(1.f,.88f,.53f) :
        Item->Form==EForm::Reach ? FLinearColor(1.f,.91f,.68f) :
        Sniper ? FLinearColor(.92f,.95f,1.f) :
        Ordinary ? FLinearColor(1.f,.74f,.28f) :
        Item->Tint;
    float Travel=0;
    const float Gain=Reduced?.35f:1.f;
#if WITH_EDITOR
    if(ArenaPulseArt::Audit()) UE_LOG(LogTemp,Display,TEXT("PULSE_RECV action=%s type=%s style=%d alt=%d distance=%.1f contact=%d reduced=%d xyz=%.2f,%.2f,%.2f,%.2f,%.2f,%.2f posed=1"),
        Item->Action,ArenaPulseArt::Label(Type),Style,Burst,Distance,!Normal.IsNearlyZero(),Reduced,
        From.X,From.Y,From.Z,End.X,End.Y,End.Z);
#endif
    // The equipped model owns muzzle feedback. A resolved event may begin at
    // the camera, a ricochet or a previous penetration, never spawn a burst there.
    const bool Rail=Item->Form==EForm::Sleeve || Item->Form==EForm::Beam;
    const bool EnergyBeam=Item->Form==EForm::Arc || Item->Form==EForm::Prism;
    const FVector Sight=From+SightOffset;
    FVector BeamStart=From;
    TFunction<FVector()> FirstOrigin;
    // Nexus uses the bounce bit for a direct beam detonating an orb.
    if(!OverridePack && SourcePlayerId>=0 && Distance>=1.f && ArenaPulseArt::Direct(Type) &&
       (!Bounce || Item->Form==EForm::Nexus)){
        const auto* Viewed=PC?Cast<AArenaRunner>(PC->GetViewTarget()):nullptr;
        if(Viewed && Viewed->Scorecard() && Viewed->Scorecard()->GetPlayerId()==SourcePlayerId){
            BeamStart=ArenaPulseArt::OwnerOrigin(PC,Viewed,SourcePlayerId,Item->Form,From,Sight,End,bDuetLeft);
            const TWeakObjectPtr<const APlayerController> OwnerPC(PC);
            const TWeakObjectPtr<const AArenaRunner> OwnerPawn(Viewed);
            FirstOrigin=[OwnerPC,OwnerPawn,SourcePlayerId,Form=Item->Form,BeamStart,Sight,End,bDuetLeft,Life=Viewed->Wounds.Life] {
                const auto* P=OwnerPawn.Get();
                return P && P->Wounds.Life==Life?
                    ArenaPulseArt::OwnerOrigin(OwnerPC.Get(),P,SourcePlayerId,Form,BeamStart,Sight,End,bDuetLeft):BeamStart;
            };
        }else{
            const int32 Bot=AArenaState::BotId(0)-SourcePlayerId;
            const auto* Mount=BotStyles.IsValidIndex(Bot) && ArenaCatalog::View(State,BotStyles[Bot],0).Form==Item->Form?
                BotMount(Bot):nullptr;
            FirstOrigin=ArenaPulseArt::WorldOrigin(State,PC,Mount,SourcePlayerId,Item->Form,From,Sight,End,bDuetLeft);
        }
    }
    if(Rail || Item->Form==EForm::Frost || Item->Form==EForm::Surge){
        Pulses->Variant(State,bNiagaraLive?NiagaraFX.Get():nullptr,*Item,BeamStart,End,Normal,Surface,Reduced,MoveTemp(FirstOrigin));
        return;
    }
    TSharedPtr<FArenaPulseCloud::FLink> Link;
    if(FirstOrigin && (Item->Form==EForm::Nexus || Item->Form==EForm::Chorus)){
        Link=MakeShared<FArenaPulseCloud::FLink>();
        Link->Initial=BeamStart;
        Link->Sample=MoveTemp(FirstOrigin);
    }
    auto AttachLink=[&](FArenaPulseCloud::FMark& Mark,double StartT,double EndT){
        if(!Link) return;
        Mark.Link=Link;
        Mark.BeginWeight=1.-StartT;
        Mark.EndWeight=1.-EndT;
    };
    auto Ribbon=[&](FVector X,FVector Y,FLinearColor Color,float Width,float Glow,float Seconds,
                    bool Root=false,float Clear=0.f,double StartT=0.,double EndT=1.){
        auto& Mark=Pulses->Add(State,Color,X,Y,FVector::ZeroVector,FVector::Distance(X,Y),Width,Glow*Gain,Seconds,0,false,true);
        if(Link) AttachLink(Mark,StartT,EndT);
        else if(Root){
            Mark.FirstOrigin=FirstOrigin;
            Mark.Clearance=Clear;
        }
    };
    const double LiveTime=GetWorld()?GetWorld()->GetTimeSeconds():0.0;
    if(EnergyBeam){
        using E=FArenaBeamTrails::EStyle;
        if(Reduced){
            auto& Span=Pulses->Add(State,Tint,BeamStart,End,FVector::ZeroVector,FVector::Distance(BeamStart,End),
                .8f,4.f*Gain,Item->Form==EForm::Prism?.22f:.055f,0,false,true);
            Span.FirstOrigin=MoveTemp(FirstOrigin);
        }else Pulses->Beams.Fire(State,BeamStart,End,Normal,Item->Form==EForm::Prism?E::Prism:E::Arc,MoveTemp(FirstOrigin));
        // The beam already carries its contact. A sustained arc would otherwise
        // stack a full-size white impact emitter every 50 ms.
        if(!Normal.IsNearlyZero() && !Reduced){
            const FVector N=Normal.GetSafeNormal();
            Ribbon(End+N,End+N*4.,Tint,1.7f,5.f,.064f);
        }
        return;
    }else if(Type==EPath::Beam){
        const bool bShock=Item->Form==EForm::Nexus;
        const bool bShockCombo=bShock && Burst;
        // Core blinding inner laser beam + iconic lingering railgun helical spiral OR ASMD shock rings!
        Ribbon(BeamStart,End,FMath::Lerp(Tint,FLinearColor::White,.78f),bShockCombo?3.6f:1.9f,bShockCombo?16.f:12.f,bShock?.38f:.68f,true);
        if(!Reduced){
            Ribbon(BeamStart,End,Tint,bShockCombo?7.2f:3.8f,5.2f,bShock?.30f:.48f,true);
            if(bShock){
                // Each chord expands with its midpoint, keeping the five
                // circles closed as they travel out from the beam axis.
                constexpr int32 Rings=5,Sides=12;
                for(int32 R=1;R<=Rings;++R){
                    const FVector At=BeamStart+(End-BeamStart)*(double(R)/(Rings+1));
                    const double Radius=FMath::Min(11.,double(Distance)*.03);
                    FVector Prev=A*Radius;
                    for(int32 I=1;I<=Sides;++I){
                        const double Angle=UE_TWO_PI*I/Sides;
                        const FVector Next=(A*FMath::Cos(Angle)+B*FMath::Sin(Angle))*Radius;
                        auto& Chord=Pulses->Add(State,Tint,At+Prev,At+Next,FVector::ZeroVector,
                            (Next-Prev).Size()*1.09,1.75f,7.f,.29f,.012f*R,true,true,false,(Prev+Next)*.5);
                        const double RingT=double(R)/(Rings+1);
                        AttachLink(Chord,RingT,RingT);
                        Prev=Next;
                    }
                }
            }
        }
    }else if(Type==EPath::Arc){
        const bool bPulseBeam=Item->Form==EForm::Chorus;
        const int32 Segments=Reduced?4:(bPulseBeam?8:11);
        const double JitterSeed=LiveTime*(bPulseBeam?26.0:58.0);
        FVector Previous=BeamStart;
        for(int32 I=1;I<=Segments;++I){
            const double T=double(I)/Segments;
            const double Envelope=FMath::Sin(UE_DOUBLE_PI*T);
            const double Amp=bPulseBeam?FMath::Min(9.5,Distance*.028):FMath::Min(15.5,Distance*.052);
            const FVector Offset=(A*FMath::Sin(JitterSeed+I*2.9)+B*FMath::Cos(JitterSeed*1.37+I*4.3))*Amp*Envelope;
            const FVector Next=I==Segments?FVector(End):BeamStart+(End-BeamStart)*T+Offset;
            Ribbon(Previous,Next,FMath::Lerp(Tint,FLinearColor::White,.65f),bPulseBeam?3.2f:2.1f,11.f,.075f,false,0.f,double(I-1)/Segments,T);
            if(!Reduced){
                Ribbon(Previous,Next,Tint,bPulseBeam?6.2f:4.4f,5.5f,.068f,false,0.f,double(I-1)/Segments,T);
                // Branching crackling lightning forks on Quake 3 Lightning Gun!
                if(!bPulseBeam && (I==3 || I==7) && I<Segments){
                    const FVector ForkEnd=Next+(A*FMath::Cos(JitterSeed+I*5.1)+B*FMath::Sin(JitterSeed+I*3.7))*34.0+Forward*45.0;
                    Ribbon(Next,ForkEnd,Tint,1.5f,7.f,.055f);
                }
            }
            Previous=Next;
        }
#if WITH_EDITOR
        if(bPulseBeam && !OverridePack && Viewer && Viewer->Scorecard() &&
           SourcePlayerId!=INDEX_NONE && Viewer->Scorecard()->GetPlayerId()==SourcePlayerId)
            ArenaReactionReel::ObserveChorus(Viewer,Segments,Distance);
#endif
    }else if(Ordinary){
        // Keep only the aligned ribbon or short glint downrange. The glint
        // also fades near any viewer, including the target of incoming fire.
        const float Clear=Tactical?200.f:72.f;
        const FVector Start=From+Forward*Clear;
        if(Distance>Clear && Sniper){
            const float Life=Item->Form==EForm::SaltPrism?.45f:Item->Form==EForm::Reach?.19f:.38f;
            Ribbon(Start,End,Tint,Item->Form==EForm::Reach?.69f:1.15f,3.8f,Life,true,Clear);
            if(!Reduced) Ribbon(Start,End,FLinearColor(.68f,.78f,.90f),2.2f,1.2f,Life*.7f,true,Clear);
        }else if(Distance>Clear){
            Travel=FMath::Clamp(.018f+Distance*.000014f,.024f,.062f);
            const float Length=FMath::Min(.22f*(Distance-Clear),Fan?4.f:Suppressed?5.f:9.f);
            const float Width=Fan?.16f:Suppressed?.13f:.24f;
            const float Glow=Suppressed?.18f:Fan?.32f:.68f;
#if WITH_DEV_AUTOMATION_TESTS
            if(Item->Form==EForm::M4A1S) LastCarbineGlint=Glow*Gain;
#endif
            const FVector Inset=Forward*(Length*.5f);
            auto& Glint=Pulses->Add(State,Tint,Start+Inset,End-Inset,FVector::ZeroVector,Length,Width,
                        Glow*Gain,Travel,0,false,false,true,FVector::ZeroVector,true);
#if WITH_EDITOR
            Glint.AuditOrigin=From;
#endif
            Glint.FirstOrigin=MoveTemp(FirstOrigin);
            Glint.Clearance=Clear;
        }
    }else if(Type==EPath::Contact){
        if(Item->Form==EForm::ImpactHammer){
            // The piston handles the swing. A landed hit leaves a brief
            // compression mark confined to the surface.
            if(!Normal.IsNearlyZero()){
                const FVector Face=Normal.GetSafeNormal();
                Ribbon(End+Face,End+Face*4.,FLinearColor(1.f,.32f,.06f),2.1f,3.f,.065f);
            }
            return;
        }
        const float Reach=FMath::Min(Distance,135.f);
        const FVector Sweep=FVector(From)+Forward*Reach*.73;
        const float Span=FMath::Min(38.f,Reach*.34f);
        Travel=.078f;
        const FLinearColor SlashCol(.16f,.92f,1.f);
        Pulses->Add(State,SlashCol,Sweep-A*Span,Sweep+A*Span,Forward*Span*.85+B*Span*.24,
                    Span*.90f,3.0f,5.2f*Gain,Travel,0,false);
        if(!Reduced){
            // A second short sweep follows the rim in full effects.
            Pulses->Add(State,FLinearColor::White,Sweep+A*Span*.7-B*10,Sweep-A*Span*.7+B*10,Forward*Span*.6,
                        Span*.75f,1.8f,7.5f*Gain,.065f,0,false);
        }
        return; // A heavy swing is still contact, never a blast.
    }else if(Type==EPath::Utility){
        if(Item->Form==EForm::Chime && bNiagaraLive && !Reduced){
            for(int32 I=0;I<2;++I)
                NiagaraFX->SpawnShockwave(State,End+FVector(0,0,26*I-25),FLinearColor(.06f,1.f,.46f),
                    58.f+I*14.f,.33f+I*.13f,false,false,FVector::UpVector);
        }
        for(int I=-1;I<=1;++I){
            if(Reduced && I) continue;
            Pulses->Add(State,Tint,End+FVector(11*I,0,-16),End+FVector(11*I,0,33),B*I*4,
                        7,6,2.f*Gain,.26f,.025f*(I+1),true);
        }
        return;
    }else if(Type!=EPath::Field){
        Travel=FMath::Clamp(.038f+Distance*.000024f,.042f,.095f);
        const int32 Count=Reduced?1:Burst?5:2;
        for(int32 I=0;I<Count;++I){
            const double Angle=UE_TWO_PI*I/Count+LiveTime*8.0;
            const FVector Radial=A*FMath::Cos(Angle)+B*FMath::Sin(Angle);
            const double Span=Count==1?0.:FMath::Min(double(Distance)*.032,Burst?24.:9.);
            const float Length=FMath::Min(Distance*.22f,32.f);
            const auto Color=I%2?FMath::Lerp(Tint,FLinearColor::White,.55f):Tint;
            auto& Strand=Pulses->Add(State,Color,BeamStart,End,Radial*Span,Length,2.1f,6.5f*Gain,Travel,0,false);
            Strand.FirstOrigin=FirstOrigin;
            // Sentry fire shares this form but has no player firing socket.
            Strand.StartAtBore=Item->Form==EForm::RailPistol && SourcePlayerId!=INDEX_NONE;
        }
    }
    if(Ordinary){
        // Only surface contact belongs here. The camera and held weapon
        // each draw their own flash from the mounted barrel.
        const bool First=!Fan || Pulses->LastFoldFrame!=GFrameCounter || !Pulses->LastFoldOrigin.Equals(From,2.);
        if(Fan){Pulses->LastFoldFrame=GFrameCounter; Pulses->LastFoldOrigin=From;}
        if(!Normal.IsNearlyZero()){
            const FVector Face=Normal.GetSafeNormal();
            const float Size=Sniper?1.18f:Fan?.31f:Suppressed?.36f:.72f;
#if WITH_EDITOR
            const int32 Before=Pulses->Active;
#endif
            Pulses->BallisticImpact(State,*NiagaraFX,Surface,End,Face,Size,Fan,First,Reduced);
#if WITH_EDITOR
            if(ArenaPulseArt::Audit()) UE_LOG(LogTemp,Display,TEXT("PULSE_CONTACT action=%s chips=%d delay=%.4f surface=%d first=%d"),
                Item->Action,Pulses->Active-Before,Travel,int32(Surface),int32(First));
#endif
        }
        return;
    }
    // The weapon owns its muzzle flash. World effects start downrange or
    // at the impact, never with another particle emitter at the barrel.
    const FVector N=FVector(Normal).GetSafeNormal();
    if(Item->Form==EForm::Courier || (Item->Form==EForm::Mender && !ArenaView::IsInjector(Item->Collector))){
        // The snapshot already drew the nail. At contact leave one small,
        // camera-faded glint without replaying a shot or a splash explosion.
        if(!N.IsNearlyZero())
            Pulses->Add(State,Tint,End+N,End+N*4.,FVector::ZeroVector,3.f,1.35f,2.2f*Gain,.06f,
                0,false,false,false,FVector::ZeroVector,true);
        return;
    }
    if((Bounce && Item->Form==EForm::Comet) ||
       ((Item->Form==EForm::Loop || Item->Form==EForm::Bloom) && (!Burst || Bounce)) ||
       (Bounce && Item->Form==EForm::Wisp)){
        // Metallic ricochet ping-clang for hot Flak shrapnel & spinning Ripper blades.
        if(Item->Form==EForm::Bloom || Item->Form==EForm::Loop){
            if(auto* Pool=State->FindComponentByClass<UArenaGearPool>())
                Pool->PlayRicochet(End,Item->Form==EForm::Loop?.78f:.55f);
        }
        if(bNiagaraLive) NiagaraFX->SpawnImpact(State,End,N,FLinearColor(1.f,.68f,.24f),Item->Form==EForm::Bloom?.85f:.65f,Reduced);
        // Incandescent molten spark shower on metal/wall bounce.
        if(!Reduced){
            N.FindBestAxisVectors(A,B);
            // Nine flak shards can strike together. Keep an even spread of
            // both colors at every contact and leave room for other impacts.
            const int32 SparkCount=Item->Form==EForm::Bloom?8:5;
            for(int32 I=0;I<SparkCount;++I){
                const double Ang=UE_TWO_PI*(I+FMath::FRand()*.6)/SparkCount;
                const double Reach=Item->Form==EForm::Bloom?FMath::FRandRange(28.,72.):FMath::FRandRange(18.,44.);
                const FVector D=(N*1.15+(A*FMath::Cos(Ang)+B*FMath::Sin(Ang))*1.45).GetSafeNormal()*Reach;
                const FLinearColor SparkCol=(I&1)?FLinearColor(1.f,.96f,.58f):FLinearColor(1.f,.48f,.08f);
                Pulses->Add(State,SparkCol,End+N*2.5,End+N*2.5+D,N*8.,Item->Form==EForm::Bloom?6.0f:4.5f,1.2f,Item->Form==EForm::Bloom?28.f:9.f*Gain,Item->Form==EForm::Bloom?FMath::FRandRange(.16f,.36f):FMath::FRandRange(.10f,.22f),0,true);
            }
        }
        return;
    }
    const bool bShockCombo=(Item->Form==EForm::Nexus && Burst && Bounce);
    const bool bRedeemer=(Item->Form==EForm::Crown);
    if(bNiagaraLive && (bShockCombo || bRedeemer)){
        const FLinearColor DomeTint=bRedeemer?FLinearColor(1.f,.82f,.32f):FLinearColor(.74f,.18f,1.f);
        const float BlastScale=bRedeemer?2.85f:2.15f;
        NiagaraFX->SpawnBlast(State,FVector(End)+N*6.,DomeTint,BlastScale,Reduced);
        if(bShockCombo) NiagaraFX->SpawnShockwave(State,FVector(End)+N*6.,DomeTint,480.f,.52f,true,Reduced);
        else if(!Reduced) Pulses->Fragments(State,End,N.IsNearlyZero()?FVector::UpVector:N,true);
        return;
    }
    if(N.IsNearlyZero()) return;
    using ArenaTimbre::EBlast;
    const EBlast Kind=(Item->Form==EForm::Comet || (Burst && !Bounce && (Item->Form==EForm::Bloom || Item->Form==EForm::Loop))) ? EBlast::Comet :
                      (Item->Form==EForm::Vortex || Item->Form==EForm::Wisp) ? EBlast::Vortex :
                      Item->Form==EForm::Eclipse ? EBlast::Eclipse : EBlast::Standard;
    if(Kind!=EBlast::Standard && FApp::CanEverRender() && !GUsingNullRHI){
        NiagaraFX->SpawnAmmoBurst(State,End,N,Kind,Reduced);
        if(Reduced) return;

        if(Kind!=EBlast::Eclipse){
            Pulses->Fragments(State,End,N,Kind==EBlast::Vortex);
            return;
        }
        // Plasma discharges along the surface.
        const int32 Count=9;
        N.FindBestAxisVectors(A,B);
        const FVector Center=End+N*5.;
        for(int32 I=0;I<Count;++I){
            const double Angle=UE_TWO_PI*(I+FMath::FRand())/Count;
            const FVector Radial=A*FMath::Cos(Angle)+B*FMath::Sin(Angle);
            const float Life=FMath::FRandRange(.58f,1.f)*.12f;
            const FVector Reach=(Radial+N*.12).GetSafeNormal()*FMath::FRandRange(.48f,1.f)*86.;
            Pulses->Add(State,FLinearColor(.09f,.68f,1.f),Center,Center+Reach,FVector::ZeroVector,
                        12.f,.8f,6.f*Gain,Life,0,true);
        }
        return;
    }
    if(Item->Form==EForm::Vault && !Bounce){
        FVector Eye=From;
        FRotator Facing;
        if(PC) PC->GetPlayerViewPoint(Eye,Facing);
        Pulses->GelSplash(State,End,N,Burst,Reduced,FVector::Dist(Eye,End));
        // Preserve the old blast mix, including simultaneous charged fields.
        if(bNiagaraLive) PlayExplosion(End+N*4.,Burst?1.35f*.42f:.78f);
        return;
    }
    if(bNiagaraLive){
        if(ArenaPulseArt::IsBlast(Type,Burst) && !(Item->Form==EForm::Chorus && Burst) &&
           Item->Form!=EForm::Vault){
            const bool bPlasmaSplash=Item->Form==EForm::Chorus;
            const FLinearColor BlastTint=Item->Form==EForm::Nexus?Tint:bPlasmaSplash?FLinearColor(.12f,1.f,.36f)
                :FLinearColor(1.f,.48f,.10f);
            const float BlastScale=bPlasmaSplash?0.62f:(Burst?1.45f:1.15f);
            NiagaraFX->SpawnBlast(State,FVector(End)+N*4.,BlastTint,BlastScale,Reduced);
        }else{
            NiagaraFX->SpawnImpact(State,FVector(End),N,Tint,1.f,Reduced);
        }
        return;
    }
    N.FindBestAxisVectors(A,B);
    const FVector Center=FVector(End)+N*2.;
    const int32 Flakes=Reduced || Fan?2:Burst?9:4;
    for(int32 I=0;I<Flakes;++I){
        const double Angle=UE_TWO_PI*I/Flakes+.42;
        const FVector Radial=A*FMath::Cos(Angle)+B*FMath::Sin(Angle);
        const FVector Drift=Radial*((Burst?23.:14.)*(1-.13*(I%3)))+N*(6+I%3*5)+FVector(0,0,7);
        const float Size=(Burst?9.f:6.f)-I%3;
        Pulses->Add(State,I%2?Tint:Tint*.37f,Center,Center+Drift,N*2.,Size,Size,
                    Gain*(I%2?2.2f:.72f),.13f+.031f*(I%4),Travel*.72f,true);
    }
    const float Diameter=Burst?15.f:9.f;
    Pulses->Add(State,FMath::Lerp(Tint,FLinearColor::White,.52f),Center,Center+N*4,FVector::ZeroVector,
                Diameter,Diameter,Gain*4,.085f,Travel*.65f,true);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "ArenaIntervals.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Conversion/CircuitMode.h"
#include "Conversion/CircuitPlay.h"
#include "Conversion/RelayMode.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaSaltSurfacesTest,"ModArena.Salt.SurfaceImpacts",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FArenaSaltSurfacesTest::RunTest(const FString&)
{
    using E=EArenaImpactSurface;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    if(!TestNotNull(TEXT("Impact fixture"),State)) return false;
    FArenaPulseCloud Cloud;
    FArenaNiagaraPool FX;
    const FVector Start(0,0,100), End(400,0,100);
    auto* Pool=NewObject<UArenaGearPool>(State);
    State->bLobbyOpen=false;
    State->Winner=-1;
    Pool->ShowPulse(Start,End,FVector::UpVector,9+7,false,TEXT("salt"),false,E::Metal);
    Pool->ShowPulse(Start,End,FVector::ZeroVector,9+7,false,TEXT("salt"),false,E::None);
    Pool->ShowPulse(Start,End,FVector::UpVector,uint8(ArenaCatalog::Rows(TEXT("relay")).Num()+1),false,TEXT("relay"),false,E::Metal);
    Pool->ShowPulse(Start,End,FVector::ZeroVector,uint8(ArenaCatalog::Rows(TEXT("relay")).Num()+1),false,TEXT("relay"),false,E::None);
    TestFalse(TEXT("Knife and Wrench hit and miss spawn no pulse or impact FX"),Pool->Pulses.IsValid() || Pool->NiagaraFX.IsValid());
    auto* Guide=World->SpawnActor<AImpactRig>();
    FHitResult GuideHit(Guide,nullptr,End,FVector::UpVector);
    GuideHit.bBlockingHit=true;
    TestTrue(TEXT("Practice targets are not scenery"),ArenaPulseArt::SurfaceOf(*State,&GuideHit)==E::None);
    if(Guide) Guide->SetActorEnableCollision(false);
    TestTrue(TEXT("No incoming glint at the camera, smooth reappearance downrange"),
        ArenaPulseArt::GlintVisibility(5.)==0.f && ArenaPulseArt::GlintVisibility(130.)==0.f &&
        ArenaPulseArt::GlintVisibility(190.)==.5f && ArenaPulseArt::GlintVisibility(250.)==1.f);
    for(int32 Slot:{0,1,2}){
        Pool->ShowPulse(Start,End,FVector::UpVector,Slot,false,TEXT("arena"),false,E::None);
        if(!TestTrue(TEXT("Body receives only a short in-flight glint"),
            Pool->Pulses && Pool->Pulses->Active==1 && Pool->NiagaraFX &&
            Pool->NiagaraFX->Entries.IsEmpty() &&
            !Pool->NiagaraFX->Smokes.ContainsByPredicate([](const auto& Puff){return Puff.Age<Puff.Duration;}))) return false;
        const auto& Glint=Pool->Pulses->Marks[0];
        TestTrue(TEXT("No emitter, orb or bright ribbon on a body"),
            Glint.Bullet && !Glint.Span && Glint.Length<=(Slot==1?4.f:9.f) && Glint.Glow<1.f &&
            Glint.Shape->GetStaticMesh()==State->Block);
        Pool->Pulses->Update(0,true);
        Pool->ShowPulse(Start,End,FVector::UpVector,Slot,false,TEXT("arena"),false,E::Concrete);
        TestTrue(TEXT("Concrete chips replace the spark emitter"),Pool->Pulses->Active>1 &&
            Pool->Pulses->Active<=4 && Pool->NiagaraFX->Entries.IsEmpty());
        Pool->Pulses->Update(0,true);
        Pool->NiagaraFX->Update(1.f,true);
    }
    Pool->ShowPulse(Start,End,FVector::UpVector,9+1,false,TEXT("salt"),false,E::Metal);
    TestTrue(TEXT("Rifle still presents firearm effects"),Pool->Pulses.IsValid() && Pool->NiagaraFX.IsValid());
    for(int32 Kind:{0,1,5}){
        auto* Wall=State->Surface(FVector(200,0,100),FVector(20,160,160),FLinearColor::White,Kind,true);
        FHitResult Hit;
        if(!TestTrue(TEXT("Actual cover trace"),World->LineTraceSingleByChannel(Hit,Start,End,ECC_Visibility)
            && Hit.GetComponent()==Wall)) return false;
        TestTrue(TEXT("Concrete, rust and corrugated parents"),
            ArenaPulseArt::SurfaceOf(*State,&Hit)==(Kind==0?E::Concrete:E::Metal));
        Wall->ComponentTags.Add(TEXT("Wood"));
        TestTrue(TEXT("Timber override"),ArenaPulseArt::SurfaceOf(*State,&Hit)==E::Wood);
        Wall->ComponentTags.Reset();
        Wall->ComponentTags.Add(TEXT("Glass"));
        TestTrue(TEXT("Glass override"),ArenaPulseArt::SurfaceOf(*State,&Hit)==E::Glass);
        Wall->DestroyComponent();
    }
    FHitResult Miss;
    TestTrue(TEXT("Miss"),ArenaPulseArt::SurfaceOf(*State,&Miss)==E::None);
    for(E Surface:{E::Concrete,E::Wood,E::Glass,E::Metal}){
        Cloud.BallisticImpact(State,FX,Surface,End,FVector::UpVector,.72f,false,true,false);
        Cloud.Update(.03f,false);
        TestTrue(TEXT("Bounded debris"),Cloud.Active>0 && Cloud.Active<=(Surface==E::Metal?3:6));
        for(const auto& Part:Cloud.Marks){
            if(!Part.Shape.IsValid() || !Part.Shape->IsVisible()) continue;
            TestTrue(TEXT("No round debris"),Part.Shape->GetStaticMesh()==State->Block && !Part.Shape->IsCollisionEnabled());
            TestTrue(TEXT("Only metal sparks"),(Part.Glow>1.f)==(Surface==E::Metal));
        }
        Cloud.Update(.45f,false);
        FX.Update(.7f,false);
        TestEqual(TEXT("No persistent contact geometry"),Cloud.Active,0);
    }
    Cloud.BallisticImpact(State,FX,E::Metal,End,FVector::UpVector,1.f,false,true,true);
    TestEqual(TEXT("Reduced sparks off"),Cloud.Active,0);
    Cloud.Fragments(State,End,FVector::UpVector,false);
    TestEqual(TEXT("HE fragment budget"),Cloud.Active,24);
    Cloud.Update(.06f,false);
    for(const auto& Part:Cloud.Marks){
        if(!Part.Shown) continue;
        TestTrue(TEXT("Independent noncolliding fragments"),Part.Debris && !Part.Span &&
            Part.Bend.Z>0 && !Part.Shape->IsCollisionEnabled());
    }
    Cloud.Update(0,true);
    TestEqual(TEXT("Fragments retire on reset"),Cloud.Active,0);
    Cloud.Add(State,FLinearColor::White,Start,End,FVector::ZeroVector,25,1,1,.08f,0,false);
    TestTrue(TEXT("Tracer restores original shape"),Cloud.Marks[0].Shape->GetStaticMesh()==State->Sphere);
    Cloud.Update(0,true);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaPulseFireTest,"ModArena.Gear.PulseFire",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaPulseFireTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Pulse world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Hero=World->SpawnActor<AArenaRunner>();
    auto* Card=World->SpawnActor<AArenaPlayer>();
    auto* Pool=State?State->FindComponentByClass<UArenaGearPool>():nullptr;
    if(!TestTrue(TEXT("Live DM presentation"),Pool && PC && Hero && Card && State->Block)) return false;
    if(FApp::CanEverRender() && !GUsingNullRHI){
        Pool->NiagaraFX=MakeShared<FArenaNiagaraPool>();
        Pool->NiagaraFX->EnsureAssets();
        TestTrue(TEXT("Legacy launch systems available for regression test"),
            Pool->NiagaraFX->HasAsset(FArenaNiagaraPool::EKind::Muzzle) &&
            Pool->NiagaraFX->HasAsset(FArenaNiagaraPool::EKind::Tracer));
    }
    PC->Possess(Hero);
    Card->SetPlayerId(1);
    Hero->SetPlayerState(Card);
    Hero->Volume=0.f;
    State->bFromLobby=true;
    State->Ready=true;
    auto* Held=NewObject<UProceduralMeshComponent>(Hero);
    Pool->BotActions.SetNum(1);
    Pool->BotStyles.Add(0);
    auto& Flash=Pool->BotFlashes.AddDefaulted_GetRef();
    Flash.Bind(Held,ArenaCatalog::EForm::Pulse);
    if(!TestTrue(TEXT("Mounted bot flash"),Flash.Section!=INDEX_NONE)) return false;
    auto* Swift=NewObject<UProceduralMeshComponent>(Hero);
    FArenaHeldFlash Twin;
    Twin.Bind(Swift,ArenaCatalog::EForm::Courier);
    if(!TestTrue(TEXT("Independent Swift ports"),Twin.Section>=0 && Twin.RightSection>=0)) return false;
    for(bool Right:{false,true,true,false}){
        Twin.Remaining=.025f;
        Twin.Advance(Swift,.01f,true,Right);
        TestTrue(TEXT("Swift follows the selected port, including repeated sides"),
            Swift->IsMeshSectionVisible(Twin.Section)==!Right && Swift->IsMeshSectionVisible(Twin.RightSection)==Right);
        Twin.Advance(Swift,.03f,false,Right);
        TestFalse(TEXT("Reduced Swift hides both ports"),
            Swift->IsMeshSectionVisible(Twin.Section) || Swift->IsMeshSectionVisible(Twin.RightSection));
    }
    // Use the same call as ResolveCore. PreviewPulse supplies a catalog override
    // which bypasses live emitters and masked the original regression.
    const FVector Start(0,0,160),End(1100,270,195);
    const FVector Axis=(End-Start).GetSafeNormal();
    FHitResult Miss;
    for(int32 Setting:{0,1,2}){
        Hero->bReduced=Setting==1;
        Hero->EffectsPreset=Setting==2?0:1;
        auto* Nails=NewObject<UArenaGearPool>(State);
        for(uint8 Role:{Relay::Courier,Relay::Mender}) for(bool Alt:{false,true}){
            Nails->ShowPulse(Start,End,FVector::UpVector,Role,Alt,TEXT("relay"),false,EArenaImpactSurface::Metal);
            if(!TestTrue(TEXT("One nail contact without an explosive emitter"),Nails->Pulses &&
                Nails->Pulses->Active==1 && Nails->NiagaraFX && Nails->NiagaraFX->Entries.IsEmpty())) return false;
            const auto& Contact=Nails->Pulses->Marks[0];
            TestTrue(TEXT("Small contact stays at the target and respects reduced effects"),
                Contact.Bullet && !Contact.Span && !Contact.Puff && Contact.Width<1.5f &&
                Contact.Begin.Equals(End+FVector::UpVector,.001) && Contact.End.Equals(End+FVector::UpVector*4.,.001) &&
                FMath::IsNearlyEqual(Contact.Glow,2.2f*(Setting==0?1.f:.35f)));
            Nails->Pulses->Update(.016f,false);
            Nails->Pulses->Update(.06f,false);
            TestEqual(TEXT("Contact expires before the next shot"),Nails->Pulses->Active,0);
        }
        Pool->PresentAction(Start,1,0,false);
        Pool->PresentAction(Start,AArenaState::BotId(0),1,false);
        TestEqual(TEXT("No replay for owner or switched slot"),Flash.Remaining,0.f);
        for(int32 Shot=0;Shot<8;++Shot){
            Pool->PresentAction(Start,AArenaState::BotId(0),0,Shot==7);
            Flash.Advance(Held,.025f,true);
            TestEqual(TEXT("Muted observer sees only full FX"),Held->IsMeshSectionVisible(Flash.Section),Setting==0);
            Flash.Advance(Held,.075f,true);
            TestFalse(TEXT("Held flash ends after 25 ms"),Held->IsMeshSectionVisible(Flash.Section));
            Pool->PresentPulse(Hero,Start,End,FVector::ZeroVector,Shot==7,0,false,&Miss);
            if(!TestTrue(TEXT("Only one glint per shot, no world emitters"),Pool->Pulses &&
                Pool->Pulses->Active==1 && Pool->NiagaraFX && Pool->NiagaraFX->Entries.IsEmpty())) return false;
            const auto& Mark=Pool->Pulses->Marks[0];
            TestTrue(TEXT("Glint stays on the resolved ray and ends at the hit"),
                Mark.Bullet && !Mark.Span && !Mark.Puff && !Mark.Shape->IsCollisionEnabled() &&
                Mark.Begin.Equals(Start+Axis*(72.+Mark.Length*.5),.01) &&
                Mark.End.Equals(End-Axis*(Mark.Length*.5),.01) && Mark.Duration<.1f &&
                FMath::IsNearlyEqual(Mark.Glow,.68f*(Setting?.35f:1.f)));
            for(int32 Frame=0;Frame<6;++Frame) Pool->UpdatePulseArt(1.f/60,false);
            TestEqual(TEXT("Retired before next carbine shot"),Pool->Pulses->Active,0);
        }
        Pool->ShowPulse(Start,End,-Axis,0,false,nullptr,false,EArenaImpactSurface::Metal);
        TestEqual(TEXT("Only full effects add two metal chips"),Pool->Pulses->Active,Setting?1:3);
        for(const auto& Mark:Pool->Pulses->Marks)
            if(Mark.Age<Mark.Duration && !Mark.Bullet)
                TestTrue(TEXT("Sparks originate at metal contact"),Mark.Glow>1.f && Mark.Begin.Equals(End-Axis*2.,.01));
        Pool->UpdatePulseArt(0,true);
    }
    Hero->EffectsPreset=1;
    Hero->bReduced=false;
    auto* Remote=World->SpawnActor<ARelayRunner>(FVector(600,0,200),FRotator::ZeroRotator);
    auto* RemoteCard=World->SpawnActor<AArenaPlayer>();
    auto* Gear=Remote?Remote->FindComponentByClass<UArenaGear>():nullptr;
    if(!TestTrue(TEXT("Remote loadout"),RemoteCard && Gear)) return false;
    RemoteCard->SetPlayerId(2);
    Remote->SetPlayerState(RemoteCard);
    State->AddPlayerState(RemoteCard);
    World->SetGameState(State);
    Remote->Health=100;
    auto CheckShot=[&](uint8 Slot){
        Gear->Equipped=Slot;
        Gear->UpdatePresentation(Remote,State,.1f);
        const uint32 Before=Gear->ShotSequence();
        Pool->PresentAction(Start,2,Slot,true);
        TestEqual(TEXT("One accepted remote alternate"),Gear->ShotSequence(),Before+1);
        TestTrue(TEXT("Alternate bullet fires at the mounted muzzle"),Gear->RemoteFlashTime()>0.f);
    };
    CheckShot(0); // Pulse
    Hero->bReduced=true;
    Gear->UpdatePresentation(Remote,State,.1f);
    const uint32 ReducedBefore=Gear->ShotSequence();
    Pool->PresentAction(Start,2,0,false);
    TestEqual(TEXT("Reduced observer skips remote cycle"),Gear->ShotSequence(),ReducedBefore);
    TestEqual(TEXT("Reduced observer skips remote flash"),Gear->RemoteFlashTime(),0.f);
    Hero->bReduced=false;
    CheckShot(1); // Tide
    CheckShot(2); // Nova
    State->GameModeClass=ACircuitMode::StaticClass();
    CheckShot(CircuitPlay::Needle);
    // The Circuit network exercise delivers all nine flak contacts and a
    // Nexus orb in the same frame. Count the fallback marks with NullRHI too.
    for(bool Reduced:{false,true}){
        Hero->bReduced=Reduced;
        for(int32 Lane=0;Lane<CircuitPlay::Rule(CircuitPlay::Bloom).Count;++Lane){
            const FVector At=End+FVector(0.,Lane*48.,0.);
            const int32 Previous=Pool->Pulses->Active;
            Pool->ShowPulse(At-Axis*10.,At,-Axis,CircuitPlay::Bloom,false,nullptr,true);
            TestTrue(TEXT("Each ricochet retains its own full-FX spray"),
                Reduced?Pool->Pulses->Active==Previous:Pool->Pulses->Active>Previous);
        }
        Pool->ShowPulse(End-Axis*10.,End,-Axis,CircuitPlay::Nexus,true);
        TestTrue(TEXT("Combined Circuit impacts stay within the delivery budget"),Pool->Pulses->Marks.Num()<=96);
        Pool->UpdatePulseArt(0,true);
    }
    Hero->bReduced=false;
    State->GameModeClass=ARelayMode::StaticClass();
    Remote->RelayRole=Relay::Mender;
    Remote->RelayWeaponSlot=1;
    Gear->UpdatePresentation(Remote,State,.1f);
    const auto* Tool=Gear->HeldFor(uint8(ArenaCatalog::EForm::Mender));
    if(!TestTrue(TEXT("Mounted injector"),Tool && Tool->ComponentHasTag(TEXT("ArenaForm.injector")))) return false;
    const uint32 Before=Gear->ShotSequence();
    Pool->PresentAction(Start,2,Relay::Mender,false);
    TestEqual(TEXT("Stale primary cue cannot cycle injector"),Gear->ShotSequence(),Before);
    Pool->PresentAction(Start,2,Relay::Count+4,false);
    TestEqual(TEXT("Injector uses its own cue"),Gear->ShotSequence(),Before+1);
    TestEqual(TEXT("Injector has no flash"),Gear->RemoteFlashTime(),0.f);
    auto& Drive=Gear->HeldAction;
    TestTrue(TEXT("Single injector stroke retains original duration"),
        Drive.Part.IsValid() && !Drive.SecondFeed.IsValid() && FMath::IsNearlyEqual(Drive.Tune.Period,.21));
    Remote->RelayWeaponSlot=0;
    Gear->UpdatePresentation(Remote,State,.1f);
    Pool->PresentAction(Start,2,Relay::Count+4,false);
    TestEqual(TEXT("Stale injector cue cannot cycle primary"),Gear->ShotSequence(),Before+1);
    Pool->PresentAction(Start,2,Relay::Mender,false);
    TestEqual(TEXT("Restored primary uses its own cue"),Gear->ShotSequence(),Before+2);
    if(!TestTrue(TEXT("Mounted both Mender feeds"),Drive.Part.IsValid() && Drive.SecondFeed.IsValid())) return false;
    const auto OldFeed=Drive.SecondFeed;
    Drive.Advance(.032f);
    TestTrue(TEXT("First committed primary moves only the top tab"),
        Drive.Part->GetRelativeLocation().X< -3. && OldFeed->GetRelativeLocation().IsNearlyZero());
    Pool->PresentAction(Start,2,Relay::Mender,false);
    Drive.Advance(.032f);
    TestTrue(TEXT("Next committed primary moves only the bottom tab"),
        Drive.Part->GetRelativeLocation().IsNearlyZero() && OldFeed->GetRelativeLocation().X< -3.);
    Remote->RelayWeaponSlot=1;
    Gear->UpdatePresentation(Remote,State,.01f);
    TestTrue(TEXT("Switching back mid-stroke removes the lower tab and resets the injector"),
        !OldFeed.IsValid() && !Drive.SecondFeed.IsValid() && !Drive.Active && Drive.Part.IsValid() &&
        Drive.Part->GetRelativeLocation().IsNearlyZero() && FMath::IsNearlyEqual(Drive.Tune.Period,.21));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaRailChargeTest,"ModArena.Gear.RailCharge",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaRailChargeTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Charge world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<AArenaRunner>();
    auto* Shooter=World->SpawnActor<AArenaRunner>(FVector(600,0,200),FRotator::ZeroRotator);
    auto* Local=World->SpawnActor<AArenaPlayer>();
    auto* Other=World->SpawnActor<AArenaPlayer>();
    auto* Pool=State?State->FindComponentByClass<UArenaGearPool>():nullptr;
    auto* Gear=Shooter?Shooter->FindComponentByClass<UArenaGear>():nullptr;
    if(!TestTrue(TEXT("Remote rail fixture"),Pool && PC && Viewer && Gear && Local && Other && State->Alloy)) return false;
    World->SetGameState(State);
    State->bFromLobby=State->Ready=true;
    PC->Possess(Viewer);
    Local->SetPlayerId(1);
    Viewer->SetPlayerState(Local);
    Viewer->Volume=0.f;
    Other->SetPlayerId(2);
    Shooter->SetPlayerState(Other);
    State->AddPlayerState(Other);
    Shooter->Health=100;
    for(bool Glacier:{false,true}){
        State->Playlist=Glacier?TEXT("INSTAFREEZE"):TEXT("INSTAGIB");
        Gear->UpdatePresentation(Shooter,State,.1f);
        auto& Drive=Gear->HeldAction;
        if(!TestTrue(TEXT("Live rail and private gauge"),Drive.Part.IsValid() && Drive.Emitter.IsValid() &&
            Drive.Tune.Recharge && FMath::IsNearlyEqual(Drive.Tune.Period,Glacier?.64:.67))) return false;
        auto Frost=[&Drive](){
            return Drive.GlacierWindow.IsValid()?Drive.GlacierWindow->K2_GetScalarParameterValue(TEXT("EmissiveScale")):-1.f;
        };
        TestEqual(TEXT("Only held Glacier has a frost window at rest"),Frost(),Glacier?0.f:-1.f);
        for(int32 Mode:{0,1,2,3}){
            Viewer->bReduced=Mode==1;
            Viewer->bStableView=Mode==2;
            Viewer->EffectsPreset=Mode==3?0:1;
            const uint32 Before=Gear->ShotSequence();
            Pool->PresentAction(Shooter->GetActorLocation(),2,0,true);
            TestTrue(TEXT("One discharge without accessibility motion"),Gear->RemoteCharge()==0.f &&
                Gear->ShotSequence()==Before+(Mode==0?1u:0u));
            Gear->UpdatePresentation(Shooter,State,.335f);
            TestTrue(TEXT("Half charge at 335 ms"),FMath::IsNearlyEqual(Gear->RemoteCharge(),.5f,.0001f) &&
                Drive.Emitter->K2_GetVectorParameterValue(TEXT("Signal")).Equals(Drive.Tune.Light*.86f,.001f));
            if(Glacier) TestTrue(TEXT("Frost follows full shots only"),
                Mode==0?(Frost()>.5f && Frost()<3.f):Frost()==0.f);
            TestEqual(TEXT("Only full motion moves the plate"),Drive.Part->GetRelativeLocation().X<0.,Mode==0);
            Gear->UpdatePresentation(Shooter,State,.31f);
            TestTrue(TEXT("Gauge still charging at 645 ms"),Gear->RemoteCharge()<1.f && (!Glacier || !Drive.Active));
            Gear->UpdatePresentation(Shooter,State,.026f);
            if(Glacier) TestEqual(TEXT("Frost clears on recovery"),Frost(),0.f);
            TestTrue(TEXT("Fully recovered after 670 ms"),Gear->RemoteCharge()==1.f && !Drive.Active);
        }
        if(Glacier){
            Viewer->EffectsPreset=1;
            Viewer->bStableView=Viewer->bReduced=false;
            Pool->PresentAction(Shooter->GetActorLocation(),2,0,true);
            Gear->UpdatePresentation(Shooter,State,.10f);
            TestTrue(TEXT("Glacier stroke in progress"),Drive.Active && Frost()>.5f);
            Viewer->bReduced=true;
            Gear->UpdatePresentation(Shooter,State,.10f);
            TestTrue(TEXT("Reducing motion cancels frost and travel but preserves charge"),
                !Drive.Active && Frost()==0.f && Drive.Part->GetRelativeLocation().IsNearlyZero() &&
                Gear->RemoteCharge()>0.f && Gear->RemoteCharge()<1.f);
            Gear->UpdatePresentation(Shooter,State,.5f);
            Viewer->bReduced=false;
        }
    }
    // Rime fires again before a full 550 ms mechanical stroke. Verify the
    // charge indication on its own, including when translation is disabled.
    State->Playlist=TEXT("FREEZE");
    Gear->UpdatePresentation(Shooter,State,.1f);
    auto& Fins=Gear->HeldAction;
    if(!TestTrue(TEXT("Mounted Rime fins and private display"),Fins.Rime && Fins.Part.IsValid() &&
        Fins.Emitter.IsValid() && Fins.Tune.Recharge && FMath::IsNearlyEqual(Fins.Tune.Period,.55))) return false;
    for(int32 Mode:{0,1,2,3,4}){
        Viewer->bReduced=Mode==1;
        Viewer->bStableView=Mode==2;
        Viewer->EffectsPreset=Mode==3?0:1;
        Shooter->HasteTime=Mode==4?10.f:0.f;
        const float Interval=.15f*(Mode==4?.74f:1.f);
        const bool Motion=Mode==0 || Mode==4;
        Pool->PresentAction(Shooter->GetActorLocation(),2,0,false);
        TestTrue(TEXT("Rime discharge has the actual cooldown"),Gear->RemoteCharge()==0.f &&
            FMath::IsNearlyEqual(Fins.ChargePeriod,Interval,.0001f));
        Gear->UpdatePresentation(Shooter,State,.5f*Interval);
        TestTrue(TEXT("Half refill independent of fins and sound"),FMath::IsNearlyEqual(Gear->RemoteCharge(),.5f,.0001f) &&
            Fins.Emitter->K2_GetVectorParameterValue(TEXT("Signal")).Equals(Fins.Tune.Light*.86f,.001f));
        Gear->UpdatePresentation(Shooter,State,.5f*Interval);
        const FVector AtRestart=Fins.Part->GetRelativeLocation();
        TestTrue(TEXT("Rime ready while fins remain engaged"),Gear->RemoteCharge()>.999f &&
            (Motion?AtRestart.X < -3. && AtRestart.X >= -3.801:AtRestart.IsNearlyZero()));
        Pool->PresentAction(Shooter->GetActorLocation(),2,0,false);
        Gear->UpdatePresentation(Shooter,State,0.f);
        TestTrue(TEXT("No step at Rime retrigger"),Gear->RemoteCharge()==0.f &&
            Fins.Part->GetRelativeLocation().Equals(AtRestart,.0001));
        Gear->UpdatePresentation(Shooter,State,.15f);
        TestTrue(TEXT("Four linked fins reach their common stop"),Fins.Part->GetRelativeLocation().Equals(
            FVector(Motion?-3.8:0.,0.,0.),.0001));
        Gear->UpdatePresentation(Shooter,State,.41f);
        TestTrue(TEXT("Rime fully seated"),!Fins.Active && Fins.Part->GetRelativeLocation().IsNearlyZero());
    }
    Shooter->HasteTime=0.f;
    // Watch a real mounted Prism while muted. Simulated proxies have no
    // player input clock. Deliberately leave the local slot on the starter.
    constexpr uint8 PrismSlot=7;
    State->Playlist=TEXT("DM");
    PC->SetAsLocalPlayerController();
    Viewer->Health=0;
    Viewer->RespawnFocus=Shooter;
    PC->SetViewTarget(Shooter);
    Gear->Equipped=PrismSlot;
    Gear->Local.Selected=0;
    Shooter->NextPulse=0.f;
    Gear->UpdatePresentation(Shooter,State,.01f);
    auto& Prism=Gear->HeldAction;
    UMaterialInstanceDynamic* Diamond=nullptr;
    TInlineComponentArray<UStaticMeshComponent*> Parts(Shooter);
    for(auto* Part:Parts){
        if(!Part->ComponentHasTag(TEXT("ArenaCollector")) || !Part->IsVisible() || !Part->bOnlyOwnerSee ||
           !Part->GetStaticMesh() || Part->GetStaticMesh()->GetFName()!=TEXT("SM_Prism158")) continue;
        const int32 Ion=Part->GetMaterialIndex(TEXT("Ion"));
        if(Ion!=INDEX_NONE) Diamond=Cast<UMaterialInstanceDynamic>(Part->GetMaterial(Ion));
    }
    if(!TestTrue(TEXT("Independent held and watched Prism meters"),Diamond && Prism.Part.IsValid() &&
        Prism.Tune.Recharge && Prism.Emitter.IsValid() && Diamond!=Prism.Emitter.Get())) return false;
    auto CheckCharge=[&](float Expected){
        // HeldAction advances after UpdateViewModel. Read the new value
        // with no more elapsed time, as a second camera query would.
        Shooter->UpdateViewModel(State,0.f);
        const auto Signal=Prism.Tune.Light*ArenaView::FMechanism::ChargeLevel(Expected);
        TestTrue(TEXT("Prism refill uses the observed interval"),
            FMath::IsNearlyEqual(Gear->RemoteCharge(),Expected,.0001f));
        TestTrue(TEXT("Watched diamond and held emitter use that same charge"),
            Diamond->K2_GetVectorParameterValue(TEXT("Signal")).Equals(Signal,.001f) &&
            Prism.Emitter->K2_GetVectorParameterValue(TEXT("Signal")).Equals(Signal,.001f));
    };
    for(int32 Mode:{0,1,2,3}){
        Viewer->bReduced=Mode==1;
        Viewer->bStableView=Mode==2;
        Viewer->EffectsPreset=Mode==3?0:1;
        Shooter->HasteTime=Mode==1 || Mode==3?10.f:0.f;
        State->Rules.IntervalsMS.Reset();
        if(Mode>=2){
            State->Rules.IntervalsMS.SetNumZeroed(ArenaIntervals::Count);
            State->Rules.IntervalsMS[2*PrismSlot]=1100;
            State->Rules.IntervalsMS[2*PrismSlot+1]=930;
        }
        const float Period=Mode==0?1.45f:Mode==1?1.45f*.74f:Mode==2?1.1f:.93f*.74f;
        const uint32 Before=Gear->ShotSequence();
        Pool->PresentAction(Shooter->GetActorLocation(),2,PrismSlot,Mode==3);
        Gear->UpdatePresentation(Shooter,State,0.f);
        CheckCharge(0.f);
        TestTrue(TEXT("Only full motion starts a Prism slide"),
            Gear->ShotSequence()==Before+(Mode==0?1u:0u) && Prism.Active==(Mode==0));
        Gear->UpdatePresentation(Shooter,State,.5f*Period);
        CheckCharge(.5f);
        TestFalse(TEXT("Prism slide seats independently of the longer stock refill"),Prism.Active);
        Gear->UpdatePresentation(Shooter,State,.49f*Period);
        CheckCharge(.99f);
        Gear->UpdatePresentation(Shooter,State,.011f*Period);
        CheckCharge(1.f);
    }
    return !HasAnyErrors();
}

struct FArenaRailBeamProof
{
    static bool Run(FAutomationTestBase& Test,bool Glacier);
#if WITH_EDITOR
    static bool Arena(FAutomationTestBase& Test);
#endif
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaSleeveBeamTest,"ModArena.Gear.SleeveBeam",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaSleeveBeamTest::RunTest(const FString&)
{
    return FArenaRailBeamProof::Run(*this,false);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaGlacierBeamTest,"ModArena.Gear.GlacierBeam",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaGlacierBeamTest::RunTest(const FString&)
{
    return FArenaRailBeamProof::Run(*this,true);
}

bool FArenaRailBeamProof::Run(FAutomationTestBase& Test,bool Glacier)
{
    const auto Form=Glacier?ArenaCatalog::EForm::Beam:ArenaCatalog::EForm::Sleeve;
    const TCHAR* Label=Glacier?TEXT("Glacier"):TEXT("Lance");
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!Test.TestNotNull(TEXT("Rail world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Hero=World->SpawnActor<AArenaRunner>();
    auto* Card=World->SpawnActor<AArenaPlayer>();
    auto* Pool=State?State->FindComponentByClass<UArenaGearPool>():nullptr;
    if(!Test.TestTrue(TEXT("Rail fixture"),PC && Hero && Card && Pool && State->Alloy)) return false;
    State->bFromLobby=State->Ready=true;
    State->Playlist=Glacier?TEXT("INSTAFREEZE"):TEXT("INSTAGIB");
    PC->SetAsLocalPlayerController();
    PC->Possess(Hero);
    PC->SetViewTarget(Hero);
    Card->SetPlayerId(257);
    Hero->SetPlayerState(Card);
    Hero->bStableView=true;
    Hero->UpdateViewModel(State,.016f);
    TInlineComponentArray<UStaticMeshComponent*> Parts(Hero);
    const auto* Found=Parts.FindByPredicate([](const UStaticMeshComponent* Part){
        return Part->bOnlyOwnerSee && Part->ComponentHasTag(TEXT("ArenaMechanism"));
    });
    if(!Test.TestTrue(TEXT("First-person rail mechanism"),Found && (*Found)->GetStaticMesh())) return false;
    auto* Slide=*Found;
    const auto* Body=Parts.FindByPredicate([](const UStaticMeshComponent* Part){
        return Part->bOnlyOwnerSee && Part->ComponentHasTag(TEXT("ArenaCollector"));
    });
    if(!Test.TestTrue(TEXT("Mounted receiver"),Body && (*Body)->GetStaticMesh())) return false;
    auto* Barrel=Glacier?*Body:Slide;
    const double Front=Barrel->GetStaticMesh()->GetBoundingBox().Max.X;
    const FVector Lip=Glacier?Barrel->GetSocketTransform(TEXT("Muzzle"),RTS_Component).GetLocation():FVector(Front,0,0);
    if(!Test.TestTrue(TEXT("Imported muzzle at forward lip"),FMath::Abs(Lip.X-Front)<.05)) return false;
    const FVector Sight=Hero->Eyes->GetComponentLocation();
    const FRotator Facing=PC->GetControlRotation();
    const FVector End=Sight+Facing.Vector()*1700.;
    const FVector Wire=Sight+Facing.RotateVector({45,17,-16});
    for(float Fov:{80.f,106.f,125.f}){
        Hero->Eyes->SetFieldOfView(Fov);
        Slide->SetRelativeLocation(FVector(Fov==106.f?(Glacier?-6.:-1.4):0.,0.,0.));
        // Independently project the imported lip and the world-space trail
        // with their own focal lengths, without the runtime conversion helper.
        const FVector Local=Hero->Eyes->GetComponentTransform().InverseTransformPosition(
            Barrel->GetComponentTransform().TransformPosition(Lip));
        auto Screen=[](FVector V,double Angle){
            const double Focal=640./FMath::Tan(FMath::DegreesToRadians(Angle*.5));
            return FVector2D(640.+Focal*V.Y/V.X,360.-Focal*V.Z/V.X);
        };
        const FVector2D Expected=Screen(Local,Hero->Eyes->FirstPersonFieldOfView);
        Pool->PresentPulse(Hero,Sight,End,FVector::ZeroVector,true);
        if(!Test.TestTrue(TEXT("One full trail"),Pool->Pulses && Pool->Pulses->Beams.Trails.Num()==1 &&
            Pool->Pulses->Active==0)) return false;
        const auto& Trail=Pool->Pulses->Beams.Trails[0];
        if(!Test.TestTrue(TEXT("Active world trail"),Trail.Mesh.IsValid() && Trail.Age<Trail.Life)) return false;
        const FVector Start=Trail.Mesh->GetComponentLocation();
        const FVector2D Actual=Screen(Facing.UnrotateVector(Start-Sight),Fov);
        Test.AddInfo(FString::Printf(TEXT("%s FOV %.0f lip=%s beam=%s"),Label,Fov,*Expected.ToString(),*Actual.ToString()));
        Test.TestTrue(TEXT("Muzzle within one pixel and world impact unchanged"),Actual.Equals(Expected,1.) &&
            (Start+Trail.Mesh->GetForwardVector()*Trail.Length).Equals(End,.01));
        Pool->UpdatePulseArt(0,true);
        Hero->bReduced=true;
        for(int32 Id:{257,258,int32(INDEX_NONE)}){
            Pool->ShowPulse(Wire,End,FVector::ZeroVector,0,true,nullptr,false,EArenaImpactSurface::None,Sight-Wire,Id);
            if(!Test.TestTrue(TEXT("Single reduced trail"),Pool->Pulses->Active==1)) return false;
            const auto& Mark=Pool->Pulses->Marks[0];
            Test.TestTrue(TEXT("Only the owner uses the private muzzle"),Mark.Span &&
                Mark.Begin.Equals(Id==257?Start:Wire,.01) && Mark.End.Equals(End,.01));
            Test.TestTrue(TEXT("An absent remote rig retains the wire origin"),bool(Mark.FirstOrigin)==(Id==257));
            Pool->UpdatePulseArt(0,true);
            Test.TestFalse(TEXT("Stopping a pending span releases the pose callback"),bool(Mark.FirstOrigin));
        }
        Hero->bReduced=false;
    }
    Test.TestTrue(TEXT("Close hit cannot reverse the trail"),ArenaPulseArt::OwnerOrigin(PC,Hero,257,Form,Sight,Sight,
        Sight+Facing.Vector()*3.).Equals(Sight));

    // Standalone input calls ServerPulse synchronously, then updates the
    // weapon on scope exit. Measure the first visible core after both steps.
    constexpr float Dt=1.f/60.f;
    Hero->bStableView=false;
    Hero->EffectsPreset=1;
    Hero->Eyes->SetFieldOfView(106.f);
    Hero->UpdateViewModel(State,Dt);
    Hero->Flash=.085f;
    Hero->NextPulse=Hero->LocalPulsePeriod=.67f;
    Pool->PresentPulse(Hero,Sight,End,FVector::ZeroVector,true);
    Hero->UpdateViewModel(State,Dt);
    Pool->UpdatePulseArt(Dt,false);
    const auto& Shot=Pool->Pulses->Beams.Trails[0];
    if(!Test.TestTrue(TEXT("Visible first recoil frame"),Shot.Shown && Shot.Mesh.IsValid() &&
        Shot.Mesh->IsVisible() && Slide->GetRelativeLocation().X<0.)) return false;
    const auto* Core=Shot.Mesh->GetProcMeshSection(0);
    if(!Test.TestTrue(TEXT("Two rings on the visible rail core"),Core && Core->bSectionVisible &&
        Core->ProcVertexBuffer.Num()==12)) return false;
    auto RingCenter=[&](int32 Offset){
        FVector Center=FVector::ZeroVector;
        for(int32 I=0;I<6;++I) Center+=Core->ProcVertexBuffer[Offset+I].Position;
        return Shot.Mesh->GetComponentTransform().TransformPosition(Center/6.);
    };
    FMinimalViewInfo View;
    Hero->CalcCamera(0.f,View);
    auto Pixel=[&](FVector Point,double FOV){
        const FVector Ray=View.Rotation.UnrotateVector(Point-View.Location);
        const double Focal=640./FMath::Tan(FMath::DegreesToRadians(FOV*.5));
        return FVector2D(640.+Focal*Ray.Y/Ray.X,360.-Focal*Ray.Z/Ray.X);
    };
    const FVector2D MovingLip=Pixel(Barrel->GetComponentTransform().TransformPosition(Lip),View.FirstPersonFOV);
    const FVector StartAtFire=RingCenter(0);
    const FVector2D VisibleCore=Pixel(StartAtFire,View.FOV);
    Test.AddInfo(FString::Printf(TEXT("%s recoil lip=%s beam=%s gap=%.2f px"),Label,
        *MovingLip.ToString(),*VisibleCore.ToString(),(MovingLip-VisibleCore).Size()));
    Test.TestTrue(TEXT("First visible core meets the recoiling muzzle within one pixel"),
        (MovingLip-VisibleCore).Size()<=1.);
    Test.TestTrue(TEXT("First visible impact stays on the hit"),RingCenter(6).Equals(End,.01));
    Hero->Flash-=Dt;
    Hero->UpdateViewModel(State,Dt);
    Pool->UpdatePulseArt(Dt,false);
    Test.TestTrue(TEXT("Trail stays in world space as the slide continues to move"),
        RingCenter(0).Equals(StartAtFire,.01) && RingCenter(6).Equals(End,.01));

    // Reduced effects draw a scaled sphere. Stable view would hide the kick
    // that occurs between dispatch and the first visible pose.
    Pool->UpdatePulseArt(0,true);
    Hero->Flash=Hero->NextPulse=0.f;
    Hero->bReduced=Hero->bStableView=true;
    Hero->UpdateViewModel(State,Dt);
    Hero->bStableView=false;
    Hero->UpdateViewModel(State,Dt);
    Hero->Flash=.085f;
    Hero->NextPulse=Hero->LocalPulsePeriod;
    Pool->PresentPulse(Hero,Sight,End,FVector::ZeroVector,true);
    if(!Test.TestTrue(TEXT("One reduced span queued"),Pool->Pulses->Active==1 && Pool->Pulses->Marks[0].Span)) return false;
    const auto& Span=Pool->Pulses->Marks[0];
    const FVector BeforeKick=Span.Begin;
    Hero->UpdateViewModel(State,Dt);
    Pool->UpdatePulseArt(Dt,false);
    if(!Test.TestTrue(TEXT("Reduced span shown exactly once after rebase"),Span.Shown && Span.Shape.IsValid() &&
        Span.Shape->IsVisible() && !Span.FirstOrigin)) return false;
    auto Endpoint=[&](double X){return Span.Shape->GetComponentTransform().TransformPosition({X,0.,0.});};
    Hero->CalcCamera(0.f,View);
    const FVector2D ReducedLip=Pixel(Barrel->GetComponentTransform().TransformPosition(Lip),View.FirstPersonFOV);
    const FVector VisibleStart=Endpoint(-50.);
    const double InitialGap=(Pixel(BeforeKick,View.FOV)-ReducedLip).Size();
    const double Gap=(Pixel(VisibleStart,View.FOV)-ReducedLip).Size();
    Test.AddInfo(FString::Printf(TEXT("%s reduced recoil gap before=%.2f after=%.2f px"),Label,InitialGap,Gap));
    Test.TestTrue(TEXT("Reduced first frame closes a measurable recoil gap"),InitialGap>1. && Gap<1.);
    Test.TestTrue(TEXT("Reduced first frame holds the impact"),Endpoint(50.).Equals(End,.01));
    Hero->Flash-=Dt;
    Hero->UpdateViewModel(State,Dt);
    Pool->UpdatePulseArt(Dt,false);
    Test.TestTrue(TEXT("Reduced second frame stays fixed while the rig recovers"),Span.Shape->IsVisible() &&
        Endpoint(-50.).Equals(VisibleStart,.01) && Endpoint(50.).Equals(End,.01));
    return !Test.HasAnyErrors();
}

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaEnergyFeedbackTest,"ModArena.Gear.ArenaEnergyFeedback",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaEnergyFeedbackTest::RunTest(const FString&)
{
    return FArenaRailBeamProof::Arena(*this);
}

bool FArenaRailBeamProof::Arena(FAutomationTestBase& Test)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!Test.TestNotNull(TEXT("Energy world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Hero=World->SpawnActor<AArenaRunner>();
    auto* Card=World->SpawnActor<AArenaPlayer>();
    auto* Pool=State?State->FindComponentByClass<UArenaGearPool>():nullptr;
    if(!Test.TestTrue(TEXT("Energy fixture"),PC && Hero && Card && Pool && State->Alloy)) return false;
    State->bFromLobby=State->Ready=true;
    State->Playlist=TEXT("DM");
    PC->SetAsLocalPlayerController();
    PC->Possess(Hero);
    PC->SetViewTarget(Hero);
    Card->SetPlayerId(257);
    Hero->SetPlayerState(Card);
    Hero->bStableView=true;
    constexpr float Dt=1.f/60.f;
    Hero->EffectsPreset=1;
    const FVector Sight=Hero->Eyes->GetComponentLocation();
    const FRotator Facing=PC->GetControlRotation();
    const FVector End=Sight+Facing.Vector()*1700.;
    const FVector Wire=Sight+Facing.RotateVector({45,17,-16});
    for(bool Reduced:{true,false}){
        Hero->bReduced=Reduced;
        for(bool Heavy:{true,false}) for(bool Hit:{true,false}){
            Pool->UpdatePulseArt(0,true);
            Pool->NiagaraFX=MakeShared<FArenaNiagaraPool>();
            Pool->ShowPulse(Sight,Sight+Facing.Vector()*140.,Hit?-Facing.Vector():FVector::ZeroVector,3,
                Heavy,nullptr,false,Hit?EArenaImpactSurface::Metal:EArenaImpactSurface::None);
            Test.TestTrue(TEXT("Flux swing emits only contact arcs"),Pool->Pulses->Active==(Reduced?1:2) &&
                Pool->NiagaraFX->Entries.IsEmpty());
        }
    }
    {
        const auto& Item=ArenaCatalog::Base[0];
        TGuardValue<ArenaView::FReviewMount> Review(ArenaView::Review,{Hero,&Item,false});
        Hero->UpdateViewModel(State,Dt);
        Pool->UpdatePulseArt(0,true);
        Pool->PresentPulse(Hero,Sight,End,FVector::ZeroVector,false,0);
        if(!Test.TestEqual(TEXT("Single Pulse glint"),Pool->Pulses->Active,1)) return false;
        Hero->RecoilPitch=2.f;
        const auto Tip=ArenaPulseArt::OwnerOrigin(PC,Hero,257,Item.Form,Sight,Sight,End);
        Pool->UpdatePulseArt(Dt,false);
        const auto& Mark=Pool->Pulses->Marks[0];
        const FVector Dir=(End-Tip).GetSafeNormal();
        Test.TestTrue(TEXT("Glint rebases to the firing pose once and preserves the contact and short length"),
            !Mark.FirstOrigin && !Tip.Equals(Sight,.01) && Mark.Bullet && Mark.Length<=9.f &&
            Mark.Begin.Equals(Tip+Dir*(72.+Mark.Length*.5),.01) && Mark.End.Equals(End-Dir*(Mark.Length*.5),.01));
        Hero->RecoilPitch=0.f;
    }
    for(uint8 Key:{6,7}){
        const auto& Item=ArenaCatalog::Base[Key];
        TGuardValue<ArenaView::FReviewMount> Review(ArenaView::Review,{Hero,&Item,false});
        Hero->UpdateViewModel(State,Dt);
        const auto Tip=ArenaPulseArt::OwnerOrigin(PC,Hero,257,Item.Form,Wire,Sight,End);
        Test.TestFalse(TEXT("Arena beam has a private origin"),Tip.Equals(Wire,.01));
        for(bool Reduced:{true,false}){
            for(int32 Id:{257,258}){
                Pool->UpdatePulseArt(0,true);
                Pool->NiagaraFX=MakeShared<FArenaNiagaraPool>();
                Hero->bReduced=Reduced;
                Pool->ShowPulse(Wire,End,-Facing.Vector(),Key,false,nullptr,false,EArenaImpactSurface::Metal,Sight-Wire,Id);
                Test.TestTrue(TEXT("No shared muzzle or impact spray"),Pool->NiagaraFX->Entries.IsEmpty());
                const auto Expected=Id==257?Tip:Wire;
                if(Reduced){
                    if(!Test.TestEqual(TEXT("One reduced beam"),Pool->Pulses->Active,1)) return false;
                    const auto& Beam=Pool->Pulses->Marks[0];
                    Test.TestTrue(TEXT("Reduced beam endpoints and recoil callback"),Beam.Span &&
                        Beam.Begin.Equals(Expected,.01) && Beam.End.Equals(End,.01) && bool(Beam.FirstOrigin)==(Id==257));
                }else{
                    const auto* Beam=Pool->Pulses->Beams.Trails.FindByPredicate([](const auto& T){return T.Mesh.IsValid() && T.Age<T.Life;});
                    if(!Test.TestNotNull(TEXT("Active Arena beam"),Beam)) return false;
                    const auto Origin=Beam->Mesh->GetComponentLocation();
                    Test.TestTrue(TEXT("Arena beam endpoints"),Origin.Equals(Expected,.01) &&
                        (Origin+Beam->Mesh->GetForwardVector()*Beam->Length).Equals(End,.01));
                }
            }
        }
    }
    return !Test.HasAnyErrors();
}
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaPulseArtTest,"ModArena.Gear.PulseArt",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaPulseArtTest::RunTest(const FString&)
{
    using namespace ArenaPulseArt;
    for(uint8 I=0;I<ArenaCatalog::CircuitSize;++I){
        TestTrue(TEXT("Circuit launch identity"),Resolve(TEXT("circuit"),Encode(TEXT("circuit"),I,(I+1)%ArenaCatalog::CircuitSize,0))==&ArenaCatalog::Circuit[I]);
    }
    for(uint8 I=0;I<ArenaCatalog::Size;++I){
        TestTrue(TEXT("confirmed slot"),Resolve(TEXT("arena"),Encode(TEXT("arena"),255,I,0))==&ArenaCatalog::Base[I]);
        TestTrue(TEXT("launch slot survives a switch"),Resolve(TEXT("arena"),Encode(TEXT("arena"),I,(I+1)%ArenaCatalog::Size,0))==&ArenaCatalog::Base[I]);
    }
    for(const TCHAR* Pack:{TEXT("salt"),TEXT("surge"),TEXT("freeze"),TEXT("beam"),TEXT("instafreeze"),TEXT("relay")}){
        const auto Items=ArenaCatalog::Rows(Pack);
        TestFalse(TEXT("known conversion"),Items.IsEmpty());
        for(int32 I=0;I<Items.Num();++I){
            const uint8 Style=Encode(Pack,255,7,I);
            TestTrue(TEXT("source kit supplies color and form"),Resolve(Pack,Style)==&Items[I]);
        }
    }
    using F=ArenaCatalog::EForm;
    for(const auto& Row:ArenaCatalog::Rows(TEXT("salt"))){
        for(bool Alt:{false,true}){
            const auto Type=Path(Row.Form,Alt);
            TestTrue(TEXT("No sustained Salt paths"),Type!=EPath::Beam && Type!=EPath::Arc);
        }
    }
    for(uint8 Role=0;Role<4;++Role){
        const auto* Shot=Resolve(TEXT("relay"),Encode(TEXT("relay"),Role,0,4));
        TestTrue(TEXT("A delayed Relay impact cannot become a second shot after switching to Kite"),
            Shot && Path(Shot->Form,false)==EPath::Field && Path(Shot->Form,true)==EPath::Field);
    }
    TestTrue(TEXT("Both flak triggers only kick remains in flight"),
        Path(F::Bloom,false)==EPath::Field && Path(F::Bloom,true)==EPath::Field &&
        Path(F::Bloom,false,true)==EPath::Field);
    TestTrue(TEXT("Carbine, shotgun and machine gun use bullets"),Path(F::Pulse,false)==EPath::Trace && Path(F::Nova,false)==EPath::Trace && Path(F::Tide,true)==EPath::Trace);
    TestTrue(TEXT("Weaver fires ordinary bullets on both triggers"),
        Path(F::Weaver,false)==EPath::Trace && Path(F::Weaver,true)==EPath::Trace);
    for (F Form : {F::Pulse, F::Tide, F::Nova, F::SaltPrism, F::Needle, F::Fold, F::Weaver}){
        for(bool Heavy : {false,true})
            TestFalse(TEXT("Ballistic hits never detonate"),IsBlast(Path(Form,Heavy),Heavy));
    }
    TestTrue(TEXT("Projectile contacts still detonate"),IsBlast(EPath::Field,false));
    TestFalse(TEXT("Heavy contact is not explosive"),IsBlast(Path(F::Flux,true),true));
    for(bool Alt:{false,true}){
        TestTrue(TEXT("Hammer contact and beacon relocation never use firearm or blast paths"),
            Path(F::ImpactHammer,Alt)==EPath::Contact && !IsBlast(Path(F::ImpactHammer,Alt),Alt) &&
            Path(F::Translocator,Alt)==EPath::Utility && !IsBlast(Path(F::Translocator,Alt),Alt));
    }
    TestTrue(TEXT("Nexus orb impact is distinct from a beam combo"),
        Path(F::Nexus,true)==EPath::Field && Path(F::Nexus,true,true)==EPath::Beam && Path(F::Nexus,false)==EPath::Beam);
    TestTrue(TEXT("Contact stays local"),Path(F::Knot,false)==EPath::Contact && Path(F::Wrench,false)==EPath::Contact && Path(F::Flux,true)==EPath::Contact);
    TestTrue(TEXT("Utility and primary differ"),Path(F::Chime,true)==EPath::Utility && Path(F::Chime,false)==EPath::Trace);
    TestTrue(TEXT("Explicit energy only"),Path(F::Arc,false)==EPath::Arc &&
        Path(F::Sleeve,false)==EPath::Beam && Path(F::Sleeve,true)==EPath::Beam &&
        Path(F::Beam,true)==EPath::Beam && Path(F::Prism,false)==EPath::Beam && Path(F::SaltPrism,true)==EPath::Trace);
    TestEqual(TEXT("Salt wire style"),Encode(TEXT("salt"),255,0,2),uint8(11));
    TestEqual(TEXT("Surge wire style"),Encode(TEXT("surge"),255,0,0),uint8(12));
    TestTrue(TEXT("invalid style discarded"),!Resolve(TEXT("arena"),255) && !Resolve(TEXT("salt"),8));
    return true;
}

#if WITH_EDITOR
#include "Engine/Engine.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaVariantFXTest,"ModArena.Gear.VariantEffects",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaVariantFXTest::RunTest(const FString&)
{
    AArenaState* S=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts())
        if(auto* W=Context.World(); Context.WorldType==EWorldType::Game && W && W->GetNetMode()==NM_Standalone)
            S=W->GetGameState<AArenaState>();
    if(!S || !S->Sphere || !S->Block || !S->Alloy){AddError(TEXT("Needs isolated game world"));return false;}
    using E=FArenaBeamTrails::EStyle;
    FArenaPulseCloud Cloud;
    const FVector Start(5,12,23),End(8005,12,23),Wall(-1,0,0);
    for(bool Alt:{false,true}) for(bool Low:{false,true}){
        Cloud.GelSplash(S,End,Wall,Alt,Low,110.);
        TestEqual(TEXT("Vault splash density"),Cloud.Active,Low?3:Alt?12:8);
        for(const auto& Drop:Cloud.Marks) if(Drop.Age<Drop.Duration)
            TestTrue(TEXT("Compact gel arcs with no white core"),Drop.Puff && Drop.Bend.Z>0 &&
                !Drop.Span && Drop.Width<2.4f && Drop.Glow<.5f && Drop.Duration<=.25f);
        // The first tick guarantees one draw even after a hitch.
        for(int32 Frame=0;Frame<16;++Frame) Cloud.Update(1.f/60.f,false);
        TestEqual(TEXT("Vault droplets retire"),Cloud.Active,0);
    }
    // Reuse the same trail for both materials and then for a forked bolt.
    for(const TCHAR* Pack:{TEXT("beam"),TEXT("instafreeze"),TEXT("surge"),TEXT("freeze")}){
        const auto* Row=ArenaPulseArt::Resolve(Pack,ArenaPulseArt::Encode(Pack,255,8,0));
        if(!TestNotNull(TEXT("Variant catalog entry"),Row)) return false;
        const bool Ice=FCString::Strcmp(Pack,TEXT("instafreeze"))==0;
        const bool Surge=FCString::Strcmp(Pack,TEXT("surge"))==0;
        const bool Frost=FCString::Strcmp(Pack,TEXT("freeze"))==0;
        Cloud.Variant(S,nullptr,*Row,Start,End,Wall,EArenaImpactSurface::Concrete,false);
        Cloud.Update(.01f,false);
        TestEqual(TEXT("Distinct contact patterns"),Cloud.Active,Frost?10:Ice?14:Surge?12:6);
        if(Frost){
            for(int32 I=0;I<3;++I){
                const auto& Mark=Cloud.Marks[I];
                TestTrue(TEXT("Traveling frost shards use flat geometry"),Mark.Shown && Mark.Debris &&
                    !Mark.Span && Mark.Shape->GetStaticMesh()==S->Block && Mark.End.Equals(End));
            }
        }else{
            if(!TestEqual(TEXT("Pooled beam reused"),Cloud.Beams.Trails.Num(),1)) return false;
            const auto& Trail=Cloud.Beams.Trails[0];
            TestTrue(TEXT("Signature and geometry"),Trail.Style==(Surge?E::Surge:Ice?E::Glacier:E::Lance) &&
                Trail.Shown && Trail.Mesh->GetNumSections()==3 && Trail.Length==8000.);
            TestTrue(TEXT("Rail variants use translucent plasma coils; Surge stays opaque"),
                (Trail.Mesh->GetMaterial(1)->GetBlendMode()==BLEND_Translucent)==!Surge);
            TestEqual(TEXT("Signature lifetime"),Trail.Life,Surge?.088f:.9f);
            Cloud.Update(Surge?.079f:.891f,false);
            TestFalse(TEXT("Trail retires"),Trail.Mesh->IsVisible());
        }
        Cloud.Update(0,true);
        Cloud.Variant(S,nullptr,*Row,Start,End,FVector::ZeroVector,EArenaImpactSurface::None,true);
        Cloud.Update(.01f,false);
        TestTrue(TEXT("Reduced miss leaves one path and no impact"),Cloud.Active==1 &&
            Cloud.Marks[0].Span==!Frost && !Cloud.Beams.Trails[0].Mesh->IsVisible());
        Cloud.Update(0,true);
        TestEqual(TEXT("Reset clears all particles"),Cloud.Active,0);
    }
    for(auto& Mark:Cloud.Marks) if(Mark.Shape.IsValid()) Mark.Shape->DestroyComponent();
    for(auto& Trail:Cloud.Beams.Trails) if(Trail.Mesh.IsValid()) Trail.Mesh->DestroyComponent();
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaPulsePoolTest,"ModArena.Gear.PulsePool",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaPulsePoolTest::RunTest(const FString&)
{
    AArenaState* S=nullptr;
    for(const auto& Context:GEngine->GetWorldContexts())
        if(auto* W=Context.World(); Context.WorldType==EWorldType::Game && W && W->GetNetMode()==NM_Standalone)
            S=W->GetGameState<AArenaState>();
    if(!S || !S->Sphere || !S->Alloy){AddError(TEXT("Needs isolated game world"));return false;}
    FArenaPulseCloud Cloud;
    const FVector Start(22,10,135),End(1022,10,135);
    auto Spawn=[&](bool Line,float Delay=0){
        Cloud.Add(S,FLinearColor::White,Start,End,FVector::ZeroVector,Line?1000.f:21.f,1,1,.081f,Delay,false,Line);
    };
    for(int Rate:{30,60,144,360,480}){
        const float Dt=1.f/Rate;
        auto& Strand=Cloud.Add(S,FLinearColor::White,Start,End,FVector::ZeroVector,32,2.1f,1,.081f,0,false);
        Strand.StartAtBore=true;
        FVector Final=Start+FVector(0,10,0);
        Strand.FirstOrigin=[&Final]{return Final;};
        Cloud.Update(Dt,false);
        const auto* Shape=Strand.Shape.Get();
        if(!TestTrue(TEXT("Registered pistol strand starts on final pose"),Shape && Shape->IsRegistered() &&
           Shape->IsVisible() && Shape->GetComponentLocation().Equals(Final,.001))) return false;
        const FVector Expected=FMath::Lerp(Final,End,double(Dt/Strand.Duration));
        Final+=FVector(0,20,0);
        Cloud.Update(Dt,false);
        TestTrue(TEXT("Pistol detaches and advances at normal speed"),Shape->GetComponentLocation().Equals(Expected,.001));
        Cloud.Update(0,true);
        Spawn(false); Spawn(true);
        const float Step=1.f/Rate;
        double Last=Start.X;
        int32 Frames=0;
        while(Cloud.Active && Frames<=Rate){
            Cloud.Update(Step,false);
            ++Frames;
            if(!Cloud.Active) break;
            auto* Short=Cloud.Marks[0].Shape.Get();
            auto* Line=Cloud.Marks[1].Shape.Get();
            TestTrue(TEXT("Moving, short, collision free"),Short && Short->IsVisible() &&
                Short->GetComponentLocation().X>Last && Short->GetComponentLocation().X<=End.X &&
                Short->GetComponentScale().X<=.211 && Short->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
            TestTrue(TEXT("Fixed midpoint and length"),Line && Line->IsVisible() &&
                Line->GetComponentLocation().Equals((Start+End)*.5,.01) && FMath::IsNearlyEqual(Line->GetComponentScale().X,10.,.00001));
            if(Short) Last=Short->GetComponentLocation().X;
        }
        TestTrue(TEXT("Real-time expiry"),Frames>=2 && !Cloud.Active && FMath::Abs(Frames*Step-.081f)<=Step+.001f);
    }
    Spawn(false);
    Cloud.Update(.25f,false);
    TestTrue(TEXT("Hitch still displays the event"),Cloud.Active==1 && Cloud.Marks[0].Shape->IsVisible());
    Cloud.Update(.25f,false);
    TestEqual(TEXT("Hitch retires"),Cloud.Active,0);
    for(int32 I=0;I<400;++I) Spawn((I&1)!=0,I%3?.3f:0.f);
    TestTrue(TEXT("Bounded mixed burst"),Cloud.Active==FArenaPulseCloud::Limit && Cloud.Marks.Num()==FArenaPulseCloud::Limit);
    Cloud.Update(.016f,false);
    Cloud.Update(0,true);
    TestEqual(TEXT("Reset also cancels delayed marks"),Cloud.Active,0);
    for(auto& Mark:Cloud.Marks) if(Mark.Shape.IsValid()){
        TestFalse(TEXT("Nothing visible after reset"),Mark.Shape->IsVisible());
        Mark.Shape->DestroyComponent();
    }
    return true;
}
#endif
#endif
