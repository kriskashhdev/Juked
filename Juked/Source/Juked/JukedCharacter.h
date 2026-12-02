// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "JukedCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UJukedCharacterMovementComponent;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A basic first person character
 *  with sprinting, crouching, sliding, diving and wall running
 */
UCLASS(abstract)
class AJukedCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Pawn mesh: first person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* FirstPersonMesh;

	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FirstPersonCameraComponent;

protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* MouseLookAction;

	/** Sprint Input Action. If left empty, a default one bound to Left Shift / Left Stick click is created at runtime. */
	UPROPERTY(EditAnywhere, Category ="Input|Movement")
	UInputAction* SprintInputAction;

	/** Crouch / Slide Input Action. If left empty, a default one bound to Left Ctrl, C / Gamepad B is created at runtime. */
	UPROPERTY(EditAnywhere, Category ="Input|Movement")
	UInputAction* CrouchInputAction;

	/** Dive Input Action. If left empty, a default one bound to Left Alt, V / Right Stick click is created at runtime. */
	UPROPERTY(EditAnywhere, Category ="Input|Movement")
	UInputAction* DiveInputAction;

	/** If false, sprint/crouch/slide/dive/wall run are disabled for this character */
	UPROPERTY(EditAnywhere, Category="Movement")
	bool bEnableAdvancedMovement = true;

	/** If true, the crouch input toggles crouching instead of being held */
	UPROPERTY(EditAnywhere, Category="Movement")
	bool bToggleCrouch = false;

	/** If true, the sprint input toggles sprinting instead of being held */
	UPROPERTY(EditAnywhere, Category="Movement")
	bool bToggleSprint = false;

	/** FOV used when there's no Juked player controller providing the player's setting */
	UPROPERTY(EditAnywhere, Category="Camera|FOV", meta=(ClampMin=60, ClampMax=120, Units="deg"))
	float DefaultFieldOfView = 90.0f;

	/** FOV added when moving at full sprint speed */
	UPROPERTY(EditAnywhere, Category="Camera|FOV", meta=(ClampMin=0, ClampMax=40, Units="deg"))
	float SprintFOVBoost = 10.0f;

	/** FOV added at HighSpeedFOVSpeed and above (slides, dives, wall runs) */
	UPROPERTY(EditAnywhere, Category="Camera|FOV", meta=(ClampMin=0, ClampMax=40, Units="deg"))
	float HighSpeedFOVBoost = 16.0f;

	/** Speed at which HighSpeedFOVBoost is fully applied */
	UPROPERTY(EditAnywhere, Category="Camera|FOV", meta=(ClampMin=0, Units="cm/s"))
	float HighSpeedFOVSpeed = 1600.0f;

	/** The final FOV, including speed boosts, never goes above this */
	UPROPERTY(EditAnywhere, Category="Camera|FOV", meta=(ClampMin=60, ClampMax=170, Units="deg"))
	float AbsoluteMaxFieldOfView = 140.0f;

	/** How quickly the FOV blends toward its target */
	UPROPERTY(EditAnywhere, Category="Camera|FOV", meta=(ClampMin=0))
	float FOVInterpSpeed = 8.0f;

	/** How far the camera drops while crouched or sliding */
	UPROPERTY(EditAnywhere, Category="Camera|Crouch", meta=(ClampMin=0, Units="cm"))
	float CrouchCameraDrop = 65.0f;

	/** How quickly the camera moves to its crouched / standing height */
	UPROPERTY(EditAnywhere, Category="Camera|Crouch", meta=(ClampMin=0))
	float CrouchCameraInterpSpeed = 12.0f;

	/** Camera roll while wall running. Positive tilts away from the wall. */
	UPROPERTY(EditAnywhere, Category="Camera|Wall Run", meta=(ClampMin=-45, ClampMax=45, Units="deg"))
	float WallRunCameraTilt = 12.0f;

	/** Camera roll while sliding */
	UPROPERTY(EditAnywhere, Category="Camera|Slide", meta=(ClampMin=-45, ClampMax=45, Units="deg"))
	float SlideCameraTilt = 4.0f;

	/** How quickly the camera roll blends */
	UPROPERTY(EditAnywhere, Category="Camera|Wall Run", meta=(ClampMin=0))
	float CameraTiltInterpSpeed = 10.0f;

public:
	AJukedCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

	/** Adds / removes the default movement mapping context as controllers change */
	virtual void NotifyControllerChanged() override;

	/** Called from Input Actions for movement input */
	void MoveInput(const FInputActionValue& Value);

	/** Called from Input Actions for looking input */
	void LookInput(const FInputActionValue& Value);

	/** Handles aim inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAim(float Yaw, float Pitch);

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles jump start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

	/** Handles sprint start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoSprintStart();

	/** Handles sprint end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoSprintEnd();

	/** Handles crouch / slide start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoCrouchStart();

	/** Handles crouch / slide end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoCrouchEnd();

	/** Handles dive inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoDive();

protected:

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

	/** Creates runtime input actions and a mapping context for any movement actions not assigned in the editor */
	void CreateDefaultMovementInput();

	/** Updates FOV, crouch camera height and camera roll */
	void UpdateCamera(float DeltaSeconds);

	/** Player's base FOV setting */
	float GetBaseFieldOfView() const;

	/** Runtime mapping context for default movement keys */
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> DefaultMovementMappingContext;

	/** First person mesh offset at BeginPlay, before crouch adjustments */
	FVector FirstPersonMeshBaseLocation = FVector::ZeroVector;

	float CurrentCrouchCameraOffset = 0.0f;
	float CurrentCameraRoll = 0.0f;
	bool bSprintToggled = false;
	bool bCrouchToggled = false;

public:

	/** Returns the first person mesh **/
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }

	/** Returns first person camera component **/
	UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent; }

	/** Returns the movement component with the advanced movement features */
	UFUNCTION(BlueprintPure, Category="Movement")
	UJukedCharacterMovementComponent* GetJukedMovement() const;

	/** Extra roll applied to the view by the camera manager */
	float GetCameraRollOffset() const { return CurrentCameraRoll; }
};
