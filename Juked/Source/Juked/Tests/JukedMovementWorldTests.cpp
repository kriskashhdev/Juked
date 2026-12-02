// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/WorldSettings.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "JukedMovementComponent.h"
#include "JukedMovementConfig.h"
#include "JukedMovementTestCharacter.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace JukedMovementWorldTests
{
	using S = EJukedMoveState;

	static constexpr float Dt = 1.0f / 60.0f;
	static constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	/** A game world with a 100 m floor (top at z = 0) and one test character at the origin facing +X */
	struct FTestWorld
	{
		UWorld* World = nullptr;
		AJukedMovementTestCharacter* Character = nullptr;
		UJukedMovementComponent* Move = nullptr;

		FVector Input = FVector::ZeroVector;
		TArray<S> StatesSeen;

		FTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, MakeUniqueObjectName(GetTransientPackage(), UWorld::StaticClass(), TEXT("JukedMoveTest")));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);

			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();

			// there is no game mode to start play, so dispatch BeginPlay directly (registers tick functions)
			if (!World->GetBegunPlay())
			{
				World->GetWorldSettings()->NotifyBeginPlay();
			}

			AddBox(FVector(0.0f, 0.0f, -50.0f), FVector(10000.0f, 10000.0f, 100.0f));

			Character = World->SpawnActor<AJukedMovementTestCharacter>(FVector(0.0f, 0.0f, 100.0f), FRotator::ZeroRotator);
			Move = Character ? Cast<UJukedMovementComponent>(Character->GetCharacterMovement()) : nullptr;

			// let the character settle on the floor
			Tick(0.25f);
		}

		~FTestWorld()
		{
			if (World)
			{
				GEngine->DestroyWorldContext(World);
				World->DestroyWorld(false);
			}
		}

		bool IsValid() const { return World && Character && Move; }

		AStaticMeshActor* AddBox(const FVector& Center, const FVector& Size)
		{
			UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			AStaticMeshActor* Box = World->SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator);
			Box->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			Box->GetStaticMeshComponent()->SetStaticMesh(Cube);
			Box->SetActorScale3D(Size / 100.0f);
			return Box;
		}

		/** Advances the world, applying Input every frame */
		void Tick(float Seconds, TFunctionRef<void()> PerFrame = [] {})
		{
			const int32 Frames = FMath::CeilToInt(Seconds / Dt);
			for (int32 i = 0; i < Frames; ++i)
			{
				PerFrame();
				if (!Input.IsNearlyZero())
				{
					Character->AddMovementInput(Input, 1.0f);
				}
				World->Tick(LEVELTICK_All, Dt);
				StatesSeen.AddUnique(Move->GetMoveState());
			}
		}

		/** Ticks until Condition is true. Returns elapsed seconds, or a negative value on timeout */
		float TickUntil(float MaxSeconds, TFunctionRef<bool()> Condition)
		{
			float Elapsed = 0.0f;
			while (Elapsed < MaxSeconds)
			{
				Tick(Dt);
				Elapsed += Dt;
				if (Condition())
				{
					return Elapsed;
				}
			}
			return -1.0f;
		}

		float Speed2D() const { return Move->Velocity.Size2D(); }
		float FeetZ() const
		{
			return Character->GetActorLocation().Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		}
		float HalfHeight() const { return Character->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(); }
		const UJukedMovementConfig& Cfg() const { return Move->GetConfig(); }

		/** Holds sprint and forward input until the character is sprinting */
		bool StartSprinting()
		{
			Input = FVector::ForwardVector;
			Move->SetSprintHeld(false);
			Tick(Dt);
			Move->SetSprintHeld(true);
			return TickUntil(1.0f, [this] { return Move->GetMoveState() == S::Sprint && Speed2D() > Cfg().BaseSpeed * Cfg().SprintMultiplier * 0.95f; }) >= 0.0f;
		}
	};
}

using namespace JukedMovementWorldTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJukedMoveGroundResponseTest, "Juked.Movement.Ground.Responsiveness", TestFlags)

bool FJukedMoveGroundResponseTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	if (!TestTrue(TEXT("World set up"), W.IsValid()))
	{
		return false;
	}

	TestTrue(TEXT("Settled on the ground"), W.Move->IsMovingOnGround());
	TestEqual(TEXT("Idle at start"), W.Move->GetMoveState(), S::Idle);

	const float Walk = W.Cfg().BaseSpeed;

	// R1.1 reach 90% of walk speed within 0.15 s
	W.Input = FVector::ForwardVector;
	const float AccelTime = W.TickUntil(1.0f, [&] { return W.Speed2D() >= Walk * 0.9f; });
	AddInfo(FString::Printf(TEXT("Time to 90%% walk speed: %.3f s"), AccelTime));
	TestTrue(TEXT("Reaches 90% walk speed within 0.15 s"), AccelTime >= 0.0f && AccelTime <= 0.15f + Dt);
	TestEqual(TEXT("Walk state"), W.Move->GetMoveState(), S::Walk);

	W.Tick(0.5f);
	TestNearlyEqual(TEXT("Walk speed equals BaseSpeed"), W.Speed2D(), Walk, Walk * 0.02f);

	// R1.2 stop within 0.15 s
	W.Input = FVector::ZeroVector;
	const float StopTime = W.TickUntil(1.0f, [&] { return W.Speed2D() < 1.0f; });
	AddInfo(FString::Printf(TEXT("Time to stop: %.3f s"), StopTime));
	TestTrue(TEXT("Stops within 0.15 s"), StopTime >= 0.0f && StopTime <= 0.15f + Dt);
	TestEqual(TEXT("Idle after stopping"), W.Move->GetMoveState(), S::Idle);

	// R1.3 reverse direction quickly
	W.Input = FVector::ForwardVector;
	W.Tick(0.5f);
	W.Input = -FVector::ForwardVector;
	const float ReverseTime = W.TickUntil(1.0f, [&] { return W.Move->Velocity.X <= -Walk * 0.9f; });
	AddInfo(FString::Printf(TEXT("Time to reverse: %.3f s"), ReverseTime));
	TestTrue(TEXT("Reverses to 90% speed within 0.3 s"), ReverseTime >= 0.0f && ReverseTime <= 0.3f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJukedMoveSprintTest, "Juked.Movement.Sprint.SpeedAndConditions", TestFlags)

bool FJukedMoveSprintTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	if (!TestTrue(TEXT("World set up"), W.IsValid()))
	{
		return false;
	}

	const float Base = W.Cfg().BaseSpeed;

	// strafing does not sprint
	W.Input = FVector::RightVector;
	W.Move->SetSprintHeld(true);
	W.Tick(0.5f);
	TestEqual(TEXT("Sideways input does not sprint"), W.Move->GetMoveState(), S::Walk);
	W.Move->SetSprintHeld(false);
	W.Input = FVector::ZeroVector;
	W.Tick(0.3f);

	// forward sprint
	TestTrue(TEXT("Sprint reached"), W.StartSprinting());
	W.Tick(0.5f);
	TestNearlyEqual(TEXT("Sprint speed"), W.Speed2D(), Base * W.Cfg().SprintMultiplier, Base * 0.03f);

	// ADS ends sprint and slows down
	W.Move->SetADS(true);
	W.Tick(0.5f);
	TestEqual(TEXT("ADS ends sprint"), W.Move->GetMoveState(), S::Walk);
	TestNearlyEqual(TEXT("ADS speed"), W.Speed2D(), Base * W.Cfg().ADSMultiplier, Base * 0.03f);

	// sprint blocked while aiming
	W.Move->SetSprintHeld(false);
	W.Tick(Dt);
	W.Move->SetSprintHeld(true);
	W.Tick(0.3f);
	TestEqual(TEXT("Sprint blocked while aiming"), W.Move->GetMoveState(), S::Walk);
	W.Move->SetADS(false);

	// letting go of forward ends sprint
	W.Move->SetSprintHeld(false);
	W.Tick(Dt);
	TestTrue(TEXT("Sprint reached again"), W.StartSprinting());
	W.Input = FVector::ZeroVector;
	W.Tick(0.3f);
	TestEqual(TEXT("No input ends sprint"), W.Move->GetMoveState(), S::Idle);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJukedMoveTacSprintTest, "Juked.Movement.Sprint.Tactical", TestFlags)

bool FJukedMoveTacSprintTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	if (!TestTrue(TEXT("World set up"), W.IsValid()) || !TestTrue(TEXT("Sprint reached"), W.StartSprinting()))
	{
		return false;
	}

	const UJukedMovementConfig& Cfg = W.Cfg();

	// press sprint again
	W.Move->SetSprintHeld(false);
	W.Tick(Dt);
	W.Move->SetSprintHeld(true);
	W.Tick(Dt * 2);
	TestEqual(TEXT("Second press starts tactical sprint"), W.Move->GetMoveState(), S::TacSprint);

	W.Tick(0.5f);
	TestNearlyEqual(TEXT("Tactical sprint speed"), W.Speed2D(), Cfg.BaseSpeed * Cfg.TacSprintMultiplier, Cfg.BaseSpeed * 0.03f);

	const float Duration = W.TickUntil(Cfg.TacSprintDuration + 1.0f, [&] { return W.Move->GetMoveState() == S::Sprint; });
	TestTrue(TEXT("Returns to sprint after the duration"), Duration >= 0.0f);
	TestNearlyEqual(TEXT("Total tactical sprint time"), Duration + 0.5f + Dt * 2, Cfg.TacSprintDuration, 0.1f);

	// cooldown blocks a new tactical sprint
	W.Move->SetSprintHeld(false);
	W.Tick(Dt);
	W.Move->SetSprintHeld(true);
	W.Tick(Dt * 2);
	TestEqual(TEXT("Cooldown blocks tactical sprint"), W.Move->GetMoveState(), S::Sprint);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJukedMoveSlideTest, "Juked.Movement.Slide", TestFlags)

