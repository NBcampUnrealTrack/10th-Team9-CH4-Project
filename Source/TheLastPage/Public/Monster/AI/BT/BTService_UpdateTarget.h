#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BTService_UpdateTarget.generated.h"

/*
 * 주기적으로(기본 0.2초) 타겟 상태를 갱신하는 Service.
 * BT의 Selector 같은 컴포짓 노드 위에 붙여서 사용함.
 *
 * 하는 일:
 *   1. TargetActor가 비어 있으면 플레이어를 다시 채움. (배치 몬스터가 플레이어보다 먼저 빙의한 경우 대비)
 *   2. 타겟과의 2D 거리를 재서 bInAttackRange를 갱신함.
 *
 * 매 프레임이 아니라 Interval 간격으로만 도는 이유:
 *   몬스터가 여러 마리일 때 매 프레임 거리 계산은 낭비. 0.2초면 체감 차이가 없음.
*/
UCLASS()
class THELASTPAGE_API UBTService_UpdateTarget : public UBTService
{
	GENERATED_BODY()

public:
	UBTService_UpdateTarget();

protected:
	// Interval마다 호출된다.
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};
