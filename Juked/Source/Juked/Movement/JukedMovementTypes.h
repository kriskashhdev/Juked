// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "JukedMovementTypes.generated.h"

/** High level movement state. Transitions are governed by UJukedMovementComponent::IsTransitionAllowed */
UENUM(BlueprintType)
enum class EJukedMoveState : uint8
{
	Idle,
	Walk,
	Sprint,
	TacSprint,
	Crouch,
	Slide,
	Prone,
	Dive,
	Airborne,
	Mantle
};

/** Custom movement modes used with MOVE_Custom (CustomMovementMode). Dive uses MOVE_Falling */
UENUM(BlueprintType)
enum class EJukedCustomMove : uint8
{
	None,
	Slide,
	Mantle
};