bool FJukedMoveSlideTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	if (!TestTrue(TEXT("World set up"), W.IsValid()))
	{
		return false;
	}

	const UJukedMovementConfig& Cfg = W.Cfg();

	// from walk, crouch only crouches
	W.Input = FVector::ForwardVector;
	W.Tick(0.3f);
	W.Move->ToggleCrouch();
	W.Tick(0.3f);
	TestEqual(TEXT("Crouch from walk"), W.Move->GetMoveState(), S::Crouch);
	TestFalse(TEXT("No slide from walk"), W.StatesSeen.Contains(S::Slide));
	TestNearlyEqual(TEXT("Crouch capsule"), W.HalfHeight(), Cfg.CrouchHalfHeight, 0.1f);
	TestNearlyEqual(TEXT("Crouch speed"), W.Speed2D(), Cfg.BaseSpeed * Cfg.CrouchMultiplier, Cfg.BaseSpeed * 0.03f);
	TestNearlyEqual(TEXT("Feet stay on the floor"), W.FeetZ(), 0.0f, 3.0f);

	// sprint cancels crouch
	TestTrue(TEXT("Sprint from crouch"), W.StartSprinting());
	TestNearlyEqual(TEXT("Standing capsule"), W.HalfHeight(), W.Move->GetStandingHalfHeight(), 0.1f);

	// crouch while sprinting slides
	const float SprintSpeed = W.Speed2D();
	W.Move->ToggleCrouch();
	W.Tick(Dt * 2);
	TestEqual(TEXT("Slide from sprint"), W.Move->GetMoveState(), S::Slide);
	TestTrue(TEXT("Slide boost"), W.Speed2D() > SprintSpeed);
	TestTrue(TEXT("Slide speed capped"), W.Speed2D() <= Cfg.SlideMaxSpeed + 1.0f);
	TestNearlyEqual(TEXT("Slide capsule"), W.HalfHeight(), Cfg.CrouchHalfHeight, 0.1f);

	const float SlideTime = W.TickUntil(Cfg.SlideMaxDuration + 1.0f, [&] { return W.Move->GetMoveState() != S::Slide; });
	TestTrue(TEXT("Slide ends"), SlideTime >= 0.0f && SlideTime <= Cfg.SlideMaxDuration + 0.05f);
	TestEqual(TEXT("Slide ends in crouch"), W.Move->GetMoveState(), S::Crouch);

	// slide cannot start in the air
	W.Move->ToggleCrouch();
	TestTrue(TEXT("Sprint again"), W.StartSprinting());
	W.Character->Jump();
	W.Tick(0.1f);
	W.Character->StopJumping();
	TestEqual(TEXT("Airborne after jump"), W.Move->GetMoveState(), S::Airborne);
	W.Move->ToggleCrouch();
	W.Tick(Dt * 3);
	TestNotEqual(TEXT("No slide in the air"), W.Move->GetMoveState(), S::Slide);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJukedMoveDiveTest, "Juked.Movement.Dive", TestFlags)

bool FJukedMoveDiveTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	if (!TestTrue(TEXT("World set up"), W.IsValid()))
	{
		return false;
	}

	const UJukedMovementConfig& Cfg = W.Cfg();

	// from walk, prone only goes prone
	W.Input = FVector::ForwardVector;
	W.Tick(0.3f);
	W.Move->ToggleProne();
	W.Tick(0.3f);
	TestEqual(TEXT("Prone from walk"), W.Move->GetMoveState(), S::Prone);
	TestFalse(TEXT("No dive from walk"), W.StatesSeen.Contains(S::Dive));
	TestNearlyEqual(TEXT("Prone speed"), W.Speed2D(), Cfg.BaseSpeed * Cfg.ProneMultiplier, Cfg.BaseSpeed * 0.03f);

	// stand up, sprint, dive
	TestTrue(TEXT("Sprint from prone"), W.StartSprinting());
	W.Move->ToggleProne();
	W.Tick(Dt * 2);
	TestEqual(TEXT("Dive from sprint"), W.Move->GetMoveState(), S::Dive);
	TestTrue(TEXT("Dive is airborne"), W.Move->IsFalling());

	const float LandTime = W.TickUntil(2.0f, [&] { return W.Move->GetMoveState() == S::Prone; });
	TestTrue(TEXT("Dive lands in prone"), LandTime >= 0.0f);
	TestTrue(TEXT("On the ground"), W.Move->IsMovingOnGround());

	// stand up
	W.Input = FVector::ZeroVector;
	W.Move->ToggleProne();
	W.Tick(0.5f);
	TestEqual(TEXT("Stands up from prone"), W.Move->GetMoveState(), S::Idle);
	TestNearlyEqual(TEXT("Standing capsule"), W.HalfHeight(), W.Move->GetStandingHalfHeight(), 0.1f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJukedMoveJumpTest, "Juked.Movement.Jump.VariableHeight", TestFlags)

