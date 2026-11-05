#include "Monster/AI/BT/BTService_UpdateTarget.h"

#include "Monster/MonsterBase.h"
#include "Monster/AI/MonsterAIController.h"   // Blackboard 키 이름 상수
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Kismet/GameplayStatics.h"

UBTService_UpdateTarget::UBTService_UpdateTarget()
{
	NodeName = TEXT("Update Target");  // BT 에디터에 보이는 이름
	Interval = 0.2f;                   // 0.2초마다 TickNode 호출
	RandomDeviation = 0.05f;           // ±0.05초 랜덤. 여러 마리가 같은 프레임에 몰려서 계산하는 걸 분산
}

void UBTService_UpdateTarget::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

	// 필요한 것들 가져오기: 컨트롤러 → 몬스터, Blackboard
	AAIController* AIC = OwnerComp.GetAIOwner();
	AMonsterBase* Monster = AIC ? Cast<AMonsterBase>(AIC->GetPawn()) : nullptr;
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	if (!Monster || !BB || Monster->IsDead())
	{
		return;
	}

	// 1. 타겟이 비어 있으면 플레이어로 다시 채움.
	AActor* Target = Cast<AActor>(BB->GetValueAsObject(AMonsterAIController::Key_TargetActor));
	if (!Target)
	{
		Target = UGameplayStatics::GetPlayerPawn(Monster, 0);
		BB->SetValueAsObject(AMonsterAIController::Key_TargetActor, Target);
	}

	// 2. 사거리 체크. 탑뷰라 Z를 무시한 2D 거리로 비교함.
	const bool bInRange = Target && Monster->GetDistance2DTo(Target) <= Monster->GetStats().AttackRange;
	BB->SetValueAsBool(AMonsterAIController::Key_InAttackRange, bInRange);
}