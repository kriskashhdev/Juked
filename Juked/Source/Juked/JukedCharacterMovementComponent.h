// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "JukedCharacterMovementComponent.generated.h"

/** Custom movement modes used with MOVE_Custom */
UENUM(BlueprintType)
enum class EJukedCustomMovementMode : uint8
{
	None		UMETA(Hidden),
	Slide		UMETA(DisplayName = "Slide"),
	WallRun		UMETA(DisplayName = "Wall Run"),
};

/**
 *  Character movement with sprinting, sliding, diving and wall running.
 *
 *  Note: the extra state (sprint, dive, etc.) is driven locally and is not
 *  packed into saved moves, so it is intended for single player / listen-server
 *  play. Networked client prediction would need custom FSavedMove support.
 */
UCLASS()
class JUKED_API UJukedCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:

	UJukedCharacterMovementComponent();

	// ---------------------------------------------------------------- Sprint

	/** Max ground speed while sprinting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Sprint", meta=(ClampMin=0, Units="cm/s"))
	float SprintSpeed = 950.0f;

	/** How closely movement input has to line up with the facing direction to sprint (1 = straight ahead only) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Sprint", meta=(ClampMin=-1, ClampMax=1))
	float SprintMinForwardDot = 0.5f;

	// ----------------------------------------------------------------- Slide

	/** Minimum horizontal speed required to start a slide */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Slide", meta=(ClampMin=0, Units="cm/s"))
	float SlideMinEnterSpeed = 650.0f;

	/** The slide ends once horizontal speed drops below this */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Slide", meta=(ClampMin=0, Units="cm/s"))
	float SlideExitSpeed = 350.0f;

	/** Speed added in the slide direction when a slide starts from the ground */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Slide", meta=(ClampMin=0, Units="cm/s"))
	float SlideEnterBoost = 300.0f;

	/** Minimum time between two slide boosts, so slide spamming can't gain speed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Slide", meta=(ClampMin=0, Units="s"))
	float SlideBoostCooldown = 1.25f;

	/** Constant deceleration applied while sliding */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Slide", meta=(ClampMin=0, Units="cm/s^2"))
	float SlideDeceleration = 500.0f;

	/** Scale of gravity pulling along the slope while sliding (downhill speeds up, uphill slows down) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Slide", meta=(ClampMin=0))
	float SlideGravityScale = 1.0f;

	/** Sideways steering acceleration while sliding */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Slide", meta=(ClampMin=0, Units="cm/s^2"))
	float SlideSteerAcceleration = 700.0f;

	/** Absolute cap on slide speed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Slide", meta=(ClampMin=0, Units="cm/s"))
	float SlideMaxSpeed = 1900.0f;

	// ------------------------------------------------------------------ Dive

	/** Minimum horizontal speed of a dive */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Dive", meta=(ClampMin=0, Units="cm/s"))
	float DiveForwardSpeed = 1100.0f;

	/** Vertical launch speed of a dive started on the ground */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Dive", meta=(ClampMin=0, Units="cm/s"))
	float DiveUpSpeed = 380.0f;

	/** Minimum vertical speed of a dive started in the air */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Dive", meta=(Units="cm/s"))
	float DiveAirUpSpeed = 100.0f;

	/** Time between dives */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Dive", meta=(ClampMin=0, Units="s"))
	float DiveCooldown = 1.0f;

	/** If true, landing from a dive turns into a slide when fast enough */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Dive")
	bool bDiveLandsIntoSlide = true;

	// -------------------------------------------------------------- Wall run

	/** Enables automatic wall run attachment while airborne */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run")
	bool bWallRunEnabled = true;

	/** Minimum horizontal speed needed to attach to a wall */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run", meta=(ClampMin=0, Units="cm/s"))
	float WallRunMinSpeed = 450.0f;

	/** Target speed along the wall */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run", meta=(ClampMin=0, Units="cm/s"))
	float WallRunSpeed = 1000.0f;

	/** How fast speed along the wall approaches WallRunSpeed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run", meta=(ClampMin=0, Units="cm/s^2"))
	float WallRunAcceleration = 1200.0f;

	/** Maximum time a single wall run can last */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run", meta=(ClampMin=0, Units="s"))
	float WallRunMaxDuration = 1.75f;

	/** Gravity scale while wall running */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run", meta=(ClampMin=0))
	float WallRunGravityScale = 0.2f;

	/** Max falling speed while wall running */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run", meta=(ClampMin=0, Units="cm/s"))
	float WallRunMaxFallSpeed = 250.0f;

	/** Upward speed is clamped to this when attaching to a wall */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run", meta=(ClampMin=0, Units="cm/s"))
	float WallRunMaxEntryUpSpeed = 250.0f;

	/** Must be at least this high above the ground to start a wall run */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run", meta=(ClampMin=0, Units="cm"))
	float WallRunMinHeight = 50.0f;

	/** How far past the capsule edge we look for walls */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run", meta=(ClampMin=0, Units="cm"))
	float WallRunCheckDistance = 35.0f;

	/** Walls whose normal has a larger vertical component than this are not runnable */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run", meta=(ClampMin=0, ClampMax=1))
	float WallRunMaxNormalZ = 0.3f;

	/** Movement input must point at least this much along the wall to keep running */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run", meta=(ClampMin=-1, ClampMax=1))
	float WallRunMinInputDot = 0.1f;

	/** Speed away from the wall when jumping off it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run", meta=(ClampMin=0, Units="cm/s"))
	float WallJumpOffSpeed = 600.0f;

	/** Vertical speed when jumping off a wall */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run", meta=(ClampMin=0, Units="cm/s"))
	float WallJumpUpSpeed = 650.0f;

	/** Time before the same wall (same facing) can be run on again after leaving it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Juked|Wall Run", meta=(ClampMin=0, Units="s"))
	float WallRunSameWallCooldown = 0.8f;

	// ---------------------------------------------------------------- Input state

	/** Set by the owning character while the sprint input is active */
	bool bWantsToSprint = false;

	/** Set by the owning character while the crouch input is active */
	bool bCrouchInputHeld = false;

	// ---------------------------------------------------------------- Queries

	UFUNCTION(BlueprintPure, Category="Juked|Movement")
	bool IsSprinting() const;

	UFUNCTION(BlueprintPure, Category="Juked|Movement")
	bool IsSliding() const { return IsCustomMode(EJukedCustomMovementMode::Slide); }

	UFUNCTION(BlueprintPure, Category="Juked|Movement")
	bool IsWallRunning() const { return IsCustomMode(EJukedCustomMovementMode::WallRun); }

	UFUNCTION(BlueprintPure, Category="Juked|Movement")
	bool IsDiving() const { return bIsDiving; }

	/** True if the wall being run on is on the character's right side */
	UFUNCTION(BlueprintPure, Category="Juked|Movement")
	bool IsWallOnRight() const;

	UFUNCTION(BlueprintPure, Category="Juked|Movement")
	FVector GetWallRunNormal() const { return WallRunNormal; }

	bool IsCustomMode(EJukedCustomMovementMode Mode) const
	{
		return MovementMode == MOVE_Custom && CustomMovementMode == static_cast<uint8>(Mode);
	}

	// ---------------------------------------------------------------- Actions

	/** Starts a slide if on the ground and moving fast enough. Returns true on success. */
	bool TryStartSlide();

	/** Launches a dive. Returns true on success. */
	bool TryDive();

	/** Jumps off the current wall. Returns true on success. */
	bool TryWallJump();

	/** Jumps out of the current slide. Returns true on success. */
	bool TrySlideJump();

	//~ Begin UCharacterMovementComponent interface
	virtual float GetMaxSpeed() const override;
	virtual bool CanCrouchInCurrentState() const override;
	virtual void OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity) override;
	//~ End UCharacterMovementComponent interface

