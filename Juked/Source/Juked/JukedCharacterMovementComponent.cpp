// Copyright Epic Games, Inc. All Rights Reserved.

#include "JukedCharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

UJukedCharacterMovementComponent::UJukedCharacterMovementComponent()
{
	NavAgentProps.bCanCrouch = true;
	bCanWalkOffLedgesWhenCrouching = true;
	MaxWalkSpeedCrouched = 300.0f;
	SetCrouchedHalfHeight(55.0f);
}

double UJukedCharacterMovementComponent::GetTime() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

// ------------------------------------------------------------------------ Queries

bool UJukedCharacterMovementComponent::IsSprinting() const
{
	if (!bWantsToSprint || MovementMode != MOVE_Walking || IsCrouching() || !UpdatedComponent)
	{
		return false;
	}

	// only sprint while moving roughly forward
	const FVector InputDir = Acceleration.GetSafeNormal2D();
	if (InputDir.IsNearlyZero())
	{
		return false;
	}

	const FVector Forward = UpdatedComponent->GetForwardVector().GetSafeNormal2D();
	return FVector::DotProduct(InputDir, Forward) >= SprintMinForwardDot;
}

bool UJukedCharacterMovementComponent::IsWallOnRight() const
{
	if (!CharacterOwner)
	{
		return false;
	}

	// the wall normal points away from the wall, so a wall on the right has a normal pointing left
	return FVector::DotProduct(WallRunNormal, CharacterOwner->GetActorRightVector()) < 0.0f;
}

float UJukedCharacterMovementComponent::GetMaxSpeed() const
{
	if (IsSliding())
	{
		return SlideMaxSpeed;
	}

	if (IsWallRunning())
	{
		return WallRunSpeed;
	}

	if (MovementMode == MOVE_Walking && IsSprinting())
	{
		return SprintSpeed;
	}

	if (MovementMode == MOVE_Falling)
	{
		// don't let air braking eat the momentum we took off with
		return FMath::Max(Super::GetMaxSpeed(), FMath::Min(AirSpeedCap, SlideMaxSpeed));
	}

	return Super::GetMaxSpeed();
}

bool UJukedCharacterMovementComponent::CanCrouchInCurrentState() const
{
	if (IsSliding())
	{
		return CanEverCrouch() && UpdatedComponent && !UpdatedComponent->IsSimulatingPhysics();
	}

	return Super::CanCrouchInCurrentState();
}

// ------------------------------------------------------------------------ Mode changes

void UJukedCharacterMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);

	// remember the wall we just left so we don't instantly re-attach to it
	const bool bWasWallRunning = PreviousMovementMode == MOVE_Custom && PreviousCustomMode == static_cast<uint8>(EJukedCustomMovementMode::WallRun);
	if (bWasWallRunning && !IsWallRunning())
	{
		LastWallNormal = WallRunNormal;
		LastWallLeaveTime = GetTime();
	}

	// slid off a ledge: only stay tucked if crouch is still held
	const bool bWasSliding = PreviousMovementMode == MOVE_Custom && PreviousCustomMode == static_cast<uint8>(EJukedCustomMovementMode::Slide);
	if (bWasSliding && MovementMode == MOVE_Falling && !bIsDiving)
	{
		bWantsToCrouch = bCrouchInputHeld;
	}

	if (IsSliding())
	{
		// sliding is a ground mode: keep the capsule base planted when crouching and use planar velocity
		bCrouchMaintainsBaseLocation = true;
		Velocity = FVector::VectorPlaneProject(Velocity, -GetGravityDirection());
		FindFloor(UpdatedComponent->GetComponentLocation(), CurrentFloor, false);
	}
	else if (IsWallRunning())
	{
		bIsDiving = false;
		bWantsToCrouch = false;
	}
	else if (MovementMode == MOVE_Falling)
	{
		AirSpeedCap = FVector::VectorPlaneProject(Velocity, -GetGravityDirection()).Size();
	}
}

