#include "ArenaMode.h"
#include "ArenaFinisher.h"
#include "ArenaAnnouncer.h"
#include "ArenaLanDiscovery.h"
#include "ArenaAnimInstance.h"
#include "ArenaOpponent.h"
#include "GoreLab.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "TimerManager.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

namespace ArenaTrauma
{
// Four independently removable branches. Head and torso are contact
// locations only for a live pawn.
const FName Bones[]={"lowerarm_l","lowerarm_r","calf_l","calf_r","head","spine_03"};
const FName ProximalBones[]={"upperarm_l","upperarm_r","thigh_l","thigh_r","head","spine_03"};
constexpr uint8 Head=4,Core=5;

uint8 ProximalBone(FName Bone)
{
    if(Bone.IsNone()) return 0;
    const FString Name=Bone.ToString();
    return (Name.StartsWith(TEXT("upperarm_")) || Name.StartsWith(TEXT("clavicle_")) ||
            Name.StartsWith(TEXT("thigh_")))?1:0;
}

AArenaRunner* Viewer(const AArenaRunner* Pawn)
{
    auto* PC=Pawn->GetWorld()->GetFirstPlayerController();
    return PC && PC->IsLocalController()?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
}

uint8 Region(const AArenaRunner* Target,const FHitResult& Hit)
{
    if(!Hit.BoneName.IsNone()){
        const FString Name=Hit.BoneName.ToString();
        const uint8 Side=Name.EndsWith(TEXT("_r"))?1:0;
        if(Name.Contains(TEXT("arm")) || Name.Contains(TEXT("hand")) || Name.Contains(TEXT("clavicle"))) return Side;
        if(Name.Contains(TEXT("thigh")) || Name.Contains(TEXT("calf")) || Name.Contains(TEXT("foot"))) return 2+Side;
        if(Hit.BoneName==Bones[Head]) return Head;
        if(Name.StartsWith(TEXT("spine")) || Name.StartsWith(TEXT("neck")) || Name==TEXT("pelvis")) return Core;
    }
    // Snapshot guides have a bone trace but no runner capsule.
    if(!Target) return Core;
    // Normal hits are visibility traces against a 34 x 88 capsule. Classify
    // its contact in the target frame without changing gameplay traces.
    const FVector Local=Target->GetActorQuat().UnrotateVector(FVector(Hit.ImpactPoint)-Target->GetActorLocation());
    const uint8 Side=Local.Y>0?1:0;
    if(Local.Z>53) return Head;
    if(Local.Z<-12) return 2+Side;
    return FMath::Abs(Local.Y)>=12?Side:Core;
}

void Restore(AArenaRunner* Pawn)
{
    for(int I=0;I<4;++I) if(Pawn->VisibleWounds&(1<<I))
        Pawn->GetMesh()->UnHideBoneByName(Bones[I]);
    Pawn->VisibleWounds=0;
    AArenaState::RetireDebris(Pawn->WoundRig.Get());
    Pawn->WoundRig.Reset();
}

// A single bounded, viewer-owned pool outlives individual respawns. Only
// existing static surfaces receive marks. Don't attach to other players.
AImpactRig* MarksFor(AArenaRunner* Local)
{
    auto* World=Local->GetWorld();
    auto* Rack=Local->ArenaStains.Get();
    if(!Rack){
        Rack=World->SpawnActor<AImpactRig>();
        if(!Rack) return nullptr;
        Rack->SetActorTickEnabled(false);
        Local->ArenaStains=Rack;
    }
    Rack->SetLifeSpan(18.f);
    return Rack;
}

void Stain(AArenaRunner* Local,FVector Point,FVector Push,uint32 Seed,int32 Count)
{
    auto* Rack=MarksFor(Local);
    if(!Rack) return;
    auto* World=Local->GetWorld();
    FRandomStream Stream(int32(Seed^0x14ec03u));
    FCollisionObjectQueryParams Geometry;
    Geometry.AddObjectTypesToQuery(ECC_WorldStatic);
    Geometry.AddObjectTypesToQuery(ECC_WorldDynamic);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ArenaTraumaMarks),false,Local);
    for(int I=0;I<Count;++I){
        FHitResult Surface;
        const FVector End=Point+Push*Stream.FRandRange(35.f,210.f)+
            FVector(Stream.FRandRange(-145.f,145.f),Stream.FRandRange(-145.f,145.f),-380);
        if(World->LineTraceSingleByObjectType(Surface,Point,End,Geometry,Params) &&
           !Surface.bStartPenetrating && Surface.GetComponent() && !Surface.GetComponent()->IsSimulatingPhysics()){
            Rack->SurfaceMark(Surface,End-Point,I==0?83.f:Stream.FRandRange(20.f,62.f),false);
        }
    }
}

void LivePart(AImpactRig* FX,USkeletalMeshComponent* Mesh,uint8 Index,FVector Push,bool Strong)
{
    const FName Bone=Bones[Index];
    const FName Tip=Index<2?(Index?"hand_r":"hand_l"):(Index==2?"foot_l":"foot_r");
    const int32 BoneIndex=Mesh->GetBoneIndex(Bone);
    if(!Mesh->GetSkeletalMeshAsset() || !Mesh->GetComponentSpaceTransforms().IsValidIndex(BoneIndex)) return;
    const FVector At=Mesh->GetBoneLocation(Bone);
    auto* Part=NewObject<ULabFragment>(FX);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->RegisterComponent();
    Part->Capture(Mesh,Bone);
    FX->Effects.Add(Part);
    const FVector Axis=Mesh->GetBoneLocation(Tip)-At;
    const FVector Across=FVector::CrossProduct(FVector::UpVector,Push).GetSafeNormal();
    const double Side=(Index&1)?1.:-1.;
    const FVector Velocity=Push*(Strong?335.:205.)+Across*(Side*285.)+FVector(0,0,Strong?395:255);
    FX->Flying.Add({Part,Velocity,At-Part->GetComponentLocation(),8.f});
    auto& Piece=FX->Flying.Last();
    if(Axis.SizeSquared()>1){
        Piece.LongAxis=Axis.GetSafeNormal();
        Piece.Length=Axis.Size();
    }
    FX->SimulatePart(Piece);
    if(!FX->Body) FX->Removed.Add(Bone);
    FX->Gibs(At,Strong?6:4,1.34f);
}
}

void AArenaRunner::ResetWounds()
{
    const uint16 Next=Wounds.Life+1;
    Wounds=FArenaWounds();
    Wounds.Life=Next;
    WoundProgress=0;
    SeenHit=0;
    ArenaTrauma::Restore(this);
    // A reset can have no hit marker. Flush the old pose immediately instead
    // of waiting for the new life's first shot to enter the normal tick path.
    ArenaReactionNet::Runner(*this,0.,false);
}

