// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "JukedMovementConfig.generated.h"

/**
 *  All tunable movement values. Units are centimeters and seconds.
 *  The class defaults are used when a movement component has no asset assigned.
 */
UCLASS(BlueprintType)
class UJukedMovementConfig : public UDataAsset
{
	GENERATED_BODY()

public:

	// ---- Speed and feel ----

	/** Walk speed (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed", meta=(ClampMin="0"))
	float BaseSpeed = 450.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed", meta=(ClampMin="0"))
	float SprintMultiplier = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed", meta=(ClampMin="0"))
	float TacSprintMultiplier = 1.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed", meta=(ClampMin="0"))
	float CrouchMultiplier = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed", meta=(ClampMin="0"))
	float ProneMultiplier = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed", meta=(ClampMin="0"))
	float ADSMultiplier = 0.6f;

	/** Strafe input scale while sprinting */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed", meta=(ClampMin="0", ClampMax="1"))
	float SprintStrafeScale = 0.6f;

	/** Max angle (degrees) between move input and facing that still counts as forward for sprinting */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed", meta=(ClampMin="0", ClampMax="90"))
	float SprintMaxInputAngle = 50.0f;

	// ---- Stance ----

	/** Capsule half height while crouched or sliding. Standing height comes from the character's capsule */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stance", meta=(ClampMin="1"))
	float CrouchHalfHeight = 60.0f;

	/** Capsule half height while prone or diving. Clamped to at least the capsule radius */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stance", meta=(ClampMin="1"))
	float ProneHalfHeight = 34.0f;

	/** Ground acceleration (cm/s^2) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Feel", meta=(ClampMin="0"))
	float MaxAcceleration = 4096.0f;

	/** Constant braking deceleration on the ground when there is no input (cm/s^2) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Feel", meta=(ClampMin="0"))
	float BrakingDeceleration = 3072.0f;

	/** Ground friction applied while moving */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Feel", meta=(ClampMin="0"))
	float GroundFriction = 8.0f;

	/** Friction applied while braking */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Feel", meta=(ClampMin="0"))
	float BrakingFriction = 8.0f;

	/** Fraction of ground acceleration available in the air (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Feel", meta=(ClampMin="0", ClampMax="1"))
	float AirControl = 0.5f;

	// ---- Jump ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jump", meta=(ClampMin="0"))
	float MinJumpHeight = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jump", meta=(ClampMin="0"))
	float MaxJumpHeight = 140.0f;

	// ---- Tactical sprint ----

	/** Seconds sprint must be held to enter tactical sprint */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tactical Sprint", meta=(ClampMin="0"))
	float TacSprintHoldTime = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tactical Sprint", meta=(ClampMin="0"))
	float TacSprintDuration = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tactical Sprint", meta=(ClampMin="0"))
	float TacSprintCooldown = 6.0f;

	// ---- Slide ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slide", meta=(ClampMin="0"))
	float SlideBoostMultiplier = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slide", meta=(ClampMin="0"))
	float SlideMaxSpeed = 850.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slide", meta=(ClampMin="0"))
	float SlideFriction = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slide", meta=(ClampMin="0"))
	float SlideEndSpeed = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Slide", meta=(ClampMin="0"))
	float SlideMaxDuration = 1.2f;

	// ---- Dive ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dive", meta=(ClampMin="0"))
	float DiveLaunchSpeed = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dive", meta=(ClampMin="0"))
	float DiveUpImpulse = 250.0f;

	// ---- Mantle ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mantle", meta=(ClampMin="0"))
	float MantleMinHeight = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mantle", meta=(ClampMin="0"))
	float MantleMaxHeight = 170.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mantle", meta=(ClampMin="0.01"))
	float MantleDuration = 0.45f;

	/** How far past the capsule edge the forward wall trace reaches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mantle", meta=(ClampMin="0"))
	float MantleTraceDistance = 80.0f;

	/** Minimum dot product between move input and facing to attempt a mantle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mantle", meta=(ClampMin="-1", ClampMax="1"))
	float MantleMinInputDot = 0.5f;

	/** Fraction of the mantle duration spent rising */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mantle", meta=(ClampMin="0.01", ClampMax="1"))
	float MantleRiseFraction = 0.6f;

	/** Fraction of the mantle duration before forward motion starts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mantle", meta=(ClampMin="0", ClampMax="0.99"))
	float MantleForwardDelay = 0.3f;
};
