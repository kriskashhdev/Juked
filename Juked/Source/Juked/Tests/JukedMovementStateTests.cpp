// Copyright Epic Games, Inc. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "JukedMovementComponent.h"
#include "JukedMovementConfig.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace JukedMovementTests
{
	using S = EJukedMoveState;

	static const TArray<S>& AllStates()
	{
		static const TArray<S> States = {
			S::Idle, S::Walk, S::Sprint, S::TacSprint, S::Crouch,
			S::Slide, S::Prone, S::Dive, S::Airborne, S::Mantle
		};
		return States;
	}

	/** Mirror of the transition table in .kiro/specs/cod_movement/design.md */
	static const TMap<S, TArray<S>>& ExpectedTransitions()
	{
		static const TMap<S, TArray<S>> Table = {
			{ S::Idle,      { S::Walk, S::Crouch, S::Prone, S::Airborne } },
			{ S::Walk,      { S::Idle, S::Sprint, S::Crouch, S::Prone, S::Airborne } },
			{ S::Sprint,    { S::Walk, S::Idle, S::TacSprint, S::Slide, S::Dive, S::Airborne, S::Mantle } },
			{ S::TacSprint, { S::Sprint, S::Walk, S::Idle, S::Slide, S::Dive, S::Airborne } },
			{ S::Slide,     { S::Crouch, S::Sprint, S::Walk, S::Airborne } },
			{ S::Dive,      { S::Prone } },
			{ S::Airborne,  { S::Walk, S::Idle, S::Sprint, S::Crouch, S::Prone, S::Mantle } },
			{ S::Mantle,    { S::Walk, S::Sprint } },
			{ S::Crouch,    { S::Walk, S::Idle, S::Prone, S::Airborne } },
			{ S::Prone,     { S::Crouch, S::Walk, S::Idle, S::Airborne } },
		};
		return Table;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJukedMoveTransitionTableTest, "Juked.Movement.StateMachine.TransitionTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FJukedMoveTransitionTableTest::RunTest(const FString& Parameters)
{
	using namespace JukedMovementTests;

	for (const S From : AllStates())
	{
		const TArray<S>& Allowed = ExpectedTransitions().FindChecked(From);

		for (const S To : AllStates())
		{
			const bool bExpected = Allowed.Contains(To);
			const bool bActual = UJukedMovementComponent::IsTransitionAllowed(From, To);

			TestEqual(
				FString::Printf(TEXT("%s -> %s"), *UEnum::GetValueAsString(From), *UEnum::GetValueAsString(To)),
				bActual, bExpected);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJukedMoveSlideDiveOnlyFromSprintTest, "Juked.Movement.StateMachine.SlideDiveOnlyFromSprint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FJukedMoveSlideDiveOnlyFromSprintTest::RunTest(const FString& Parameters)
{
	using namespace JukedMovementTests;

	for (const S From : AllStates())
	{
		const bool bFromSprint = (From == S::Sprint || From == S::TacSprint);

		TestEqual(FString::Printf(TEXT("Slide from %s"), *UEnum::GetValueAsString(From)),
			UJukedMovementComponent::IsTransitionAllowed(From, S::Slide), bFromSprint);
		TestEqual(FString::Printf(TEXT("Dive from %s"), *UEnum::GetValueAsString(From)),
			UJukedMovementComponent::IsTransitionAllowed(From, S::Dive), bFromSprint);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJukedMoveRequestTransitionTest, "Juked.Movement.StateMachine.RequestTransition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FJukedMoveRequestTransitionTest::RunTest(const FString& Parameters)
{
	UJukedMovementComponent* Comp = NewObject<UJukedMovementComponent>(GetTransientPackage());

	TestEqual(TEXT("Starts in Idle"), Comp->GetMoveState(), EJukedMoveState::Idle);

	TestFalse(TEXT("Idle -> Slide is rejected"), Comp->RequestTransition(EJukedMoveState::Slide));
	TestEqual(TEXT("State unchanged after rejection"), Comp->GetMoveState(), EJukedMoveState::Idle);

	TestTrue(TEXT("Idle -> Walk"), Comp->RequestTransition(EJukedMoveState::Walk));
	TestTrue(TEXT("Walk -> Sprint"), Comp->RequestTransition(EJukedMoveState::Sprint));
	TestTrue(TEXT("Sprint -> Slide"), Comp->RequestTransition(EJukedMoveState::Slide));
	TestEqual(TEXT("Now in Slide"), Comp->GetMoveState(), EJukedMoveState::Slide);
	TestTrue(TEXT("Same state request succeeds"), Comp->RequestTransition(EJukedMoveState::Slide));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJukedMoveConfigAppliedTest, "Juked.Movement.Config.AppliedToComponent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FJukedMoveConfigAppliedTest::RunTest(const FString& Parameters)
{
	UJukedMovementComponent* Comp = NewObject<UJukedMovementComponent>(GetTransientPackage());
	Comp->ApplyConfig();

	const UJukedMovementConfig& Cfg = Comp->GetConfig();

	TestEqual(TEXT("MaxAcceleration"), Comp->MaxAcceleration, Cfg.MaxAcceleration);
	TestEqual(TEXT("BrakingDecelerationWalking"), Comp->BrakingDecelerationWalking, Cfg.BrakingDeceleration);
	TestEqual(TEXT("GroundFriction"), Comp->GroundFriction, Cfg.GroundFriction);
	TestEqual(TEXT("BrakingFriction"), Comp->BrakingFriction, Cfg.BrakingFriction);
	TestEqual(TEXT("AirControl"), Comp->AirControl, Cfg.AirControl);

	// Speed per state is BaseSpeed * multiplier (R3)
	TestEqual(TEXT("Walk"), Comp->GetStateSpeedMultiplier(EJukedMoveState::Walk), 1.0f);
	TestEqual(TEXT("Sprint"), Comp->GetStateSpeedMultiplier(EJukedMoveState::Sprint), Cfg.SprintMultiplier);
	TestEqual(TEXT("Crouch"), Comp->GetStateSpeedMultiplier(EJukedMoveState::Crouch), Cfg.CrouchMultiplier);
	TestEqual(TEXT("Prone"), Comp->GetStateSpeedMultiplier(EJukedMoveState::Prone), Cfg.ProneMultiplier);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