void FArenaResponseCycle::FDeck::Draw(uint8 Initial,bool Reverse,uint32 Seed)
{
    if(Last>=3){
        Last=Initial;
        Step=Reverse?2:1;
        Remaining=2;
    }else if(Remaining){
        Last=(Last+Step)%3;
        --Remaining;
    }else{
        // Of the six permutations, three start on a different style and
        // change the order of the preceding group. Pick among those three.
        const int32 Order=FRandomStream(int32(Seed)).RandRange(0,2);
        Last=(Last+(Order==0?Step:3-Step))%3;
        if(Order!=1) Step=3-Step;
        Remaining=2;
    }
}

uint8 FArenaResponseCycle::Choose(const FArenaRecoilSample& Hit,uint32 ActorSlot,uint16 Life)
{
    const uint32 Seat=ActorSlot+Life;
    const bool Across=FMath::Abs(Hit.LocalDirection.X)>FMath::Abs(Hit.LocalDirection.Y);
    const uint32 Seed=HashCombine(GetTypeHash(Hit.At),Seat);
    Upper.Draw(uint8((Seat+Hit.Region+(Hit.LocalOffset.X>0?1u:0u))%3),
        (Hit.LocalDirection.X<0)!=bool(Seat&1u),Seed);

    const bool Plant=Hit.Support==2 && Hit.Strength>=80 && (Hit.Region==2 || Hit.Region==3);
    if(!Hit.Support) LockedUntil=-1.f;
    if(Plant){
        if(Lower.Last>=3 || Hit.At>LockedUntil){
            const uint8 Lean=Across?2:Hit.LocalOffset.Z<-10.?0:1;
            const uint8 Initial=uint8((Seat+Lean)%3);
            Lower.Draw(Initial,(Hit.Region==3)!=bool(Seat&1u),HashCombine(Seed,0x48aabc17u));
        }
        // Match the overlap window used to replay an interrupted drop.
        // The supporting leg cannot change halfway through recovery.
        LockedUntil=Hit.At+1.55f;
    }
    const uint8 Stance=Lower.Last<3?Lower.Last:uint8((Seat+(Across?2u:1u))%3);
    return uint8(Stance+3*Upper.Last);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaResponseCycleTest,"ModArena.Reactions.Net.Variation",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FArenaResponseCycleTest::RunTest(const FString&)
{
    FArenaRecoilSample Leg;
    Leg.LocalDirection=FVector(0,-1,0);
    Leg.Strength=88;
    Leg.Region=2;
    Leg.Support=2;
    TSet<int32> Openers;
    int32 Knees=0;
    for(int32 Slot=0;Slot<3;++Slot){
        FArenaResponseCycle Cycle;
        uint8 Styles[6];
        for(int32 I=0;I<6;++I){
            Leg.At=I*2.f;
            Styles[I]=Cycle.Choose(Leg,Slot,1);
            TestTrue(TEXT("Compact response code"),Styles[I]<9);
            for(int32 J=FMath::Max(0,I-FMath::Max(1,I%3));J<I;++J){
                TestTrue(TEXT("Separate drops cycle all stances"),Styles[J]%3!=Styles[I]%3);
                TestTrue(TEXT("Consecutive hits cycle all guards"),Styles[J]/3!=Styles[I]/3);
            }
        }
        TestTrue(TEXT("New decks change order"),
            (Styles[0]%3!=Styles[3]%3 || Styles[1]%3!=Styles[4]%3) &&
            (Styles[0]/3!=Styles[3]/3 || Styles[1]/3!=Styles[4]/3));
        Openers.Add(Styles[0]%3);
        FArenaResponseCycle Heavy;
        FArenaRecoilSample Strong=Leg;
        Strong.Strength=95;
        if(Heavy.Choose(Strong,Slot,1)%3==0) ++Knees;
    }
    TestEqual(TEXT("Identical Pulse shots vary across pawns"),Openers.Num(),3);
    TestEqual(TEXT("Heavy hits balance across stances"),Knees,1);
    FArenaResponseCycle Burst;
    const uint8 First=Burst.Choose(Leg,0,1);
    FArenaRecoilSample Arm=Leg;
    Arm.Region=0;
    Arm.At+=.2f;
    const uint8 Guard=Burst.Choose(Arm,0,1);
    Leg.Region=3;
    Leg.At+=.5f;
    const uint8 Follow=Burst.Choose(Leg,0,1);
    TestTrue(TEXT("Interrupted drop keeps its stance but varies upper body"),
        First%3==Guard%3 && First%3==Follow%3 && First/3!=Guard/3 && Guard/3!=Follow/3);
    Leg.At+=1.6f;
    TestTrue(TEXT("New drop selects next stance"),Burst.Choose(Leg,0,1)%3!=First%3);
    return !HasAnyErrors();
}
#endif

void FArenaInjury::Record(uint8 Region,int32 Damage,int32 Health,float Now,bool Heavy,uint8 Missing)
{
    if(Health<=0 || !FMath::IsFinite(Now)){ *this={}; return; }
    if(Damage<=0) return;
    // Carry only the unexpired portion into the next impact. One ordinary
    // ten-point Pulse round reads as 50%, a repeated wound can approach 100%.
    const int32 Base=30+2*FMath::Min(Damage,35)+(Heavy?12:0);
    auto Accumulate=[Now](uint8 Previous,float At,float Life,int32 Power){
        const float Age=Now-At;
        const float Residual=Age>=0.f && Age<Life?Previous*(1.f-Age/Life):0.f;
        return uint8(FMath::Min(100,Power+FMath::RoundToInt(Residual*.58f)));
    };
    const uint8 Side=Region&1;
    if(Region<2 && !(Missing&(1<<Region))){
        ArmSeverity=Accumulate(ArmSide==Side?ArmSeverity:0,ArmAt,5.f,Base);
        ArmSide=Side;
        ArmAt=Now;
    }else if((Region==2 || Region==3) && !(Missing&12)){
        LegSeverity=Accumulate(LegSide==Side?LegSeverity:0,LegAt,6.f,Base);
        LegSide=Side;
        LegAt=Now;
    }
    const int32 LowHealth=FMath::Clamp(50-Health,0,50);
    DistressSeverity=Accumulate(DistressSeverity,DistressAt,8.f,Base+LowHealth);
    DistressAt=Now;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaInjuryMarkerTest,"ModArena.Reactions.Net.InjuryMarker",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FArenaInjuryMarkerTest::RunTest(const FString&)
{
    FArenaInjury I;
    I.Record(3,10,90,10.f,false,0);
    TestTrue(TEXT("Pulse affects the right leg and breathing"),I.LegSeverity==50 && I.LegSide==1 &&
        I.ArmSeverity==0 && I.DistressSeverity==50 && I.LegAt==10.f);
    I.Record(0,10,80,10.5f,false,0);
    TestTrue(TEXT("Opposite arm has a separate clock"),I.ArmSeverity==50 && I.ArmSide==0 &&
        I.ArmAt==10.5f && I.LegAt==10.f && I.DistressSeverity>50);
    I.Record(3,10,70,11.f,false,0);
    TestTrue(TEXT("Second hit on the same side builds severity"),I.LegSeverity>50 && I.LegAt==11.f);
    I.Record(2,10,60,11.4f,false,0);
    TestTrue(TEXT("Switching legs does not inherit opposite-side damage"),I.LegSide==0 && I.LegSeverity==50);
    I.Record(2,10,50,21.f,false,0);
    TestTrue(TEXT("Recovered limb and breathing return to base severity"),I.LegSeverity==50 && I.DistressSeverity==50);
    I.Record(5,10,15,31.f,false,0);
    TestTrue(TEXT("Low health increases torso distress without refreshing limbs"),
        I.DistressSeverity>50 && I.DistressAt==31.f && I.LegAt==21.f && I.ArmAt==10.5f);
    FArenaWounds W;
    W.Injury=I;
    FHitResult Hit;
    Hit.BoneName="lowerarm_l";
    int32 Progress=0;
    W.Contact(nullptr,Hit,65,true,false,32.f,Progress,true);
    TestTrue(TEXT("Severance clears all injury layers"),(W.Missing&1) && !W.Injury.LegSeverity &&
        !W.Injury.ArmSeverity && !W.Injury.DistressSeverity);
    W.Injury.Record(0,10,15,33.f,false,W.Missing);
    TestTrue(TEXT("Absent arm cannot restart its guard"),!W.Injury.ArmSeverity);
    FArenaWounds Legs;
    FHitResult Shin;
    Shin.BoneName="calf_l";
    int32 LegProgress=0;
    Legs.Contact(nullptr,Shin,90,true,true,35.f,LegProgress,true);
    TestTrue(TEXT("A living runner keeps both legs"),!(Legs.Missing&12));
    W.Injury=I;
    Hit.BoneName="calf_l";
    W.Contact(nullptr,Hit,15,false,false,34.f,Progress,false);
    TestTrue(TEXT("Death clears injury clocks"),!W.Injury.LegAt && !W.Injury.ArmAt && !W.Injury.DistressAt);
    return !HasAnyErrors();
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaAftermathTiming,"ModArena.Reaction.Aftermath",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FArenaAftermathTiming::RunTest(const FString&)
{
    TestFalse(TEXT("Exclude lethal contact"),AImpactRig::AcceptsContact(0.));
    TestFalse(TEXT("Guard before 25 ms"),AImpactRig::AcceptsContact(.024999));
    TestTrue(TEXT("Accept from 25 ms"),AImpactRig::AcceptsContact(.025));
    TestTrue(TEXT("Active before four seconds"),AImpactRig::AcceptsContact(3.999));
    TestFalse(TEXT("No further contacts at expiry"),AImpactRig::AcceptsContact(4.));
    FArenaWounds W;
    W.Missing=2;
    W.Injury.LegAt=3.8f;
    W.Injury.LegSeverity=75;
    W.Injury.LegSide=1;
    W.Recent.AddDefaulted_GetRef().Strength=90;
    W.Recent.Last().At=3.95f;
    FHitResult H;
    H.BoneName="not_a_body";
    H.TraceStart=FVector(-50,0,0);
    int32 Progress=0;
    W.Contact(nullptr,H,50,false,false,4.f,Progress,false);
    TestTrue(TEXT("Lethal fallback captures recent support without invalid bone lookup"),
        W.Fatal.Bone.IsNone() && W.Fatal.Weakened==11 && W.Fatal.Severity==50 &&
        W.Recent.IsEmpty() && !W.Injury.LegSeverity);
    W.Contact(nullptr,H,5,false,false,5.f,Progress,true);
    TestTrue(TEXT("Next living contact clears the fatal sample"),!W.Fatal.Severity && !W.Fatal.Weakened);
    return !HasAnyErrors();
}
#endif

void FArenaWounds::Contact(const AArenaRunner* Pawn,const FHitResult& Hit,int32 Amount,bool Heavy,bool Burst,
    float Now,int32& Progress,bool Alive,USkeletalMeshComponent* Guide,int32 GuideHealth,FVector GuideVelocity)
{
    if(Pawn) RememberMotion(Now,Pawn->GetVelocity());
    Region=ArenaTrauma::Region(Pawn,Hit);
    Proximal=Region<4?ArenaTrauma::ProximalBone(Hit.BoneName):0;
    const bool Strong=Heavy || Amount>=60 || Burst;
    if(!++Serial) ++Serial;
    Energy=Burst?3:Strong?2:1;
    At=Now;
    Direction=(FVector(Hit.ImpactPoint)-Hit.TraceStart).GetSafeNormal();
    if(Direction.IsNearlyZero()) Direction=-FVector(Hit.ImpactNormal);
    auto* Mesh=Pawn?Pawn->GetMesh():Guide;
    Fatal={};
    if(!Alive){
        // Sample before DisableMovement zeros the runner velocity. Keep the
        // active injury context even when the last two hits share a net update.
        Fatal.Velocity=Pawn?BeforeHits:Mesh?Mesh->GetComponentVelocity():FVector::ZeroVector;
        Fatal.Airborne=Pawn && Pawn->GetCharacterMovement() && Pawn->GetCharacterMovement()->IsFalling();
        Fatal.Severity=uint8(FMath::Clamp(Amount+(Strong?24:0),1,150));
        Fatal.Weakened=Missing;
        if(Injury.LegSeverity && Now-Injury.LegAt<1.5f) Fatal.Weakened|=1<<(2+Injury.LegSide);
        if(Injury.ArmSeverity && Now-Injury.ArmAt<1.2f) Fatal.Weakened|=1<<Injury.ArmSide;
        for(const auto& Sample:Recent)
            if(Sample.Region<4 && Now-Sample.At<.45f && Sample.Strength>=75)
                Fatal.Weakened|=1<<Sample.Region;
        if(Mesh && !Hit.BoneName.IsNone() && Mesh->GetBoneIndex(Hit.BoneName)!=INDEX_NONE){
            Fatal.Bone=Hit.BoneName;
            Fatal.Offset=Mesh->GetSocketTransform(Hit.BoneName).InverseTransformPosition(Hit.ImpactPoint).GetClampedToMaxSize(40.);
        }
        Recent.Reset();
        Injury={};
        return;
    }
    if(Mesh && ArenaReactionNet::Enabled()){
        // Replaying the recent server timeline also carries the initiating
        // leg strike through a burst. Keep its support side until the rise.
        Recent.RemoveAll([Now](const auto& H){return Now-H.At>1.55f || H.At>Now;});
        // One region gets one slot per simulation instant. A pellet fan
        // should not evict every other region from the replicated timeline.
        uint8 PreviousStrength=0;
        const int32 Same=Recent.IndexOfByPredicate([this,Now](const auto& H){
            return H.At==Now && H.Region==Region;
        });
        if(Same!=INDEX_NONE){
            PreviousStrength=Recent[Same].Strength;
            Recent.RemoveAt(Same,1,EAllowShrinking::No);
        }
        if(Recent.Num()>=6){
            const bool KeepDrop=Recent[0].Region>=2 && Recent[0].Region<4 &&
                Recent[0].Support==2 && Recent[0].Strength>=80;
            Recent.RemoveAt(KeepDrop?1:0,1,EAllowShrinking::No);
        }
        auto& H=Recent.AddDefaulted_GetRef();
        H.At=Now;
        H.Region=Region;
        H.Proximal=Proximal;
        const FVector V=Pawn?Pawn->GetVelocity():(!GuideVelocity.IsNearlyZero()?GuideVelocity:Mesh->GetComponentVelocity());
        const bool Air=Pawn && Pawn->GetCharacterMovement() && Pawn->GetCharacterMovement()->IsFalling();
        const FTransform Base=Mesh->GetComponentTransform();
        const bool Leg=Region==2 || Region==3;
        const FName Foot=Region==3?TEXT("foot_r"):TEXT("foot_l");
        const bool Running=V.SizeSquared2D()>FMath::Square(175.);
        const FName Other=Region==3?TEXT("foot_l"):TEXT("foot_r");
        const double Height=Leg?Base.InverseTransformPosition(Mesh->GetBoneLocation(Foot)).Z:0.;
        const double OtherHeight=Leg?Base.InverseTransformPosition(Mesh->GetBoneLocation(Other)).Z:0.;
        const bool Loaded=Leg && Height<16. && Height<=OtherHeight;
        const bool SlopeAware=FMath::Abs(Height-OtherHeight)<12.;
        const bool Plant=V.SizeSquared2D()<FMath::Square(65.) || (Leg && Height<14. && SlopeAware);
        H.Support=Air?0:Running?(Loaded?3:1):Plant?2:1;
        const int32 Power=Strong?FMath::Clamp(78+Amount/3,82,100):
            (Amount>=40?FMath::Clamp(46+Amount,80,96):FMath::Clamp(24+(Amount*3)/2,28,72));
        H.Strength=uint8(PreviousStrength?FMath::Min(100,FMath::Max(Power,int32(PreviousStrength))+8):Power);
        H.LocalDirection=Base.InverseTransformVectorNoScale(FVector(Direction)).GetSafeNormal();
        if(H.LocalDirection.IsNearlyZero()) H.LocalDirection=FVector(0,-1,0);
        const FName Joint=(Proximal && Region<4)?ArenaTrauma::ProximalBones[Region]:ArenaTrauma::Bones[Region];
        if(Mesh->GetBoneIndex(Joint)!=INDEX_NONE){
            const FVector Offset=Base.InverseTransformVector(Hit.ImpactPoint-Mesh->GetBoneLocation(Joint)).GetClampedToMaxSize(30.);
            H.LocalOffset=FVector(FMath::RoundToFloat(Offset.X),FMath::RoundToFloat(Offset.Y),FMath::RoundToFloat(Offset.Z));
        }
        H.Style=ResponseCycle.Choose(H,Pawn?uint32(Pawn->Slot):Mesh->GetUniqueID(),Life);
        if(Pawn && Pawn->Frozen) Injury={};
        else Injury.Record(Region,Amount,Pawn?Pawn->Health:GuideHealth,Now,Strong,Missing);
    }
    // Give ordinary bullets a living response. A hard direct hit or
    // accumulated trauma can still detach a limb. Freeze uses ice instead.
    if(Pawn && Pawn->GetWorld()){
        const auto* State=Pawn->GetWorld()->GetGameState<AArenaState>();
        if(State && State->FreezeGame()) return;
    }
    Progress=FMath::Min(100,Progress+FMath::Min(Amount,100));
    const bool Direct=Region<4 && !(Missing&(1<<Region));
    if(Amount<60 && !(Burst && Amount>=45) && !(Heavy && Direct && Amount>=36) &&
        !(Amount>=24 && Progress>=72)) return;
    const int MaxCuts=Burst && Amount>=45?2:1;
    // A living runner cannot keep moving without legs. Living cuts take an
    // arm only. A leg can detach on the killing contact and on the remains.
    const bool ArmHit=Direct && Region<2;
    const int Start=ArmHit?Region:(Serial+Life)%2;
    int Cuts=0;
    for(int Offset=0;Offset<2 && Cuts<MaxCuts && FMath::CountBits64(uint64(Missing))<2;++Offset){
        const uint8 Bit=1<<((Start+Offset)%2);
        if(Missing&Bit) continue;
        Missing|=Bit;
        ++Cuts;
    }
    if(Cuts){
        Progress=0;
        Injury={};
    }
}

void AArenaRunner::RegisterWound(const FHitResult& Contact,int32 Amount,bool Heavy,bool Burst,float Now)
{
    if(!HasAuthority()) return;
    Wounds.Contact(this,Contact,Amount,Heavy,Burst,Now,WoundProgress,Health>0);
    ForceNetUpdate();
}

namespace ArenaTrauma
{
void PresentBurst(AImpactRig* Rig,AArenaRunner* Local,const FArenaWounds& Wounds,FVector Push,uint32 Seed,float Spray)
{
    const int32 GoreLevel=Local?FMath::Clamp(Local->GorePreset,0,3):2;
    if(GoreLevel==0){
        Rig->bEliminationPresented=true;
        return;
    }
    auto* Body=Rig->Body.Get();
    const bool Strong=Wounds.Energy>=2;
    // Retain cuts from the living pose, without emitting a second copy
    // of a branch severed earlier in this life.
    if(GoreLevel>=2){
        for(int I=0;I<4;++I) if(Wounds.Missing&(1<<I)){
            const FName Bone=ArenaTrauma::Bones[I];
            if(Body->GetBoneIndex(Bone)!=INDEX_NONE) Body->HideBoneByName(Bone,PBO_Term);
        }
    }
    const FVector Center=Body->GetBoneLocation(TEXT("spine_03"));
    const float GoreScale=GoreLevel==1?.65f:GoreLevel==3?1.35f:1.f;
    const float Intensity=FMath::Clamp(Spray*GoreScale,1.f,3.5f);
    const FName Branches[]={"upperarm_l","upperarm_r","thigh_l","thigh_r","head"};
    const int First=Wounds.Region<=ArenaTrauma::Head?int(Wounds.Region):int(Seed%4u);
    const int Limit=GoreLevel==1?1:(Strong?5:3);
    // A direct chest breakup puts the main impulse into the trunk. The
    // shoulders and hips receive only the weaker outward part of the blast.
    const bool ChestBurst=Limit==5 && Wounds.bShatter && Wounds.Region==Core && Wounds.Fatal.Severity;
    const FVector Carry=Wounds.Fatal.Velocity;
    const double Power=FMath::Min(1.,Wounds.Fatal.Severity/100.);
    FRandomStream Scatter(int32(Seed^0x371dc2u));
    // Synthetic cuts are local to this burst. Keep issued hit IDs monotonic
    // across respawns, even if the original multicast was lost or delayed.
    // Reserve the first drops for an outward fan before the smaller
    // joint jets fill the capped per-body droplet pool.
    if(Strong && GoreLevel>=2){
        const int DropCount=GoreLevel==3?54:36;
        for(int I=0;I<DropCount;++I){
            const double Angle=I*2.399963;
            const FVector Radial(FMath::Cos(Angle),FMath::Sin(Angle),Scatter.FRandRange(-.45f,.65f));
            const FVector Launch=Push*185.+Radial*Scatter.FRandRange(260.f,660.f)+FVector(0,0,130);
            Rig->SpawnDrop(Center,Launch,Scatter.FRandRange(1.6f,4.f),Scatter.FRandRange(8.f,23.f));
        }
    }
    TGuardValue<uint32> RestoreSequence(Rig->LastSequence,0u);
    uint32 Sequence=0;
    for(int J=0;J<5 && Rig->Removed.Num()<Limit;++J){
        // Step through both sides and heights before repeating a side.
        const int Index=(First+J*3)%5;
        const FName Joint=Branches[Index];
        if((Wounds.Missing&(1<<Index)) || Body->GetBoneIndex(Joint)==INDEX_NONE) continue;
        const FVector Point=Body->GetBoneLocation(Joint);
        const float Kg=ArenaFinisher::BranchMass(*Body,Joint);
        ++Sequence;
        if(!Rig->PresentImpact({Joint,Point,Push,Intensity,Seed+Sequence*7919u,Sequence,true}) ||
           Rig->Flying.IsEmpty()) continue;
        auto& Piece=Rig->Flying.Last();
        if(auto* Shape=Piece.Rigid.Get();Shape && Kg>0.f) Shape->SetMassOverrideInKg(NAME_None,Kg);
        const FVector Side=FVector::CrossProduct(FVector::UpVector,Push).GetSafeNormal();
        FVector Toss;
        if(ChestBurst){
            const FVector Out=Side*FMath::Sign((Point-Center)|Side);
            Toss=(Push*(210.+110.*Power)+Out*185.+FVector(0,0,155))*ArenaFinisher::LaunchScale(Kg);
            Toss+=Carry;
        }else{
            Toss=Push*Scatter.FRandRange(115.f,395.f)+
                Side*((Index&1)?1.:-1.)*Scatter.FRandRange(210.f,465.f)+
                FVector(0,0,Scatter.FRandRange(245.f,475.f));
            Toss*=(Strong?1.8:1.4)*ArenaFinisher::LaunchScale(Kg);
        }
        Piece.Launch(Toss,Scatter.VRand()*9.);
    }
    if(ChestBurst && Rig->Removed.Contains("upperarm_l") && Rig->Removed.Contains("upperarm_r") &&
       Rig->Removed.Contains("thigh_l") && Rig->Removed.Contains("thigh_r")){
        // Only a separated torso can take this much momentum. Apply the
        // extra rotation at the original chest contact, above its centre.
        const FVector Travel=Carry+Push*(535.+240.*Power)+FVector(0,0,70);
        Body->SetAllPhysicsLinearVelocity(Travel);
        const FName Bone=Wounds.Fatal.Bone.IsNone()?FName("spine_03"):Wounds.Fatal.Bone;
        if(auto* ChestBody=Body->GetBodyInstance(Bone);ChestBody && ChestBody->IsInstanceSimulatingPhysics()){
            const FVector Hit=Body->GetSocketTransform(Bone).TransformPosition(Wounds.Fatal.Offset);
            ChestBody->AddImpulseAtPosition(Push*ChestBody->GetBodyMass()*145.,Hit);
        }
    }
    const int GibCount=GoreLevel==1?6:GoreLevel==3?(Strong?40:24):(Strong?28:17);
    const int SoftCount=GoreLevel==1?0:GoreLevel==3?(Strong?32:20):(Strong?24:14);
    const int StainCount=GoreLevel==1?2:GoreLevel==3?(Strong?16:10):(Strong?12:7);
    Rig->Gibs(Center,GibCount,Strong?1.75f:1.5f);
    if(SoftCount>0) Rig->PresentElimination(Seed,SoftCount);
    else Rig->bEliminationPresented=true;
    if(Local) ArenaTrauma::Stain(Local,Center,Push,Seed,StainCount);
}
}

// Cosmetic intersections only. No scene query, damage, hit confirmation or
// second score. The segment already ends at the authoritative obstruction.
void AArenaState::TraceRemains(const FVector& Start,const FVector& End,UStaticMeshComponent* Flight,float Force)
{
    if(ActiveFalls.IsEmpty() || GetNetMode()==NM_DedicatedServer || bLobbyOpen ||
        !FMath::IsFinite(Force) || Force<=0.f || Start.ContainsNaN() || End.ContainsNaN() || Start.Equals(End,.01)) return;
    const double Now=GetWorld()->GetTimeSeconds();
    float First=2.f;
    int32 LooseIndex=INDEX_NONE;
    AImpactRig* Selected=nullptr;
    FName Joint=NAME_None;
    FVector Point=FVector::ZeroVector;
    for(int32 I=ActiveFalls.Num()-1;I>=0;--I){
        auto& Item=ActiveFalls[I];
        auto* Rig=Item.Rig.Get();
        if(!Rig || !Rig->bIntactFall || !Rig->Body || Now-Rig->FallStartedAt>=AImpactRig::RemainsDuration){
            ActiveFalls.RemoveAtSwap(I,1,EAllowShrinking::No);
            continue;
        }
        // A delayed multicast of the killing shot can arrive in the same frame.
        if(!AImpactRig::AcceptsContact(Now-Rig->FallStartedAt) || (Flight && Item.Flights.Contains(Flight))) continue;
        // Detached segments can travel outside the body broad phase.
        for(int32 J=0;J<Rig->Flying.Num();++J){
            const auto& Limb=Rig->Flying[J];
            auto* Shape=Limb.Rigid.Get();
            if(!Shape || !Cast<ULabFragment>(Limb.Part.Get()) ||
                FMath::PointDistToSegmentSquared(Shape->Bounds.Origin,Start,End)>FMath::Square(Shape->Bounds.SphereRadius)) continue;
            auto* Instance=Shape->GetBodyInstance();
            FHitResult Contact;
            if(!Instance || !Instance->IsValidBodyInstance() || !Instance->LineTrace(Contact,Start,End,false,false) ||
                Contact.Time>=First) continue;
            First=Contact.Time;
            Selected=Rig;
            LooseIndex=J;
            Joint=NAME_None;
            Point=Contact.ImpactPoint;
        }
        auto* Mesh=Rig->Body.Get();
        if(FMath::PointDistToSegmentSquared(Mesh->GetBoneLocation(TEXT("pelvis")),Start,End)>FMath::Square(180.)) continue;
        for(const FBodyInstance* Part:Mesh->Bodies){
            if(!Part || !Part->IsValidBodyInstance() || Part->InstanceBoneIndex<0) continue;
            FHitResult Contact;
            if(!Part->LineTrace(Contact,Start,End,false,false) || Contact.Time>=First) continue;
            const FName Bone=Mesh->GetBoneName(Part->InstanceBoneIndex);
            if(Bone.IsNone() || Mesh->IsBoneHiddenByName(Bone)) continue;
            bool bDetached=false;
            for(const FName Gone:Rig->Removed){
                if(Bone==Gone || Mesh->BoneIsChildOf(Bone,Gone)){ bDetached=true; break; }
            }
            if(bDetached) continue;
            First=Contact.Time;
            Selected=Rig;
            LooseIndex=INDEX_NONE;
            Joint=Bone;
            Point=Contact.ImpactPoint;
        }
    }
    if(!Selected) return;
    if(Flight){
        for(auto& Item:ActiveFalls) if(Item.Rig.Get()==Selected){
            Item.Flights.RemoveAllSwap([](const auto& F){return !F.IsValid();});
            Item.Flights.Add(Flight);
            break;
        }
    }
    Selected->HitRemains(Joint,Point,(End-Start).GetSafeNormal(),FMath::Clamp(Force,.3f,2.f),LooseIndex);
}

namespace ArenaTrauma
{
void PresentFall(AImpactRig* Rig,AArenaRunner* Local,const FArenaWounds& Wounds,FVector Push,uint32 Seed,float Spray,double DeathAge)
{
    if(Wounds.bShatter){
        PresentBurst(Rig,Local,Wounds,Push,Seed,Spray);
        return;
    }
    const int32 Level=Local?FMath::Clamp(Local->GorePreset,0,3):2;
    // One reproducible roll per replicated killing contact, independent of observer and frame rate.
    const uint32 DeathSeed=HashCombineFast(GetTypeHash(Wounds.At),(uint32(Wounds.Life)<<16)|Wounds.Serial);
    Rig->FallIntact(Push,Wounds.Region,Wounds.Missing,Level,DeathAge,&Wounds.Fatal,DeathSeed);
    if(auto* State=Rig->GetWorld()->GetGameState<AArenaState>()){
        auto& Falls=State->ActiveFalls;
        if(Falls.Num()>=AArenaState::RemainsLimit) Falls.RemoveAt(0);
        Falls.AddDefaulted_GetRef().Rig=Rig;
    }
}
}

// A piece can outlive the original pawn's current life. Keep its contact
// mark on the viewer's bounded surface pool through ordinary respawns.
AImpactRig* AImpactRig::LandingMarks()
{
    auto* World=GetWorld();
    if(!World || LabMode || World->GetNetMode()==NM_DedicatedServer) return this;
    const auto* State=World->GetGameState<AArenaState>();
    if(!State || !State->bFromLobby || State->bLobbyOpen) return this;
    auto* PC=World->GetFirstPlayerController();
    auto* Viewer=PC && PC->IsLocalController()?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(Viewer) if(auto* Rack=ArenaTrauma::MarksFor(Viewer)) return Rack;
    return this;
}

// Snapshot opponents expose a skeletal hit target. Keep the unmodified,
// animated source available for traces and mask only this visual copy.
void ULabFragment::Follow(USkeletalMeshComponent* Source,uint8 Mask)
{
    SetWorldTransform(Source->GetComponentTransform());
    auto& Pose=GetEditableComponentSpaceTransforms();
    Pose=Source->GetComponentSpaceTransforms();
    for(int32 I=0;I<4;++I) if(Mask&(1<<I)){
        const FName Joint=ArenaTrauma::Bones[I];
        const int32 Index=GetBoneIndex(Joint);
        if(!Pose.IsValidIndex(Index)) continue;
        const FTransform Closed(FQuat::Identity,Pose[Index].GetLocation(),FVector::ZeroVector);
        for(int32 B=Index;B<Pose.Num();++B)
            if(B==Index || BoneIsChildOf(GetBoneName(B),Joint)) Pose[B]=Closed;
    }
    MarkRenderDynamicDataDirty();
    UpdateBounds();
}

void FArenaWounds::PresentGuide(AImpactRig* Rig,bool Down,float Now,float Spray,uint32 Seed) const
{
    if(!Rig || !Rig->Body || Rig->bEliminationPresented) return;
    ArenaReactionNet::Guide(Rig->Body,*this,Now,!Down && !Rig->Fallen);
    if(!Serial || Rig->GetNetMode()==NM_DedicatedServer) return;
    const int Delta=Missing&~Rig->VisibleCuts;
    if(!Down && !Delta) return;
    auto* Body=Rig->Body.Get();
    auto* PC=Rig->GetWorld()->GetFirstPlayerController();
    auto* Local=PC && PC->IsLocalController()?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const int32 GoreLevel=Local?FMath::Clamp(Local->GorePreset,0,3):2;
    const FVector Push=Direction.IsNearlyZero()?FVector::ForwardVector:FVector(Direction);
    const bool Fresh=Now-At>=-.25f && Now-At<=.75f;
    if(Down){
        if(Rig->WoundedPose){
            Rig->WoundedPose->DestroyComponent();
            Rig->WoundedPose=nullptr;
            Body->SetHiddenInGame(false);
        }
        if(Fresh) ArenaTrauma::PresentFall(Rig,Local,*this,Push,Seed,Spray,Now-At);
        else Rig->bEliminationPresented=true;
        return;
    }
    if(GoreLevel<2) return;
    if(!Body->GetSkeletalMeshAsset() || Body->GetComponentSpaceTransforms().IsEmpty()) return;
    if(!Rig->WoundedPose){
        auto* Copy=NewObject<ULabFragment>(Rig);
        Copy->SetCanEverAffectNavigation(false);
        Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Copy->RegisterComponent();
        Copy->Capture(Body,Body->GetBoneName(0));
        Rig->WoundedPose=Copy;
        Body->SetHiddenInGame(true);
    }
    if(Fresh){
        for(uint8 I=0;I<4;++I) if(Delta&(1<<I))
            ArenaTrauma::LivePart(Rig,Body,I,Push,Energy>=2);
        if(Local) ArenaTrauma::Stain(Local,Body->GetBoneLocation(ArenaTrauma::Bones[FMath::Min(Region,ArenaTrauma::Core)]),Push,Seed+Serial,Energy>=2?4:2);
    }
    Rig->VisibleCuts=Missing;
    Rig->WoundedPose->Follow(Body,Missing);
}

void AArenaRunner::UpdateWounds(const AArenaState* State)
{
    using namespace ArenaTrauma;
    auto* Local=Viewer(this);
    if(!Local || !State || GetNetMode()==NM_DedicatedServer) return;
    // This pooled actor has no physics tick. Retire marks when their
    // receiver disappears, including a pane shattered later in the round.
    if(auto* Marks=ArenaStains.Get()) Marks->AdvanceDrops(0.f);
    if(SeenLife!=Wounds.Life){
        Restore(this);
        SeenHit=0;
        SeenLife=Wounds.Life;
    }
    const int32 GoreLevel=FMath::Clamp(Local->GorePreset,0,3);
    const bool Show=GoreLevel>0 && State->bFromLobby && State->Ready && !State->bLobbyOpen &&
        !Frozen && !State->FreezeGame();
    if(!Show){
        Restore(this);
        if(!State->bFromLobby || State->bLobbyOpen || GoreLevel==0){
            if(auto* Marks=ArenaStains.Get()) Marks->Destroy();
            ArenaStains.Reset();
        }
        SeenHit=Wounds.Serial;
        return;
    }
    if(!Wounds.Serial || Health<=0) return;
    const int DeltaMask=GoreLevel>=2?(Wounds.Missing & ~VisibleWounds):0;
    if(SeenHit==Wounds.Serial && !DeltaMask) return;
    const double Age=State->GetServerWorldTimeSeconds()-Wounds.At;
    const bool NewHit=SeenHit!=Wounds.Serial && Age>=-.25 && Age<=.55;
    SeenHit=Wounds.Serial;
    auto* VictimMesh=GetMesh();
    if(!VictimMesh || !VictimMesh->GetSkeletalMeshAsset()) return;
    auto* FX=WoundRig.Get();
    if(NewHit && !FX){
        FX=GetWorld()->SpawnActor<AImpactRig>();
        if(FX){
            FX->Origin=GetActorLocation();
            WoundRig=FX;
        }
    }
    const FVector Push=Wounds.Direction.IsNearlyZero()?-GetActorForwardVector():FVector(Wounds.Direction);
    const bool Strong=Wounds.Energy>=2;
    if(NewHit && FX){
        const uint32 Seed=uint32(Wounds.Life)*7919u+Wounds.Serial;
        FX->SetLifeSpan(DeltaMask || !FX->Flying.IsEmpty()?AArenaState::RemainsSeconds:3.f);
        FX->ImpactRandom.Initialize(int32(Seed));
        const FVector At=VictimMesh->GetBoneLocation(Bones[FMath::Min(Wounds.Region,Core)]);
        const float GoreScale=GoreLevel==1?.5f:GoreLevel==3?1.35f:1.f;
        const float Amount=FMath::Clamp(State->Rules.Spray*GoreScale,.6f,3.5f);
        FX->Spray(At,-Push,FMath::RoundToInt((DeltaMask?30:10)*Amount),Amount);
        if(DeltaMask) Stain(Local,At,Push,Seed,GoreLevel==3?(Strong?6:3):(Strong?4:2));
    }
    for(uint8 I=0;I<4;++I) if(DeltaMask&(1<<I)){
        if(VictimMesh->GetBoneIndex(Bones[I])==INDEX_NONE) continue;
        if(NewHit && FX) LivePart(FX,VictimMesh,I,Push,Strong);
        // Hiding a render branch is reversible. Never terminate the living
        // pawn's physics bodies, change its speed, aim, loadout or capsule.
        VictimMesh->HideBoneByName(Bones[I],PBO_None);
        VisibleWounds|=1<<I;
    }
}

void AArenaRunner::SetOutCollision(bool Out)
{
    auto* Capsule=GetCapsuleComponent();
    if(Out && !LiveCollision.IsSet()){
        LiveCollision=Capsule->GetCollisionEnabled();
        Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }else if(!Out && LiveCollision.IsSet()){
        Capsule->SetCollisionEnabled(LiveCollision.GetValue());
        LiveCollision.Reset();
    }
}

namespace ArenaTrauma
{
// Let the fragments make real contacts first. Keep the last rendered poses
// without continuing to solve chains, simulate capsules or tick animations.
void Settle(AImpactRig* Rig)
{
    for(auto& Piece:Rig->SoftPieces) Piece.Active=false;
    bool Moving=false;
    for(auto& Part:Rig->Flying){
        auto* Shape=Part.Rigid.Get();
        if(!Shape || !Shape->IsSimulatingPhysics()) continue;
        if(Shape->GetPhysicsLinearVelocity().SizeSquared()>FMath::Square(60.)){
            Moving=true;
            continue;
        }
        Shape->SetNotifyRigidBodyCollision(false);
        Shape->SetSimulatePhysics(false);
        Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    if(Moving && Rig->GetLifeSpan()>AArenaState::RemainsSeconds-7.f){
        FTimerHandle Retry;
        Rig->GetWorldTimerManager().SetTimer(Retry,FTimerDelegate::CreateWeakLambda(Rig,[Rig]{ Settle(Rig); }),.25f,false);
        return;
    }
    // Don't leave a piece suspended if it fell out of the playable space.
    for(auto& Part:Rig->Flying) if(auto* Shape=Part.Rigid.Get();Shape && Shape->IsSimulatingPhysics()){
        if(auto* Mesh=Part.Part.Get()) Mesh->SetVisibility(false,true);
        Shape->DestroyComponent();
    }
    if(auto* Body=Rig->Body.Get()){
        Body->SetComponentTickEnabled(false);
        // Clearing individual bodies leaves the component's simulation flag
        // set. Disable both before removing collision from a settled ragdoll.
        Body->SetSimulatePhysics(false);
        Body->SetAllBodiesSimulatePhysics(false);
        Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
    for(auto& Drop:Rig->DropMeshes) if(IsValid(Drop)) Drop->SetVisibility(false);
    Rig->Drops.Reset();
    Rig->SetActorTickEnabled(false);
}
}

void AArenaState::RetireDebris(AImpactRig* Rig)
{
    if(!IsValid(Rig)) return;
    auto* World=Rig->GetWorld();
    if(!World || World->bIsTearingDown) return;
    auto* State=World->GetGameState<AArenaState>();
    if(!State || State->bLobbyOpen || World->GetNetMode()==NM_DedicatedServer ||
       (!Rig->bIntactFall && Rig->Flying.IsEmpty() && Rig->SoftPieces.IsEmpty())){
        Rig->Destroy();
        return;
    }
    if(auto* Body=Rig->Body.Get()){
        // A former snapshot opponent must never absorb another shot.
        Body->SetGenerateOverlapEvents(false);
        Body->SetCanEverAffectNavigation(false);
        Body->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
        Body->SetCollisionResponseToAllChannels(ECR_Ignore);
        Body->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
        Body->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
        if(!Rig->Fallen) Body->SetHiddenInGame(true);
    }
    if(Rig->WoundedPose) Rig->WoundedPose->SetHiddenInGame(true);
    auto& Queue=Rig->Body?State->Remains:State->LooseCuts;
    Queue.RemoveAll([](const TWeakObjectPtr<AImpactRig>& Item){ return !Item.IsValid(); });
    if(Queue.Num()>=RemainsLimit){
        Queue[0]->Destroy();
        Queue.RemoveAt(0);
    }
    Queue.Add(Rig);
    Rig->SetLifeSpan(RemainsSeconds);
    // Use the burst age because respawn delays vary between playlists.
    const float Age=Rig->bIntactFall?float(World->GetTimeSeconds()-Rig->FallStartedAt):
        Rig->SoftPieces.IsEmpty()?0.f:Rig->SoftPieces[0].Age;
    FTimerHandle Timer;
    World->GetTimerManager().SetTimer(Timer,FTimerDelegate::CreateWeakLambda(Rig,
        [Rig]{ ArenaTrauma::Settle(Rig); }),FMath::Max(.01f,(Rig->bIntactFall?5.f:4.f)-Age),false);
}

AImpactRig* AArenaState::NextBotRig(AImpactRig* Rig)
{
    if(Rig->GetNetMode()==NM_DedicatedServer || (!Rig->bIntactFall && Rig->Flying.IsEmpty() && Rig->SoftPieces.IsEmpty())) return Rig;
    auto* Next=Rig->GetWorld()->SpawnActor<AImpactRig>(Rig->GetClass());
    if(!Next) return Rig;
    Next->Origin=Rig->Origin;
    Next->Model=Rig->Model;
    Next->bRelay=Rig->bRelay;
    Next->Intensity=Rig->Intensity;
    RetireDebris(Rig);
    return Next;
}

void AArenaRunner::ClearFall()
{
    AArenaState::RetireDebris(FallRig);
    FallRig=nullptr;
}

void AArenaRunner::EndPlay(const EEndPlayReason::Type Reason)
{
    if(IsLocallyControlled()){
        ArenaAnnouncer::StopMusic();
        ArenaLanDiscovery::Shutdown();
    }
    ArenaTrauma::Restore(this);
    if(auto* Marks=ArenaStains.Get()) Marks->Destroy();
    ClearFall();
    ClearGrappleVisual();
    Super::EndPlay(Reason);
}

static void CopyArenaPose(AArenaRunner& Pawn,AImpactRig& RigRef,const AArenaPlayer& CardRef,const FVector& Location)
{
    auto* Rig=&RigRef;
    auto* Card=&CardRef;
    auto* Mesh=Pawn.GetMesh();
    auto Pose=Mesh->GetComponentTransform();
    Pose.AddToTranslation(Location-Pawn.GetActorLocation());
    Rig->Origin=Pose.GetLocation();
    Rig->bRelay=false;
    Rig->Rebuild();
    auto* Body=Rig->Body.Get();
    ArenaOpponent::Dress(Body,Card->RookStyle>=0?Card->RookStyle:Card->GetPlayerId(),Card->Team,true,nullptr,Mesh);
    Body->SetWorldTransform(Pose,false,nullptr,ETeleportType::TeleportPhysics);
    Body->SetCanEverAffectNavigation(false);
    Body->SetGenerateOverlapEvents(false);
    Body->SetCollisionResponseToAllChannels(ECR_Ignore);
    Body->SetCollisionResponseToChannel(ECC_WorldStatic,ECR_Block);
    Body->SetCollisionResponseToChannel(ECC_WorldDynamic,ECR_Block);
    if(const auto* Locomotion=Cast<UArenaLocomotionAnimInstance>(Mesh->GetAnimInstance())){
        float ClipTime=0.f;
        if(auto* Clip=Locomotion->GetActiveClipAndTime(ClipTime)){
            Body->PlayAnimation(Clip,true);
            Body->SetPosition(ClipTime,false);
        }
    }else if(auto* Animation=Mesh->GetSingleNodeInstance()){
        if(auto* Clip=Animation->GetCurrentAsset()){
            Body->PlayAnimation(Clip,true);
            Body->SetPosition(Mesh->GetPosition(),false);
        }
    }
    Body->TickAnimation(0,false);
    Body->RefreshBoneTransforms();
}

void AArenaRunner::ScatterFrozenBody(const FVector& Center,const FVector& Direction,int32 Seed)
{
    auto* Card=Scorecard();
    if(!Card || !GetMesh()) return;
    auto* Rig=GetWorld()->SpawnActor<AImpactRig>();
    if(!Rig) return;
    LastIceRig=Rig;
    // Independent of the possessed pawn. An immediate round reset can move
    // that pawn across the arena while the fragments are still airborne.
    CopyArenaPose(*this,*Rig,*Card,Center-FVector(0,0,11));
    FArenaWounds Wipe;
    Wipe.Energy=3;
    Wipe.Region=ArenaTrauma::Core;
    FVector Push=Direction.GetSafeNormal2D();
    if(Push.IsNearlyZero()) Push=FVector::ForwardVector;
    ArenaTrauma::PresentBurst(Rig,ArenaTrauma::Viewer(this),Wipe,Push,uint32(Seed),2.6f);
    FRandomStream Scatter(Seed);
    const double Offset=Scatter.FRandRange(-PI,PI);
    int32 I=0;
    for(auto& Limb:Rig->Flying){
        const double Angle=Offset+I++*2.399963;
        const FVector Radial(FMath::Cos(Angle),FMath::Sin(Angle),0);
        Limb.Launch(Push*245.+Radial*Scatter.FRandRange(460.f,825.f)+
            FVector(0,0,Scatter.FRandRange(370.f,740.f)),Scatter.VRand()*15.);
    }
    Rig->Collapse(Push*480.+FVector(0,0,440));
    AArenaState::RetireDebris(Rig);
}

void AArenaRunner::UpdateFall(const AArenaState* State)
{
    // The runner remains possessed. Never turn its movement or hit capsule into
    // a physics body. An out-of-round spectator has no fall to replay.
    const bool Out=State && State->bFromLobby && State->Ready && !State->bLobbyOpen &&
        Health<=0 && !Frozen && !State->FreezeGame();
    if(!HasAuthority()) SetOutCollision(Out);
    if(Out!=bHiddenForFall){
        GetMesh()->SetHiddenInGame(Out,true);
        bHiddenForFall=Out;
    }
    if(!Out || FallExpires<=0 || State->GetServerWorldTimeSeconds()>=FallExpires){
        if(FallRig) ClearFall();
        if(!Out) PresentedFall=0;
        return;
    }
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* Viewer=PC && PC->IsLocalController()?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    if(PresentedFall==FallExpires) return;
    auto* Card=Scorecard();
    if(!Viewer || !Card || (State->TeamGame() && Card->Team<0)) return;
    ClearFall();
    // A newly relevant player may already have been out for several seconds.
    // Hide the eliminated pawn without replaying the original burst on late join.
    const double Remaining=FallExpires-State->GetServerWorldTimeSeconds();
    if(Remaining>6.25 || Remaining<5.25) return;
    auto* Rig=GetWorld()->SpawnActor<AImpactRig>();
    if(!Rig) return;
    PresentedFall=FallExpires;
    FallRig=Rig;
    CopyArenaPose(*this,*Rig,*Card,GetActorLocation());
    const uint32 Seed=uint32(Card->GetPlayerId())*7919u+uint32(FallExpires*100.);
    const FVector Push=FallDirection.IsNearlyZero()?-GetActorForwardVector():FVector(FallDirection);
    const bool Strong=Wounds.Energy>=2;
    Rig->FallSource=GetMesh();
    ArenaTrauma::PresentFall(Rig,Viewer,Wounds,Push,Seed,State->Rules.Spray,6.-Remaining);
    if(!Rig->Fallen) Rig->Collapse(Push*(Strong?380:180)+FVector(0,0,Strong?215:90));
}
