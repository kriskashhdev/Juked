// Copyright Epic Games, Inc. All Rights Reserved.

#include "JukedMovementComponent.h"
#include "JukedMovementConfig.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"
#include "Juked.h"

UJukedMovementComponent::UJukedMovementComponent()
{
	bWantsInitializeComponent = true;
	SetIsReplicatedByDefault(true);
}

void UJukedMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(UJukedMovementComponent, CurrentState, COND_SimulatedOnly);
}

void UJukedMovementComponent::InitializeComponent()
{
	Super::InitializeComponent();

	if (const ACharacter* Owner = Cast<ACharacter>(GetOwner()))
	{
		const ACharacter* DefaultCharacter = Owner->GetClass()->GetDefaultObject<ACharacter>();
		StandingHalfHeight = DefaultCharacter->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	}

	ApplyConfig();
}

const UJukedMovementConfig& UJukedMovementComponent::GetConfig() const
{
	return Config ? *Config : *GetDefault<UJukedMovementConfig>();
}

void UJukedMovementComponent::ApplyConfig()
{
	const UJukedMovementConfig& Cfg = GetConfig();

	MaxWalkSpeed = Cfg.BaseSpeed;
	MaxAcceleration = Cfg.MaxAcceleration;
	BrakingDecelerationWalking = Cfg.BrakingDeceleration;
	GroundFriction = Cfg.GroundFriction;
	BrakingFriction = Cfg.BrakingFriction;
	bUseSeparateBrakingFriction = true;
	AirControl = Cfg.AirControl;

	// Variable jump height: a tap reaches MinJumpHeight, holding for JumpMaxHoldTime reaches MaxJumpHeight.
	// Tap height = v^2 / 2g. Holding keeps vertical speed at v, adding v * HoldTime.
	if (GetWorld())
	{
		const float Gravity = FMath::Abs(GetGravityZ());
		if (Gravity > UE_KINDA_SMALL_NUMBER && Cfg.MinJumpHeight > 0.0f)
		{
			JumpZVelocity = FMath::Sqrt(2.0f * Gravity * Cfg.MinJumpHeight);

			if (ACharacter* Owner = Cast<ACharacter>(GetOwner()))
			{
				Owner->JumpMaxHoldTime = FMath::Max(0.0f, Cfg.MaxJumpHeight - Cfg.MinJumpHeight) / JumpZVelocity;
			}
		}
	}
}

float UJukedMovementComponent::GetMaxSpeed() const
{
	if (MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking)
	{
		// MaxWalkSpeed is the base speed (set from the config, can be changed at runtime by gameplay code)
		const float ADSScale = bWantsADS ? GetConfig().ADSMultiplier : 1.0f;
		return MaxWalkSpeed * GetStateSpeedMultiplier(CurrentState) * ADSScale;
	}

	return Super::GetMaxSpeed();
}

float UJukedMovementComponent::GetStateSpeedMultiplier(EJukedMoveState State) const
{
	const UJukedMovementConfig& Cfg = GetConfig();

	switch (State)
	{
	case EJukedMoveState::Sprint:
		return Cfg.SprintMultiplier;
	case EJukedMoveState::TacSprint:
		return Cfg.TacSprintMultiplier;
	case EJukedMoveState::Crouch:
	case EJukedMoveState::Slide:
		return Cfg.CrouchMultiplier;
	case EJukedMoveState::Prone:
	case EJukedMoveState::Dive:
		return Cfg.ProneMultiplier;
	default:
		return 1.0f;
	}
}

