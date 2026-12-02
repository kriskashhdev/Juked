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
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A basic first person character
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

	/** Sprint Input Action (press again while sprinting for tactical sprint) */
	UPROPERTY(EditAnywhere, Category ="Input|Movement")
	UInputAction* MoveSprintAction;

	/** Crouch Input Action (slides while sprinting) */
	UPROPERTY(EditAnywhere, Category ="Input|Movement")
	UInputAction* MoveCrouchAction;

	/** Prone Input Action (dives while sprinting) */
	UPROPERTY(EditAnywhere, Category ="Input|Movement")
	UInputAction* MoveProneAction;

	/** Aim Down Sights Input Action (movement speed modifier) */
	UPROPERTY(EditAnywhere, Category ="Input|Movement")
	UInputAction* MoveADSAction;
	
public:
	AJukedCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:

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

	/** Sprint input pressed or released */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoSprint(bool bPressed);

	/** Crouch input pressed */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoCrouchToggle();

	/** Prone input pressed */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoProneToggle();

	/** Aim input pressed or released */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoADS(bool bPressed);

	void SprintStarted() { DoSprint(true); }
	void SprintCompleted() { DoSprint(false); }
	void ADSStarted() { DoADS(true); }
	void ADSCompleted() { DoADS(false); }

protected:

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;
	

public:

	/** Returns the first person mesh **/
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }

	/** Returns first person camera component **/
	UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent; }

	/** Returns the movement component as UJukedMovementComponent **/
	class UJukedMovementComponent* GetJukedMovement() const;

};

