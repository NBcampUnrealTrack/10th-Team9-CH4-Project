// Copyright Epic Games, Inc. All Rights Reserved.

#include "TheLastPageCharacter.h"
#include "UObject/ConstructorHelpers.h"
#include "Camera/CameraComponent.h"
#include "Components/DecalComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/Material.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

ATheLastPageCharacter::ATheLastPageCharacter()
{
	// Set size for player capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	// Don't rotate character to camera direction
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 640.f, 0.f);
	GetCharacterMovement()->bConstrainToPlane = true;
	GetCharacterMovement()->bSnapToPlaneAtStart = true;

	// Create the camera boom component
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));

	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetUsingAbsoluteRotation(true);
	CameraBoom->TargetArmLength = 800.f;
	CameraBoom->SetRelativeRotation(FRotator(-60.f, 0.f, 0.f));
	CameraBoom->bDoCollisionTest = false;

	// Create the camera component
	TopDownCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("TopDownCamera"));

	TopDownCameraComponent->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	TopDownCameraComponent->bUsePawnControlRotation = false;

	// Activate ticking in order to update the cursor every frame.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void ATheLastPageCharacter::BeginPlay()
{
	Super::BeginPlay();

	// MP는 피격 여부와 관계없이 일정한 간격으로 회복함.
	GetWorldTimerManager().SetTimer(
		MPRegenTimerHandle, this, &ATheLastPageCharacter::RegenerateMP,
		RegenInterval, true
	);
}

void ATheLastPageCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

	// stub
}

float ATheLastPageCharacter::TakeDamage(
    float DamageAmount,
    const FDamageEvent& DamageEvent,
    AController* EventInstigator,
    AActor* DamageCauser
)
{
    if (CurrentHP <= 0.0f || DamageAmount <= 0.0f || !CanBeDamaged())
    {
        return 0.0f;
    }

    const float ActualDamage = Super::TakeDamage(
        DamageAmount, DamageEvent, EventInstigator, DamageCauser
    );
    const float AppliedDamage = FMath::Clamp(ActualDamage, 0.0f, CurrentHP);
    if (AppliedDamage <= 0.0f)
    {
        return 0.0f;
    }

    CurrentHP -= AppliedDamage;
    if (CurrentHP <= 0.0f)
    {
        GetWorldTimerManager().ClearTimer(HPRegenTimerHandle);
        GetWorldTimerManager().ClearTimer(MPRegenTimerHandle);
        return AppliedDamage;
    }

    // 같은 핸들을 재설정해 마지막 피격부터 8초를 다시 셈.
    GetWorldTimerManager().SetTimer(
        HPRegenTimerHandle, this, &ATheLastPageCharacter::RegenerateHP,
        RegenInterval, true, HPRegenDelay
    );

    return AppliedDamage;
}

void ATheLastPageCharacter::RegenerateHP()
{
    CurrentHP = FMath::Min(CurrentHP + HPRegenAmount, MaxHP);
    if (CurrentHP >= MaxHP)
    {
        GetWorldTimerManager().ClearTimer(HPRegenTimerHandle);
    }
}

void ATheLastPageCharacter::RegenerateMP()
{
    CurrentMP = FMath::Min(CurrentMP + MPRegenAmount, MaxMP);
}

bool ATheLastPageCharacter::IsAttackTargetValid(const AActor* Target) const
{
    return IsValid(Target) && Target != this && Target->CanBeDamaged();
}

bool ATheLastPageCharacter::TryCommitAction(
    float MPCost,
    float CooldownSeconds,
    double& NextUseTime
)
{
    const UWorld* World = GetWorld();
    if (World == nullptr || CurrentHP <= 0.0f || CurrentMP < MPCost)
    {
        return false;
    }

    const double CurrentTime = World->GetTimeSeconds();
    if (CurrentTime < NextUseTime)
    {
        return false;
    }

    CurrentMP -= MPCost;
    NextUseTime = CurrentTime + CooldownSeconds;
    return true;
}

bool ATheLastPageCharacter::TryBasicAttack(AActor* Target)
{
    if (!IsAttackTargetValid(Target) ||
        !TryCommitAction(BasicAttackMPCost, BasicAttackInterval, NextBasicAttackTime))
    {
        return false;
    }

    UGameplayStatics::ApplyDamage(
        Target, BasicAttackDamage, GetController(), this, nullptr
    );
    return true;
}

bool ATheLastPageCharacter::TryUseSkill(
    EPlayerSkill Skill,
    const TArray<AActor*>& Targets
)
{
    const int32 SkillIndex = static_cast<int32>(Skill);
    if (SkillIndex < 0 || SkillIndex >= UE_ARRAY_COUNT(SkillDefaults))
    {
        return false;
    }

    const FSkillDefaults& Defaults = SkillDefaults[SkillIndex];
    double& NextUseTime = NextSkillUseTimes[SkillIndex];

    if (Skill == EPlayerSkill::Heal)
    {
        if (CurrentHP >= MaxHP ||
            !TryCommitAction(Defaults.MPCost, Defaults.CooldownSeconds, NextUseTime))
        {
            return false;
        }

        CurrentHP = FMath::Min(CurrentHP + Defaults.EffectAmount, MaxHP);
        if (CurrentHP >= MaxHP)
        {
            GetWorldTimerManager().ClearTimer(HPRegenTimerHandle);
        }

        return true;
    }

    // 범위 판정에서 같은 적이 여러 번 들어와도 한 번만 피해를 줌.
    TArray<AActor*> ValidTargets;
    for (AActor* Target : Targets)
    {
        if (!IsAttackTargetValid(Target))
        {
            continue;
        }

        ValidTargets.AddUnique(Target);
        if (Skill == EPlayerSkill::SingleAttack)
        {
            break;
        }
    }

    if (ValidTargets.IsEmpty() ||
        !TryCommitAction(Defaults.MPCost, Defaults.CooldownSeconds, NextUseTime))
    {
        return false;
    }

    for (AActor* Target : ValidTargets)
    {
        // 앞선 피해 처리에서 다른 대상이 제거됐을 수 있음.
        if (IsAttackTargetValid(Target))
        {
            UGameplayStatics::ApplyDamage(
                Target, Defaults.EffectAmount, GetController(), this, nullptr
            );
        }
    }

    return true;
}