float UJukedMovementComponent::GetStateHalfHeight(EJukedMoveState State) const
{
	const UJukedMovementConfig& Cfg = GetConfig();

	switch (State)
	{
	case EJukedMoveState::Crouch:
	case EJukedMoveState::Slide:
		return Cfg.CrouchHalfHeight;
	case EJukedMoveState::Prone:
	case EJukedMoveState::Dive:
	{
		const float Radius = CharacterOwner ? CharacterOwner->GetCapsuleComponent()->GetUnscaledCapsuleRadius() : 0.0f;
		return FMath::Max(Cfg.ProneHalfHeight, Radius);
	}
	case EJukedMoveState::Airborne:
	case EJukedMoveState::Mantle:
		// keep the current height; grown back to standing when there is room
		return -1.0f;
	default:
		return StandingHalfHeight;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------------------------------------------------

void UJukedMovementComponent::ToggleCrouch()
{
	bWantsCrouchStance = !bWantsCrouchStance || bWantsProneStance;
	bWantsProneStance = false;
}

void UJukedMovementComponent::ToggleProne()
{
	bWantsProneStance = !bWantsProneStance;
	bWantsCrouchStance = false;
}

bool UJukedMovementComponent::HasMoveInput() const
{
	return Acceleration.SizeSquared2D() > UE_KINDA_SMALL_NUMBER;
}

bool UJukedMovementComponent::IsForwardInput() const
{
	if (!HasMoveInput() || !UpdatedComponent)
	{
		return false;
	}

	const FVector Forward = UpdatedComponent->GetForwardVector().GetSafeNormal2D();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(GetConfig().SprintMaxInputAngle));

	return FVector::DotProduct(Acceleration.GetSafeNormal2D(), Forward) >= MinDot;
}

// ---------------------------------------------------------------------------------------------------------------------
// State machine
// ---------------------------------------------------------------------------------------------------------------------

bool UJukedMovementComponent::RequestTransition(EJukedMoveState NewState)
{
	if (NewState == CurrentState)
	{
		return true;
	}

	if (!IsTransitionAllowed(CurrentState, NewState))
	{
		return false;
	}

	const float TargetHalfHeight = GetStateHalfHeight(NewState);
	if (TargetHalfHeight > 0.0f && !SetCapsuleHalfHeight(TargetHalfHeight))
	{
		// no room for the new stance
		return false;
	}

	const EJukedMoveState OldState = CurrentState;
	CurrentState = NewState;
	OnStateChanged(OldState, NewState);

	return true;
}

void UJukedMovementComponent::OnStateChanged(EJukedMoveState OldState, EJukedMoveState NewState)
{
	UE_LOG(LogJuked, Verbose, TEXT("Movement state %s -> %s"),
		*UEnum::GetValueAsString(OldState), *UEnum::GetValueAsString(NewState));

	const UJukedMovementConfig& Cfg = GetConfig();

	// exit actions
	if (OldState == EJukedMoveState::TacSprint)
	{
		TacSprintTimeLeft = 0.0f;
		TacSprintCooldownLeft = Cfg.TacSprintCooldown;
	}

	if (NewState == EJukedMoveState::TacSprint)
	{
		TacSprintTimeLeft = Cfg.TacSprintDuration;
	}

	if (!HasValidData())
	{
		return;
	}

	if (OldState == EJukedMoveState::Slide && IsInCustomMode(EJukedCustomMove::Slide))
	{
		SetMovementMode(MOVE_Walking);
	}

	const FVector Forward = UpdatedComponent->GetForwardVector().GetSafeNormal2D();
	const FVector Dir2D = Velocity.SizeSquared2D() > UE_KINDA_SMALL_NUMBER ? Velocity.GetSafeNormal2D() : Forward;

	switch (NewState)
	{
	case EJukedMoveState::Slide:
	{
		SlideTime = 0.0f;
		const float Speed = FMath::Min(Velocity.Size2D() * Cfg.SlideBoostMultiplier, Cfg.SlideMaxSpeed);
		Velocity = Dir2D * Speed;
		SetMovementMode(MOVE_Custom, static_cast<uint8>(EJukedCustomMove::Slide));
		break;
	}
	case EJukedMoveState::Dive:
		Velocity = Dir2D * Cfg.DiveLaunchSpeed + FVector::UpVector * Cfg.DiveUpImpulse;
		SetMovementMode(MOVE_Falling);
		break;

	case EJukedMoveState::Mantle:
		MantleTime = 0.0f;
		Velocity = FVector::ZeroVector;
		SetMovementMode(MOVE_Custom, static_cast<uint8>(EJukedCustomMove::Mantle));
		break;

	default:
		break;
	}
}

void UJukedMovementComponent::OnRep_CurrentState()
{
	// Simulated proxies: the server already moved the capsule center, only match the size
	if (!CharacterOwner)
	{
		return;
	}

	const float TargetHalfHeight = GetStateHalfHeight(CurrentState);
	if (TargetHalfHeight > 0.0f)
	{
		UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
		Capsule->SetCapsuleSize(Capsule->GetUnscaledCapsuleRadius(), TargetHalfHeight);
	}
}

void UJukedMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	TickStateMachine(DeltaSeconds);
}

