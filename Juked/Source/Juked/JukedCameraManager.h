// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "JukedCameraManager.generated.h"

/**
 *  Basic First Person camera manager.
 *  Limits min/max look pitch.
 */
UCLASS()
class AJukedCameraManager : public APlayerCameraManager
{
	GENERATED_BODY()
	
public:

	/** Constructor */
	AJukedCameraManager();

protected:

	/** Adds the character's movement camera roll (wall running, sliding) */
	virtual void UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime) override;
};
