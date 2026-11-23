#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AnimNotify_MonsterShoot.generated.h"

class AMonsterProjectile;

/*
 * 몬스터 원거리 공격 AnimNotify.
 * 공격 몽타주의 "쏘는 프레임"에 찍어두면, 그 순간 발사체를 타겟(플레이어) 방향으로 발사.
 *
 * - 근접의 MeleeHit 노티파이와 같은 역할 (때리는 대신 쏜다).
 * - Count > 1이면 SpreadAngle 안에 부채꼴로 여러 발 (샷건/산탄형 몬스터).
 * - 탄 높이는 바닥 + ProjectileHeight로 고정 → 몬스터 크기와 상관없이 플레이어 몸통 높이로 날아감.
 * - 몽타주 에디터 노티파이 트랙 우클릭 → Add Notify → "Monster Shoot"
*/
UCLASS(meta = (DisplayName = "Monster Shoot"))
class THELASTPAGE_API UAnimNotify_MonsterShoot : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

	virtual FString GetNotifyName_Implementation() const override { return TEXT("Shoot"); }

protected:
	// 쏠 발사체 BP
	UPROPERTY(EditAnywhere, Category = "Shoot")
	TSubclassOf<AMonsterProjectile> ProjectileClass;

	// 탄속(cm/s). 플레이어 이동속도(600)보다 약간 빠르게
	UPROPERTY(EditAnywhere, Category = "Shoot", meta = (ClampMin = "0"))
	float Speed = 800.f;

	// 스탯 AttackDamage에 곱할 배율
	UPROPERTY(EditAnywhere, Category = "Shoot")
	float DamageMultiplier = 1.f;

	// 한 번에 쏘는 발 수
	UPROPERTY(EditAnywhere, Category = "Shoot", meta = (ClampMin = "1"))
	int32 Count = 1;

	// 여러 발일 때 펼쳐지는 전체 각도(도). Count 1이면 무시
	UPROPERTY(EditAnywhere, Category = "Shoot", meta = (ClampMin = "0", ClampMax = "360"))
	float SpreadAngle = 30.f;

	// true면 타겟을 향해, false면 몬스터 정면으로
	UPROPERTY(EditAnywhere, Category = "Shoot")
	bool bAimAtTarget = true;

	// 몬스터 몸 바깥으로 얼마나 앞에서 나갈지(cm)
	UPROPERTY(EditAnywhere, Category = "Shoot", meta = (ClampMin = "0"))
	float ForwardOffset = 40.f;

	// 탄 높이(바닥 기준, cm)
	UPROPERTY(EditAnywhere, Category = "Shoot", meta = (ClampMin = "0"))
	float ProjectileHeight = 90.f;
};