void UJukedMovementComponent::TickStateMachine(float DeltaSeconds)
{
	if (!HasValidData())
	{
		return;
	}

	const UJukedMovementConfig& Cfg = GetConfig();

	const bool bSprintPressed = bSprintHeld && !bPrevSprintHeld;
	bPrevSprintHeld = bSprintHeld;

	TacSprintCooldownLeft = FMath::Max(0.0f, TacSprintCooldownLeft - DeltaSeconds);
	if (CurrentState == EJukedMoveState::TacSprint)
	{
		TacSprintTimeLeft -= DeltaSeconds;
	}

	if (bSprintPressed)
	{
		HandleSprintPressed();
	}

	// sprint is blocked while aiming
	if (bWantsADS)
	{
		bSprintLatched = false;
	}

	// jumping from crouch or prone stands up first
	if (CharacterOwner->bPressedJump && (CurrentState == EJukedMoveState::Crouch || CurrentState == EJukedMoveState::Prone))
	{
		bWantsCrouchStance = false;
		bWantsProneStance = false;
	}

	switch (CurrentState)
	{
	case EJukedMoveState::Mantle:
		// PhysMantle ends the mantle. Recover if something else changed the movement mode
		if (!IsInCustomMode(EJukedCustomMove::Mantle))
		{
			RequestTransition(EJukedMoveState::Walk);
		}
		break;

	case EJukedMoveState::Slide:
		TickSlide(DeltaSeconds);
		break;

	case EJukedMoveState::Dive:
		if (IsMovingOnGround())
		{
			bWantsProneStance = true;
			RequestTransition(EJukedMoveState::Prone);
		}
		break;

	case EJukedMoveState::Airborne:
		TickAirborne();
		break;

	default:
		TickGrounded();
		break;
	}

	// reduce strafing while sprinting
	if (IsSprinting() && HasMoveInput())
	{
		const FVector Forward = UpdatedComponent->GetForwardVector().GetSafeNormal2D();
		const FVector Right = UpdatedComponent->GetRightVector().GetSafeNormal2D();
		Acceleration = Forward * FVector::DotProduct(Acceleration, Forward)
			+ Right * FVector::DotProduct(Acceleration, Right) * Cfg.SprintStrafeScale
			+ FVector::UpVector * Acceleration.Z;
	}
}

void UJukedMovementComponent::HandleSprintPressed()
{
	switch (CurrentState)
	{
	case EJukedMoveState::Sprint:
		// pressing sprint again while sprinting starts a tactical sprint
		if (TacSprintCooldownLeft <= 0.0f)
		{
			RequestTransition(EJukedMoveState::TacSprint);
		}
		break;

	case EJukedMoveState::Slide:
	case EJukedMoveState::Crouch:
	case EJukedMoveState::Prone:
		// sprint cancels the lower stance
		bWantsCrouchStance = false;
		bWantsProneStance = false;
		bSprintLatched = !bWantsADS;
		break;

	default:
		bSprintLatched = !bWantsADS;
		break;
	}
}