protected:

	//~ Begin UCharacterMovementComponent interface
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
	virtual void SetPostLandedPhysics(const FHitResult& Hit) override;
	//~ End UCharacterMovementComponent interface

	void PhysSlide(float DeltaTime, int32 Iterations);
	void PhysWallRun(float DeltaTime, int32 Iterations);

	/** Switches into slide mode. Optionally applies the entry boost. */
	void EnterSlide(bool bApplyBoost);

	/** Leaves slide mode for walking and restores the crouch state from input */
	void ExitSlide();

	/** Looks for a runnable wall near the character and starts a wall run on it */
	bool TryStartWallRun();

	/** Traces from the capsule center in Direction and returns true if a runnable wall was hit */
	bool TraceForWall(const FVector& Direction, FHitResult& OutHit) const;

	/** Returns true if the hit surface can be run on */
	bool IsRunnableWall(const FHitResult& Hit) const;

	/** Leaves the wall run for falling */
	void EndWallRun();

	double GetTime() const;

	bool bIsDiving = false;

	FVector WallRunNormal = FVector::ZeroVector;
	float WallRunElapsed = 0.0f;

	FVector LastWallNormal = FVector::ZeroVector;
	double LastWallLeaveTime = -1000.0;

	double LastSlideBoostTime = -1000.0;
	double LastDiveTime = -1000.0;

	/** Horizontal speed when we last left the ground; keeps air momentum from being braked away */
	float AirSpeedCap = 0.0f;
};
