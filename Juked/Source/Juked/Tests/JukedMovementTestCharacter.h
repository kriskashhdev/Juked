// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "JukedMovementTestCharacter.generated.h"

/**
 *  Minimal character used by the movement automation tests.
 *  Uses UJukedMovementComponent and the same capsule as AJukedCharacter, with no meshes or input assets.
 */
UCLASS(NotBlueprintable, HideDropdown, NotPlaceable)
class AJukedMovementTestCharacter : public ACharacter
{
	GENERATED_BODY()

public:

	AJukedMovementTestCharacter(const FObjectInitializer& ObjectInitializer);
};
