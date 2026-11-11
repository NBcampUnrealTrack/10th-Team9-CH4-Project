#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_BossStripes.generated.h"

class ABossBase;
class ATelegraphActor;

/*
 * 보스 패턴 ⑤ 줄무늬.
 * 원형 방을 BandCount개의 띠로 나누고, 짝수 띠 → 홀수 띠 → ... 순서로 번갈아 터뜨림.
 * 방향(가로/세로)은 실행할 때마다 랜덤.
 *
 * - 방 크기는 보스의 BossArena에서 가져옴. (Arena가 없으면 Failed)
 * - 띠 하나 = 직사각형 텔레그래프 하나 (TelegraphClass = BP_Telegraph_Rect)
 * - 숫자는 전부 BT 디테일에서 조절. 블링크가 들어오면 WarningTime/WaveInterval을 줄이면 됨.
*/
UCLASS()
class THELASTPAGE_API UBTTask_BossStripes : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_BossStripes();

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	// 띠에 쓸 텔레그래프 BP (BP_Telegraph_Rect)
	UPROPERTY(EditAnywhere, Category = "Stripes")
	TSubclassOf<ATelegraphActor> TelegraphClass;

	// 방 지름을 몇 개의 띠로 나눌지 (짝수 권장)
	UPROPERTY(EditAnywhere, Category = "Stripes", meta = (ClampMin = "2"))
	int32 BandCount = 6;

	// 몇 번 터뜨릴지 (2 = 짝수 띠 → 홀수 띠)
	UPROPERTY(EditAnywhere, Category = "Stripes", meta = (ClampMin = "1"))
	int32 WaveCount = 2;

	// 경고 표시 → 폭발까지 시간(초)
	UPROPERTY(EditAnywhere, Category = "Stripes", meta = (ClampMin = "0.1"))
	float WarningTime = 1.5f;

	// 웨이브 사이 간격(초). WarningTime과 같으면 "앞 웨이브가 터지는 순간 다음 경고 시작"
	UPROPERTY(EditAnywhere, Category = "Stripes", meta = (ClampMin = "0.1"))
	float WaveInterval = 1.5f;

	// 마지막 폭발 후 Task가 끝나기까지 여유(초)
	UPROPERTY(EditAnywhere, Category = "Stripes", meta = (ClampMin = "0"))
	float EndDelay = 0.3f;

	// 스탯 AttackDamage에 곱할 배율
	UPROPERTY(EditAnywhere, Category = "Stripes")
	float DamageMultiplier = 1.f;

private:
	// WaveIndex번째 웨이브의 띠들을 생성함. (짝수 웨이브 = 0,2,4번 띠 / 홀수 웨이브 = 1,3,5번 띠)
	void SpawnWave(int32 WaveIndex);

	// 이번 실행 동안의 상태 (bCreateNodeInstance = true라 보스마다 따로 있음)
	TWeakObjectPtr<ABossBase> CachedBoss;
	TArray<TWeakObjectPtr<ATelegraphActor>> SpawnedTelegraphs;  // Abort 시 지우기 위해 기록
	FRotator BandRotation;   // 띠 방향 (X = 띠 길이 방향)
	float Elapsed = 0.f;
	int32 NextWave = 0;
};