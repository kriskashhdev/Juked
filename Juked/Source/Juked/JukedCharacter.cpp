// Copyright Epic Games, Inc. All Rights Reserved.

#include "JukedCharacter.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "GameFramework/PlayerController.h"
#include "JukedCharacterMovementComponent.h"
#include "JukedPlayerController.h"
#include "Juked.h"

AJukedCharacter::AJukedCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UJukedCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);

	// Create the first person mesh that will be viewed only by this character's owner
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	// Create the Camera Component
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCameraComponent->SetupAttachment(FirstPersonMesh, FName("head"));
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;
}

UJukedCharacterMovementComponent* AJukedCharacter::GetJukedMovement() const
{
	return Cast<UJukedCharacterMovementComponent>(GetCharacterMovement());
}

void AJukedCharacter::BeginPlay()
{
	Super::BeginPlay();

	FirstPersonMeshBaseLocation = FirstPersonMesh->GetRelativeLocation();

	if (UJukedCharacterMovementComponent* Movement = GetJukedMovement())
	{
		Movement->bWallRunEnabled = Movement->bWallRunEnabled && bEnableAdvancedMovement;
	}

	// start at the player's FOV without blending in from the default
	FirstPersonCameraComponent->SetFieldOfView(GetBaseFieldOfView());
}

void AJukedCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsLocallyControlled() && IsPlayerControlled())
	{
		UpdateCamera(DeltaSeconds);
	}
}

void AJukedCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AJukedCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AJukedCharacter::DoJumpEnd);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AJukedCharacter::MoveInput);

		// Looking/Aiming
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AJukedCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AJukedCharacter::LookInput);

		if (bEnableAdvancedMovement)
		{
			CreateDefaultMovementInput();

			// Sprinting
			EnhancedInputComponent->BindAction(SprintInputAction, ETriggerEvent::Started, this, &AJukedCharacter::DoSprintStart);
			EnhancedInputComponent->BindAction(SprintInputAction, ETriggerEvent::Completed, this, &AJukedCharacter::DoSprintEnd);

			// Crouching / sliding
			EnhancedInputComponent->BindAction(CrouchInputAction, ETriggerEvent::Started, this, &AJukedCharacter::DoCrouchStart);
			EnhancedInputComponent->BindAction(CrouchInputAction, ETriggerEvent::Completed, this, &AJukedCharacter::DoCrouchEnd);

			// Diving
			EnhancedInputComponent->BindAction(DiveInputAction, ETriggerEvent::Started, this, &AJukedCharacter::DoDive);
		}
	}
	else
	{
		UE_LOG(LogJuked, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AJukedCharacter::CreateDefaultMovementInput()
{
	if (DefaultMovementMappingContext)
	{
		return;
	}

	DefaultMovementMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_JukedMovementDefaults"));

	// only actions we create here get default keys; editor-assigned actions are mapped in their own contexts
	auto CreateAction = [this](UInputAction*& Action, const TCHAR* Name, std::initializer_list<FKey> Keys)
	{
		if (Action)
		{
			return;
		}

		Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = EInputActionValueType::Boolean;

		for (const FKey& Key : Keys)
		{
			DefaultMovementMappingContext->MapKey(Action, Key);
		}
	};

	CreateAction(SprintInputAction, TEXT("IA_Sprint_Default"), { EKeys::LeftShift, EKeys::Gamepad_LeftThumbstick });
	CreateAction(CrouchInputAction, TEXT("IA_Crouch_Default"), { EKeys::LeftControl, EKeys::C, EKeys::Gamepad_FaceButton_Right });
	CreateAction(DiveInputAction, TEXT("IA_Dive_Default"), { EKeys::LeftAlt, EKeys::V, EKeys::Gamepad_RightThumbstick });
}

void AJukedCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	if (!bEnableAdvancedMovement)
	{
		return;
	}

	// remove the default movement keys from whoever controlled us before
	if (const APlayerController* OldPC = Cast<APlayerController>(PreviousController))
	{
		if (DefaultMovementMappingContext && OldPC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(OldPC->GetLocalPlayer()))
			{
				Subsystem->RemoveMappingContext(DefaultMovementMappingContext);
			}
		}
	}

	// and add them for the new local player
	if (const APlayerController* NewPC = Cast<APlayerController>(GetController()))
	{
		if (NewPC->IsLocalController() && NewPC->GetLocalPlayer())
		{
			CreateDefaultMovementInput();

			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(NewPC->GetLocalPlayer()))
			{
				Subsystem->AddMappingContext(DefaultMovementMappingContext, 1);
			}
		}
	}
}

void AJukedCharacter::MoveInput(const FInputActionValue& Value)
{
	// get the Vector2D move axis
	FVector2D MovementVector = Value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(MovementVector.X, MovementVector.Y);

}

