#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_BossPull.generated.h"

class ABossBase;
class ATelegraphActor;
class UBlackboardComponent;

/*
 * 보스 패턴 ⑦ 끌어당기기.
 * 준비(보라 부채꼴 표시) → PullDuration 동안 부채꼴 안의 플레이어를 보스 쪽으로 당김 → 끝   // ← 주석 수정
 *
 * - 방향은 시작 순간 플레이어 쪽으로 고정. 옆으로 빠지면 탈출할 수 있음.                    // ← 주석 추가
 * - 당기는 속도(PullSpeed)는 플레이어 이동속도(600)보다 느리게 → 반대로 뛰어도 버틸 수 있음.
 * - 보스 발밑엔 상시 독 장판이 있어서, 끌려가면 독 데미지를 받음. (이 Task는 데미지를 주지 않음)
 * - 범위 표시는 부채꼴 텔레그래프를 데미지 0으로 재사용 (BP_Telegraph_Pull, 보라색)        // ← 주석 수정
*/
UCLASS()
class THELASTPAGE_API UBTTask_BossPull : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_BossPull();

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	// 범위 표시용 텔레그래프 (BP_Telegraph_Pull: 보라색 부채꼴, 데미지 0으로 사용)
	UPROPERTY(EditAnywhere, Category = "Pull")
	TSubclassOf<ATelegraphActor> FieldClass;

	// 당기는 범위 반지름(cm) = 부채꼴 길이
	UPROPERTY(EditAnywhere, Category = "Pull", meta = (ClampMin = "0"))
	float PullRadius = 1500.f;

	// ★ 새로 추가: 부채꼴 전체 각도(도). 좁을수록 옆으로 피하기 쉬움.
	UPROPERTY(EditAnywhere, Category = "Pull", meta = (ClampMin = "5", ClampMax = "360"))
	float PullAngle = 30.f;

	// 당기는 속도(cm/s). 플레이어 이동속도(600)보다 작아야 버틸 수 있음.
	UPROPERTY(EditAnywhere, Category = "Pull", meta = (ClampMin = "0"))
	float PullSpeed = 350.f;

	// 당기기 끝 무렵 속도(cm/s). PullSpeed에서 이 값까지 점점 세짐.
	UPROPERTY(EditAnywhere, Category = "Pull", meta = (ClampMin = "0"))
	float PullSpeedEnd = 700.f;

	// 시작 전 준비 시간(초). 보라 부채꼴만 보이고 아직 안 당김.
	UPROPERTY(EditAnywhere, Category = "Pull", meta = (ClampMin = "0"))
	float WindUp = 0.8f;

	// 당기는 시간(초)
	UPROPERTY(EditAnywhere, Category = "Pull", meta = (ClampMin = "0.1"))
	float PullDuration = 3.f;

	// 보스와 이 거리 안이면 더 안 당김 (중심에서 덜덜 떨리는 것 방지)
	UPROPERTY(EditAnywhere, Category = "Pull", meta = (ClampMin = "0"))
	float MinDistance = 150.f;

	// 끝난 뒤 여유(초)
	UPROPERTY(EditAnywhere, Category = "Pull", meta = (ClampMin = "0"))
	float EndDelay = 0.3f;

private:
	TWeakObjectPtr<ABossBase> CachedBoss;
	TWeakObjectPtr<UBlackboardComponent> CachedBB;
	TWeakObjectPtr<ATelegraphActor> Field;
	float Elapsed = 0.f;
};