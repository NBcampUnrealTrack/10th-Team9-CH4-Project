#include "Monster/AI/BT/BTTask_BossChase.h"

#include "Monster/AI/MonsterAIController.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"

UBTTask_BossChase::UBTTask_BossChase()
{
	NodeName = TEXT("Boss Chase");
	bCreateNodeInstance = true;
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_BossChase::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	if (!OwnerComp.GetAIOwner())
	{
		return EBTNodeResult::Failed;
	}

	Elapsed = 0.f;
	RepathTimer = 0.f;
	MoveToTarget(OwnerComp);

	return EBTNodeResult::InProgress;
}

void UBTTask_BossChase::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Elapsed += DeltaSeconds;
	RepathTimer += DeltaSeconds;

	// 시간 끝 → 멈추고 성공 (도착 못 했어도 성공. 다음 패턴으로 넘어가야 하니까)
	if (Elapsed >= Duration)
	{
		if (AAIController* AIC = OwnerComp.GetAIOwner())
		{
			AIC->StopMovement();
		}
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
		return;
	}

	// 일정 간격으로 목적지 갱신 (플레이어가 움직이니까)
	if (RepathTimer >= RepathInterval)
	{
		RepathTimer = 0.f;
		MoveToTarget(OwnerComp);
	}
}

EBTNodeResult::Type UBTTask_BossChase::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 변신/자폭으로 끊기면 바로 멈춤
	if (AAIController* AIC = OwnerComp.GetAIOwner())
	{
		AIC->StopMovement();
	}
	return EBTNodeResult::Aborted;
}

void UBTTask_BossChase::MoveToTarget(UBehaviorTreeComponent& OwnerComp)
{
	AAIController* AIC = OwnerComp.GetAIOwner();
	const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	AActor* Target = BB ? Cast<AActor>(BB->GetValueAsObject(AMonsterAIController::Key_TargetActor)) : nullptr;
	if (!AIC || !Target)
	{
		return;
	}

	// NavMesh 경로로 이동. 이미 AcceptableRadius 안이면 이동하지 않음
	AIC->MoveToActor(Target, AcceptableRadius);
}