void AJukedCharacter::LookInput(const FInputActionValue& Value)
{
	// get the Vector2D look axis
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// pass the axis values to the aim input
	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void AJukedCharacter::DoAim(float Yaw, float Pitch)
{
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AJukedCharacter::DoMove(float Right, float Forward)
{
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void AJukedCharacter::DoJumpStart()
{
	UJukedCharacterMovementComponent* Movement = GetJukedMovement();

	if (bEnableAdvancedMovement && Movement)
	{
		// kick off a wall
		if (Movement->TryWallJump())
		{
			return;
		}

		// jump out of a slide, keeping its momentum
		if (Movement->TrySlideJump())
		{
			return;
		}

		// stand up first so crouch doesn't block the jump
		if (bIsCrouched && Movement->IsMovingOnGround())
		{
			UnCrouch();
			Movement->UnCrouch(false);
		}
	}

	// pass Jump to the character
	Jump();
}

void AJukedCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}

void AJukedCharacter::DoSprintStart()
{
	UJukedCharacterMovementComponent* Movement = GetJukedMovement();
	if (!Movement)
	{
		return;
	}

	bSprintToggled = bToggleSprint ? !bSprintToggled : true;
	Movement->bWantsToSprint = bSprintToggled;

	// sprinting stands you back up from a regular crouch
	if (Movement->bWantsToSprint && bIsCrouched && !Movement->IsSliding() && !Movement->IsDiving())
	{
		bCrouchToggled = false;
		Movement->bCrouchInputHeld = false;
		UnCrouch();
	}
}

void AJukedCharacter::DoSprintEnd()
{
	if (bToggleSprint)
	{
		return;
	}

	bSprintToggled = false;

	if (UJukedCharacterMovementComponent* Movement = GetJukedMovement())
	{
		Movement->bWantsToSprint = false;
	}
}

void AJukedCharacter::DoCrouchStart()
{
	UJukedCharacterMovementComponent* Movement = GetJukedMovement();
	if (!Movement)
	{
		return;
	}

	bCrouchToggled = bToggleCrouch ? !bCrouchToggled : true;
	Movement->bCrouchInputHeld = bCrouchToggled;

	if (bCrouchToggled)
	{
		// sprinting into crouch turns into a slide
		if (!Movement->TryStartSlide())
		{
			Crouch();
		}

		if (bToggleSprint)
		{
			bSprintToggled = false;
			Movement->bWantsToSprint = false;
		}
	}
	else if (!Movement->IsSliding() && !Movement->IsDiving())
	{
		UnCrouch();
	}
}

void AJukedCharacter::DoCrouchEnd()
{
	if (bToggleCrouch)
	{
		return;
	}

	bCrouchToggled = false;

	if (UJukedCharacterMovementComponent* Movement = GetJukedMovement())
	{
		Movement->bCrouchInputHeld = false;

		// slides and dives finish on their own and then restore the crouch state
		if (!Movement->IsSliding() && !Movement->IsDiving())
		{
			UnCrouch();
		}
	}
}

void AJukedCharacter::DoDive()
{
	if (UJukedCharacterMovementComponent* Movement = GetJukedMovement())
	{
		Movement->TryDive();
	}
}

float AJukedCharacter::GetBaseFieldOfView() const
{
	if (const AJukedPlayerController* PC = Cast<AJukedPlayerController>(GetController()))
	{
		return PC->GetBaseFieldOfView();
	}

	return FMath::Clamp(DefaultFieldOfView, AJukedPlayerController::MinFieldOfView, AJukedPlayerController::MaxFieldOfView);
}

void AJukedCharacter::UpdateCamera(float DeltaSeconds)
{
	const UJukedCharacterMovementComponent* Movement = GetJukedMovement();

	// ---- FOV: scales up with speed while sprinting, sliding, diving or wall running
	float TargetFOV = GetBaseFieldOfView();

	if (Movement)
	{
		const bool bWalkingWithoutSprint = Movement->IsMovingOnGround() && !Movement->IsSprinting();
		if (!bWalkingWithoutSprint)
		{
			const float Speed = Movement->Velocity.Size2D();
			const float WalkSpeed = Movement->MaxWalkSpeed;
			const float SprintSpeed = FMath::Max(Movement->SprintSpeed, WalkSpeed + 1.0f);

			// walk speed -> sprint speed ramps to SprintFOVBoost
			const float SprintAlpha = FMath::Clamp((Speed - WalkSpeed) / (SprintSpeed - WalkSpeed), 0.0f, 1.0f);
			float Boost = SprintFOVBoost * SprintAlpha;

			// sprint speed -> high speed ramps on to HighSpeedFOVBoost
			if (HighSpeedFOVSpeed > SprintSpeed && HighSpeedFOVBoost > SprintFOVBoost)
			{
				const float HighAlpha = FMath::Clamp((Speed - SprintSpeed) / (HighSpeedFOVSpeed - SprintSpeed), 0.0f, 1.0f);
				Boost = FMath::Lerp(Boost, HighSpeedFOVBoost, HighAlpha);
			}

			TargetFOV += Boost;
		}
	}

	TargetFOV = FMath::Min(TargetFOV, AbsoluteMaxFieldOfView);
	FirstPersonCameraComponent->SetFieldOfView(FMath::FInterpTo(FirstPersonCameraComponent->FieldOfView, TargetFOV, DeltaSeconds, FOVInterpSpeed));

	// ---- Crouch height: move the first person rig (arms + camera) down
	const float TargetCrouchOffset = bIsCrouched ? -CrouchCameraDrop : 0.0f;
	CurrentCrouchCameraOffset = FMath::FInterpTo(CurrentCrouchCameraOffset, TargetCrouchOffset, DeltaSeconds, CrouchCameraInterpSpeed);
	FirstPersonMesh->SetRelativeLocation(FirstPersonMeshBaseLocation + FVector(0.0f, 0.0f, CurrentCrouchCameraOffset));

	// ---- Roll: lean away from the wall while wall running, slight lean while sliding
	float TargetRoll = 0.0f;
	if (Movement && Movement->IsWallRunning())
	{
		TargetRoll = Movement->IsWallOnRight() ? -WallRunCameraTilt : WallRunCameraTilt;
	}
	else if (Movement && Movement->IsSliding())
	{
		TargetRoll = -SlideCameraTilt;
	}

	CurrentCameraRoll = FMath::FInterpTo(CurrentCameraRoll, TargetRoll, DeltaSeconds, CameraTiltInterpSpeed);
}
