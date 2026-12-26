#include "ArenaReaction.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaAnimInstance.h"
#include "Core/ArenaRules.h"
#include "ArenaOpponent.h"
#include "ArenaTeamBots.h"
#include "LabRigProfile.h"
#include "GoreLab.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaActiveFallTest,"ModArena.Reaction.ActiveFall",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaActiveFallTest::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Fall world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* Rig=World->SpawnActor<AImpactRig>();
    if(!TestNotNull(TEXT("Lab rig"),Rig)) return false;
    Rig->LabMode=Rig->bLocomotionLab=true;
    Rig->bRelay=false;
    Rig->Rebuild();
    Rig->SetMotion(1);
    Rig->Body->TickAnimation(1.f/60.f,false);
    Rig->Body->RefreshBoneTransforms();
    FHitResult Hit;
    Hit.BoneName="upperarm_l";
    Hit.ImpactPoint=Rig->Body->GetBoneLocation(Hit.BoneName);
    Hit.ImpactNormal=-FVector::ForwardVector;
    Rig->ImpactAt(Hit,false,FVector::ForwardVector,.9f,true,true);
    TestTrue(TEXT("Lab shares physical fall retaining visibility queries"),
        Rig->Fallen && !Rig->Health && Rig->bIntactFall && Rig->FallControl &&
        Rig->Body->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Block);
    const int32 DrivesBefore=Rig->BraceDrives;
    Rig->FallStartedAt=World->GetTimeSeconds()-0.1;
    // Non-detaching hit on torso preserves all active bracing drives.
    Rig->HitRemains(TEXT("spine_03"),Rig->Body->GetBoneLocation(TEXT("spine_03")),FVector::ForwardVector,.5f,INDEX_NONE);
    TestTrue(TEXT("Non-detaching post-death hit preserves FallControl bracing"),
        Rig->FallControl.IsValid() && Rig->BraceDrives==DrivesBefore);
    // Detaching one arm releases only that arm's drive while preserving remaining drives.
    Rig->ReleaseFallControlForBranch(TEXT("lowerarm_l"));
    TestTrue(TEXT("Severing one arm preserves remaining bracing drives"),
        Rig->FallControl.IsValid() && Rig->BraceDrives>0 && Rig->BraceDrives<DrivesBefore);
    Rig->Rebuild();
    TestTrue(TEXT("Reset releases drives and restores the live target"),
        !Rig->FallControl && !Rig->Fallen && Rig->Health==100 && Rig->LabVelocity.IsZero());
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaReactionDynamicsTest, "ModArena.Reaction.Dynamics",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaReactionDynamicsTest::RunTest(const FString&)
{
    const FVector Travel(0.,-1.,0.), Contact(0.,0.,-18.);
    auto Hit = [&](FName Bone, float Strength, bool Planted=true)
    {
        FArenaReaction R;
        R.Strike(Bone, Contact, Travel, Strength, true, Planted);
        R.Advance(.08f);
        return R;
    };
    const auto L = Hit("lowerarm_l",.8f), R = Hit("lowerarm_r",.8f), Weak = Hit("lowerarm_l",.35f);
    TestTrue(TEXT("Mirrored elbow recoil"), L.Elbow[0].Angle.Equals(R.Elbow[1].Angle,.001) &&
        R.Elbow[0].Angle.IsZero() && L.Elbow[0].Angle.Size() > Weak.Elbow[0].Angle.Size());
    TestTrue(TEXT("Protective lift and counterbalance"), L.Guard[0] > .5f && L.Guard[1] == 0.f &&
        (L.Shoulder[0].Angle | L.Shoulder[1].Angle) < 0.);
    TestTrue(TEXT("Left/right shoulder yaw"), Hit("upperarm_l",1.f).Torso.Angle.Z * Hit("upperarm_r",1.f).Torso.Angle.Z < 0.);
    // REACT-3: front-facing arm hits include lateral abduction and outward shoulder twist.
    const auto FrontArmL = Hit("upperarm_l",1.f), FrontArmR = Hit("upperarm_r",1.f);
    TestTrue(TEXT("Front-facing arm hit adds lateral lift and shoulder twist"),
        FMath::Abs(FrontArmL.Shoulder[0].Angle.Y) > 3.f &&
        FMath::Abs(FrontArmL.Shoulder[0].Angle.Z) > 3.f &&
        FMath::IsNearlyEqual(FrontArmL.Shoulder[0].Angle.Y, -FrontArmR.Shoulder[1].Angle.Y, .01) &&
        FMath::IsNearlyEqual(FrontArmL.Shoulder[0].Angle.Z, -FrontArmR.Shoulder[1].Angle.Z, .01));
    FArenaReaction RevArm;
    RevArm.Strike("upperarm_l", Contact, -Travel, 1.f, true);
    RevArm.Advance(.08f);
    TestTrue(TEXT("Reversing front-facing arm shot reverses shoulder response"),
        (FrontArmL.Shoulder[0].Angle | RevArm.Shoulder[0].Angle) < 0.);
    FArenaReaction SideArm;
    SideArm.Strike("upperarm_l", Contact, FVector(1.,0.,0.), 1.f, true);
    SideArm.Advance(.08f);
    TestTrue(TEXT("Pure side arm hit preserves axial swing without front bias"),
        FMath::IsNearlyZero(SideArm.Shoulder[0].Angle.Z, .05f) ||
        FMath::Abs(SideArm.Shoulder[0].Angle.Y) > FMath::Abs(FrontArmL.Shoulder[0].Angle.Y));
    FArenaReaction Back, Forward, Edge;
    Back.Strike("spine_03",{}, -Travel,.55f,true);
    Forward.Strike("spine_03",{}, Travel,.55f,true);
    Edge.Strike("spine_03",FVector(15.,0.,0.),Travel,.55f,true);
    for (auto* A : {&Back,&Forward,&Edge}) A->Advance(.08f);
    TestTrue(TEXT("Reversing force reverses angular response"), Forward.Torso.Angle.Equals(-Back.Torso.Angle,.001));
    TestTrue(TEXT("Moving contact changes torque"), FMath::Abs(Edge.Torso.Angle.Z) > 1. && Forward.Torso.Angle.Z == 0.);
    TestTrue(TEXT("Off-center chest strike loads nearer shoulder"),
        Edge.Shoulder[0].Angle.Size() > Edge.Shoulder[1].Angle.Size() &&
        Forward.Shoulder[0].Angle.Equals(Forward.Shoulder[1].Angle,.001));
    FArenaReaction Quick,Slow;
    Quick.Strike("calf_r",Contact,Travel,.88f,true,true,true,0.f,-1.f);
    Slow.Strike("calf_r",Contact,Travel,.88f,true,true,true,0.f,1.f);
    Quick.Advance(1.f);
    Slow.Advance(1.f);
    TestTrue(TEXT("Recovery timing varies without changing support"),
        Slow.Knee-Quick.Knee>.15f && Quick.KneeSide==1 && Slow.KneeSide==1);
    TestTrue(TEXT("A planted calf resists angular impulse"), Hit("calf_l",.9f).Shin[0].Angle.Size() <
        Hit("calf_r",.9f,false).Shin[1].Angle.Size());
    auto Swing = Hit("thigh_r",.92f,false), Loaded = Hit("thigh_r",.92f), Moderate = Hit("thigh_l",.6f);
    for (auto* A : {&Swing,&Loaded,&Moderate}) A->Advance(.21f);
    TestTrue(TEXT("Swinging step / loaded drop / partial brace"), Swing.Step>.9f && Swing.Knee==0.f &&
        Loaded.Knee>.9f && Loaded.KneeSide==1 && Moderate.Brace>.9f && Moderate.Knee==0.f);
    auto Sprint=Loaded;
    Sprint.Advance(.2f,true,true);
    TestTrue(TEXT("Sprinting releases the planted knee before the hold ends"),Sprint.Knee<.04f && Sprint.Active());
    FArenaReaction LeftStride,RightStride;
    LeftStride.Strike("calf_l",Contact,Travel,.9f,true,false);
    RightStride.Strike("calf_r",Contact,Travel,.9f,true,false);
    LeftStride.LoadStride(false,.9f);
    RightStride.LoadStride(true,.9f);
    for(auto* S : {&LeftStride,&RightStride}) S->Advance(.12f,true,true);
    TestTrue(TEXT("Running load mirrors without grounding either knee"),
        LeftStride.Stumble<-.65f && FMath::IsNearlyEqual(LeftStride.Stumble,-RightStride.Stumble) &&
        !LeftStride.Knee && !RightStride.Knee && !Swing.Stumble);
    RightStride.Advance(.017f,false,true);
    LeftStride.Advance(.9f,true,true);
    TestTrue(TEXT("Flight clears support, continued stride recovers"),
        !RightStride.Stumble && FMath::Abs(LeftStride.Stumble)<.015f);
    const float Before = Loaded.Knee;
    Loaded.Strike("upperarm_l",Contact,Travel,.8f,true);
    TestTrue(TEXT("No pose reset on second hit"), Loaded.Knee==Before && Loaded.Collapse==0.f);
    Loaded.Advance(.3f);
    TestTrue(TEXT("Temporary collapse, preserved support"), Loaded.Collapse>.9f && Loaded.KneeSide==1);
    Loaded.Advance(.7f);
    TestTrue(TEXT("Rise begins"), Loaded.Knee>0.f && Loaded.Knee<.9f);
    const float Rising = Loaded.Knee;
    Loaded.Strike("calf_l",Contact,Travel,1.f,true);
    TestTrue(TEXT("Rising interruption retains supporting side and height"), Loaded.KneeSide==1 && Loaded.Knee==Rising);
    Loaded.Advance(.2f,false);
    TestTrue(TEXT("No midair drop"), Loaded.Knee==0.f && Loaded.Collapse==0.f);
    for (int32 I=0; I<120; ++I)
    {
        Loaded.Strike("lowerarm_r",Contact,Travel,500.f,true);
        Loaded.Advance(1.f/120.f);
        if (Loaded.Elbow[1].Angle.Size()>32.001 || Loaded.Torso.Angle.Size()>30.001 || Loaded.Guard[1]>1.f)
            return TestTrue(TEXT("Repeated impulses stay inside limits"),false);
    }
    Loaded.Advance(2.2f);
    TestFalse(TEXT("Recovery ends"),Loaded.Active());
    FArenaReaction Soft, Rigid;
    Soft.Resistance=.75f;
    Rigid.Resistance=1.5f;
    Rigid.Damping=1.3f;
    for (auto* A : {&Soft,&Rigid})
    {
        A->Strike("thigh_l",Contact,Travel,.85f,true);
        A->Advance(.12f);
    }
    TestTrue(TEXT("Increased joint resistance and damping reduce displacement"),
        Soft.Hip[0].Angle.Size() > Rigid.Hip[0].Angle.Size());
    FArenaReaction Net;
    Net.Strike("calf_l",{},Travel,1.f,false,true,true,.8f);
    TestFalse(TEXT("Expired impulse ignored"), Net.Active());
    Net.Strike("calf_l",{},Travel,1.f,false,true,true,.09f);
    TestTrue(TEXT("Network age samples residual without a major pose"),
        Net.Active() && Net.Shin[0].Angle.Size() > 1. && Net.Knee==0.f && Net.KneeSide==0);
    // REACT-5: interrupted multi-limb bursts redirect cleanly without pose lock or blowup.
    FArenaReaction Redirect;
    Redirect.Strike("upperarm_l",Contact,Travel,.85f,true,true,true,0.f,0.f,0,true);
    Redirect.Advance(.04f);
    Redirect.Strike("thigh_r",Contact,Travel,.92f,true,true,true,0.f,0.f,0,true);
    Redirect.Advance(.21f);
    TestTrue(TEXT("Recoil redirection flows smoothly into leg drop"),
        Redirect.Knee > .8f && Redirect.KneeSide == 1 && !Redirect.Torso.Angle.ContainsNaN());
    Redirect.Strike("upperarm_r",Contact,Travel,.85f,true,true,true,0.f,0.f,0,true);
    Redirect.Advance(.95f);
    const float MidRise = Redirect.Knee;
    TestTrue(TEXT("Mid-rise state reachable after kneeling interruption"),
        MidRise > .05f && MidRise < .9f && Redirect.KneeSide == 1);
    Redirect.Strike("lowerarm_r",Contact,Travel,.8f,true,true,true,0.f,0.f,0,true);
    Redirect.Strike("thigh_l",Contact,Travel,.9f,true,true,true,0.f,0.f,0,true);
    TestTrue(TEXT("Rising multi-limb burst keeps supporting side without snap"),
        Redirect.KneeSide == 1 && Redirect.Knee == MidRise && Redirect.TravelCm() <= 22.01);
    Redirect.Advance(.15f,true,true);
    TestTrue(TEXT("Support switch to running releases knee cleanly"), Redirect.Knee < MidRise && Redirect.Active());
    Redirect.Advance(.2f,false,true);
    TestTrue(TEXT("Support switch to airborne clears ground support"),
        Redirect.Knee == 0.f && Redirect.KneeSide == 0 && Redirect.Brace == 0.f && Redirect.Step == 0.f);
    FArenaReaction LowBurst;
    const FName AltLimbs[] = {"upperarm_l","calf_r","lowerarm_r","thigh_l"};
    for (int32 I=0; I<40; ++I)
    {
        LowBurst.Strike(AltLimbs[I%4],Contact,Travel,.39f,true,true,true,0.f,0.f,0,true);
        LowBurst.Advance(.06f,true,false);
        if (LowBurst.Knee > 0.f || LowBurst.Brace > 0.f || LowBurst.TravelCm() > 22.01 ||
            LowBurst.Torso.Angle.Size() > 30.001 || LowBurst.Shoulder[0].Angle.Size() > 28.001)
            return TestTrue(TEXT("Repeated low-damage multi-limb hits stay bounded without kneeling"),false);
    }
    LowBurst.Advance(2.2f);
    TestFalse(TEXT("Repeated low-damage burst recovers cleanly"),LowBurst.Active());
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaReactionPoseTest, "ModArena.Reaction.Pose",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaReactionPoseTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Pose world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto Floor = [&](double Width)
    {
        auto* Actor = World->SpawnActor<AActor>();
        auto* Box = NewObject<UBoxComponent>(Actor);
        Box->InitBoxExtent(FVector(Width,180,4));
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->SetCollisionObjectType(ECC_WorldStatic);
        Box->SetCollisionResponseToAllChannels(ECR_Block);
        Actor->SetRootComponent(Box);
        Box->RegisterComponent();
        return Box;
    };
    auto* Base = Floor(180.);
    auto* Tread = Floor(80.);
    Base->SetWorldLocation(FVector(0,0,-4));
    Tread->SetWorldLocation(FVector(0,0,-140));
    auto Mesh = [&](float X)
    {
        auto* Actor = World->SpawnActor<AActor>();
        auto* Skel = NewObject<USkeletalMeshComponent>(Actor);
        Actor->SetRootComponent(Skel);
        Skel->RegisterComponent();
        Skel->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr,RelayRig::Primary));
        // Use the runtime grounding pass when returning to the standing pose.
        ArenaOpponent::Dress(Skel,0,0,false,TEXT("/Game/Rigs/Roster/SK_Q3_Ranger"));
        Skel->SetWorldLocation(FVector(X,0,0));
        return Skel;
    };
    auto* Body=Mesh(0.f);
    auto* Rest=Mesh(600.f);
    auto Bone = [](USkeletalMeshComponent* M, FName Name)
    {
        return M->GetBoneTransform(M->GetBoneIndex(Name),FTransform::Identity);
    };
    using ArenaCatalog::EForm;
    auto Tick = [&](int32 Count, EForm Form,FVector Velocity=FVector::ZeroVector)
    {
        for (int32 Frame=0; Frame<Count; ++Frame)
            for (auto* M : {Body,Rest})
            {
                ArenaBotMotion::Update(M,Velocity,FVector::ForwardVector,0.f,false,Form);
                M->TickAnimation(1.f/60.f,false);
                M->RefreshBoneTransforms();
            }
    };
    Tick(36,EForm::Pulse);
    auto Hit = [&](FName Name,bool Lab)
    {
        auto* Anim = CastChecked<UArenaLocomotionAnimInstance>(Body->GetAnimInstance());
        Anim->ReactToHit(Name,Body->GetBoneLocation(Name),FVector(0,-1,0),1.f,Lab);
    };
    for (auto Form : {EForm::Pulse,EForm::Spark})
    {
        Tick(36,Form);
        Hit("lowerarm_r",true);
        Tick(6,Form);
        const double Lift = Bone(Body,"hand_r").GetLocation().Z - Bone(Rest,"hand_r").GetLocation().Z;
        TestTrue(TEXT("Struck forearm clears grip"),Lift > 7.);
        Tick(132,Form);
        for (FName Name : {FName("hand_l"),FName("hand_r")})
            TestTrue(TEXT("Returned exactly to moving grip"),Bone(Body,Name).Equals(Bone(Rest,Name),.01));
    }
    // REACT-2: FArenaWounds::Contact preserves proximal vs distal limb segment through replay.
    {
        auto* Anim = CastChecked<UArenaLocomotionAnimInstance>(Body->GetAnimInstance());
        const TPair<FName, uint8> SegmentCases[] = {
            {"upperarm_l",1}, {"upperarm_r",1}, {"clavicle_l",1}, {"clavicle_r",1},
            {"lowerarm_l",0}, {"lowerarm_r",0}, {"hand_l",0}, {"hand_r",0},
            {"thigh_l",1}, {"thigh_r",1},
            {"calf_l",0}, {"calf_r",0}, {"foot_l",0}, {"foot_r",0}, {"ball_l",0}, {"ball_r",0}
        };
        for (const auto& Case : SegmentCases)
        {
            FArenaWounds W;
            FHitResult HitInfo;
            HitInfo.BoneName = Case.Key;
            HitInfo.ImpactPoint = Body->GetBoneLocation(Case.Key);
            HitInfo.TraceStart = HitInfo.ImpactPoint + FVector(0,200,0);
            HitInfo.ImpactNormal = FVector(0,1,0);
            int32 Progress = 0;
            W.Contact(nullptr, HitInfo, 10, false, false, 1.f, Progress, true, Body, 90, FVector::ZeroVector);
            TestEqual(FString::Printf(TEXT("Proximal flag for %s"), *Case.Key.ToString()), int32(W.Proximal), int32(Case.Value));
            if (!W.Recent.IsEmpty())
                TestEqual(FString::Printf(TEXT("Sample Proximal flag for %s"), *Case.Key.ToString()), int32(W.Recent.Last().Proximal), int32(Case.Value));
        }
        auto ReplaySeg = [&](uint8 Region, uint8 Proximal, uint8 Support, float Strength)
        {
            Tick(24,EForm::Pulse);
            FArenaWounds W;
            W.Life = 1;
            W.Serial = 1;
            auto& S = W.Recent.AddDefaulted_GetRef();
            S.At = 5.f;
            S.Region = Region;
            S.Proximal = Proximal;
            S.Strength = uint8(Strength);
            S.Support = Support;
            S.LocalDirection = FVector(0,-1,0);
            Anim->PlayCombatImpact(W, 5.08);
            Tick(1,EForm::Pulse);
        };
        ReplaySeg(0, 1, 2, 85.f);
        const auto UpperArmL = Anim->GetReaction();
        const FVector UpperWristL = Bone(Body,"hand_l").GetLocation() - Bone(Rest,"hand_l").GetLocation();
        Anim->ClearReactions();
        ReplaySeg(0, 0, 2, 85.f);
        const auto ForeArmL = Anim->GetReaction();
        const FVector ForeWristL = Bone(Body,"hand_l").GetLocation() - Bone(Rest,"hand_l").GetLocation();
        Anim->ClearReactions();
        ReplaySeg(1, 1, 2, 85.f);
        const auto UpperArmR = Anim->GetReaction();
        Anim->ClearReactions();
        TestTrue(TEXT("Upper-arm vs forearm replay preserves segment chain and mirroring"),
            UpperArmL.Shoulder[0].Angle.Size() > ForeArmL.Shoulder[0].Angle.Size() &&
            ForeArmL.Elbow[0].Angle.Size() > UpperArmL.Elbow[0].Angle.Size() &&
            FVector::Distance(UpperWristL, ForeWristL) > 1.0 &&
            FMath::IsNearlyEqual(UpperArmL.Shoulder[0].Angle.Y, -UpperArmR.Shoulder[1].Angle.Y, .01));
        ReplaySeg(2, 1, 1, 85.f);
        const auto ThighL = Anim->GetReaction();
        const FVector ThighAnkleL = Bone(Body,"foot_l").GetLocation() - Bone(Rest,"foot_l").GetLocation();
        Anim->ClearReactions();
        ReplaySeg(2, 0, 1, 85.f);
        const auto CalfL = Anim->GetReaction();
        const FVector CalfAnkleL = Bone(Body,"foot_l").GetLocation() - Bone(Rest,"foot_l").GetLocation();
        Anim->ClearReactions();
        TestTrue(TEXT("Thigh vs calf replay preserves segment chain"),
            ThighL.Hip[0].Angle.Size() > CalfL.Hip[0].Angle.Size() &&
            CalfL.Shin[0].Angle.Size() > ThighL.Shin[0].Angle.Size() &&
            FVector::Distance(ThighAnkleL, CalfAnkleL) > 0.2);
        // REACT-2 fallback path (no Recent array) also honors Event.Proximal.
        FArenaWounds FallbackProx, FallbackDist;
        FallbackProx.Serial = FallbackDist.Serial = 1;
        FallbackProx.Energy = FallbackDist.Energy = 2;
        FallbackProx.Region = FallbackDist.Region = 1;
        FallbackProx.Proximal = 1; FallbackDist.Proximal = 0;
        FallbackProx.At = FallbackDist.At = 6.f;
        FallbackProx.Direction = FallbackDist.Direction = FVector(0,-1,0);
        Anim->PlayCombatImpact(FallbackProx, 6.08);
        const float FallbackProxShoulder = Anim->GetReaction().Shoulder[1].Angle.Size();
        Anim->ClearReactions();
        Anim->PlayCombatImpact(FallbackDist, 6.08);
        const float FallbackDistShoulder = Anim->GetReaction().Shoulder[1].Angle.Size();
        Anim->ClearReactions();
        TestTrue(TEXT("Fallback replay honors Event.Proximal"), FallbackProxShoulder > FallbackDistShoulder);

        // REACT-3: front-facing upper-arm hit produces shooter-readable lateral/vertical wrist motion.
        for (FName UpperArm : {FName("upperarm_l"), FName("upperarm_r")})
        {
            Tick(24,EForm::Pulse);
            const FName Wrist = UpperArm == "upperarm_l" ? "hand_l" : "hand_r";
            const FName Elbow = UpperArm == "upperarm_l" ? "lowerarm_l" : "lowerarm_r";
            Hit(UpperArm, true);
            Tick(6,EForm::Pulse);
            const FVector WristDelta = Bone(Body,Wrist).GetLocation() - Bone(Rest,Wrist).GetLocation();
            const FVector ElbowDelta = Bone(Body,Elbow).GetLocation() - Bone(Rest,Elbow).GetLocation();
            const double CrossPlane = FVector2D(WristDelta.X, WristDelta.Z).Size();
            TestTrue(FString::Printf(TEXT("Front-facing %s readable cross-plane wrist motion (%.2f / %.2f cm, elbow %.2f cm)"),
                *UpperArm.ToString(), CrossPlane, WristDelta.Size(), ElbowDelta.Size()),
                CrossPlane > 10. && CrossPlane > .3 * WristDelta.Size() && ElbowDelta.Size() > 3.);
            Tick(132,EForm::Pulse);
            TestTrue(TEXT("Upper-arm reaction returns cleanly to Pulse grip"),
                Bone(Body,Wrist).Equals(Bone(Rest,Wrist),.01));
        }

        // REACT-4: planted 10-damage light Pulse leg hit steps/stumbles without a 35-46 cm knee drop;
        // heavy planted leg hit preserves one-knee drop; midair leg hit never kneels.
        for (FName LegBone : {FName("calf_l"), FName("thigh_r")})
        {
            Tick(24,EForm::Pulse);
            FArenaWounds Light;
            Light.Life = 2;
            FHitResult Contact;
            Contact.BoneName = LegBone;
            Contact.ImpactPoint = Body->GetBoneLocation(LegBone);
            Contact.TraceStart = Contact.ImpactPoint + FVector(0,200,0);
            Contact.ImpactNormal = FVector(0,1,0);
            int32 Progress = 0;
            Light.Contact(nullptr, Contact, 10, false, false, 8.f, Progress, true, Body, 90, FVector::ZeroVector);
            TestTrue(TEXT("10-damage Pulse leg hit stays below kneel threshold"),
                !Light.Recent.IsEmpty() && Light.Recent.Last().Strength < 80);
            Anim->PlayCombatImpact(Light, 8.0);
            double MaxDrop = 0.;
            float MaxKnee = 0.f, MaxStep = 0.f;
            for (int32 F=0; F<30; ++F)
            {
                Tick(1,EForm::Pulse);
                const auto& Rx = Anim->GetReaction();
                MaxKnee = FMath::Max(MaxKnee, Rx.Knee);
                MaxStep = FMath::Max(MaxStep, Rx.Step);
                MaxDrop = FMath::Max(MaxDrop, Bone(Rest,"pelvis").GetLocation().Z - Bone(Body,"pelvis").GetLocation().Z);
            }
            AddInfo(FString::Printf(TEXT("LIGHT_LEG bone=%s str=%d maxKnee=%.3f maxStep=%.3f maxDrop=%.2f cm"),
                *LegBone.ToString(), int32(Light.Recent.Last().Strength), MaxKnee, MaxStep, MaxDrop));
            TestTrue(TEXT("Light planted leg hit steps without kneeling"),
                MaxKnee == 0.f && MaxStep > .5f && MaxDrop < 22.);
            Anim->ClearReactions();
        }
        Tick(24,EForm::Pulse);
        {
            FArenaWounds Heavy;
            Heavy.Life = 2;
            FHitResult Contact;
            Contact.BoneName = "calf_l";
            Contact.ImpactPoint = Body->GetBoneLocation("calf_l");
            Contact.TraceStart = Contact.ImpactPoint + FVector(0,200,0);
            Contact.ImpactNormal = FVector(0,1,0);
            int32 Progress = 0;
            Heavy.Contact(nullptr, Contact, 60, true, false, 9.f, Progress, true, Body, 40, FVector::ZeroVector);
            Heavy.Recent.Last().Style = 0; // Explicitly verify one-knee drop stance for the heavy planted case.
            Anim->PlayCombatImpact(Heavy, 9.0);
            double MaxDrop = 0.;
            float MaxKnee = 0.f;
            for (int32 F=0; F<42; ++F)
            {
                Tick(1,EForm::Pulse);
                MaxKnee = FMath::Max(MaxKnee, Anim->GetReaction().Knee);
                MaxDrop = FMath::Max(MaxDrop, Bone(Rest,"pelvis").GetLocation().Z - Bone(Body,"pelvis").GetLocation().Z);
            }
            TestTrue(TEXT("Heavy planted leg hit preserves one-knee drop"), MaxKnee > .8f && MaxDrop > 30.);
            Anim->ClearReactions();
        }
    }
    for (double Degrees : {0.,14.,-14.,0.})
    {
        const FQuat Tilt(FVector::UnitY(),FMath::DegreesToRadians(Degrees));
        const FVector N = Tilt.GetAxisZ();
        Base->SetWorldLocationAndRotation(-4.*N,Tilt);
        for (int32 Side : {-1,1})
        {
            const FName Knee = Side<0 ? "calf_l" : "calf_r";
            const FName Toe = Side<0 ? "ball_l" : "ball_r";
            const FName Front = Side<0 ? "ball_r" : "ball_l";
            const FName Palm = Side<0 ? "hand_r" : "hand_l";
            const FName Thigh = Side<0 ? "calf_r" : "calf_l";
            Tick(15,EForm::Pulse);
            Hit(Knee,true);
            double Lowest = 100.;
            for (int32 Frame=0; Frame<38; ++Frame)
            {
                Tick(1,EForm::Pulse);
                const auto OnPlane = [&](FName Name)
                {
                    const FVector P=Bone(Body,Name).GetLocation();
                    return (P|N)-(Tread->GetComponentLocation().Z>0 && P.X>0 ? 12. : 0.);
                };
                Lowest=FMath::Min3(Lowest,OnPlane(Toe),OnPlane(Front));
            }
            TestTrue(FString::Printf(TEXT("Toe clearance throughout transfer %.2f cm"),Lowest),Lowest>=-.8);
            const double Step = Side<0 && Tread->GetComponentLocation().Z>0 ? 12. : 0.;
            const double KneeZ = (Bone(Body,Knee).GetLocation()|N)-Step;
            const double ToeZ = (Bone(Body,Toe).GetLocation()|N)-Step;
            const double FrontZ = (Bone(Body,Front).GetLocation()|N)-(Side>0 && Tread->GetComponentLocation().Z>0 ? 12. : 0.);
            const double Hand = (Bone(Body,Palm).GetLocation()-Bone(Body,Thigh).GetLocation()).Size();
            const FVector Offset = Side<0 ? ArenaGripPose::HandPalmLocalOffset() : ArenaGripPose::SupportPalmLocalOffset();
            const double ContactError = (Bone(Body,Palm).TransformPosition(Offset)-Bone(Body,Thigh).GetLocation()-
                FVector(0.,0.,7.)).Size();
            if (Side > 0)
            {
                TestTrue(TEXT("Bracing palm on forward knee"),ContactError < 1.);
                TestTrue(TEXT("Bracing wrist reaches forward knee"), Hand < 20.);
            }
            else
            {
                // Armed right trigger hand stays on the weapon rather than gluing to the knee (KINETIC-3).
                TestTrue(TEXT("Armed trigger hand stays clear of forward knee"), ContactError > 5.);
            }
            AddInfo(FString::Printf(TEXT("KNEE side=%d ramp=%.0f tread=%.0f knee=%.2f toe=%.2f lead=%.2f handGap=%.2f palmError=%.3f"),
                Side,Degrees,Step,KneeZ,ToeZ,FrontZ,Hand,ContactError));
            TestTrue(TEXT("Knee, toe and forward foot supported"), KneeZ>=4. && KneeZ<=10. && ToeZ>=-.5 &&
                ToeZ<=4. && FrontZ>=-.5 && FrontZ<=4.);
            TestTrue(TEXT("Mesh still"),Body->GetComponentLocation().IsNearlyZero());
            const FVector Trailing=Bone(Body,Toe).GetLocation(),Leading=Bone(Body,Front).GetLocation();
            double Load=0.,Lead=0.,RiseClearance=100.;
            for (int32 Frame=0; Frame<49; ++Frame)
            {
                Tick(1,EForm::Pulse);
                const auto& Pose=CastChecked<UArenaLocomotionAnimInstance>(Body->GetAnimInstance())->GetReaction();
                if (Pose.Knee<.2f || Pose.Knee>.93f) continue;
                const FVector Pelvis=Bone(Body,"pelvis").GetLocation();
                const double Center=FMath::Lerp(Bone(Rest,"pelvis").GetLocation().X,Side*2.,double(Pose.Knee));
                Load=FMath::Max(Load,Side*(Pelvis.X-Center));
                const FVector BackFoot=Bone(Body,Toe).GetLocation(),FrontFoot=Bone(Body,Front).GetLocation();
                Lead=FMath::Max(Lead,(BackFoot-Trailing).Size2D()-(FrontFoot-Leading).Size2D());
                for (const FVector& Foot : {BackFoot,FrontFoot})
                    RiseClearance=FMath::Min(RiseClearance,(Foot|N)-(Tread->GetComponentLocation().Z>0 && Foot.X>0 ? 12. : 0.));
            }
            AddInfo(FString::Printf(TEXT("RISE side=%d ramp=%.0f tread=%.0f load=%.2f lead=%.2f clearance=%.2f"),
                Side,Degrees,Step,Load,Lead,RiseClearance));
            TestTrue(TEXT("Weight moves toward the supporting foot during rise"),Load>2.5);
            TestTrue(TEXT("Trailing toe recovers before the leading foot"),Lead>3.);
            TestTrue(TEXT("Toes clear the surface through the rise"),RiseClearance>=-.8);
            Tick(54,EForm::Pulse);

            // Both standing catches plant their feet at different offsets.
            // Exercise the actual pose solver on the same slope and split step.
            for (uint8 Stance : {1,2})
            {
                auto* Anim=CastChecked<UArenaLocomotionAnimInstance>(Body->GetAnimInstance());
                FArenaWounds Hits;
                auto& Sample=Hits.Recent.AddDefaulted_GetRef();
                Sample.Support=2; Sample.Strength=88; Sample.At=12.f;
                Sample.Region=Side<0?2:3; Sample.Style=Stance;
                Sample.LocalDirection=FVector(0,-1,0);
                Anim->PlayCombatImpact(Hits,12.);
                double MinToe=100.,LowKnee=100.,Sink=0.,GroundGap=0.;
                for (int32 Frame=0; Frame<90; ++Frame)
                {
                    Tick(1,EForm::Pulse);
                    const auto Height=[&](FName Id){
                        const FVector At=Bone(Body,Id).GetLocation();
                        return (At|N)-(Tread->GetComponentLocation().Z>0 && At.X>0 ? 12. : 0.);
                    };
                    const double A=Height(Toe), B=Height(Front);
                    MinToe=FMath::Min3(MinToe,A,B);
                    LowKnee=FMath::Min(LowKnee,Height(Knee));
                    if(Frame==20){
                        Sink=Bone(Rest,"pelvis").GetLocation().Z-Bone(Body,"pelvis").GetLocation().Z;
                        GroundGap=FMath::Max(A,B);
                    }
                }
                AddInfo(FString::Printf(TEXT("CATCH style=%d side=%d slope=%.0f tread=%.0f sink=%.2f knee=%.2f minToe=%.2f gap=%.2f"),
                    Stance,Side,Degrees,Step,Sink,LowKnee,MinToe,GroundGap));
                TestTrue(TEXT("Standing catches stay off the floor and visibly differ in depth"),
                    LowKnee>14. && (Stance==1 ? Sink>24. && Sink<39. : Sink>12. && Sink<24.));
                TestTrue(TEXT("Both feet find support and clear the ground"),MinToe>=-.8 && GroundGap<4.);
                Anim->ClearReactions();
                Tick(2,EForm::Pulse);
            }
        }
        if (Degrees<0.) Tread->SetWorldLocation(FVector(80,0,8));
    }
    Tread->SetWorldLocation(FVector(0,0,-140));
    for (const TCHAR* Name : {TEXT("SK_Q3_Ranger"),TEXT("SK_Q3_Visor"),TEXT("SK_CS_CT"),TEXT("SK_CS_T"),
        TEXT("SK_UT_Xan"),TEXT("SK_UT_Commando"),TEXT("SK_Q3F_Trooper"),TEXT("SK_Variant_Cryo")})
    {
        const FString Path=FString(TEXT("/Game/Rigs/Roster/"))+Name;
        for (auto* M : {Body,Rest})
        {
            ArenaOpponent::Dress(M,0,0,false,*Path);
            if (!TestEqual(TEXT("Requested roster"),GetNameSafe(M->GetSkeletalMeshAsset()),FString(Name))) return false;
        }
        Tick(30,EForm::Pulse);
        double Worst=0.;
        for (int32 I=0; I<53; ++I)
        {
            if (I<8)
                for (FName Target : {FName("upperarm_r"),FName("lowerarm_r"),FName("thigh_l"),FName("calf_l")})
                    Hit(Target,false);
            Tick(1,EForm::Pulse);
            const auto& A = Body->GetComponentSpaceTransforms();
            const auto& B = Rest->GetComponentSpaceTransforms();
            if (A.Num()!=B.Num()) return TestTrue(TEXT("Same rig"),false);
            for (int32 J=0; J<A.Num(); ++J)
                Worst=FMath::Max(Worst,(A[J].GetLocation()-B[J].GetLocation()).Size());
            if (!Bone(Body,"head").Equals(Bone(Rest,"head"),.001))
                return TestTrue(TEXT("Minor hits preserve head"),false);
        }
        AddInfo(FString::Printf(TEXT("REACTION roster=%s maxDisplacement=%.3f cm"),Name,Worst));
        TestTrue(TEXT("Minor pose visible and <=3 cm"),Worst>.3 && Worst<=3.);

        // Reconstruct a burst after two hits arrived in the same network
        // update. Evaluate the actual combat response on every roster mesh.
        auto* Anim=CastChecked<UArenaLocomotionAnimInstance>(Body->GetAnimInstance());
        FArenaWounds W;
        auto Strike=[&](uint8 Region,float At)
        {
            auto& S=W.Recent.AddDefaulted_GetRef();
            S.Region=Region; S.At=At; S.Strength=88; S.Support=2;
            S.LocalDirection=FVector(0,-1,0);
        };
        Strike(0,10.f);
        Anim->PlayCombatImpact(W,10.06);
        Tick(3,EForm::Pulse);
        const float Guard=Anim->GetReaction().Guard[0];
        Strike(3,10.3f);
        Strike(5,10.6f);
        Anim->PlayCombatImpact(W,10.68);
        Tick(6,EForm::Pulse);
        const auto& Pose=Anim->GetReaction();
        const double Drop=Bone(Rest,"pelvis").GetLocation().Z-Bone(Body,"pelvis").GetLocation().Z;
        AddInfo(FString::Printf(TEXT("COMBAT roster=%s guard=%.3f knee=%.3f collapse=%.3f drop=%.2f cm"),
            Name,Guard,Pose.Knee,Pose.Collapse,Drop));
        TestTrue(TEXT("Delayed combat burst still guards, drops and folds"),Guard>.1f &&
            Pose.Knee>.8f && Pose.Collapse>.5f && Drop>25. && Pose.KneeSide==1);
        Tick(135,EForm::Pulse);
        TestTrue(TEXT("Recovered combat stance"),!Anim->GetReaction().Active() &&
            Bone(Body,"pelvis").Equals(Bone(Rest,"pelvis"),.05) &&
            Bone(Body,"hand_r").Equals(Bone(Rest,"hand_r"),.05));
        // Delivery may be coalesced or delayed. Replaying the same sample at
        // the same server time must recover the exact same weight transfer.
        W.Recent.Reset();
        Strike(2,20.f);
        Anim->PlayCombatImpact(W,20.5);
        Tick(30,EForm::Pulse);
        const float Live=Anim->GetReaction().Knee;
        ++W.Serial;
        Anim->PlayCombatImpact(W,21.);
        TestTrue(TEXT("Late replay agrees with live recovery"),
            Live>.05f && Live<.9f && FMath::IsNearlyEqual(Anim->GetReaction().Knee,Live,.002f));
        Anim->ClearReactions();

        // Compare upper-body silhouettes at the same phase with identical
        // impact data. Every measured pose must also match delayed replay.
        for (uint8 Lower=0; Lower<3; ++Lower)
        {
            FVector Hands[3], Heads[3];
            for (uint8 Upper=0; Upper<3; ++Upper)
            {
                W.Recent.Reset();
                Strike(3,30.f);
                W.Recent.Last().Style=Lower+3*Upper;
                Anim->PlayCombatImpact(W,30.);
                Tick(18,EForm::Pulse);
                Hands[Upper]=Bone(Body,"hand_l").GetLocation()-Bone(Body,"pelvis").GetLocation();
                Heads[Upper]=Bone(Body,"head").GetLocation()-Bone(Body,"pelvis").GetLocation();
                const float Load=Anim->GetReaction().Knee;
                Anim->PlayCombatImpact(W,30.3);
                const auto& Late=Anim->GetReaction();
                TestTrue(TEXT("Pose chosen by the initiating contact survives delay"),
                    Load>.9f && Late.Stance==Lower && Late.UpperStyle==Upper && FMath::Abs(Load-Late.Knee)<.003f);
                Strike(5,30.3f);
                W.Recent.Last().Style=(Lower+1)%3+3*((Upper+1)%3);
                Anim->PlayCombatImpact(W,30.45);
                Tick(1,EForm::Pulse);
                TestTrue(TEXT("Follow-up preserves loaded stance and driving arm"),
                    Late.Stance==Lower && Late.UpperStyle==Upper && Late.Collapse>.5f);
                Anim->PlayCombatImpact(W,32.6);
                Tick(2,EForm::Pulse);
                for (FName Id : {FName("hand_l"), FName("hand_r"), FName("head"), FName("pelvis")})
                    TestTrue(TEXT("Pose returns to synchronized control"),Bone(Body,Id).Equals(Bone(Rest,Id),.1));
            }
            for(int32 I=0;I<3;++I){
                const int32 J=(I+1)%3;
                TestTrue(TEXT("Arm and head positions visibly differ for a fixed stance"),
                    FVector::Distance(Hands[I],Hands[J])>10. && FVector::Distance(Heads[I],Heads[J])>4.);
            }
        }
        for(uint8 Region : {0,1,5}){
            FVector Positions[3];
            for(uint8 Style=0;Style<3;++Style){
                W.Recent.Reset();
                Strike(Region,40.f);
                W.Recent.Last().Style=3*Style;
                Anim->PlayCombatImpact(W,40.09);
                Tick(1,EForm::Pulse);
                Positions[Style]=Bone(Body,Region==0?"hand_l":Region==1?"hand_r":"head").GetLocation();
            }
            for(int32 I=0;I<3;++I){
                TestTrue(TEXT("Upper hits vary without requiring any leg hit"),
                    FVector::Distance(Positions[I],Positions[(I+1)%3])>(Region==5?3.:10.));
            }
            Anim->ClearReactions();
        }
        Tick(5,EForm::Pulse);
        FArenaInjury Marker;
        Marker.Record(2,10,90,50.f,false,0);
        Marker.Record(1,10,80,50.25f,false,0);
        Anim->UpdateInjury(Marker,52.55);
        Tick(14,EForm::Pulse);
        TestTrue(TEXT("Grip compensation outlives flinch"),
            !Anim->GetReaction().Active() && FVector::Distance(Bone(Body,"hand_r").GetLocation(),
                Bone(Rest,"hand_r").GetLocation())>.5);
        double High=0.,Low=100.;
        for(int32 I=0;I<68;++I){
            Tick(1,EForm::Pulse,FVector(450,0,0));
            if(I<10) continue;
            const double Dip=Bone(Rest,"pelvis").GetLocation().Z-Bone(Body,"pelvis").GetLocation().Z;
            High=FMath::Max(High,Dip);
            Low=FMath::Min(Low,Dip);
        }
        AddInfo(FString::Printf(TEXT("%s injured stride %.2f to %.2f cm"),Name,Low,High));
        TestTrue(TEXT("Stride loads and unloads the injured leg"),High>.65 && High-Low>.45 && Low>=-.05);
        Anim->UpdateInjury(Marker,59.);
        Tick(40,EForm::Pulse);
        for(FName Id : {FName("pelvis"),FName("hand_r"),FName("head")})
            TestTrue(TEXT("Fully recovered pose matches control"),Bone(Body,Id).Equals(Bone(Rest,Id),.1));

        // Compare the evaluated bones against the same clip and stride phase.
        // A strong guard on paper is not sufficient if grip or gait cancels it.
        for (bool Running : {false,true})
        {
            const FVector Velocity=Running?FVector(0,540,0):FVector::ZeroVector;
            Tick(48,EForm::Pulse,Velocity);
            for (uint8 Region : {0,3,5})
            {
                const FName Probe=Region==0?"hand_l":Region==3?"calf_r":"spine_03";
                FArenaWounds Burst;
                const int32 Damage[]={5,6,7,8,10,12};
                double First=0.,Peak=0.,Backward=0.;
                int32 Pulses=0;
                auto Shift=[&](FName Id){return Bone(Body,Id).GetLocation()-Bone(Rest,Id).GetLocation();};
                for (int32 Round=0;Round<6;++Round)
                {
                    auto& Shot=Burst.Recent.AddDefaulted_GetRef();
                    Shot.At=60.f+.1f*Round;
                    Shot.Region=Region;
                    // Use the v1.5.1+ FArenaWounds::Contact light-damage power curve instead of the obsolete v1.5.0 formula.
                    Shot.Strength=uint8(FMath::Clamp(24+(Damage[Round]*3)/2,28,72));
                    Shot.LocalDirection=FVector(0,-1,0);
                    Shot.Support=Running?1:2;
                    Shot.Style=3*(Round%3);
                    Anim->PlayCombatImpact(Burst,Shot.At);
                    const FVector Before=Shift("pelvis");
                    double Pulse=0.;
                    for(int32 Frame=0;Frame<6;++Frame){
                        Tick(1,EForm::Pulse,Velocity);
                        const FVector Hip=Shift("pelvis");
                        const double Distance=Shift(Probe).Size();
                        Peak=FMath::Max(Peak,Distance);
                        Pulse=FMath::Max(Pulse,(Hip-Before).Size());
                        if(!Round){
                            First=FMath::Max(First,Distance);
                            Backward=FMath::Max(Backward,-Hip.Y);
                        }
                        if(Hip.ContainsNaN() || Hip.Size()>90. || !FMath::IsFinite(Distance))
                            return TestTrue(TEXT("Finite, bounded burst response"),false);
                    }
                    if(Pulse>1.) ++Pulses;
                }
                AddInfo(FString::Printf(TEXT("AUTOMATIC mesh=%s running=%d region=%d first=%.2f peak=%.2f backward=%.2f pulses=%d"),
                    Name,int32(Running),Region,First,Peak,Backward,Pulses));
                TestTrue(TEXT("First five-damage contact shifts weight along the shot"),First>5. && Backward>3.);
                TestTrue(TEXT("Repeated rounds move the struck region visibly"),Peak>9. && Pulses>=5);
                if(!Running && Region==3) TestTrue(TEXT("Light automatic planted leg hits step without kneeling"),
                    Anim->GetReaction().Knee==0.f && Anim->GetReaction().Brace==0.f);
                if(Running) TestTrue(TEXT("Automatic hits preserve the running stride"),
                    Anim->GetLocomotionProxy().ActiveClip==EArenaAnimClip::JogRight && Anim->GetReaction().Knee<.01f);
                Anim->ClearReactions();
                Tick(4,EForm::Pulse,Velocity);
            }
        }
        Tick(48,EForm::Pulse);
        for(int32 Side : {-1,1})
        {
            FArenaWounds Pellets;
            for(int32 I=0;I<11;++I)
            {
                auto& Shot=Pellets.Recent.AddDefaulted_GetRef();
                Shot.At=70.f;
                Shot.Region=5;
                Shot.Support=2;
                Shot.Strength=68;
                Shot.Style=3*(I%3);
                Shot.LocalDirection=FVector(Side,0,0);
            }
            Anim->PlayCombatImpact(Pellets,70.);
            Tick(3,EForm::Pulse);
            const FVector Shift=Bone(Body,"pelvis").GetLocation()-Bone(Rest,"pelvis").GetLocation();
            TestTrue(TEXT("Simultaneous pellets follow travel and share one displacement limit"),
                Side*Shift.X>5. && Shift.Size()<22.01);
            Anim->ClearReactions();
        }
        FArenaWounds Single;
        Single.Serial=1; Single.Region=5; Single.Energy=1; Single.At=72.f;
        Single.Direction=FVector(0,-1,0);
        Anim->PlayCombatImpact(Single,72.);
        Tick(4,EForm::Pulse);
        TestTrue(TEXT("Marker without a sampled mesh retains a visible recoil"),
            Bone(Rest,"pelvis").GetLocation().Y-Bone(Body,"pelvis").GetLocation().Y>3.);
        Anim->ClearReactions();
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaPersistentTest,"ModArena.Reaction.Persistent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaPersistentTest::RunTest(const FString&)
{
    using ArenaCatalog::EForm;
    FArenaLocomotionAnimProxy Proxy;
    auto& Pose=Proxy.Injury;
    FArenaInjury Marker;
    Marker.Record(2,10,90,10.f,false,0);
    Marker.Record(1,10,80,10.2f,false,0);
    Pose.Sync(Marker,12.4);
    for(int32 I=0;I<30;++I) Pose.Advance(1.f/60.f);
    TestTrue(TEXT("Independent sides"),Pose.LegBias<-.95f && Pose.ArmBias>.95f && Pose.Leg>.1f && Pose.Arm>.1f);
    const float Breath=Pose.Breath;
    for(int32 I=0;I<150;++I) Pose.Advance(1.f/60.f);
    TestTrue(TEXT("Arm recovers first"),Pose.Arm==0.f && Pose.Leg>0.f && Breath!=Pose.Breath);
    for(int32 I=0;I<60;++I) Pose.Advance(1.f/60.f);
    TestTrue(TEXT("Breathing outlasts limp"),Pose.Leg==0.f && Pose.Distress>0.f);
    for(int32 I=0;I<122;++I) Pose.Advance(1.f/60.f);
    TestFalse(TEXT("Inactive after recovery"),Pose.Active());
    auto& Stock=Proxy.Stock;
    Stock.Kick(EForm::Pulse);
    Stock.Advance(.04f);
    TestTrue(TEXT("Shoulder takes the shot"),Stock.Compression>1.f && Stock.Rise>1.f);
    for(int32 I=0;I<30;++I) Stock.Advance(1.f/60.f);
    TestTrue(TEXT("Returns to neutral"),Stock.Compression==0.f && Stock.Rise==0.f);
    Pose.Sync(Marker,11.);
    Pose.Advance(.05f);
    Stock.Kick(EForm::Pulse);
    Proxy.ResetCombatMotion();
    TestTrue(TEXT("Respawn resets both"),!Pose.Active() && Stock.Settle==0.f);
    return !HasAnyErrors();
}
#endif