EJukedMoveState UJukedMovementComponent::ChooseGroundState()
{
	if (bWantsProneStance)
	{
		return EJukedMoveState::Prone;
	}

	if (bWantsCrouchStance)
	{
		return EJukedMoveState::Crouch;
	}

	if (!IsForwardInput())
	{
		bSprintLatched = false;
	}

	if (bSprintLatched && !bWantsADS)
	{
		return CurrentState == EJukedMoveState::TacSprint ? EJukedMoveState::TacSprint : EJukedMoveState::Sprint;
	}

	return HasMoveInput() ? EJukedMoveState::Walk : EJukedMoveState::Idle;
}

void UJukedMovementComponent::GoToState(EJukedMoveState Target)
{
	if (Target == CurrentState || RequestTransition(Target))
	{
		return;
	}

	// no direct transition: go through Walk
	if (RequestTransition(EJukedMoveState::Walk))
	{
		RequestTransition(Target);
	}
}

void UJukedMovementComponent::TickGrounded()
{
	if (!IsMovingOnGround())
	{
		if (IsFalling())
		{
			RequestTransition(EJukedMoveState::Airborne);
		}
		return;
	}

	if (IsSprinting())
	{
		if (bWantsCrouchStance && RequestTransition(EJukedMoveState::Slide))
		{
			return;
		}

		if (bWantsProneStance && RequestTransition(EJukedMoveState::Dive))
		{
			return;
		}

		if (CurrentState == EJukedMoveState::TacSprint && TacSprintTimeLeft <= 0.0f)
		{
			RequestTransition(EJukedMoveState::Sprint);
		}
	}

	GoToState(ChooseGroundState());
}

void UJukedMovementComponent::TickAirborne()
{
	// grow back to standing if we left the ground in a lower stance
	SetCapsuleHalfHeight(StandingHalfHeight);

	if (IsMovingOnGround())
	{
		GoToState(ChooseGroundState());
		return;
	}

	if (IsFalling())
	{
		TryStartMantle();
	}
}

void UJukedMovementComponent::TickSlide(float DeltaSeconds)
{
	const UJukedMovementConfig& Cfg = GetConfig();

	SlideTime += DeltaSeconds;

	if (!IsInCustomMode(EJukedCustomMove::Slide))
	{
		// jumped or slid off a ledge
		if (IsFalling())
		{
			RequestTransition(EJukedMoveState::Airborne);
		}
		return;
	}

	const bool bTooSlow = Velocity.Size2D() < Cfg.SlideEndSpeed;
	const bool bTooLong = SlideTime >= Cfg.SlideMaxDuration;
	const bool bCancelled = !bWantsCrouchStance;

	if (!bTooSlow && !bTooLong && !bCancelled)
	{
		return;
	}

	SetMovementMode(MOVE_Walking);

	EJukedMoveState Next = EJukedMoveState::Crouch;
	if (!bWantsCrouchStance)
	{
		Next = (bSprintLatched && IsForwardInput()) ? EJukedMoveState::Sprint : EJukedMoveState::Walk;
	}

	if (!RequestTransition(Next))
	{
		// no headroom to stand
		bWantsCrouchStance = true;
		RequestTransition(EJukedMoveState::Crouch);
	}
}

bool UJukedMovementComponent::CanAttemptJump() const
{
	switch (CurrentState)
	{
	case EJukedMoveState::Crouch:
	case EJukedMoveState::Prone:
	case EJukedMoveState::Dive:
	case EJukedMoveState::Mantle:
		return false;
	default:
		break;
	}

	return IsJumpAllowed() && (IsMovingOnGround() || IsFalling() || IsInCustomMode(EJukedCustomMove::Slide));
}

