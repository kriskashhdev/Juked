// Copyright Epic Games, Inc. All Rights Reserved.


#include "JukedCameraManager.h"
#include "JukedCharacter.h"

AJukedCameraManager::AJukedCameraManager()
{
	// set the min/max pitch
	ViewPitchMin = -70.0f;
	ViewPitchMax = 80.0f;
}

void AJukedCameraManager::UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime)
{
	Super::UpdateViewTarget(OutVT, DeltaTime);

	if (const AJukedCharacter* Character = Cast<AJukedCharacter>(OutVT.Target))
	{
		OutVT.POV.Rotation.Roll += Character->GetCameraRollOffset();
	}
}
