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
    case F::Arc: return EPath::Arc;
    case F::Flux: case F::Knot: return EPath::Contact;
    case F::Comet: case F::Vortex: case F::Eclipse:
    case F::Duet: case F::Chorus: case F::Loop: case F::Vault: case F::Bloom: case F::Wisp: case F::Crown:
        return EPath::Field; // Flight is drawn from authoritative snapshots.
    case F::Chime: case F::Veil:
        return Alternate?EPath::Utility:EPath::Trace;
    case F::Pulse: case F::Nova:
    case F::Tide: case F::Spark: case F::Wave: case F::SaltPrism: case F::Skip:
    case F::Reach: case F::Fold: case F::Needle:
    case F::Courier: case F::Warden: case F::Anchor: case F::Kite:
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
    static constexpr int32 Limit=96;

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
    NiagaraFX->SpawnTrail(State,At,BackwardDir,Tint,Scale,Reduced);
}

void UArenaGearPool::ShowPulse(FVector From,FVector End,FVector Normal,uint8 Style,bool Burst)
{
    auto* State=Cast<AArenaState>(GetOwner());
    if(!State || State->GetNetMode()==NM_DedicatedServer || !State->Sphere || !State->Alloy || State->bLobbyOpen || State->Winner>=0) return;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const bool Reduced=Viewer && (Viewer->bReduced || Viewer->EffectsPreset==0);
    const auto* Item=ArenaPulseArt::Resolve(ArenaCatalog::Profile(State),Style);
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
    const FLinearColor Tint=Ordinary?FLinearColor(1,.63f,.24f):
        (State->Playlist=="INSTAFREEZE" || State->Playlist=="INSTAFREEZECTF")?FLinearColor(.12f,.82f,1.f):Item->Tint;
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
    if(Type==EPath::Beam){
        // Each remote player gets a separate, transient core and sheath.
        // Neither endpoint depends on the viewer's camera or current item.
        Ribbon(From,End,FMath::Lerp(Tint,FLinearColor::White,.68f),1.8f,9,.102f);
        if(!Reduced) Ribbon(From,End,Tint,3.4f,3.4f,.073f);
    }else if(Type==EPath::Arc){
        const int32 Segments=Reduced?3:7;
        FVector Previous=From;
        for(int32 I=1;I<=Segments;++I){
            const double T=double(I)/Segments;
            const FVector Next=I==Segments?FVector(End):FVector(From)+Axis*T+
                (A*FMath::Cos(2.6*I)+B*FMath::Sin(4.7*I))*FMath::Min(8.,Distance*.035)*FMath::Sin(UE_DOUBLE_PI*T);
            Ribbon(Previous,Next,Tint,2.35f,6,.084f);
            Previous=Next;
        }
    }else if(Ordinary){
        // Each resolved lane draws one moving glint. The finish point
        // and the number of lanes come from the match, even on a miss.
        Travel=FMath::Clamp(.025f+Distance*.000018f,.038f,.085f);
        const float Length=FMath::Min(.18f*Distance,Fan?12.f:Item->Form==EForm::Reach?32.f:22.f);
        const FVector Inset=Forward*(Length*.5f);
        Pulses->Add(State,Tint,From+Inset,End-Inset,FVector::ZeroVector,Length,Fan?.82f:1.25f,
                    2.5f*Gain,Travel,0,false);
    }else if(Type==EPath::Contact){
        const float Reach=FMath::Min(Distance,135.f);
        const FVector Sweep=FVector(From)+Forward*Reach*.73;
        const float Span=FMath::Min(32.f,Reach*.29f);
        Travel=.072f;
        Pulses->Add(State,Tint,Sweep-A*Span,Sweep+A*Span,Forward*Span*.8+B*Span*.22,
                    Span*.82f,2.7f,3.1f*Gain,Travel,0,false);
    }else if(Type==EPath::Utility){
        for(int I=-1;I<=1;++I){
            if(Reduced && I) continue;
            Pulses->Add(State,Tint,End+FVector(11*I,0,-16),End+FVector(11*I,0,33),B*I*4,
                        7,6,2.f*Gain,.26f,.025f*(I+1),true);
        }
        return;
    }else if(Type!=EPath::Field){
        Travel=FMath::Clamp(.048f+Distance*.00003f,.05f,.112f);
        const int32 Count=Reduced?1:Burst?5:Star?3:1;
        for(int32 I=0;I<Count;++I){
            const double Angle=UE_TWO_PI*I/Count;
            const FVector Radial=A*FMath::Cos(Angle)+B*FMath::Sin(Angle);
            const double Span=Count==1?0.:FMath::Min(double(Distance)*.045,Burst?32.:11.);
            const float Length=FMath::Min(Distance*.24f,Star?16.f:37.f);
            const auto Color=I%2?FMath::Lerp(Tint,FLinearColor::White,.45f):Tint;
            Pulses->Add(State,Color,From,End,Radial*Span,Length,Burst?3.2f:2.2f,5.f*Gain,Travel,0,false);
        }
    }
    if(bNiagaraLive && Type!=EPath::Utility && Type!=EPath::Contact){
        const float MuzzleScale=Burst?1.25f:(Type==EPath::Beam || Type==EPath::Arc?1.15f:(Fan?1.1f:.85f));
        NiagaraFX->SpawnMuzzle(State,From,Forward,Tint,MuzzleScale,Reduced);
        if(Ordinary && !Fan) NiagaraFX->SpawnTracer(State,From,End,Tint,.85f,Reduced);
    }
    // A zero normal represents open air. Surface contact adds a colored cloud
    // with a brighter, shorter-lived center and drifting fragments of light.
    const FVector N=FVector(Normal).GetSafeNormal();
    if(N.IsNearlyZero()) return;
    if(bNiagaraLive){
        if(Burst || Type==EPath::Field){
            NiagaraFX->SpawnBlast(State,FVector(End)+N*4.,Tint,Burst?1.35f:1.1f,Reduced,N);
        }else{
            const FLinearColor SparkColor=Ordinary?FLinearColor(1.f,.76f,.32f):Tint;
            NiagaraFX->SpawnImpact(State,FVector(End),N,SparkColor,Fan?.8f:1.f,Reduced);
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
    TestTrue(TEXT("Bounded mixed burst"),Cloud.Active==96 && Cloud.Marks.Num()==96);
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