bool UJukedMovementComponent::IsTransitionAllowed(EJukedMoveState From, EJukedMoveState To)
{
	using S = EJukedMoveState;

	if (From == To)
	{
		return false;
	}

	// Single source of truth for transitions. Keep in sync with .kiro/specs/cod_movement/design.md
	switch (From)
	{
	case S::Idle:
		return To == S::Walk || To == S::Crouch || To == S::Prone || To == S::Airborne;

	case S::Walk:
		return To == S::Idle || To == S::Sprint || To == S::Crouch || To == S::Prone || To == S::Airborne;

	case S::Sprint:
		return To == S::Walk || To == S::Idle || To == S::TacSprint || To == S::Slide
			|| To == S::Dive || To == S::Airborne || To == S::Mantle;

	case S::TacSprint:
		return To == S::Sprint || To == S::Walk || To == S::Idle || To == S::Slide
			|| To == S::Dive || To == S::Airborne;

	case S::Slide:
		return To == S::Crouch || To == S::Sprint || To == S::Walk || To == S::Airborne;

	case S::Dive:
		return To == S::Prone;

	case S::Airborne:
		return To == S::Walk || To == S::Idle || To == S::Sprint || To == S::Crouch
			|| To == S::Prone || To == S::Mantle;

	case S::Mantle:
		return To == S::Walk || To == S::Sprint;

	case S::Crouch:
		return To == S::Walk || To == S::Idle || To == S::Prone || To == S::Airborne;

	case S::Prone:
		return To == S::Crouch || To == S::Walk || To == S::Idle || To == S::Airborne;

	default:
		return false;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Capsule
// ---------------------------------------------------------------------------------------------------------------------

bool UJukedMovementComponent::SetCapsuleHalfHeight(float NewUnscaledHalfHeight)
{
	if (!HasValidData())
	{
		return true;
	}

	UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float OldUnscaledHalfHeight = Capsule->GetUnscaledCapsuleHalfHeight();

	if (FMath::IsNearlyEqual(OldUnscaledHalfHeight, NewUnscaledHalfHeight))
	{
		return true;
	}

	const float Scale = Capsule->GetShapeScale();
	const float DeltaZ = (NewUnscaledHalfHeight - OldUnscaledHalfHeight) * Scale;

	// on the ground the feet stay put; in the air the center stays put
	const bool bKeepFeet = IsMovingOnGround() || IsInCustomMode(EJukedCustomMove::Slide);
	const FVector Offset(0.0f, 0.0f, bKeepFeet ? DeltaZ : 0.0f);

	if (DeltaZ > 0.0f)
	{
		// make sure the taller capsule fits. Shrunk slightly so touching the floor or walls doesn't count
		const float Shrink = MIN_FLOOR_DIST * 0.5f;
		const FCollisionShape Shape = FCollisionShape::MakeCapsule(
			Capsule->GetScaledCapsuleRadius() - Shrink, NewUnscaledHalfHeight * Scale - Shrink);

		FCollisionQueryParams Params(SCENE_QUERY_STAT(JukedStance), false, CharacterOwner);
		FCollisionResponseParams ResponseParams;
		InitCollisionParams(Params, ResponseParams);

		if (GetWorld()->OverlapBlockingTestByChannel(UpdatedComponent->GetComponentLocation() + Offset, FQuat::Identity,
			UpdatedComponent->GetCollisionObjectType(), Shape, Params, ResponseParams))
		{
			return false;
		}
	}

	Capsule->SetCapsuleSize(Capsule->GetUnscaledCapsuleRadius(), NewUnscaledHalfHeight);

	if (bKeepFeet)
	{
		UpdatedComponent->MoveComponent(Offset, UpdatedComponent->GetComponentQuat(), false, nullptr,
			MOVECOMP_NoFlags, ETeleportType::TeleportPhysics);
	}

	bForceNextFloorCheck = true;
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Physics
// ---------------------------------------------------------------------------------------------------------------------

void UJukedMovementComponent::PhysCustom(float DeltaTime, int32 Iterations)
{
	Super::PhysCustom(DeltaTime, Iterations);

	switch (static_cast<EJukedCustomMove>(CustomMovementMode))
	{
	case EJukedCustomMove::Slide:
		PhysSlide(DeltaTime, Iterations);
		break;
	case EJukedCustomMove::Mantle:
		PhysMantle(DeltaTime, Iterations);
		break;
	default:
		break;
	}
}

void UJukedMovementComponent::PhysSlide(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME)
	{
		return;
	}

	const UJukedMovementConfig& Cfg = GetConfig();

	FFindFloorResult Floor;
	FindFloor(UpdatedComponent->GetComponentLocation(), Floor, false);
	if (!Floor.IsWalkableFloor())
	{
		SetMovementMode(MOVE_Falling);
		StartNewPhysics(DeltaTime, Iterations);
		return;
	}

	// gravity pulls along slopes, friction slows the slide
	const FVector FloorNormal = Floor.HitResult.ImpactNormal;
	Velocity += FVector::VectorPlaneProject(FVector(0.0f, 0.0f, GetGravityZ()), FloorNormal) * DeltaTime;
	Velocity = FVector::VectorPlaneProject(Velocity, FloorNormal);
	Velocity *= FMath::Max(0.0f, 1.0f - Cfg.SlideFriction * DeltaTime);

	const FVector OldLocation = UpdatedComponent->GetComponentLocation();
	const FVector Delta = Velocity * DeltaTime;

	FHitResult Hit(1.0f);
	SafeMoveUpdatedComponent(Delta, UpdatedComponent->GetComponentQuat(), true, Hit);
	if (Hit.Time < 1.0f)
	{
		HandleImpact(Hit, DeltaTime, Delta);
		SlideAlongSurface(Delta, 1.0f - Hit.Time, Hit.Normal, Hit, true);
	}

	FindFloor(UpdatedComponent->GetComponentLocation(), CurrentFloor, false);
	if (CurrentFloor.IsWalkableFloor())
	{
		AdjustFloorHeight();
		SetBaseFromFloor(CurrentFloor);
	}
	else
	{
		SetMovementMode(MOVE_Falling);
	}

	if (!bJustTeleported)
	{
		Velocity = (UpdatedComponent->GetComponentLocation() - OldLocation) / DeltaTime;
		Velocity.Z = 0.0f;
	}
}

void UJukedMovementComponent::PhysMantle(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME)
	{
		return;
	}

	const UJukedMovementConfig& Cfg = GetConfig();

	MantleTime += DeltaTime;
	const float Alpha = FMath::Clamp(MantleTime / Cfg.MantleDuration, 0.0f, 1.0f);

	// rise first, then move forward onto the ledge
	const float RiseAlpha = FMath::InterpEaseOut(0.0f, 1.0f, FMath::Clamp(Alpha / Cfg.MantleRiseFraction, 0.0f, 1.0f), 2.0f);
	const float ForwardAlpha = FMath::InterpEaseInOut(0.0f, 1.0f,
		FMath::Clamp((Alpha - Cfg.MantleForwardDelay) / (1.0f - Cfg.MantleForwardDelay), 0.0f, 1.0f), 2.0f);

	const FVector Target(
		FMath::Lerp(MantleStart.X, MantleEnd.X, ForwardAlpha),
		FMath::Lerp(MantleStart.Y, MantleEnd.Y, ForwardAlpha),
		FMath::Lerp(MantleStart.Z, MantleEnd.Z, RiseAlpha));

	const FVector OldLocation = UpdatedComponent->GetComponentLocation();

	// the path was checked for clearance when the mantle started
	UpdatedComponent->MoveComponent(Target - OldLocation, UpdatedComponent->GetComponentQuat(), false);
	Velocity = (Target - OldLocation) / DeltaTime;

	if (Alpha >= 1.0f)
	{
		Velocity = FVector::ZeroVector;
		SetMovementMode(MOVE_Walking);
		GoToState((bSprintLatched && IsForwardInput()) ? EJukedMoveState::Sprint : EJukedMoveState::Walk);
	}
}

bool UJukedMovementComponent::TryStartMantle()
{
	const UJukedMovementConfig& Cfg = GetConfig();

	const FVector Forward = UpdatedComponent->GetForwardVector().GetSafeNormal2D();
	if (FVector::DotProduct(Acceleration.GetSafeNormal2D(), Forward) < Cfg.MantleMinInputDot)
	{
		return false;
	}

	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const FVector Location = UpdatedComponent->GetComponentLocation();
	const float FeetZ = Location.Z - Capsule->GetScaledCapsuleHalfHeight();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(JukedMantle), false, CharacterOwner);
	FCollisionResponseParams ResponseParams;
	InitCollisionParams(Params, ResponseParams);
	const ECollisionChannel Channel = UpdatedComponent->GetCollisionObjectType();

	// 1. forward trace at the lowest mantle height finds the wall
	const FVector WallStart(Location.X, Location.Y, FeetZ + Cfg.MantleMinHeight);
	const FVector WallEnd = WallStart + Forward * (Radius + Cfg.MantleTraceDistance);

	FHitResult WallHit;
	if (!GetWorld()->LineTraceSingleByChannel(WallHit, WallStart, WallEnd, Channel, Params, ResponseParams))
	{
		return false;
	}

	const FVector WallNormal2D = WallHit.ImpactNormal.GetSafeNormal2D();
	if (WallNormal2D.IsNearlyZero() || WallHit.ImpactNormal.Z >= GetWalkableFloorZ())
	{
		return false;
	}

	// 2. downward trace from above the max height finds the ledge top
	const FVector LedgePoint = WallHit.ImpactPoint - WallNormal2D * Radius;
	const FVector DownStart(LedgePoint.X, LedgePoint.Y, FeetZ + Cfg.MantleMaxHeight);
	const FVector DownEnd(LedgePoint.X, LedgePoint.Y, FeetZ + Cfg.MantleMinHeight);

	FHitResult LedgeHit;
	if (!GetWorld()->LineTraceSingleByChannel(LedgeHit, DownStart, DownEnd, Channel, Params, ResponseParams)
		|| LedgeHit.bStartPenetrating || LedgeHit.Time <= 0.0f || !IsWalkable(LedgeHit))
	{
		// no ledge in range (wall too tall, or the top isn't walkable)
		return false;
	}

	// 3. the standing capsule must fit on top
	const float StandingScaledHalfHeight = StandingHalfHeight * Capsule->GetShapeScale();
	const FVector Target(LedgePoint.X, LedgePoint.Y, LedgeHit.ImpactPoint.Z + StandingScaledHalfHeight + MAX_FLOOR_DIST);
	const float Shrink = MIN_FLOOR_DIST * 0.5f;
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius - Shrink, StandingScaledHalfHeight - Shrink);

	if (GetWorld()->OverlapBlockingTestByChannel(Target, FQuat::Identity, Channel, Shape, Params, ResponseParams))
	{
		return false;
	}

	MantleStart = Location;
	MantleEnd = Target;
	return RequestTransition(EJukedMoveState::Mantle);
}

