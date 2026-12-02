// Copyright Epic Games, Inc. All Rights Reserved.

#include "JukedMovementTestCharacter.h"
#include "JukedMovementComponent.h"
#include "Components/CapsuleComponent.h"

AJukedMovementTestCharacter::AJukedMovementTestCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UJukedMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	GetCapsuleComponent()->InitCapsuleSize(34.0f, 96.0f);

	// tests drive the character without a controller
	GetCharacterMovement()->bRunPhysicsWithNoController = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
}