void UJukedCharacterMovementComponent::SetPostLandedPhysics(const FHitResult& Hit)
{
	Super::SetPostLandedPhysics(Hit);

	const bool bWasDiving = bIsDiving;
	bIsDiving = false;

	if (!IsMovingOnGround())
	{
		return;
	}

	// land straight into a slide when diving or holding crouch with enough speed
	const bool bWantsSlide = (bWasDiving && bDiveLandsIntoSlide) || bCrouchInputHeld;
	if (bWantsSlide && Velocity.Size2D() >= SlideMinEnterSpeed)
	{
		EnterSlide(false);
		return;
	}

	if (bWasDiving)
	{
		bWantsToCrouch = bCrouchInputHeld;
	}
}

void UJukedCharacterMovementComponent::OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity)
{
	Super::OnMovementUpdated(DeltaSeconds, OldLocation, OldVelocity);

	if (IsFalling())
	{
		TryStartWallRun();
	}
}

void UJukedCharacterMovementComponent::PhysCustom(float DeltaTime, int32 Iterations)
{
	switch (static_cast<EJukedCustomMovementMode>(CustomMovementMode))
	{
	case EJukedCustomMovementMode::Slide:
		PhysSlide(DeltaTime, Iterations);
		break;

	case EJukedCustomMovementMode::WallRun:
		PhysWallRun(DeltaTime, Iterations);
		break;

	default:
		Super::PhysCustom(DeltaTime, Iterations);
		break;
	}
}

// ------------------------------------------------------------------------ Slide

bool UJukedCharacterMovementComponent::TryStartSlide()
{
	if (!IsMovingOnGround() || IsSliding())
	{
		return false;
	}

	if (Velocity.Size2D() < SlideMinEnterSpeed)
	{
		return false;
	}

	EnterSlide(true);
	return true;
}

void UJukedCharacterMovementComponent::EnterSlide(bool bApplyBoost)
{
	bWantsToCrouch = true;

	// crouch while still walking so the capsule shrinks toward the floor
	if (!IsCrouching())
	{
		Crouch(false);
	}

	const double Now = GetTime();
	if (bApplyBoost && Now - LastSlideBoostTime >= SlideBoostCooldown)
	{
		Velocity += Velocity.GetSafeNormal2D() * SlideEnterBoost;
		LastSlideBoostTime = Now;
	}

	Velocity = Velocity.GetClampedToMaxSize(SlideMaxSpeed);

	SetMovementMode(MOVE_Custom, static_cast<uint8>(EJukedCustomMovementMode::Slide));
}

void UJukedCharacterMovementComponent::ExitSlide()
{
	// stay crouched only if the player is still asking for it
	bWantsToCrouch = bCrouchInputHeld;
	SetMovementMode(MOVE_Walking);
}

bool UJukedCharacterMovementComponent::TrySlideJump()
{
	if (!IsSliding())
	{
		return false;
	}

	bWantsToCrouch = false;
	UnCrouch(false);

	Velocity = FVector::VectorPlaneProject(Velocity, -GetGravityDirection()) - GetGravityDirection() * JumpZVelocity;
	SetMovementMode(MOVE_Falling);
	return true;
}