// ---------------------------------------------------------------------------------------------------------------------
// Networking
// ---------------------------------------------------------------------------------------------------------------------

void UJukedMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);

	bSprintHeld = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWantsCrouchStance = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
	bWantsProneStance = (Flags & FSavedMove_Character::FLAG_Custom_2) != 0;
	bWantsADS = (Flags & FSavedMove_Character::FLAG_Custom_3) != 0;
}

FNetworkPredictionData_Client* UJukedMovementComponent::GetPredictionData_Client() const
{
	if (ClientPredictionData == nullptr)
	{
		UJukedMovementComponent* MutableThis = const_cast<UJukedMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FJukedNetworkPredictionData_Client(*this);
	}

	return ClientPredictionData;
}

FSavedMovePtr FJukedNetworkPredictionData_Client::AllocateNewMove()
{
	return FSavedMovePtr(new FJukedSavedMove());
}

FJukedSavedMove::FJukedSavedMove()
{
	Clear();
}

void FJukedSavedMove::Clear()
{
	Super::Clear();

	bSavedSprintHeld = false;
	bSavedWantsCrouchStance = false;
	bSavedWantsProneStance = false;
	bSavedWantsADS = false;
	bSavedPrevSprintHeld = false;
	bSavedSprintLatched = false;
	SavedState = EJukedMoveState::Idle;
	SavedTacSprintTimeLeft = 0.0f;
	SavedTacSprintCooldownLeft = 0.0f;
	SavedSlideTime = 0.0f;
	SavedMantleTime = 0.0f;
	SavedMantleStart = FVector::ZeroVector;
	SavedMantleEnd = FVector::ZeroVector;
}

