// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"
#include "TheLastPageCharacter.generated.h"

/**
 *  A controllable top-down perspective character
 */
UENUM()
enum class EPlayerSkill : uint8
{
	Heal,
	AreaAttack,
	SingleAttack,
	WideAttack,
};

UCLASS(abstract)
class ATheLastPageCharacter : public ACharacter
{
	GENERATED_BODY()

private:

	/** Top down camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	class UCameraComponent* TopDownCameraComponent;

	/** Camera boom positioning the camera above the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	class USpringArmComponent* CameraBoom;

	struct FSkillDefaults
	{
		float EffectAmount;
		float MPCost;
		float CooldownSeconds;
	};

	static constexpr float MaxHP = 1000.0f;
	static constexpr float MaxMP = 200.0f;

	static constexpr float BasicAttackDamage = 50.0f;
	static constexpr float BasicAttackInterval = 0.5f;
	static constexpr float BasicAttackMPCost = 5.0f;

	static constexpr float HPRegenDelay = 8.0f;
	static constexpr float RegenInterval = 1.0f;
	static constexpr float HPRegenAmount = 10.0f;
	static constexpr float MPRegenAmount = 5.0f;

	static constexpr FSkillDefaults SkillDefaults[] = {
		{250.0f, 30.0f, 2.0f}, // Q 15.0f
		{ 80.0f, 20.0f, 2.0f}, // W 4.0f
		{220.0f, 30.0f, 2.0f}, // E  7.0f
		{180.0f, 60.0f, 2.0f}  // R 18.0f
	};

	float CurrentHP = MaxHP;
	float CurrentMP = MaxMP;

	double NextBasicAttackTime = 0.0;
	double NextSkillUseTimes[UE_ARRAY_COUNT(SkillDefaults)] = {};

	FTimerHandle HPRegenTimerHandle;
	FTimerHandle MPRegenTimerHandle;

	void RegenerateHP();
	void RegenerateMP();
	bool IsAttackTargetValid(const AActor* Target) const;

	bool TryCommitAction(
		float MPCost,
		float CooldownSeconds,
		double& NextUseTime
	);

public:

	/** Constructor */
	ATheLastPageCharacter();

	/** Initialization */
	virtual void BeginPlay() override;

	/** Update */
	virtual void Tick(float DeltaSeconds) override;

	/** Returns the camera component **/
	FORCEINLINE class UCameraComponent* GetTopDownCameraComponent() const { return TopDownCameraComponent; }

	/** Returns the Camera Boom component **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	virtual float TakeDamage(
		float DamageAmount, 
		const FDamageEvent& DamageEvent,
		AController* EventInstigator,
		AActor* DamageCauser
	) override;

	UFUNCTION(BlueprintPure, Category = "Combat|Stats")
	float GetCurrentHP() const { return CurrentHP; }

	UFUNCTION(BlueprintPure, Category = "Combat|Stats")
	float GetMaxHP() const { return MaxHP; }

	UFUNCTION(BlueprintPure, Category = "Combat|Stats")
	float GetCurrentMP() const { return CurrentMP; }

	UFUNCTION(BlueprintPure, Category = "Combat|Stats")
	float GetMaxMP() const { return MaxMP; }

	UFUNCTION(BlueprintCallable, Category = "Combat")
	bool TryBasicAttack(FVector AimLocation);

	UFUNCTION(BlueprintCallable, Category = "Combat")
	bool TryUseSkill(EPlayerSkill Skill, const TArray<AActor*>& Targets);
};

