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

	// 1. 타겟 확인. 비어 있으면 "살아 있는" 플레이어로 채운다.
	AActor* Target = Cast<AActor>(BB->GetValueAsObject(AMonsterAIController::Key_TargetActor));
	APawn* Player = UGameplayStatics::GetPlayerPawn(Monster, 0);
	if (!Target && Player && Player->CanBeDamaged())
	{
		Target = Player;
		BB->SetValueAsObject(AMonsterAIController::Key_TargetActor, Target);
	}

	// 2. 타겟이 죽었으면(CanBeDamaged == false) 타겟을 비운다. → Move To가 실패해서 몬스터가 제자리에 멈춘다.
	//    (몬스터/플레이어 공통 규칙: 죽으면 SetCanBeDamaged(false))
	if (Target && !Target->CanBeDamaged())
	{
		Target = nullptr;
		BB->ClearValue(AMonsterAIController::Key_TargetActor);
	}

	// 3. 사거리 체크. 탑뷰라 Z를 무시한 2D 거리로 비교한다.
	const bool bInRange = Target && Monster->GetDistance2DTo(Target) <= Monster->GetStats().AttackRange;
	BB->SetValueAsBool(AMonsterAIController::Key_InAttackRange, bInRange);
}