void UJukedCharacterMovementComponent::PhysSlide(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME)
	{
		return;
	}

	const FVector Up = -GetGravityDirection();
	float RemainingTime = DeltaTime;

	while (RemainingTime >= MIN_TICK_TIME && Iterations < MaxSimulationIterations && CharacterOwner && (CharacterOwner->Controller || bRunPhysicsWithNoController))
	{
		Iterations++;
		const float TimeTick = GetSimulationTimeStep(RemainingTime, Iterations);
		RemainingTime -= TimeTick;

		// need ground under us to slide
		FindFloor(UpdatedComponent->GetComponentLocation(), CurrentFloor, false);
		if (!CurrentFloor.IsWalkableFloor())
		{
			SetMovementMode(MOVE_Falling);
			StartNewPhysics(RemainingTime + TimeTick, Iterations - 1);
			return;
		}

		// gravity pulls us along the slope: downhill speeds up, uphill slows down
		const FVector GravityVector = GetGravityDirection() * FMath::Abs(GetGravityZ());
		const FVector SlopeAccel = FVector::VectorPlaneProject(FVector::VectorPlaneProject(GravityVector, CurrentFloor.HitResult.ImpactNormal), Up);
		Velocity += SlopeAccel * SlideGravityScale * TimeTick;

		// steering only bends the slide, it doesn't add speed
		const FVector VelDir = Velocity.GetSafeNormal();
		const FVector InputDir = FVector::VectorPlaneProject(Acceleration, Up).GetSafeNormal();
		if (!VelDir.IsNearlyZero() && !InputDir.IsNearlyZero())
		{
			const float SpeedBeforeSteer = Velocity.Size();
			Velocity += FVector::VectorPlaneProject(InputDir, VelDir) * SlideSteerAcceleration * TimeTick;
			Velocity = Velocity.GetSafeNormal() * SpeedBeforeSteer;
		}

		// constant friction
		const float Speed = Velocity.Size();
		Velocity = Velocity.GetSafeNormal() * FMath::Max(0.0f, Speed - SlideDeceleration * TimeTick);
		Velocity = FVector::VectorPlaneProject(Velocity, Up).GetClampedToMaxSize(SlideMaxSpeed);

		if (Velocity.Size() < SlideExitSpeed)
		{
			ExitSlide();
			StartNewPhysics(RemainingTime + TimeTick, Iterations - 1);
			return;
		}

		const FVector OldLocation = UpdatedComponent->GetComponentLocation();

		FStepDownResult StepDownResult;
		MoveAlongFloor(Velocity, TimeTick, &StepDownResult);

		// something during the move may have changed our mode
		if (!IsSliding())
		{
			StartNewPhysics(RemainingTime, Iterations);
			return;
		}

		if (StepDownResult.bComputedFloor)
		{
			CurrentFloor = StepDownResult.FloorResult;
		}
		else
		{
			FindFloor(UpdatedComponent->GetComponentLocation(), CurrentFloor, false);
		}

		// slid off a ledge
		if (!CurrentFloor.IsWalkableFloor())
		{
			SetMovementMode(MOVE_Falling);
			StartNewPhysics(RemainingTime, Iterations);
			return;
		}

		AdjustFloorHeight();
		SetBaseFromFloor(CurrentFloor);

		// derive velocity from what actually happened so walls and obstacles bleed speed
		if (!bJustTeleported)
		{
			Velocity = FVector::VectorPlaneProject((UpdatedComponent->GetComponentLocation() - OldLocation) / TimeTick, Up);
		}
	}
}

// ------------------------------------------------------------------------ Dive

bool UJukedCharacterMovementComponent::TryDive()
{
	if (!CharacterOwner || bIsDiving || IsWallRunning())
	{
		return false;
	}

	if (!IsMovingOnGround() && !IsFalling() && !IsSliding())
	{
		return false;
	}

	const double Now = GetTime();
	if (Now - LastDiveTime < DiveCooldown)
	{
		return false;
	}

	const FVector Up = -GetGravityDirection();

	// dive toward the movement input, falling back to current motion, then facing
	FVector Dir = FVector::VectorPlaneProject(Acceleration, Up).GetSafeNormal();
	if (Dir.IsNearlyZero())
	{
		Dir = FVector::VectorPlaneProject(Velocity, Up).GetSafeNormal();
	}
	if (Dir.IsNearlyZero())
	{
		Dir = FVector::VectorPlaneProject(CharacterOwner->GetActorForwardVector(), Up).GetSafeNormal();
	}

	const float HorizontalSpeed = FMath::Min(FMath::Max(FVector::VectorPlaneProject(Velocity, Up).Size(), DiveForwardSpeed), SlideMaxSpeed);
	const float VerticalSpeed = IsFalling() ? FMath::Max(FVector::DotProduct(Velocity, Up), DiveAirUpSpeed) : DiveUpSpeed;

	Velocity = Dir * HorizontalSpeed + Up * VerticalSpeed;

	bIsDiving = true;
	LastDiveTime = Now;

	// tuck the capsule in for the dive
	bWantsToCrouch = true;

	SetMovementMode(MOVE_Falling);
	return true;
}

// ------------------------------------------------------------------------ Wall run