bool FJukedMoveJumpTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	if (!TestTrue(TEXT("World set up"), W.IsValid()))
	{
		return false;
	}

	const UJukedMovementConfig& Cfg = W.Cfg();

	auto MeasureJump = [&W](float HoldSeconds)
	{
		const float StartZ = W.FeetZ();
		float PeakZ = StartZ;
		float Held = 0.0f;

		W.Character->Jump();
		W.TickUntil(3.0f, [&]
		{
			Held += Dt;
			if (Held >= HoldSeconds)
			{
				W.Character->StopJumping();
			}
			PeakZ = FMath::Max(PeakZ, W.FeetZ());
			return Held > Dt * 3 && W.Move->IsMovingOnGround();
		});
		W.Character->StopJumping();
		W.Tick(0.2f);
		return PeakZ - StartZ;
	};

	const float TapHeight = MeasureJump(Dt);
	const float HoldHeight = MeasureJump(1.0f);
	AddInfo(FString::Printf(TEXT("Tap jump %.1f cm, held jump %.1f cm"), TapHeight, HoldHeight));

	TestNearlyEqual(TEXT("Tap jump height"), TapHeight, Cfg.MinJumpHeight, 15.0f);
	TestNearlyEqual(TEXT("Held jump height"), HoldHeight, Cfg.MaxJumpHeight, 20.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJukedMoveMantleTest, "Juked.Movement.Mantle", TestFlags)

bool FJukedMoveMantleTest::RunTest(const FString& Parameters)
{
	const float LedgeHeights[] = { 100.0f, 30.0f, 1000.0f };

	for (const float Height : LedgeHeights)
	{
		FTestWorld W;
		if (!TestTrue(TEXT("World set up"), W.IsValid()))
		{
			return false;
		}

		const UJukedMovementConfig& Cfg = W.Cfg();
		const bool bShouldMantle = Height >= Cfg.MantleMinHeight && Height <= Cfg.MantleMaxHeight;

		// wall face at x = 150
		W.AddBox(FVector(1150.0f, 0.0f, Height * 0.5f), FVector(2000.0f, 400.0f, Height));
		W.Tick(Dt);

		W.Input = FVector::ForwardVector;
		W.Tick(0.1f);
		W.Character->Jump();
		W.Tick(1.5f);
		W.Character->StopJumping();
		W.Tick(0.5f);

		const FString Label = FString::Printf(TEXT("Ledge %.0f cm"), Height);
		TestEqual(Label + TEXT(": mantled"), W.StatesSeen.Contains(S::Mantle), bShouldMantle);

		if (bShouldMantle)
		{
			TestNearlyEqual(Label + TEXT(": standing on top"), W.FeetZ(), Height, 5.0f);
			TestTrue(Label + TEXT(": on the ground"), W.Move->IsMovingOnGround());
			TestNotEqual(Label + TEXT(": mantle finished"), W.Move->GetMoveState(), S::Mantle);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJukedMoveDeterminismTest, "Juked.Movement.Determinism", TestFlags)

bool FJukedMoveDeterminismTest::RunTest(const FString& Parameters)
{
	auto RunSequence = []()
	{
		FTestWorld W;
		W.Input = FVector(1.0f, 0.3f, 0.0f).GetSafeNormal();
		W.Move->SetSprintHeld(true);
		W.Tick(0.8f);
		W.Move->ToggleCrouch();
		W.Tick(1.0f);
		W.Move->ToggleCrouch();
		W.Character->Jump();
		W.Tick(0.3f);
		W.Character->StopJumping();
		W.Tick(1.0f);
		return TPair<FVector, FVector>(W.Character->GetActorLocation(), W.Move->Velocity);
	};

	const TPair<FVector, FVector> A = RunSequence();
	const TPair<FVector, FVector> B = RunSequence();

	TestTrue(TEXT("Same final location"), A.Key.Equals(B.Key, 0.01f));
	TestTrue(TEXT("Same final velocity"), A.Value.Equals(B.Value, 0.01f));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
