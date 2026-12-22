#include "ArenaGroundPose.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaAnimInstance.h"
#include "ArenaOpponent.h"
#include "ArenaTeamBots.h"
#include "LabRigProfile.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaGroundPoseTest, "ModArena.Cast.RosterGround",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FArenaGroundPoseTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Terrain test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto MakeFloor = [&]()
    {
        auto* Host = World->SpawnActor<AActor>();
        auto* Box = NewObject<UBoxComponent>(Host);
        Box->InitBoxExtent(FVector(150,150,4));
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->SetCollisionObjectType(ECC_WorldStatic);
        Box->SetCollisionResponseToAllChannels(ECR_Block);
        Host->SetRootComponent(Box);
        Box->RegisterComponent();
        return Box;
    };
    auto* Base = MakeFloor();
    auto* Step = MakeFloor();
    auto MakeMesh = [&](double X)
    {
        auto* Host = World->SpawnActor<AActor>();
        auto* Mesh = NewObject<USkeletalMeshComponent>(Host);
        Host->SetRootComponent(Mesh);
        Mesh->RegisterComponent();
        Mesh->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, RelayRig::Primary));
        Mesh->SetWorldLocation(FVector(X,0,0));
        return Mesh;
    };
    // Sync two copies of each runner. Only one has terrain under it.
    auto* Control = MakeMesh(900.);
    auto* Runner = MakeMesh(0.);
    const auto Collision = Runner->GetCollisionEnabled();
    auto Bone = [](USkeletalMeshComponent* Mesh, FName Name)
    {
        return Mesh->GetBoneTransform(Mesh->GetBoneIndex(Name), FTransform::Identity);
    };
    auto Advance = [&](int32 Frames, double SideSpeed = 0., bool Airborne = false)
    {
        for (int32 I = 0; I < Frames; ++I)
            for (auto* Mesh : {Control, Runner})
            {
                ArenaBotMotion::Update(Mesh, FVector(0,SideSpeed,0), FVector::ForwardVector,
                    0.f, Airborne, ArenaCatalog::EForm::Pulse);
                Mesh->TickAnimation(1.f/60.f, false);
                Mesh->RefreshBoneTransforms();
            }
    };
    auto Grip = [&](USkeletalMeshComponent* Mesh)
    {
        return Bone(Mesh, TEXT("hand_l")).GetRelativeTransform(Bone(Mesh, TEXT("hand_r")));
    };
    for (const TCHAR* Name : {TEXT("SK_Q3_Ranger"), TEXT("SK_Q3_Visor"), TEXT("SK_CS_CT"), TEXT("SK_CS_T"),
                               TEXT("SK_UT_Xan"), TEXT("SK_UT_Commando"), TEXT("SK_Q3F_Trooper"), TEXT("SK_Variant_Cryo")})
    {
        Base->SetWorldLocationAndRotation(FVector(0,0,-6), FQuat::Identity);
        Step->SetWorldLocation(FVector(0,0,-200));
        const FString Path = FString(TEXT("/Game/Rigs/Roster/")) + Name;
        for (auto* Mesh : {Control, Runner})
        {
            ArenaOpponent::Dress(Mesh, 0, 0, false, *Path);
            if (!TestEqual(TEXT("Requested roster skin"), GetNameSafe(Mesh->GetSkeletalMeshAsset()), FString(Name))) return false;
        }
        Advance(36);
        const auto* Anim = Cast<UArenaLocomotionAnimInstance>(Runner->GetAnimInstance());
        if (!TestNotNull(TEXT("Animation instance"), Anim)) return false;
        TestFalse(TEXT("No correction on flat floor"), Anim->GetLocomotionProxy().Ground.bActive);
        const auto& Original = Control->GetComponentSpaceTransforms();
        const auto& Sample = Runner->GetComponentSpaceTransforms();
        for (int32 I=0; I<Original.Num(); ++I)
            if (!Original[I].Equals(Sample[I], .001)) return TestTrue(TEXT("Flat pose matches control"), false);

        double Error = 0., TiltError = 0.;
        for (double Slope : {16., -16.})
        {
            const FQuat Tilt(FVector::UnitY(), FMath::DegreesToRadians(Slope));
            const FVector N = Tilt.GetAxisZ();
            Base->SetWorldLocationAndRotation(-4.*N, Tilt);
            Advance(18);
            for (FName Foot : {FName(TEXT("foot_l")), FName(TEXT("foot_r"))})
            {
                const auto A = Bone(Control, Foot), B = Bone(Runner, Foot);
                Error = FMath::Max(Error, FMath::Abs((B.GetLocation() | N) - A.GetLocation().Z));
                TiltError = FMath::Max(TiltError, FMath::RadiansToDegrees((Tilt*A.GetRotation()).AngularDistance(B.GetRotation())));
            }
            TestTrue(TEXT("Slope preserves both hand contacts"), Grip(Control).Equals(Grip(Runner), .01));
        }

        // A split tread through the stance leaves one foot 12 cm lower.
        Base->SetWorldLocationAndRotation(FVector(0,0,-16), FQuat::Identity);
        Step->SetWorldLocation(FVector(150,0,-4));
        Advance(24);
        int32 LowFeet = 0;
        for (FName Foot : {FName(TEXT("foot_l")), FName(TEXT("foot_r"))})
        {
            const auto A = Bone(Control, Foot), B = Bone(Runner, Foot);
            const bool Low = A.GetLocation().X < 0.;
            LowFeet += int32(Low);
            Error = FMath::Max(Error, FMath::Abs(B.GetLocation().Z - A.GetLocation().Z + (Low ? 12. : 0.)));
        }
        TestEqual(TEXT("Split tread under one foot"), LowFeet, 1);
        TestTrue(TEXT("Step preserves both hand contacts"), Grip(Control).Equals(Grip(Runner), .01));
        TestTrue(TEXT("Visual adjustment leaves component still"), Runner->GetComponentLocation().IsNearlyZero());
        TestTrue(TEXT("Mesh collision unchanged"), Runner->GetCollisionEnabled()==Collision);
        // Check actual toe contacts during a reversal. The control supplies
        // the authored foot roll, independent of the corrected pose.
        const FQuat Ramp(FVector::UnitY(), FMath::DegreesToRadians(10.));
        const FVector Normal = Ramp.GetAxisZ();
        Base->SetWorldLocationAndRotation(-4.*Normal, Ramp);
        Step->SetWorldLocation(FVector(0,0,-200));
        double StrideError = 0.;
        int32 Contacts = 0;
        for (double Speed : {520., -520.})
        {
            for (int32 Frame=0; Frame<54; ++Frame)
            {
                Advance(1, Speed);
                if (Frame<16) continue;
                for (FName Toe : {FName(TEXT("ball_l")), FName(TEXT("ball_r"))})
                {
                    const FVector A = Bone(Control, Toe).GetLocation();
                    if (A.Z>3.5) continue;
                    ++Contacts;
                    const FVector B = Bone(Runner, Toe).GetLocation();
                    StrideError = FMath::Max(StrideError, FMath::Abs((B | Normal) - A.Z));
                }
            }
        }
        TestTrue(FString::Printf(TEXT("%s jogging contacts on slope"),Name), Contacts>=8 && StrideError<1.);
        Advance(1, 400., true);
        TestFalse(TEXT("Jump clears ground support"), Anim->GetLocomotionProxy().Ground.bActive);
        AddInfo(FString::Printf(TEXT("GROUND %s slope=+/-16 step=12cm maxHeightError=%.3fcm maxTiltError=%.3fdeg contacts=%d toeError=%.3fcm"),
            Name,Error,TiltError,Contacts,StrideError));
        TestTrue(FString::Printf(TEXT("%s planted height error < 1 cm"),Name), Error < 1.);
        TestTrue(FString::Printf(TEXT("%s boot angle error < 1 degree"),Name), TiltError < 1.);
    }
    return !HasAnyErrors();
}
#endif
