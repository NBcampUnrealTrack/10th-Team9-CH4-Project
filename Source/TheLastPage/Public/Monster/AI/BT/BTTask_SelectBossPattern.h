#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_SelectBossPattern.generated.h"

/*
 * 보스 패턴 선택 Task.
 * 보스의 SelectNextPattern()으로 패턴을 하나 뽑아서 Blackboard의 BossPattern 키에 사용.
 *
 * - 실제 선택 규칙(페이즈/가중치/쿨타임/연속 방지)은 ABossBase에 있다. 이 Task는 결과를 BB에 옮기기만 됨.
 * - BT에서는 이 Task 다음에 "BossPattern == 줄무늬" 같은 Decorator가 붙은 패턴 Task들이 옴.
 * - 뽑을 패턴이 없으면(전부 쿨타임 등) Failed → 그 사이 BT는 다른 가지(이동/대기)로 감.
*/
UCLASS()
class THELASTPAGE_API UBTTask_SelectBossPattern : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_SelectBossPattern();

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};