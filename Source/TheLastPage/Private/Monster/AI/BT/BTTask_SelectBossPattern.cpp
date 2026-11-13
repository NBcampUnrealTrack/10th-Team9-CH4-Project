#include "Monster/AI/BT/BTTask_SelectBossPattern.h"

#include "Monster/Boss/BossBase.h"
#include "Monster/AI/MonsterAIController.h"   // Blackboard 키 이름 상수
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"

UBTTask_SelectBossPattern::UBTTask_SelectBossPattern()
{
	NodeName = TEXT("Select Boss Pattern");  // BT 에디터에 보이는 이름
}

EBTNodeResult::Type UBTTask_SelectBossPattern::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AIC = OwnerComp.GetAIOwner();
	ABossBase* Boss = AIC ? Cast<ABossBase>(AIC->GetPawn()) : nullptr;
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	if (!Boss || !BB)
	{
		// 보스가 아닌 몬스터 BT에 잘못 넣은 경우 등
		return EBTNodeResult::Failed;  
	}

	const EBossPattern Pattern = Boss->SelectNextPattern();

	// None이어도 일단 BB에 사용. → 이전 패턴 값이 남아서 그 패턴이 또 실행되는 걸 막기 위해.
	BB->SetValueAsEnum(AMonsterAIController::Key_BossPattern, static_cast<uint8>(Pattern));

	return Pattern == EBossPattern::None ? EBTNodeResult::Failed : EBTNodeResult::Succeeded;
}