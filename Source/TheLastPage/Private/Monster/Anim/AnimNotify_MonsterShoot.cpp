#include "Monster/Anim/AnimNotify_MonsterShoot.h"

#include "Monster/MonsterBase.h"
#include "Monster/Pattern/MonsterProjectile.h"
#include "Monster/AI/MonsterAIController.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

void UAnimNotify_MonsterShoot::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	// 몽타주 미리보기에서도 호출되므로, 진짜 몬스터일 때만
	AMonsterBase* Monster = MeshComp ? Cast<AMonsterBase>(MeshComp->GetOwner()) : nullptr;
	if (!Monster || Monster->IsDead() || !ProjectileClass)
	{
		return;
	}

	UWorld* World = Monster->GetWorld();
	if (!World)
	{
		return;
	}

	// 1. 기준 방향: 타겟 쪽 (없으면 정면)
	FVector AimDir = Monster->GetActorForwardVector();
	if (bAimAtTarget)
	{
		if (const AAIController* AIC = Cast<AAIController>(Monster->GetController()))
		{
			if (const UBlackboardComponent* BB = AIC->GetBlackboardComponent())
			{
				if (const AActor* Target = Cast<AActor>(BB->GetValueAsObject(AMonsterAIController::Key_TargetActor)))
				{
					FVector ToTarget = Target->GetActorLocation() - Monster->GetActorLocation();
					ToTarget.Z = 0.f;
					if (!ToTarget.IsNearlyZero())
					{
						AimDir = ToTarget.GetSafeNormal();
					}
				}
			}
		}
	}
	AimDir.Z = 0.f;
	AimDir.Normalize();

	// 2. 발사 위치: 몸 바깥 앞 + 바닥 기준 고정 높이
	const UCapsuleComponent* Capsule = Monster->GetCapsuleComponent();
	FVector Origin = Monster->GetActorLocation() + AimDir * (Capsule->GetScaledCapsuleRadius() + ForwardOffset);
	Origin.Z = Monster->GetActorLocation().Z - Capsule->GetScaledCapsuleHalfHeight() + ProjectileHeight;

	// 3. 발사 (여러 발이면 SpreadAngle 안에 고르게 펼침)
	const float Damage = Monster->GetStats().AttackDamage * DamageMultiplier;

	FActorSpawnParameters Params;
	Params.Owner = Monster;
	Params.Instigator = Monster;  // 탄이 쏜 몬스터를 무시하고, 데미지 주체가 몬스터가 되도록
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (int32 i = 0; i < Count; ++i)
	{
		// Count 1 → 0°, Count 3 / Spread 30 → -15°, 0°, +15°
		const float Angle = (Count > 1) ? (-SpreadAngle * 0.5f + SpreadAngle * i / (Count - 1)) : 0.f;
		const FVector Dir = AimDir.RotateAngleAxis(Angle, FVector::UpVector);

		if (AMonsterProjectile* Projectile = World->SpawnActor<AMonsterProjectile>(ProjectileClass, Origin, Dir.Rotation(), Params))
		{
			Projectile->Fire(Dir, Speed, Damage);
		}
	}
}