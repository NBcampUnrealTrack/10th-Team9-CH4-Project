#include "Monster/AI/BT/BTTask_BossBarrage.h"

#include "Monster/Boss/BossBase.h"
#include "Monster/Pattern/MonsterProjectile.h"
#include "Monster/AI/MonsterAIController.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

UBTTask_BossBarrage::UBTTask_BossBarrage()
{
	NodeName = TEXT("Boss Barrage");
	bCreateNodeInstance = true;
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_BossBarrage::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AIC = OwnerComp.GetAIOwner();
	ABossBase* Boss = AIC ? Cast<ABossBase>(AIC->GetPawn()) : nullptr;
	if (!Boss || !ProjectileClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Boss] Barrage 실패: Boss/ProjectileClass 확인"));
		return EBTNodeResult::Failed;
	}

	AIC->StopMovement();

	CachedBoss = Boss;
	CachedBB = OwnerComp.GetBlackboardComponent();
	Stage = EStage::WindUp;
	Elapsed = 0.f;
	ShotIndex = 0;

	FaceTarget();

	Boss->PlayCurrentPatternMontage();  // 테이블에 지정된 시전 동작 (없으면 무시)

	return EBTNodeResult::InProgress;
}

void UBTTask_BossBarrage::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	if (!CachedBoss.IsValid())
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	Elapsed += DeltaSeconds;

	switch (Stage)
	{
	case EStage::WindUp:
		FaceTarget();
		if (Elapsed >= StartDelay)
		{
			Stage = EStage::Gun;
			Elapsed = 0.f;
			ShotIndex = 0;
		}
		break;

	case EStage::Gun:
		// 쏠 시간이 된 만큼 발사 (프레임이 끊겨도 발 수가 빠지지 않게 while)
		while (ShotIndex < GunShots && Elapsed >= ShotIndex * GunInterval)
		{
			FireGunShot();
			++ShotIndex;
		}
		if (ShotIndex >= GunShots && Elapsed >= GunShots * GunInterval + GunToRingDelay)
		{
			Stage = EStage::Ring;
			Elapsed = 0.f;
			ShotIndex = 0;
		}
		break;

	case EStage::Ring:
		while (ShotIndex < RingCount && Elapsed >= ShotIndex * RingInterval)
		{
			FireRing(ShotIndex);
			++ShotIndex;
		}
		if (ShotIndex >= RingCount && Elapsed >= FMath::Max(0, RingCount - 1) * RingInterval + EndDelay)
		{
			FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
		}
		break;
	}
}

EBTNodeResult::Type UBTTask_BossBarrage::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 이미 날아가는 탄은 그대로 둠. (수명이 지나면 알아서 사라짐)
	return EBTNodeResult::Aborted;
}

void UBTTask_BossBarrage::FireGunShot()
{
	ABossBase* Boss = CachedBoss.Get();
	if (!Boss) return;

	FaceTarget();  // 매 발 다시 조준 → 플레이어가 움직여도 따라옴.

	const FVector Forward = Boss->GetActorForwardVector();   // ← 이 줄 복구

	// 총구: 보스 몸 바깥(캡슐 반지름) + 오프셋, 높이는 고정
	const float BodyRadius = Boss->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Muzzle = GetFireOrigin() + Forward * (BodyRadius + MuzzleForwardOffset);

	// 조준 방향에 ±GunSpread도 랜덤 흩뿌림.
	const FVector Dir = Forward.RotateAngleAxis(FMath::FRandRange(-GunSpread, GunSpread), FVector::UpVector);

	SpawnProjectile(Muzzle, Dir, GunSpeed, Boss->GetStats().AttackDamage * GunDamageMultiplier);
}

void UBTTask_BossBarrage::FireRing(int32 RingIndex)
{
	ABossBase* Boss = CachedBoss.Get();
	if (!Boss) return;

	const float Step = 360.f / RingBullets;
	// 홀수 번째 원은 반 칸(Step/2) 돌려서 쏜다 → 앞 원의 틈 자리에 탄이 옴.
	const float BaseYaw = Boss->GetActorRotation().Yaw + ((RingIndex % 2) ? Step * 0.5f : 0.f);
	const FVector Origin = GetFireOrigin();
	const float Damage = Boss->GetStats().AttackDamage * RingDamageMultiplier;

	for (int32 i = 0; i < RingBullets; ++i)
	{
		const FVector Dir = FRotator(0.f, BaseYaw + Step * i, 0.f).Vector();
		SpawnProjectile(Origin, Dir, RingSpeed, Damage);
	}
}

void UBTTask_BossBarrage::SpawnProjectile(const FVector& Location, const FVector& Direction, float Speed, float Damage)
{
	ABossBase* Boss = CachedBoss.Get();
	UWorld* World = Boss ? Boss->GetWorld() : nullptr;
	if (!World) return;

	FActorSpawnParameters Params;
	Params.Owner = Boss;
	Params.Instigator = Boss;  // 탄이 보스 자신을 무시하고, 데미지 주체가 보스가 되도록
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (AMonsterProjectile* Projectile = World->SpawnActor<AMonsterProjectile>(ProjectileClass, Location, Direction.Rotation(), Params))
	{
		Projectile->Fire(Direction, Speed, Damage);
	}
}

void UBTTask_BossBarrage::FaceTarget()
{
	ABossBase* Boss = CachedBoss.Get();
	AActor* Target = GetTarget();
	if (!Boss || !Target) return;

	FVector Dir = Target->GetActorLocation() - Boss->GetActorLocation();
	Dir.Z = 0.f;
	if (!Dir.IsNearlyZero())
	{
		Boss->SetActorRotation(Dir.Rotation());
	}
}

AActor* UBTTask_BossBarrage::GetTarget() const
{
	const UBlackboardComponent* BB = CachedBB.Get();
	return BB ? Cast<AActor>(BB->GetValueAsObject(AMonsterAIController::Key_TargetActor)) : nullptr;
}

FVector UBTTask_BossBarrage::GetFireOrigin() const
{
	const ABossBase* Boss = CachedBoss.Get();
	if (!Boss) return FVector::ZeroVector;

	// 캡슐 바닥(발밑) + 고정 높이 → 보스가 커져도 탄은 항상 같은 높이로 날아간다
	const float HalfHeight = Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector Origin = Boss->GetActorLocation();
	Origin.Z += -HalfHeight + ProjectileHeight;
	return Origin;
}