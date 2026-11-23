#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_BossSelfDestruct.generated.h"

class ABossBase;
class ATelegraphActor;

/*
 * 보스 패턴 ⑥ 자폭 (3페이즈 발악기). BossPhase == Phase3일 때 실행.
 * 보스 중심에 거대한 원형 경고 → ChargeTime 뒤 폭발(원 안이면 큰 데미지) → 보스 사망
 *
 * - 폭발 판정은 원형 텔레그래프가 함. (보스 자신과 다른 몬스터는 텔레그래프가 알아서 제외)
 * - 데미지는 플레이어 체력 기준의 고정값(FixedDamage). 0 이하면 AttackDamage × DamageMultiplier.
 * - 범위는 BossArena가 있으면 방 반지름 × RadiusRatio, 없으면 FallbackRadius.
*/
UCLASS()
class THELASTPAGE_API UBTTask_BossSelfDestruct : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_BossSelfDestruct();

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	// 폭발 범위 표시 + 판정 (BP_Telegraph_Circle, 빨강)
	UPROPERTY(EditAnywhere, Category = "SelfDestruct")
	TSubclassOf<ATelegraphActor> TelegraphClass;

	// 경고 → 폭발까지(초). 가장자리까지 도망갈 수 있을 만큼
	UPROPERTY(EditAnywhere, Category = "SelfDestruct", meta = (ClampMin = "0.5"))
	float ChargeTime = 4.5f;

	// 폭발 반지름 = 방 반지름 × 이 값
	UPROPERTY(EditAnywhere, Category = "SelfDestruct", meta = (ClampMin = "0.1", ClampMax = "1.5"))
	float RadiusRatio = 0.7f;

	// BossArena가 없을 때 쓸 반지름(cm)
	UPROPERTY(EditAnywhere, Category = "SelfDestruct", meta = (ClampMin = "100"))
	float FallbackRadius = 1500.f;

	// 고정 데미지 (플레이어 체력 1000 기준 즉사급). 0 이하면 스탯 × 배율 사용
	UPROPERTY(EditAnywhere, Category = "SelfDestruct")
	float FixedDamage = 750.f;

	UPROPERTY(EditAnywhere, Category = "SelfDestruct")
	float DamageMultiplier = 5.f;

	// 폭발 후 보스가 죽기까지(초). 폭발이 먼저 보이고 쓰러지게
	UPROPERTY(EditAnywhere, Category = "SelfDestruct", meta = (ClampMin = "0"))
	float DeathDelay = 0.5f;

private:
	TWeakObjectPtr<ABossBase> CachedBoss;
	TWeakObjectPtr<ATelegraphActor> Telegraph;
	float Elapsed = 0.f;
	bool bFinished = false;
};