uint8 FJukedSavedMove::GetCompressedFlags() const
{
	uint8 Flags = Super::GetCompressedFlags();

	if (bSavedSprintHeld)
	{
		Flags |= FLAG_Custom_0;
	}
	if (bSavedWantsCrouchStance)
	{
		Flags |= FLAG_Custom_1;
	}
	if (bSavedWantsProneStance)
	{
		Flags |= FLAG_Custom_2;
	}
	if (bSavedWantsADS)
	{
		Flags |= FLAG_Custom_3;
	}

	return Flags;
}

bool FJukedSavedMove::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FJukedSavedMove* Other = static_cast<const FJukedSavedMove*>(NewMove.Get());

	if (bSavedSprintHeld != Other->bSavedSprintHeld
		|| bSavedWantsCrouchStance != Other->bSavedWantsCrouchStance
		|| bSavedWantsProneStance != Other->bSavedWantsProneStance
		|| bSavedWantsADS != Other->bSavedWantsADS
		|| SavedState != Other->SavedState)
	{
		return false;
	}

	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FJukedSavedMove::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);

	if (const UJukedMovementComponent* Move = Cast<UJukedMovementComponent>(C->GetCharacterMovement()))
	{
		bSavedSprintHeld = Move->bSprintHeld;
		bSavedWantsCrouchStance = Move->bWantsCrouchStance;
		bSavedWantsProneStance = Move->bWantsProneStance;
		bSavedWantsADS = Move->bWantsADS;
		bSavedPrevSprintHeld = Move->bPrevSprintHeld;
		bSavedSprintLatched = Move->bSprintLatched;
		SavedState = Move->CurrentState;
		SavedTacSprintTimeLeft = Move->TacSprintTimeLeft;
		SavedTacSprintCooldownLeft = Move->TacSprintCooldownLeft;
		SavedSlideTime = Move->SlideTime;
		SavedMantleTime = Move->MantleTime;
		SavedMantleStart = Move->MantleStart;
		SavedMantleEnd = Move->MantleEnd;
	}
}

void FJukedSavedMove::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);

	// restore the simulation state from the start of this move before it is replayed
	if (UJukedMovementComponent* Move = Cast<UJukedMovementComponent>(C->GetCharacterMovement()))
	{
		Move->bPrevSprintHeld = bSavedPrevSprintHeld;
		Move->bSprintLatched = bSavedSprintLatched;
		Move->CurrentState = SavedState;
		Move->TacSprintTimeLeft = SavedTacSprintTimeLeft;
		Move->TacSprintCooldownLeft = SavedTacSprintCooldownLeft;
		Move->SlideTime = SavedSlideTime;
		Move->MantleTime = SavedMantleTime;
		Move->MantleStart = SavedMantleStart;
		Move->MantleEnd = SavedMantleEnd;

		// match the capsule to the restored state. The corrected position already accounts for it
		const float HalfHeight = Move->GetStateHalfHeight(SavedState);
		if (HalfHeight > 0.0f)
		{
			UCapsuleComponent* Capsule = C->GetCapsuleComponent();
			Capsule->SetCapsuleSize(Capsule->GetUnscaledCapsuleRadius(), HalfHeight);
		}
	}
}
