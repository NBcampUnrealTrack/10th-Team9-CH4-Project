#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_BossSafeZone.generated.h"

class ABossBase;
class ATelegraphActor;

/*
 * 보스 패턴 ④ 안전지대.
 * 방 전체에 경고 → WarningTime 뒤 폭발. 작은 원형 안전지대 안에 있는 대상만 무사함.
 *
 * - 빨간 방 전체 원(DangerClass)과 안전지대 원(SafeClass)은 "표시 전용"(데미지 0).
 *   실제 판정은 이 Task가 폭발 순간에 직접 한다: 방 안 && 어느 안전지대에도 없음 → 데미지
 * - 안전지대 위치는 랜덤. 서로 MinSeparation 이상 떨어지고, 보스 근처(독 장판)와 방 가장자리는 피함.
*/
UCLASS()
class THELASTPAGE_API UBTTask_BossSafeZone : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_BossSafeZone();

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	// 방 전체 경고 (BP_Telegraph_Circle, 빨강)
	UPROPERTY(EditAnywhere, Category = "SafeZone")
	TSubclassOf<ATelegraphActor> DangerClass;

	// 안전지대 표시 (BP_Telegraph_Safe, 흰/하늘색)
	UPROPERTY(EditAnywhere, Category = "SafeZone")
	TSubclassOf<ATelegraphActor> SafeClass;

	// 안전지대 개수
	UPROPERTY(EditAnywhere, Category = "SafeZone", meta = (ClampMin = "1"))
	int32 SafeCount = 3;

	// 안전지대 반지름(cm)
	UPROPERTY(EditAnywhere, Category = "SafeZone", meta = (ClampMin = "50"))
	float SafeRadius = 250.f;

	// 안전지대끼리 최소 거리(중심 간, cm)
	UPROPERTY(EditAnywhere, Category = "SafeZone", meta = (ClampMin = "0"))
	float MinSeparation = 900.f;

	// 보스 중심에서 이 거리 안에는 안전지대를 만들지 않음 (독 장판 + 여유)
	UPROPERTY(EditAnywhere, Category = "SafeZone", meta = (ClampMin = "0"))
	float AvoidBossRadius = 600.f;

	// 방 가장자리 여유(cm). 안전지대가 벽/기둥에 걸치지 않게
	UPROPERTY(EditAnywhere, Category = "SafeZone", meta = (ClampMin = "0"))
	float EdgeMargin = 150.f;

	// 경고 → 폭발 시간(초). 가장 먼 안전지대까지 뛰어갈 수 있을 만큼
	UPROPERTY(EditAnywhere, Category = "SafeZone", meta = (ClampMin = "0.5"))
	float WarningTime = 3.f;

	// 스탯 AttackDamage에 곱할 배율 (전체 공격이라 크게)
	UPROPERTY(EditAnywhere, Category = "SafeZone")
	float DamageMultiplier = 3.f;

	// 폭발 후 Task 종료까지 여유(초)
	UPROPERTY(EditAnywhere, Category = "SafeZone", meta = (ClampMin = "0"))
	float EndDelay = 0.5f;

	// 폭발 순간 판정 범위를 디버그로 그릴지
	UPROPERTY(EditAnywhere, Category = "SafeZone")
	bool bDrawDebug = false;

private:
	// 안전지대 위치를 랜덤으로 고름. (월드 좌표, 바닥 높이)
	void PickSafeSpots();

	// 폭발: 방 안 && 안전지대 밖인 대상에게 데미지
	void Explode();

	TWeakObjectPtr<ABossBase> CachedBoss;
	TArray<TWeakObjectPtr<ATelegraphActor>> SpawnedTelegraphs;
	TArray<FVector> SafeSpots;
	float Elapsed = 0.f;
	bool bExploded = false;
};