bool UJukedCharacterMovementComponent::IsRunnableWall(const FHitResult& Hit) const
{
	if (!Hit.bBlockingHit || FMath::Abs(Hit.ImpactNormal.Z) > WallRunMaxNormalZ)
	{
		return false;
	}

	// don't run on other characters or loose physics objects
	if (Cast<APawn>(Hit.GetActor()))
	{
		return false;
	}

	const UPrimitiveComponent* HitComponent = Hit.GetComponent();
	return !(HitComponent && HitComponent->IsSimulatingPhysics());
}

bool UJukedCharacterMovementComponent::TraceForWall(const FVector& Direction, FHitResult& OutHit) const
{
	if (!CharacterOwner || !UpdatedComponent)
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(JukedWallRunTrace), false, CharacterOwner);
	FCollisionResponseParams ResponseParams;
	InitCollisionParams(Params, ResponseParams);

	const float Radius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Start = UpdatedComponent->GetComponentLocation();
	const FVector End = Start + Direction.GetSafeNormal() * (Radius + WallRunCheckDistance);

	return GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, UpdatedComponent->GetCollisionObjectType(), Params, ResponseParams)
		&& IsRunnableWall(OutHit);
}

bool UJukedCharacterMovementComponent::TryStartWallRun()
{
	if (!bWallRunEnabled || !IsFalling() || !CharacterOwner || !CharacterOwner->IsPlayerControlled())
	{
		return false;
	}

	const FVector Up = -GetGravityDirection();
	const FVector Velocity2D = FVector::VectorPlaneProject(Velocity, Up);
	const FVector InputDir = FVector::VectorPlaneProject(Acceleration, Up).GetSafeNormal();

	if (InputDir.IsNearlyZero() || Velocity2D.Size() < WallRunMinSpeed)
	{
		return false;
	}

	// must be high enough off the ground
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(JukedWallRunHeight), false, CharacterOwner);
		FCollisionResponseParams ResponseParams;
		InitCollisionParams(Params, ResponseParams);

		const float HalfHeight = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Start = UpdatedComponent->GetComponentLocation();
		const FVector End = Start - Up * (HalfHeight + WallRunMinHeight);

		FHitResult GroundHit;
		if (GetWorld()->LineTraceSingleByChannel(GroundHit, Start, End, UpdatedComponent->GetCollisionObjectType(), Params, ResponseParams))
		{
			return false;
		}
	}

	const FVector Right = CharacterOwner->GetActorRightVector();
	const FVector Forward = CharacterOwner->GetActorForwardVector();
	const FVector Directions[] = { Right, -Right, (Right + Forward).GetSafeNormal(), (Forward - Right).GetSafeNormal() };

	for (const FVector& Direction : Directions)
	{
		FHitResult Hit;
		if (!TraceForWall(Direction, Hit))
		{
			continue;
		}

		const FVector Normal = Hit.ImpactNormal;

		// recently left this same wall
		if (GetTime() - LastWallLeaveTime < WallRunSameWallCooldown && FVector::DotProduct(Normal, LastWallNormal) > 0.8f)
		{
			continue;
		}

		FVector Tangent = FVector::CrossProduct(Normal, Up).GetSafeNormal();
		if (FVector::DotProduct(Tangent, Velocity2D) < 0.0f)
		{
			Tangent = -Tangent;
		}

		// need real momentum along the wall, and input pointing the same way
		if (FVector::DotProduct(Velocity2D, Tangent) < WallRunMinSpeed * 0.5f || FVector::DotProduct(InputDir, Tangent) < WallRunMinInputDot)
		{
			continue;
		}

		WallRunNormal = Normal;
		WallRunElapsed = 0.0f;

		const float VerticalSpeed = FMath::Clamp(FVector::DotProduct(Velocity, Up), -WallRunMaxFallSpeed, WallRunMaxEntryUpSpeed);
		Velocity = Tangent * FVector::DotProduct(Velocity2D, Tangent) + Up * VerticalSpeed;

		SetMovementMode(MOVE_Custom, static_cast<uint8>(EJukedCustomMovementMode::WallRun));
		return true;
	}

	return false;
}

void UJukedCharacterMovementComponent::EndWallRun()
{
	SetMovementMode(MOVE_Falling);
}

