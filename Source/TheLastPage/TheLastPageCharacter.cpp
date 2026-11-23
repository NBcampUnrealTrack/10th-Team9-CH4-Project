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
#include "Engine/OverlapResult.h"
#include "Interaction/CorruptionObject.h"
#include "Monster/MonsterBase.h"
#include "TheLastPageGameInstance.h"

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

bool ATheLastPageCharacter::TryBeginSkillHold(EPlayerSkill Skill)
{
    const bool bSupportsHold =
        Skill == EPlayerSkill::AreaAttack ||
        Skill == EPlayerSkill::SingleAttack ||
        Skill == EPlayerSkill::WideAttack;

    if (!bSupportsHold || HeldSkill.IsSet())
    {
        return false;
    }

    HeldSkill = Skill;
    return true;
}

bool ATheLastPageCharacter::IsHoldingSkill(EPlayerSkill Skill) const
{
    return HeldSkill.IsSet() && HeldSkill.GetValue() == Skill;
}

void ATheLastPageCharacter::EndSkillHold(EPlayerSkill Skill)
{
    // 잠금을 건 스킬의 입력이 끝났을 때만 잠금을 해제합니다.
    if (IsHoldingSkill(Skill))
    {
        HeldSkill.Reset();
    }
}

bool ATheLastPageCharacter::TryBasicAttack(FVector AimLocation)
{
    if (HeldSkill.IsSet())
    {
        return false;
    }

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

    // 커서 방향의 전방 부채꼴에 들어온 몬스터와 오염 오브젝트를 찾는다.
    constexpr float AttackRadius = 240.0f;
    constexpr float MinForwardDot = 0.25f; // 공격 방향 좌우 60도
    const FVector AttackOrigin = GetActorLocation();
    const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(BasicAttack), false, this);
    const FCollisionObjectQueryParams ObjectParams(FCollisionObjectQueryParams::AllObjects);

    TArray<FOverlapResult> Overlaps;
    GetWorld()->OverlapMultiByObjectType(
        Overlaps,
        AttackOrigin,
        FQuat::Identity,
        ObjectParams,
        FCollisionShape::MakeSphere(AttackRadius),
        QueryParams
    );

    // 충돌 컴포넌트가 여러 개인 대상도 공격 한 번에 피해를 한 번만 받는다.
    TSet<AActor*> HitActors;
    for (const FOverlapResult& Overlap : Overlaps)
    {
        AActor* Target = Overlap.GetActor();
        if (!IsAttackTargetValid(Target) || HitActors.Contains(Target))
        {
            continue;
        }

        if (!Target->IsA<AMonsterBase>() && !Target->IsA<ACorruptionObject>())
        {
            continue;
        }

        const FVector ToTarget = Target->GetActorLocation() - AttackOrigin;
        if (FVector::DotProduct(AttackDirection, ToTarget.GetSafeNormal2D()) < MinForwardDot)
        {
            continue;
        }

        HitActors.Add(Target);
        UGameplayStatics::ApplyDamage(Target, BasicAttackDamage, GetController(), this, nullptr);
    }

    // 맞은 대상이 없어도 공격 자체는 성공이다.
    return true;
}

float ATheLastPageCharacter::GetSkillEffectAmount(EPlayerSkill Skill) const
{
    const int32 SkillIndex = static_cast<int32>(Skill);
    if (SkillIndex < 0 || SkillIndex >= UE_ARRAY_COUNT(SkillDefaults))
    {
        return 0.0f;
    }

    const UTheLastPageGameInstance* GameInstance =
        Cast<UTheLastPageGameInstance>(GetGameInstance());

    const int32 UpgradeLevel = GameInstance
        ? FMath::Clamp(GameInstance->GetSkillUpgradeLevel(Skill), 0, 5)
        : 0;

    constexpr float BonusPerLevel = 0.20f;
    const float BaseEffectAmount = SkillDefaults[SkillIndex].EffectAmount;

    return BaseEffectAmount * (1.0f + UpgradeLevel * BonusPerLevel);
}

