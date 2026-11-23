#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_BossPizza.generated.h"

class ABossBase;
class ATelegraphActor;

/*
 * 보스 패턴 ③ 피자.
 * 원형 방을 방 중심 기준 90° 부채꼴 4조각(동/북/서/남)으로 나누고, 한 조각씩 차례로 경고 → 폭발.
 * 경고가 SliceInterval 간격으로 겹쳐 진행되므로, 이미 터진 조각으로 피하는 것이 정답.
 *
 * - 순서: bAllowRandomOrder면 50% 확률로 완전 랜덤, 아니면 시계/반시계 방향으로 돔. (시작 조각은 랜덤)
 * - 방 크기/중심은 BossArena에서 가져옴. (Arena가 없으면 Failed)
 * - 조각 하나 = 부채꼴 텔레그래프 하나 (TelegraphClass = BP_Telegraph_Sector)
*/
UCLASS()
class THELASTPAGE_API UBTTask_BossPizza : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_BossPizza();

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	// 조각에 쓸 부채꼴 텔레그래프 BP (BP_Telegraph_Sector, 빨강)
	UPROPERTY(EditAnywhere, Category = "Pizza")
	TSubclassOf<ATelegraphActor> TelegraphClass;

	// 조각 하나의 경고 → 폭발 시간(초)
	UPROPERTY(EditAnywhere, Category = "Pizza", meta = (ClampMin = "0.1"))
	float WarningTime = 1.2f;

	// 다음 조각 경고가 시작되기까지 간격(초). WarningTime보다 짧으면 경고가 겹침.
	UPROPERTY(EditAnywhere, Category = "Pizza", meta = (ClampMin = "0.05"))
	float SliceInterval = 0.6f;

	// true면 50% 확률로 완전 랜덤 순서 (false면 항상 시계/반시계로 돈다)
	UPROPERTY(EditAnywhere, Category = "Pizza")
	bool bAllowRandomOrder = true;

	// 스탯 AttackDamage에 곱할 배율
	UPROPERTY(EditAnywhere, Category = "Pizza")
	float DamageMultiplier = 1.5f;

	// 마지막 폭발 후 Task 종료까지 여유(초)
	UPROPERTY(EditAnywhere, Category = "Pizza", meta = (ClampMin = "0"))
	float EndDelay = 0.3f;

private:
	static constexpr int32 SliceCount = 4;  // 동/북/서/남

	// Order[SliceIndex]번째 조각을 생성
	void SpawnSlice(int32 SliceIndex);

	TWeakObjectPtr<ABossBase> CachedBoss;
	TArray<TWeakObjectPtr<ATelegraphActor>> SpawnedTelegraphs;  // Abort 시 지우기 위해 기록
	TArray<int32> Order;     // 터질 조각 순서 (0=동, 1=북, 2=서, 3=남 기준의 방향 인덱스)
	float Elapsed = 0.f;
	int32 NextSlice = 0;
};
