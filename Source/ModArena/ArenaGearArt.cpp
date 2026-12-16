#include "ArenaGear.h"
#include "ArenaMode.h"
#include "Conversion/SaltRun.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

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
        bool Puff=false;
    };
    TArray<FMark> Marks;
    int32 Cursor=0;
    int32 Active=0;
    static constexpr int32 Limit=96;

    void Add(AArenaState* State,FLinearColor Color,FVector Start,FVector Finish,FVector Curve,
             float Length,float Width,float Intensity,float Seconds,float Delay,bool Puff)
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
        M.Length=Length; M.Width=Width; M.Glow=Intensity; M.Puff=Puff;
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
            const FVector Pos=M.Begin+Axis*U+M.Bend*(4*U*(1-U));
            const FVector Tangent=Axis+M.Bend*(4-8*U);
            const float Size=M.Puff?FMath::Sin(PI*(.12f+.88f*T)):(1-.42f*T);
            const float Fade=1-T;
            M.Paint->SetScalarParameterValue(TEXT("Glow"),M.Glow*Fade);
            M.Shape->SetWorldTransform(FTransform(Tangent.Rotation(),Pos,
                FVector(M.Length,M.Width,M.Width)*(.01f*Size)));
            if(!M.Shape->IsVisible()) M.Shape->SetVisibility(true);
        }
    }
};

void UArenaGearPool::UpdatePulseArt(float Dt,bool Stop)
{
    if(Pulses) Pulses->Update(Dt,Stop);
}

void UArenaGearPool::PresentPulse(AArenaRunner* Source,FVector From,FVector End,FVector Normal,bool Burst,uint8 Origin)
{
    if(!Source || !Source->HasAuthority()) return;
    const auto* S=Cast<AArenaState>(GetOwner());
    if(!S || S->BeamGame()) return;
    const auto* Gear=Source->FindComponentByClass<UArenaGear>();
    uint8 Style=Origin!=255?Origin:Gear?Gear->ConfirmedSlot():0;
    if(const auto* Salt=Cast<ASaltRunner>(Source)) Style=uint8(9+FMath::Clamp(Salt->Kit,0,2));
    else if(S->Rules.Title=="SURGE") Style=12;
    ShowPulse(From,End,Normal,Style,Burst);
}

void UArenaGearPool::ShowPulse_Implementation(FVector_NetQuantize10 From,FVector_NetQuantize10 End,
                                                FVector_NetQuantizeNormal Normal,uint8 Style,bool Burst)
{
    auto* State=Cast<AArenaState>(GetOwner());
    if(!State || State->GetNetMode()==NM_DedicatedServer || !State->Sphere || !State->Alloy || State->bLobbyOpen) return;
    const auto* PC=GetWorld()->GetFirstPlayerController();
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const bool Reduced=Viewer && (Viewer->bReduced || Viewer->EffectsPreset==0);
    const FLinearColor Tints[]={{.035f,1,.64f},{.035f,.42f,1},{1,.44f,.05f},
                               {.54f,1,.05f},{1,.06f,.29f},{.52f,.11f,1},{.02f,.90f,1},{.82f,.69f,1},{1,.76f,.08f},
                               {1,.22f,.03f},{.015f,.55f,1},{1,.065f,.45f},{.39f,1,.04f}};
    if(Style>=UE_ARRAY_COUNT(Tints)) return;
    const auto Tint=Tints[Style];
    const bool Wave=Style==1 || Style==10;
    const bool Star=Style==2 || Style==9;
    const FVector Axis=FVector(End)-FVector(From);
    const float Distance=Axis.Size();
    if(Distance<1) return;
    if(!Pulses) Pulses=MakeShared<FArenaPulseCloud>();
    FVector A,B;
    Axis.GetSafeNormal().FindBestAxisVectors(A,B);
    const float Travel=FMath::Clamp(.048f+Distance*.00003f,.05f,.112f);
    const float Gain=Reduced?.35f:1.f;
    const int32 Count=Reduced?1:Burst?5:Wave?2:Star?3:1;
    const float Width=Burst?3.2f:2.2f;
    for(int32 I=0;I<Count;++I){
        const double Angle=UE_TWO_PI*I/Count;
        const FVector Radial=A*FMath::Cos(Angle)+B*FMath::Sin(Angle);
        const double Span=Count==1?0.:FMath::Min(double(Distance)*.045,Burst?32.:Wave?17.:11.);
        const float Length=FMath::Min(Distance*.24f,Star?16.f:Wave?34.f:47.f);
        const auto Color=I%2?FMath::Lerp(Tint,FLinearColor::White,.45f):Tint;
        Pulses->Add(State,Color,From,End,Radial*Span,Length,Width,5.f*Gain,Travel,
                    Wave?I*.009f:0.f,false);
    }

    // A zero normal represents open air. Surface contact adds a colored cloud
    // with a brighter, shorter-lived center and drifting fragments of light.
    const FVector N=FVector(Normal).GetSafeNormal();
    if(N.IsNearlyZero()) return;
    N.FindBestAxisVectors(A,B);
    const FVector Center=FVector(End)+N*2.;
    const int32 Flakes=Reduced?2:Burst?9:Star?6:4;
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