bool UJukedCharacterMovementComponent::TryWallJump()
{
	if (!IsWallRunning())
	{
		return false;
	}

	const FVector Up = -GetGravityDirection();
	const FVector AwayFromWall = FVector::VectorPlaneProject(WallRunNormal, Up).GetSafeNormal();

	// keep the run momentum, push off the wall and up
	Velocity = FVector::VectorPlaneProject(Velocity, Up) + AwayFromWall * WallJumpOffSpeed + Up * WallJumpUpSpeed;

	EndWallRun();
	return true;
}

void UJukedCharacterMovementComponent::PhysWallRun(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME)
	{
		return;
	}

	const FVector Up = -GetGravityDirection();
	float RemainingTime = DeltaTime;

	while (RemainingTime >= MIN_TICK_TIME && Iterations < MaxSimulationIterations && CharacterOwner && (CharacterOwner->Controller || bRunPhysicsWithNoController))
	{
		Iterations++;
		const float TimeTick = GetSimulationTimeStep(RemainingTime, Iterations);
		RemainingTime -= TimeTick;
		WallRunElapsed += TimeTick;

		// still have a wall next to us and time left?
		FHitResult WallHit;
		if (WallRunElapsed > WallRunMaxDuration || !TraceForWall(-WallRunNormal, WallHit))
		{
			EndWallRun();
			StartNewPhysics(RemainingTime + TimeTick, Iterations - 1);
			return;
		}

		WallRunNormal = WallHit.ImpactNormal;

		FVector Tangent = FVector::CrossProduct(WallRunNormal, Up).GetSafeNormal();
		if (FVector::DotProduct(Tangent, Velocity) < 0.0f)
		{
			Tangent = -Tangent;
		}

		// player has to keep pushing along the wall
		const FVector InputDir = FVector::VectorPlaneProject(Acceleration, Up).GetSafeNormal();
		if (InputDir.IsNearlyZero() || FVector::DotProduct(InputDir, Tangent) < WallRunMinInputDot)
		{
			EndWallRun();
			StartNewPhysics(RemainingTime + TimeTick, Iterations - 1);
			return;
		}

		// close to the ground: drop off and let falling physics land us
		FFindFloorResult Floor;
		FindFloor(UpdatedComponent->GetComponentLocation(), Floor, false);
		if (Floor.IsWalkableFloor() && FVector::DotProduct(Velocity, Up) <= 0.0f)
		{
			EndWallRun();
			StartNewPhysics(RemainingTime + TimeTick, Iterations - 1);
			return;
		}

		const float AlongSpeed = FMath::FInterpConstantTo(FVector::DotProduct(Velocity, Tangent), WallRunSpeed, TimeTick, WallRunAcceleration);
		const float VerticalSpeed = FMath::Max(FVector::DotProduct(Velocity, Up) - FMath::Abs(GetGravityZ()) * WallRunGravityScale * TimeTick, -WallRunMaxFallSpeed);
		Velocity = Tangent * AlongSpeed + Up * VerticalSpeed;

		// pull toward the wall so we stay in contact
		const float Radius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
		const float GapToWall = FMath::Max(0.0f, WallHit.Distance - Radius - 1.0f);
		const FVector StickDelta = -WallRunNormal * FMath::Min(GapToWall, 400.0f * TimeTick);

		const FVector OldLocation = UpdatedComponent->GetComponentLocation();
		const FVector Delta = Velocity * TimeTick + StickDelta;

		FHitResult Hit(1.0f);
		SafeMoveUpdatedComponent(Delta, UpdatedComponent->GetComponentQuat(), true, Hit);
		if (Hit.Time < 1.0f)
		{
			HandleImpact(Hit, TimeTick, Delta);
			SlideAlongSurface(Delta, 1.0f - Hit.Time, Hit.Normal, Hit, true);
		}

		if (!bJustTeleported)
		{
			Velocity = FVector::VectorPlaneProject((UpdatedComponent->GetComponentLocation() - OldLocation) / TimeTick, WallRunNormal);
		}

		// blocked by something along the wall
		if (FVector::VectorPlaneProject(Velocity, Up).Size() < WallRunMinSpeed * 0.5f)
		{
			EndWallRun();
			StartNewPhysics(RemainingTime, Iterations);
			return;
		}
	}
}
