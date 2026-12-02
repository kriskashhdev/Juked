// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "JukedMovementTypes.h"
#include "JukedMovementComponent.generated.h"

class UJukedMovementConfig;

/**
 *  Movement component that owns the movement state machine and applies the tunable movement config.
 *  Player intent (sprint, crouch, prone, ADS) is set through the input functions and replicated with
 *  saved-move compressed flags. All state changes go through RequestTransition.
 */
UCLASS()
class UJukedMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

	friend class FJukedSavedMove;

protected:

	/** Movement tunables. If unset, the defaults of UJukedMovementConfig are used */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Movement")
	TObjectPtr<UJukedMovementConfig> Config;

	/** Current movement state. Only changed through RequestTransition. Replicated to simulated proxies for capsule size */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing=OnRep_CurrentState, Category="Movement")
	EJukedMoveState CurrentState = EJukedMoveState::Idle;

	// ---- Intent (replicated through compressed flags) ----

	/** Sprint input is held */
	bool bSprintHeld = false;

	/** Player wants to be crouched (toggle). Triggers a slide when set during sprint */
	bool bWantsCrouchStance = false;

	/** Player wants to be prone (toggle). Triggers a dive when set during sprint */
	bool bWantsProneStance = false;

	/** Aim down sights is held */
	bool bWantsADS = false;

	// ---- Simulation state (saved in moves for replay) ----

	bool bPrevSprintHeld = false;
	bool bSprintLatched = false;
	float TacSprintTimeLeft = 0.0f;
	float TacSprintCooldownLeft = 0.0f;
	float SlideTime = 0.0f;
	float MantleTime = 0.0f;
	FVector MantleStart = FVector::ZeroVector;
	FVector MantleEnd = FVector::ZeroVector;

	/** Capsule half height when standing, read from the character's class defaults */
	float StandingHalfHeight = 96.0f;

public:

	UJukedMovementComponent();

	// ---- UCharacterMovementComponent ----
	virtual void InitializeComponent() override;
	virtual float GetMaxSpeed() const override;
	virtual bool CanAttemptJump() const override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ---- Config ----

	/** Returns the config in use (the assigned asset or the class defaults) */
	const UJukedMovementConfig& GetConfig() const;

	/** Pushes the config's acceleration, friction, air control and jump values into the base movement component */
	void ApplyConfig();

	// ---- Input (call from the character) ----

	UFUNCTION(BlueprintCallable, Category="Movement|Input")
	void SetSprintHeld(bool bHeld) { bSprintHeld = bHeld; }

	/** Toggles crouch. From prone, goes to crouch */
	UFUNCTION(BlueprintCallable, Category="Movement|Input")
	void ToggleCrouch();

	/** Toggles prone. From crouch, goes to prone */
	UFUNCTION(BlueprintCallable, Category="Movement|Input")
	void ToggleProne();

	UFUNCTION(BlueprintCallable, Category="Movement|Input")
	void SetADS(bool bAiming) { bWantsADS = bAiming; }

	// ---- State machine ----

	UFUNCTION(BlueprintPure, Category="Movement")
	EJukedMoveState GetMoveState() const { return CurrentState; }

	UFUNCTION(BlueprintPure, Category="Movement")
	bool IsAiming() const { return bWantsADS; }

	/** Tries to change state. Returns true if the new state is now active (or already was). Returns false if the transition is not allowed or the capsule can't fit */
	UFUNCTION(BlueprintCallable, Category="Movement")
	bool RequestTransition(EJukedMoveState NewState);

	/** The transition table. Same-state is not a transition and returns false */
	static bool IsTransitionAllowed(EJukedMoveState From, EJukedMoveState To);

	/** Speed multiplier for a state, taken from the config. Applies to ground movement */
	float GetStateSpeedMultiplier(EJukedMoveState State) const;

	/** Capsule half height (unscaled) required by a state. Returns a negative value for states that keep the current height */
	float GetStateHalfHeight(EJukedMoveState State) const;

	float GetStandingHalfHeight() const { return StandingHalfHeight; }

protected:

	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;

	/** Called after CurrentState changed. Runs enter/exit actions */
	virtual void OnStateChanged(EJukedMoveState OldState, EJukedMoveState NewState);

	UFUNCTION()
	void OnRep_CurrentState();

private:

	void TickStateMachine(float DeltaSeconds);
	void TickGrounded();
	void TickAirborne();
	void TickSlide(float DeltaSeconds);
	void HandleSprintPressed();

	/** Picks the ground state from intent and input */
	EJukedMoveState ChooseGroundState();

	/** Transitions to Target, going through Walk if there is no direct transition */
	void GoToState(EJukedMoveState Target);

	void PhysSlide(float DeltaTime, int32 Iterations);
	void PhysMantle(float DeltaTime, int32 Iterations);

	/** Runs the mantle traces and starts a mantle if a valid ledge is found */
	bool TryStartMantle();

	/** Resizes the capsule. Growing fails if there is no room. Keeps feet in place on the ground */
	bool SetCapsuleHalfHeight(float NewUnscaledHalfHeight);

	bool HasMoveInput() const;
	bool IsForwardInput() const;
	bool IsSprinting() const { return CurrentState == EJukedMoveState::Sprint || CurrentState == EJukedMoveState::TacSprint; }
	bool IsInCustomMode(EJukedCustomMove Mode) const { return MovementMode == MOVE_Custom && CustomMovementMode == static_cast<uint8>(Mode); }
};

/** Saved move that carries intent flags and the simulation state needed for replays */
class FJukedSavedMove : public FSavedMove_Character
{
	using Super = FSavedMove_Character;

public:

	uint8 bSavedSprintHeld : 1;
	uint8 bSavedWantsCrouchStance : 1;
	uint8 bSavedWantsProneStance : 1;
	uint8 bSavedWantsADS : 1;
	uint8 bSavedPrevSprintHeld : 1;
	uint8 bSavedSprintLatched : 1;

	EJukedMoveState SavedState = EJukedMoveState::Idle;
	float SavedTacSprintTimeLeft = 0.0f;
	float SavedTacSprintCooldownLeft = 0.0f;
	float SavedSlideTime = 0.0f;
	float SavedMantleTime = 0.0f;
	FVector SavedMantleStart = FVector::ZeroVector;
	FVector SavedMantleEnd = FVector::ZeroVector;

	FJukedSavedMove();

	virtual void Clear() override;
	virtual uint8 GetCompressedFlags() const override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;
};

class FJukedNetworkPredictionData_Client : public FNetworkPredictionData_Client_Character
{
	using Super = FNetworkPredictionData_Client_Character;

public:

	explicit FJukedNetworkPredictionData_Client(const UCharacterMovementComponent& ClientMovement) : Super(ClientMovement) {}

	virtual FSavedMovePtr AllocateNewMove() override;
};
