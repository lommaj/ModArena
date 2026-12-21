#include "ArenaGear.h"
#include "ArenaMode.h"
#include "ArenaCatalog.h"
#include "ArenaVFX.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"

namespace ArenaPulseArt
{
enum class EPath:uint8 { Pulse,Trace,Contact,Beam,Arc,Field,Utility };
static EPath Path(ArenaCatalog::EForm Form,bool Alternate)
{
    using F=ArenaCatalog::EForm;
    switch(Form){
    case F::Beam: case F::Prism: return EPath::Beam;
    case F::Nexus: return Alternate?EPath::Field:EPath::Beam;
    case F::Arc: return EPath::Arc;
    case F::Chorus: return Alternate?EPath::Arc:EPath::Field;
    case F::Flux: case F::Knot: return EPath::Contact;
    case F::Comet: case F::Vortex: case F::Eclipse:
    case F::Loop: case F::Vault: case F::Bloom: case F::Wisp: case F::Crown:
    case F::Courier: case F::Warden: case F::Mender: case F::Anchor:
        return EPath::Field; // Flight is drawn from authoritative snapshots.
    case F::Chime: case F::Veil:
        return Alternate?EPath::Utility:EPath::Trace;
    case F::Pulse: case F::Nova:
    case F::Tide: case F::Spark: case F::Wave: case F::SaltPrism: case F::Skip:
    case F::Reach: case F::Fold: case F::Needle: case F::Duet:
    case F::Kite: case F::Weaver:
        return EPath::Trace;
    default:return EPath::Pulse;
    }
}
#if WITH_EDITOR
static bool Audit()
{
    static const bool Enabled=FParse::Param(FCommandLine::Get(),TEXT("PulseProof"));
    return Enabled;
}
static const TCHAR* Label(EPath Type)
{
    const TCHAR* Names[]={TEXT("pulse"),TEXT("trace"),TEXT("contact"),TEXT("beam"),TEXT("arc"),TEXT("field"),TEXT("utility")};
    return Names[int32(Type)];
}
#endif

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
    return uint8(Offset(Pack)+(Items.IsValidIndex(Kit)?Kit:0));
}

static const ArenaCatalog::FRow* Resolve(const FString& Pack,uint8 Style)
{
    // Non-playlist practice scenes use the base appearance.
    const auto Items=Pack=="none"?ArenaCatalog::Rows(TEXT("arena")):ArenaCatalog::Rows(Pack);
    const int32 Index=int32(Style)-Offset(Pack);
    return Items.IsValidIndex(Index)?&Items[Index]:nullptr;
}
}

// A bounded pool of short-lived, non-colliding marks. Clients animate a visual
// event from the already resolved endpoints. This code never queries the world.
struct FArenaPulseCloud
{
    struct FMark
    {
        TWeakObjectPtr<UStaticMeshComponent> Shape;
        TWeakObjectPtr<UMaterialInstanceDynamic> Paint;
        FVector Begin,End,Bend;
        float Age=1,Duration=0,Length=0,Width=0,Glow=0;
        bool Puff=false,Span=false,Shown=false;
    };
    TArray<FMark> Marks;
    int32 Cursor=0;
    int32 Active=0;
    static constexpr int32 Limit=256;