bool ATheLastPageCharacter::TryUseSkill(
    EPlayerSkill Skill,
    const TArray<AActor*>& Targets
)
{
    if (HeldSkill.IsSet() && !IsHoldingSkill(Skill))
    {
        return false;
    }

    const int32 SkillIndex = static_cast<int32>(Skill);
    if (SkillIndex < 0 || SkillIndex >= UE_ARRAY_COUNT(SkillDefaults))
    {
        return false;
    }

    const UTheLastPageGameInstance* GameInstance =
        Cast<UTheLastPageGameInstance>(GetGameInstance());

    if (!GameInstance || !GameInstance->IsSkillUnlocked(Skill))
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
            CurrentHP + GetSkillEffectAmount(Skill),
            MaxHP
        );

        if (CurrentHP >= MaxHP)
        {
            GetWorldTimerManager().ClearTimer(HPRegenTimerHandle);
        }

        OnHPChanged.Broadcast(CurrentHP, MaxHP);

        return true;
    }

    // 이전 사용의 타격이나 취소 처리가 끝나기 전에는
    // 같은 스킬의 새로운 사용으로 대기 상태를 덮어쓰지 않는다.
    if (bSkillHitPending[SkillIndex])
    {
        return false;
    }

    // 대상이 없어도 MP와 쿨타임 조건을 만족하면 사용할 수 있다.
    if (!TryCommitAction(
        Defaults.MPCost,
        Defaults.CooldownSeconds,
        NextUseTime))
    {
        return false;
    }

    // 여기서는 데미지를 주지 않고 실제 타격 신호를 기다린다.
    bSkillHitPending[SkillIndex] = true;

    OnSkillCooldownStarted.Broadcast(
        Skill,
        Defaults.CooldownSeconds,
        NextUseTime
    );

    return true;
}

void ATheLastPageCharacter::ResolveSkillHit(
    EPlayerSkill Skill,
    const TArray<AActor*>& Targets
)
{
    const int32 SkillIndex = static_cast<int32>(Skill);

    if (SkillIndex < 0 ||
        SkillIndex >= UE_ARRAY_COUNT(SkillDefaults) ||
        Skill == EPlayerSkill::Heal)
    {
        return;
    }

    // 사용에 성공한 스킬만 타격할 수 있다.
    if (!bSkillHitPending[SkillIndex])
    {
        return;
    }

    // 노티파이가 중복 호출되어도 한 번만 처리한다.
    // 대상이 없어도 이번 타격 기회는 소비한다.
    bSkillHitPending[SkillIndex] = false;

    if (CurrentHP <= 0.0f)
    {
        return;
    }

    const float Damage = GetSkillEffectAmount(Skill);

    // 같은 대상이 배열에 여러 번 들어와도 한 번만 공격한다.
    TArray<AActor*> ValidTargets;

    for (AActor* Target : Targets)
    {
        if (!IsAttackTargetValid(Target))
        {
            continue;
        }

        ValidTargets.AddUnique(Target);

        // E 스킬은 유효한 대상 한 명만 공격한다.
        if (Skill == EPlayerSkill::SingleAttack)
        {
            break;
        }
    }

    for (AActor* Target : ValidTargets)
    {
        // 앞선 데미지 처리 도중 다른 대상이 제거될 수 있어 재확인한다.
        if (!IsAttackTargetValid(Target))
        {
            continue;
        }

        UGameplayStatics::ApplyDamage(
            Target,
            Damage,
            GetController(),
            this,
            nullptr
        );
    }
}

void ATheLastPageCharacter::CancelSkillHit(EPlayerSkill Skill)
{
    const int32 SkillIndex = static_cast<int32>(Skill);

    if (SkillIndex < 0 ||
        SkillIndex >= UE_ARRAY_COUNT(SkillDefaults))
    {
        return;
    }

    // MP와 쿨타임은 유지하고, 남아 있는 타격 대기만 해제한다.
    bSkillHitPending[SkillIndex] = false;
}

void ATheLastPageCharacter::ResolveSingleAttack(
    const TArray<AActor*>& Targets
)
{
    ResolveSkillHit(EPlayerSkill::SingleAttack, Targets);
}

void ATheLastPageCharacter::CancelSingleAttack()
{
    CancelSkillHit(EPlayerSkill::SingleAttack);
}