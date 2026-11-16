#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_BossChase.generated.h"

/*
 * 보스 추적 (패턴 사이 휴식 시간에 사용).
 * Duration 동안 타겟(플레이어) 쪽으로 이동하고, 시간이 끝나면 멈추고 성공.
 *
 * - 기본 Move To는 도착할 때까지 안 끝나서, 느린 보스는 패턴을 못 쓰게 된다. → 시간 제한 버전.
 * - AcceptableRadius 안이면 더 다가가지 않고 그 자리에서 남은 시간을 보냄.
 * - 이동 속도는 CharacterMovement의 MaxWalkSpeed (페이즈별로 BossBase가 바꿔줌)
*/
UCLASS()
class THELASTPAGE_API UBTTask_BossChase : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_BossChase();

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	// 쫓아가는 시간(초) = 패턴 사이 휴식 시간
	UPROPERTY(EditAnywhere, Category = "Chase", meta = (ClampMin = "0.1"))
	float Duration = 2.f;

	// 타겟과 이 거리 안이면 더 다가가지 않음(cm). 독 장판 안에 플레이어를 두려면 장판 반지름 정도
	UPROPERTY(EditAnywhere, Category = "Chase", meta = (ClampMin = "0"))
	float AcceptableRadius = 300.f;

	// 이동 중 목적지를 다시 잡는 간격(초). 플레이어가 움직여도 따라가게
	UPROPERTY(EditAnywhere, Category = "Chase", meta = (ClampMin = "0.1"))
	float RepathInterval = 0.5f;

private:
	void MoveToTarget(UBehaviorTreeComponent& OwnerComp);

	float Elapsed = 0.f;
	float RepathTimer = 0.f;
};