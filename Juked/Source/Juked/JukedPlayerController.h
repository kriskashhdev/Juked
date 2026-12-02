// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "JukedPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;

/**
 *  Simple first person Player Controller
 *  Manages the input mapping context.
 *  Overrides the Player Camera Manager class.
 */
UCLASS(abstract, config="Game")
class JUKED_API AJukedPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:

	/** Constructor */
	AJukedPlayerController();

	/** Limits for the player's FOV setting */
	static constexpr float MinFieldOfView = 60.0f;
	static constexpr float MaxFieldOfView = 120.0f;

	/** Returns the player's base horizontal FOV */
	UFUNCTION(BlueprintPure, Category="Camera")
	float GetBaseFieldOfView() const { return FMath::Clamp(BaseFieldOfView, MinFieldOfView, MaxFieldOfView); }

	/** Sets the player's base horizontal FOV (clamped to 60-120) and saves it to config */
	UFUNCTION(BlueprintCallable, Category="Camera")
	void SetBaseFieldOfView(float NewFieldOfView);

	/** Console command: SetFieldOfView 110 */
	UFUNCTION(Exec)
	void SetFieldOfView(float NewFieldOfView);

protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Player's base horizontal FOV in degrees. Speed effects such as sprinting are added on top. */
	UPROPERTY(EditAnywhere, Config, Category="Camera", meta=(ClampMin=60, ClampMax=120, UIMin=60, UIMax=120, Units="deg"))
	float BaseFieldOfView = 90.0f;

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;
};
