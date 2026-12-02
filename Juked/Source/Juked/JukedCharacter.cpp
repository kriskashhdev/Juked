// Copyright Epic Games, Inc. All Rights Reserved.

#include "JukedCharacter.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Juked.h"
#include "JukedMovementComponent.h"
#include "InputAction.h"
#include "UObject/ConstructorHelpers.h"

AJukedCharacter::AJukedCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UJukedMovementComponent>(ACharacter::CharacterMovementComponentName))
{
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

	// Configure character movement. Ground feel and air control come from UJukedMovementConfig
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Default movement input actions. Can be overridden in Blueprint
	static ConstructorHelpers::FObjectFinder<UInputAction> SprintFinder(TEXT("/Game/Input/Actions/IA_Sprint.IA_Sprint"));
	static ConstructorHelpers::FObjectFinder<UInputAction> CrouchFinder(TEXT("/Game/Input/Actions/IA_Crouch.IA_Crouch"));
	static ConstructorHelpers::FObjectFinder<UInputAction> ProneFinder(TEXT("/Game/Input/Actions/IA_Prone.IA_Prone"));
	static ConstructorHelpers::FObjectFinder<UInputAction> ADSFinder(TEXT("/Game/Input/Actions/IA_ADS.IA_ADS"));
	MoveSprintAction = SprintFinder.Object;
	MoveCrouchAction = CrouchFinder.Object;
	MoveProneAction = ProneFinder.Object;
	MoveADSAction = ADSFinder.Object;
}

UJukedMovementComponent* AJukedCharacter::GetJukedMovement() const
{
	return Cast<UJukedMovementComponent>(GetCharacterMovement());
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

		// Movement abilities. The movement component decides what each input does in the current state
		if (MoveSprintAction)
		{
			EnhancedInputComponent->BindAction(MoveSprintAction, ETriggerEvent::Started, this, &AJukedCharacter::SprintStarted);
			EnhancedInputComponent->BindAction(MoveSprintAction, ETriggerEvent::Completed, this, &AJukedCharacter::SprintCompleted);
		}
		if (MoveCrouchAction)
		{
			EnhancedInputComponent->BindAction(MoveCrouchAction, ETriggerEvent::Started, this, &AJukedCharacter::DoCrouchToggle);
		}
		if (MoveProneAction)
		{
			EnhancedInputComponent->BindAction(MoveProneAction, ETriggerEvent::Started, this, &AJukedCharacter::DoProneToggle);
		}
		if (MoveADSAction)
		{
			EnhancedInputComponent->BindAction(MoveADSAction, ETriggerEvent::Started, this, &AJukedCharacter::ADSStarted);
			EnhancedInputComponent->BindAction(MoveADSAction, ETriggerEvent::Completed, this, &AJukedCharacter::ADSCompleted);
		}
	}
	else
	{
		UE_LOG(LogJuked, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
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
	// pass Jump to the character
	Jump();
}

void AJukedCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}

void AJukedCharacter::DoSprint(bool bPressed)
{
	if (UJukedMovementComponent* Move = GetJukedMovement())
	{
		Move->SetSprintHeld(bPressed);
	}
}

void AJukedCharacter::DoCrouchToggle()
{
	if (UJukedMovementComponent* Move = GetJukedMovement())
	{
		Move->ToggleCrouch();
	}
}

void AJukedCharacter::DoProneToggle()
{
	if (UJukedMovementComponent* Move = GetJukedMovement())
	{
		Move->ToggleProne();
	}
}

void AJukedCharacter::DoADS(bool bPressed)
{
	if (UJukedMovementComponent* Move = GetJukedMovement())
	{
		Move->SetADS(bPressed);
	}
}