    void Add(AArenaState* State,FLinearColor Color,FVector Start,FVector Finish,FVector Curve,
             float Length,float Width,float Intensity,float Seconds,float Delay,bool Puff,bool Span=false)
    {
        int32 Index=Marks.IndexOfByPredicate([](const FMark& M){return M.Age>=M.Duration;});
        if(Index==INDEX_NONE){
            if(Marks.Num()<Limit) Index=Marks.AddDefaulted();
            else {Index=Cursor;Cursor=(Cursor+1)%Limit;}
        }
        auto& M=Marks[Index];
        if(!M.Shape.IsValid()){
            auto* Shape=NewObject<UStaticMeshComponent>(State);
            Shape->SetStaticMesh(State->Sphere);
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
        M.Paint->SetVectorParameterValue(TEXT("Tint"),Color);
        M.Begin=Start; M.End=Finish; M.Bend=Curve;
        M.Length=Length; M.Width=Width; M.Glow=Intensity; M.Puff=Puff; M.Span=Span; M.Shown=false;
        if(M.Age>=M.Duration) ++Active;
        M.Duration=Seconds;
        M.Age=-Delay;
    }

    void Update(float Dt,bool Stop)
    {
        if(!Active) return;
        for(auto& M:Marks){
            if(M.Age>=M.Duration) continue;
            M.Age=Stop?M.Duration:M.Age+Dt;
            // Even a single long frame may not swallow a new cosmetic event.
            if(!Stop && !M.Shown && M.Age>=M.Duration) M.Age=M.Duration*.5f;
            if(M.Age>=M.Duration || !M.Shape.IsValid() || !M.Paint.IsValid()){
                if(M.Shape.IsValid()) M.Shape->SetVisibility(false);
                M.Age=M.Duration;
                --Active;
                continue;
            }
            if(M.Age<0) continue;
            const float T=M.Age/M.Duration;
            const float U=M.Puff?1-FMath::Square(1-T):T;
            const FVector Axis=M.End-M.Begin;
            const FVector Pos=M.Span?M.Begin+Axis*.5:M.Begin+Axis*U+M.Bend*(4*U*(1-U));
            const FVector Tangent=Axis+M.Bend*(4-8*U);
            const float Size=M.Puff?FMath::Sin(PI*(.12f+.88f*T)):(1-.42f*T);
            const float Fade=1-T;
            M.Paint->SetScalarParameterValue(TEXT("Glow"),M.Glow*Fade);
            M.Shape->SetWorldTransform(FTransform(Tangent.Rotation(),Pos,
                FVector(M.Span?M.Length:M.Length*Size,M.Width*Size,M.Width*Size)*.01f));
            if(!M.Shape->IsVisible()) M.Shape->SetVisibility(true);
#if WITH_EDITOR
            if(!M.Shown && ArenaPulseArt::Audit() && !M.Puff){
                const float Extent=M.Shape->GetComponentScale().X*100;
                const bool Valid=M.Shape->IsRegistered() && M.Shape->IsVisible() &&
                    M.Shape->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                    (!M.Span || (FMath::Abs(Extent-Axis.Size())<.01 && M.Shape->GetComponentLocation().Equals((M.Begin+M.End)*.5,.01)));
                UE_LOG(LogTemp,Display,TEXT("PULSE_DRAW span=%d length=%.2f path=%.2f valid=%d"),M.Span,Extent,Axis.Size(),Valid);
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

void UArenaGearPool::PresentPulse(ACharacter* Source,FVector From,FVector End,FVector Normal,bool Burst,uint8 Origin)
{
    if(!Source || !Source->HasAuthority()) return;
    const auto* S=Cast<AArenaState>(GetOwner());
    if(!S || S->bLobbyOpen || S->Winner>=0) return;
    const auto* Gear=Source->FindComponentByClass<UArenaGear>();
    // Capture the source's role at contact. The viewer can be another
    // player, and a delayed base effect may predate an equipment switch.
    const uint8 Style=ArenaPulseArt::Encode(ArenaCatalog::Profile(S),Origin,
        Gear?Gear->ConfirmedSlot():0,ArenaCatalog::Kit(Cast<AArenaRunner>(Source)));
    if(PendingPulses.Num()>=48){
#if WITH_EDITOR
        if(ArenaPulseArt::Audit()) UE_LOG(LogTemp,Display,TEXT("PULSE_DROP full=48"));
#endif
        if(S->GetNetMode()==NM_ListenServer) ShowPulse(From,End,Normal,Style,Burst);
        return;
    }
#if WITH_EDITOR
    if(ArenaPulseArt::Audit()) UE_LOG(LogTemp,Display,TEXT("PULSE_SEND style=%d alt=%d distance=%.1f contact=%d dedicated=%d cloud=%d xyz=%.2f,%.2f,%.2f,%.2f,%.2f,%.2f"),
        Style,Burst,FVector::Distance(From,End),!Normal.IsNearlyZero(),S->GetNetMode()==NM_DedicatedServer,Pulses.IsValid(),
        From.X,From.Y,From.Z,End.X,End.Y,End.Z);
#endif
    // Solo and listen-host feedback is immediate and is never replayed locally.
    if(S->GetNetMode()!=NM_DedicatedServer) ShowPulse(From,End,Normal,Style,Burst);
    if(S->HasAuthority() && S->GetNetMode()!=NM_Standalone){
        auto& Event=PendingPulses.AddDefaulted_GetRef();
        Event.From=From;
        Event.End=End;
        Event.Normal=Normal;
        Event.Style=Style;
        Event.Burst=Burst;
    }
}

void UArenaGearPool::ShowPulses_Implementation(const TArray<FArenaPulseEvent>& Events)
{
    if(GetOwner()->GetNetMode()!=NM_Client) return;
    for(const auto& E:Events) ShowPulse(E.From,E.End,E.Normal,E.Style,E.Burst);
}

void UArenaGearPool::EmitProjectileTrail(FVector At,FVector BackwardDir,FLinearColor Tint,float Scale)
{
    auto* State=Cast<AArenaState>(GetOwner());
    if(!State || State->GetNetMode()==NM_DedicatedServer || !FApp::CanEverRender()) return;
    const auto* PC=GetWorld()?GetWorld()->GetFirstPlayerController():nullptr;
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const bool Reduced=Viewer && (Viewer->bReduced || Viewer->EffectsPreset==0);
    if(Reduced) return;
    if(!NiagaraFX) NiagaraFX=MakeShared<FArenaNiagaraPool>();
    // Billowing expanding smoke/vapor puff + bright exhaust ember sparks.
    NiagaraFX->SpawnSmokePuff(State,At,BackwardDir,Tint,Scale,Reduced);
    if(Scale>=0.70f) NiagaraFX->SpawnTrail(State,At,BackwardDir,FLinearColor(1.f,.56f,.14f),Scale*0.85f,Reduced);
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
void UArenaGearPool::PreviewPulse(FVector From,FVector End,FVector Normal,const TCHAR* PackName,uint8 Style,bool Burst)
{
    ShowPulse(From,End,Normal,Style,Burst,PackName);
}

void UArenaGearPool::ClearTransientFX()
{
    UpdatePulseArt(10.f,true);
}
#endif

void UArenaGearPool::ShowPulse(FVector From,FVector End,FVector Normal,uint8 Style,bool Burst,const TCHAR* OverridePack)
{
    auto* State=Cast<AArenaState>(GetOwner());
    if(!State || State->GetNetMode()==NM_DedicatedServer || !State->Sphere || !State->Alloy || State->bLobbyOpen || State->Winner>=0) return;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const bool Reduced=Viewer && (Viewer->bReduced || Viewer->EffectsPreset==0);
    const auto* Item=ArenaPulseArt::Resolve(OverridePack?OverridePack:ArenaCatalog::Profile(State),Style);
    if(!Item) return;
    using ArenaCatalog::EForm;
    using ArenaPulseArt::EPath;
    const auto Type=ArenaPulseArt::Path(Item->Form,Burst);
    const FVector Axis=FVector(End)-FVector(From);
    const float Distance=Axis.Size();
    if(Distance<1 || !FMath::IsFinite(Distance)) return;
    if(!Pulses) Pulses=MakeShared<FArenaPulseCloud>();
    if(!NiagaraFX) NiagaraFX=MakeShared<FArenaNiagaraPool>();
    const bool bNiagaraLive=FApp::CanEverRender() && !GUsingNullRHI && NiagaraFX->EnsureAssets();
    FVector A,B;
    const FVector Forward=Axis.GetSafeNormal();
    Forward.FindBestAxisVectors(A,B);
    const bool Ordinary=Type==EPath::Trace;
    const bool Fan=Item->Form==EForm::Fold || Item->Form==EForm::Tide;
    const bool Star=Item->Form==EForm::Frost;
    const bool Sniper=Item->Form==EForm::SaltPrism || Item->Form==EForm::Needle || Item->Form==EForm::Kite || Item->Form==EForm::Reach;
    const bool Suppressed=Item->Form==EForm::Veil && !Burst;
    const bool InstaFreezeMode=(State->Playlist=="INSTAFREEZE" || State->Playlist=="INSTAFREEZECTF");
    const FLinearColor Tint=
        Item->Form==EForm::Nexus ? FLinearColor(.74f,.18f,1.f) :
        Item->Form==EForm::Chorus ? FLinearColor(.08f,1.f,.36f) :
        Item->Form==EForm::Arc ? FLinearColor(.26f,.76f,1.f) :
        Item->Form==EForm::Prism ? FLinearColor(.10f,.84f,1.f) :
        (Item->Form==EForm::Beam && InstaFreezeMode) ? FLinearColor(.18f,.88f,1.f) :
        Item->Form==EForm::Beam ? FLinearColor(1.f,.24f,.16f) :
        Item->Form==EForm::Frost ? FLinearColor(.24f,.90f,1.f) :
        Item->Form==EForm::Surge ? FLinearColor(.42f,1.f,.10f) :
        Suppressed ? FLinearColor(.58f,.62f,.68f) :
        Sniper ? FLinearColor(.92f,.95f,1.f) :
        Ordinary ? FLinearColor(1.f,.74f,.28f) :
        Item->Tint;
    float Travel=0;
    const float Gain=Reduced?.35f:1.f;
#if WITH_EDITOR
    if(ArenaPulseArt::Audit()) UE_LOG(LogTemp,Display,TEXT("PULSE_RECV action=%s type=%s style=%d alt=%d distance=%.1f contact=%d reduced=%d xyz=%.2f,%.2f,%.2f,%.2f,%.2f,%.2f"),
        Item->Action,ArenaPulseArt::Label(Type),Style,Burst,Distance,!Normal.IsNearlyZero(),Reduced,
        From.X,From.Y,From.Z,End.X,End.Y,End.Z);
#endif
    auto Ribbon=[&](FVector X,FVector Y,FLinearColor Color,float Width,float Glow,float Seconds){
        Pulses->Add(State,Color,X,Y,FVector::ZeroVector,FVector::Distance(X,Y),Width,Glow*Gain,Seconds,0,false,true);
    };
    const double LiveTime=GetWorld()?GetWorld()->GetTimeSeconds():0.0;
    if(Type==EPath::Beam){
        const bool bShock=Item->Form==EForm::Nexus;
        const bool bShockCombo=bShock && Burst;
        // Core blinding inner laser beam + iconic lingering railgun helical spiral OR ASMD shock rings!
        Ribbon(From,End,FMath::Lerp(Tint,FLinearColor::White,.78f),bShockCombo?3.6f:1.9f,bShockCombo?16.f:12.f,bShock?.38f:.68f);
        if(!Reduced){
            Ribbon(From,End,Tint,bShockCombo?7.2f:3.8f,5.2f,bShock?.30f:.48f);
            if(bShock){
                // UT99 ASMD Shock Rifle: luminous violet shock rings spaced evenly along the beam!
                const int32 Rings=FMath::Clamp(int32(Distance/260.f),2,6);
                for(int32 R=1;R<=Rings;++R){
                    const FVector At=From+Axis*(double(R)/(Rings+1));
                    const FVector RingUp=A*16.0;
                    const FVector RingRt=B*16.0;
                    const float Dur=0.34f+0.04f*R;
                    Ribbon(At-RingUp,At+RingUp,Tint,2.4f,8.f,Dur);
                    Ribbon(At-RingRt,At+RingRt,Tint,2.4f,8.f,Dur);
                }
            }else{
                // Quake III Railgun / Instagib / InstaFreeze: iconic lingering helical plasma coil wrapping the beam!
                const int32 HelixSteps=FMath::Clamp(int32(Distance/95.f),10,28);
                const double Turns=FMath::Clamp(Distance/380.0,2.5,6.0);
                const double Radius=InstaFreezeMode?10.5:9.0;
                FVector PrevPt=From;
                for(int32 H=1;H<=HelixSteps;++H){
                    const double T=double(H)/HelixSteps;
                    const double Ang=T*Turns*UE_TWO_PI;
                    const double Env=FMath::Sin(UE_DOUBLE_PI*FMath::Clamp(T*6.0,0.0,0.5));
                    const FVector NextPt=From+Axis*T+(A*FMath::Cos(Ang)+B*FMath::Sin(Ang))*(Radius*Env);
                    if(H>1) Ribbon(PrevPt,NextPt,Tint,2.2f,7.5f,0.95f);
                    PrevPt=NextPt;
                }
            }
        }
    }else if(Type==EPath::Arc){
        const bool bPulseBeam=Item->Form==EForm::Chorus;
        const int32 Segments=Reduced?4:(bPulseBeam?8:11);
        const double JitterSeed=LiveTime*(bPulseBeam?26.0:58.0);
        FVector Previous=From;
        for(int32 I=1;I<=Segments;++I){
            const double T=double(I)/Segments;
            const double Envelope=FMath::Sin(UE_DOUBLE_PI*T);
            const double Amp=bPulseBeam?FMath::Min(9.5,Distance*.028):FMath::Min(15.5,Distance*.052);
            const FVector Offset=(A*FMath::Sin(JitterSeed+I*2.9)+B*FMath::Cos(JitterSeed*1.37+I*4.3))*Amp*Envelope;
            const FVector Next=I==Segments?FVector(End):FVector(From)+Axis*T+Offset;
            Ribbon(Previous,Next,FMath::Lerp(Tint,FLinearColor::White,.65f),bPulseBeam?3.2f:2.1f,11.f,.075f);
            if(!Reduced){
                Ribbon(Previous,Next,Tint,bPulseBeam?6.2f:4.4f,5.5f,.068f);
                // Branching crackling lightning forks on Quake 3 Lightning Gun!
                if(!bPulseBeam && (I==3 || I==7) && I<Segments){
                    const FVector ForkEnd=Next+(A*FMath::Cos(JitterSeed+I*5.1)+B*FMath::Sin(JitterSeed+I*3.7))*34.0+Forward*45.0;
                    Ribbon(Next,ForkEnd,Tint,1.5f,7.f,.055f);
                }
            }
            Previous=Next;
        }
    }else if(Ordinary){
        if(Sniper){
            // Crisp lingering supersonic white-silver contrail for AWP / UT99 Sniper / Q3F Recon!
            Ribbon(From,End,FLinearColor(.92f,.95f,1.f),1.15f,3.8f,0.38f);
            if(!Reduced) Ribbon(From,End,FLinearColor(.68f,.78f,.90f),2.2f,1.2f,0.28f);
        }else{
            // Sleek, fast ballistic bullet tracer (never a fat cartoon orb).
            Travel=FMath::Clamp(.018f+Distance*.000014f,.024f,.062f);
            const float Length=FMath::Min(.22f*Distance,Fan?18.f:Suppressed?16.f:34.f);
            const float Width=Fan?.62f:Suppressed?.48f:.78f;
            const float Glow=Suppressed?1.1f:3.4f;
            const FVector Inset=Forward*(Length*.5f);
            Pulses->Add(State,Tint,From+Inset,End-Inset,FVector::ZeroVector,Length,Width,
                        Glow*Gain,Travel,0,false);
        }
    }else if(Type==EPath::Contact){
        const bool bKnife=Item->Form==EForm::Knot;
        const float Reach=FMath::Min(Distance,135.f);
        const FVector Sweep=FVector(From)+Forward*Reach*.73;
        const float Span=FMath::Min(38.f,Reach*.34f);
        Travel=.078f;
        const FLinearColor SlashCol=bKnife?FLinearColor(.88f,.94f,1.f):FLinearColor(.16f,.92f,1.f);
        Pulses->Add(State,SlashCol,Sweep-A*Span,Sweep+A*Span,Forward*Span*.85+B*Span*.24,
                    Span*.90f,bKnife?1.4f:3.0f,5.2f*Gain,Travel,0,false);
        if(!bKnife && !Reduced){
            // Quake 3 Gauntlet electric buzzsaw secondary spark arc.
            Pulses->Add(State,FLinearColor::White,Sweep+A*Span*.7-B*10,Sweep-A*Span*.7+B*10,Forward*Span*.6,
                        Span*.75f,1.8f,7.5f*Gain,.065f,0,false);
        }
    }else if(Type==EPath::Utility){
        for(int I=-1;I<=1;++I){
            if(Reduced && I) continue;
            Pulses->Add(State,Tint,End+FVector(11*I,0,-16),End+FVector(11*I,0,33),B*I*4,
                        7,6,2.f*Gain,.26f,.025f*(I+1),true);
        }
        return;
    }else if(Type!=EPath::Field){
        // Freeze Tag Cryo Rifle (Frost) & Surge Rifle: crisp multi-filament energy shards!
        Travel=FMath::Clamp(.038f+Distance*.000024f,.042f,.095f);
        const int32 Count=Reduced?1:Burst?5:Star?3:2;
        for(int32 I=0;I<Count;++I){
            const double Angle=UE_TWO_PI*I/Count+LiveTime*8.0;
            const FVector Radial=A*FMath::Cos(Angle)+B*FMath::Sin(Angle);
            const double Span=Count==1?0.:FMath::Min(double(Distance)*.032,Burst?24.:9.);
            const float Length=FMath::Min(Distance*.22f,Star?22.f:32.f);
            const auto Color=I%2?FMath::Lerp(Tint,FLinearColor::White,.55f):Tint;
            Pulses->Add(State,Color,From,End,Radial*Span,Length,Star?1.8f:2.1f,6.5f*Gain,Travel,0,false);
        }
    }
    if(bNiagaraLive && Type!=EPath::Utility && Type!=EPath::Contact && !Suppressed){
        const float MuzzleScale=Burst?1.30f:(Sniper?1.35f:(Type==EPath::Beam || Type==EPath::Arc?1.15f:(Fan?1.25f:.80f)));
        NiagaraFX->SpawnMuzzle(State,From,Forward,Tint,MuzzleScale,Reduced);
        if(Ordinary && !Fan && !Sniper) NiagaraFX->SpawnTracer(State,From,End,Tint,.72f,Reduced);
    }
    // Surface contact / detonation VFX + 3D Shockwave Domes!
    const FVector N=FVector(Normal).GetSafeNormal();
    const bool bShockCombo=(Item->Form==EForm::Nexus && Burst);
    const bool bRedeemer=(Item->Form==EForm::Crown);
    if(bNiagaraLive && (bShockCombo || bRedeemer)){
        const FLinearColor DomeTint=bRedeemer?FLinearColor(1.f,.82f,.32f):FLinearColor(.74f,.18f,1.f);
        const float BlastScale=bRedeemer?2.85f:2.15f;
        NiagaraFX->SpawnBlast(State,FVector(End)+N*6.,DomeTint,BlastScale,Reduced,N);
        NiagaraFX->SpawnShockwave(State,FVector(End)+N*6.,DomeTint,bRedeemer?720.f:460.f,bRedeemer?0.68f:0.52f,true,Reduced);
        return;
    }
    if(N.IsNearlyZero()) return;
    if(bNiagaraLive){
        if(Burst || Type==EPath::Field){
            const bool bPlasmaSplash=(Item->Form==EForm::Eclipse || Item->Form==EForm::Chorus);
            const bool bBioSplat=(Item->Form==EForm::Vault);
            const FLinearColor BlastTint=bPlasmaSplash?(Item->Form==EForm::Chorus?FLinearColor(.12f,1.f,.36f):FLinearColor(.10f,.78f,1.f))
                :bBioSplat?FLinearColor(.32f,1.f,.06f)
                :FLinearColor(1.f,.48f,.10f);
            const float BlastScale=bPlasmaSplash?0.62f:bBioSplat?(Burst?1.35f:0.78f):(Burst?1.45f:1.15f);
            NiagaraFX->SpawnBlast(State,FVector(End)+N*4.,BlastTint,BlastScale,Reduced,N);
        }else{
            const FLinearColor SparkColor=Ordinary?FLinearColor(1.f,.80f,.38f):Tint;
            NiagaraFX->SpawnImpact(State,FVector(End),N,SparkColor,Fan?.75f:Sniper?1.35f:1.f,Reduced);
        }
        return;
    }
    N.FindBestAxisVectors(A,B);
    const FVector Center=FVector(End)+N*2.;
    if(Ordinary){
        const int32 Chips=Reduced?1:Fan?2:4;
#if WITH_EDITOR
        if(ArenaPulseArt::Audit()) UE_LOG(LogTemp,Display,TEXT("PULSE_CONTACT action=%s chips=%d delay=%.4f"),Item->Action,Chips,Travel);
#endif
        for(int32 I=0;I<Chips;++I){
            const double Turn=I*2.4+.63;
            const FVector Flight=N*(5.+I*2)+(A*FMath::Cos(Turn)+B*FMath::Sin(Turn))*(9.+I);
            Pulses->Add(State,I?FLinearColor(.32f,.26f,.2f):Tint,Center,Center+Flight-FVector(0,0,8),
                        FVector(0,0,4),I?3.f:4.5f,I?2.5f:1.45f,Gain*(I?.16f:2.1f),.105f+.026f*I,Travel,true);
        }
        return;
    }
    const int32 Flakes=Reduced || Fan?2:Burst?9:Star?6:4;
    for(int32 I=0;I<Flakes;++I){
        const double Angle=UE_TWO_PI*I/Flakes+.42;
        const FVector Radial=A*FMath::Cos(Angle)+B*FMath::Sin(Angle);
        const FVector Drift=Radial*((Burst?23.:14.)*(1-.13*(I%3)))+N*(6+I%3*5)+FVector(0,0,7);
        const float Size=(Burst?9.f:6.f)-I%3;
        Pulses->Add(State,I%2?Tint:Tint*.37f,Center,Center+Drift,N*2.,Size*(Star?1.5f:1.f),Size,
                    Gain*(I%2?2.2f:.72f),.13f+.031f*(I%4),Travel*.72f,true);
    }
    const float Diameter=Burst?15.f:9.f;
    Pulses->Add(State,FMath::Lerp(Tint,FLinearColor::White,.52f),Center,Center+N*4,FVector::ZeroVector,
                Diameter,Diameter,Gain*4,.085f,Travel*.65f,true);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaPulseArtTest,"ModArena.Gear.PulseArt",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaPulseArtTest::RunTest(const FString&)
{
    using namespace ArenaPulseArt;
    for(uint8 I=0;I<ArenaCatalog::Size;++I){
        TestTrue(TEXT("Circuit launch identity"),Resolve(TEXT("circuit"),Encode(TEXT("circuit"),I,(I+1)%ArenaCatalog::Size,0))==&ArenaCatalog::Circuit[I]);
        TestTrue(TEXT("confirmed slot"),Resolve(TEXT("arena"),Encode(TEXT("arena"),255,I,0))==&ArenaCatalog::Base[I]);
        TestTrue(TEXT("launch slot survives a switch"),Resolve(TEXT("arena"),Encode(TEXT("arena"),I,(I+1)%ArenaCatalog::Size,0))==&ArenaCatalog::Base[I]);
    }
    for(const TCHAR* Pack:{TEXT("salt"),TEXT("surge"),TEXT("freeze"),TEXT("relay")}){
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
    TestTrue(TEXT("Carbine, shotgun and machine gun use bullets"),Path(F::Pulse,false)==EPath::Trace && Path(F::Nova,false)==EPath::Trace && Path(F::Tide,true)==EPath::Trace);
    TestTrue(TEXT("Contact stays local"),Path(F::Knot,false)==EPath::Contact && Path(F::Flux,true)==EPath::Contact);
    TestTrue(TEXT("Utility and primary differ"),Path(F::Chime,true)==EPath::Utility && Path(F::Chime,false)==EPath::Trace);
    TestTrue(TEXT("Explicit energy only"),Path(F::Arc,false)==EPath::Arc &&
        Path(F::Beam,true)==EPath::Beam && Path(F::Prism,false)==EPath::Beam && Path(F::SaltPrism,true)==EPath::Trace);
    TestEqual(TEXT("Salt wire style"),Encode(TEXT("salt"),255,0,2),uint8(11));
    TestEqual(TEXT("Surge wire style"),Encode(TEXT("surge"),255,0,0),uint8(12));
    TestTrue(TEXT("invalid style discarded"),!Resolve(TEXT("arena"),255) && !Resolve(TEXT("salt"),8));
    return true;
}

#if WITH_EDITOR
#include "Engine/Engine.h"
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
