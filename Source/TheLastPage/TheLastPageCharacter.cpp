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
#include "Kismet/KismetSystemLibrary.h"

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
        // 사망 후 추가 피해를 차단하고 몬스터 AI의 공격 중단 판정에 사용함.
        SetCanBeDamaged(false);

        GetWorldTimerManager().ClearTimer(HPRegenTimerHandle);
        GetWorldTimerManager().ClearTimer(MPRegenTimerHandle);

        // 사망 상태 정리를 마친 후 외부에 알림
        OnHPChanged.Broadcast(CurrentHP, MaxHP);
        OnPlayerDied.Broadcast();

        return AppliedDamage;
    }

    // 살아 있다면 변경된 HP만 알림
    OnHPChanged.Broadcast(CurrentHP, MaxHP);

    // 같은 핸들을 재설정해 마지막 피격부터 8초를 다시 셈.
    GetWorldTimerManager().SetTimer(
        HPRegenTimerHandle, this, &ATheLastPageCharacter::RegenerateHP,
        RegenInterval, true, HPRegenDelay
    );

    return AppliedDamage;
}

void ATheLastPageCharacter::RegenerateHP()
{
    if (CurrentHP <= 0.0f)
    {
        return;
    }

    const float PreviousHP = CurrentHP;

    CurrentHP = FMath::Min(CurrentHP + HPRegenAmount, MaxHP);

    if (CurrentHP >= MaxHP)
    {
        GetWorldTimerManager().ClearTimer(HPRegenTimerHandle);
    }

    // 이전 값과 비교하므로 실제로 HP가 바뀐 경우에만 알림을 보냄
    if (CurrentHP != PreviousHP)
    {
        OnHPChanged.Broadcast(CurrentHP, MaxHP);
    }
}

void ATheLastPageCharacter::RegenerateMP()
{
    if (CurrentHP <= 0.0f)
    {
        return;
    }

    const float PreviousMP = CurrentMP;

    //최대 MP에 도달했다면 타이머가 실행되더라도 같은 값을 계속 알리지 않음
    CurrentMP = FMath::Min(CurrentMP + MPRegenAmount, MaxMP);

    if (CurrentMP != PreviousMP)
    {
        OnMPChanged.Broadcast(CurrentMP, MaxMP);
    }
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

    const float PreviousMP = CurrentMP;

    CurrentMP -= MPCost;
    NextUseTime = CurrentTime + CooldownSeconds;

    if (CurrentMP != PreviousMP)
    {
        OnMPChanged.Broadcast(CurrentMP, MaxMP);
    }

    return true;
}

bool ATheLastPageCharacter::TryBasicAttack(FVector AimLocation)
{
    // 높이 차이는 무시하고 커서 방향을 구한다.
    FVector AttackDirection = AimLocation - GetActorLocation();
    AttackDirection.Z = 0.0f;

    if (!AttackDirection.Normalize())
    {
        return false;
    }

    // 몬스터가 없어도 공격 비용과 공격 간격을 적용한다.
    if (!TryCommitAction(
        BasicAttackMPCost,
        BasicAttackInterval,
        NextBasicAttackTime))
    {
        return false;
    }

    // 기존 이동을 멈춰 이동 방향으로 다시 회전하는 것을 방지한다.
    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        PC->StopMovement();
    }

    GetCharacterMovement()->StopMovementImmediately();

    // 커서 방향으로 캐릭터의 좌우 회전만 변경한다.
    SetActorRotation(
        FRotator(0.0f, AttackDirection.Rotation().Yaw, 0.0f)
    );

    // 캐릭터 앞쪽의 짧은 구간을 구체로 검사한다.
    const float TraceRadius = 40.0f;
    const FVector Start =
        GetActorLocation() + AttackDirection * 90.0f;
    const FVector End =
        GetActorLocation() + AttackDirection * 150.0f;

    TArray<AActor*> ActorsToIgnore;
    ActorsToIgnore.Add(this);

    FHitResult Hit;

    const bool bHit = UKismetSystemLibrary::SphereTraceSingle(
        this,
        Start,
        End,
        TraceRadius,
        UEngineTypes::ConvertToTraceType(ECC_Visibility),
        false,
        ActorsToIgnore,
        EDrawDebugTrace::ForDuration,
        Hit,
        true,
        FLinearColor::Red,
        FLinearColor::Green,
        0.5f
    );

    // 범위 내에서 처음 충돌한 대상 하나에게만 데미지를 준다.
    if (bHit && IsAttackTargetValid(Hit.GetActor()))
    {
        UGameplayStatics::ApplyDamage(
            Hit.GetActor(),
            BasicAttackDamage,
            GetController(),
            this,
            nullptr
        );
    }

    // 맞은 대상이 없어도 공격 자체는 성공이다.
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

        // MP 소모와 쿨타임 저장이 완료된 시점
        OnSkillCooldownStarted.Broadcast(
            Skill,
            Defaults.CooldownSeconds,
            NextUseTime
        );

        CurrentHP = FMath::Min(
            CurrentHP + Defaults.EffectAmount,
            MaxHP
        );

        if (CurrentHP >= MaxHP)
        {
            GetWorldTimerManager().ClearTimer(HPRegenTimerHandle);
        }

        OnHPChanged.Broadcast(CurrentHP, MaxHP);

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

    // 대상 유무와 관계없이 MP와 쿨타임을 확인하고 스킬을 사용한다.
    if (!TryCommitAction(
        Defaults.MPCost,
        Defaults.CooldownSeconds,
        NextUseTime))
    {
        return false;
    }

    OnSkillCooldownStarted.Broadcast(
        Skill,
        Defaults.CooldownSeconds,
        NextUseTime
    );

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