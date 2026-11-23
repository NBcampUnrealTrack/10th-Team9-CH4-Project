#include "Monster/AI/MonsterAIController.h"

#include "Monster/MonsterBase.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Kismet/GameplayStatics.h"   // GetPlayerPawn

// Blackboard 키 이름 정의 (BB_Monster 에셋의 키 이름과 똑같이 맞춘다)
const FName AMonsterAIController::Key_TargetActor = TEXT("TargetActor");
const FName AMonsterAIController::Key_InAttackRange = TEXT("bInAttackRange");
const FName AMonsterAIController::Key_IsAttacking = TEXT("bIsAttacking");
const FName AMonsterAIController::Key_AttackInterval = TEXT("AttackInterval");
const FName AMonsterAIController::Key_BossPhase = TEXT("BossPhase");
const FName AMonsterAIController::Key_BossPattern = TEXT("BossPattern");

AMonsterAIController::AMonsterAIController()
{
	// 지금은 특별히 설정할 것이 없음.
	// 나중에 몬스터끼리 길막이 심하면 부모를 ADetourCrowdAIController로 바꾸는 것을 고려.
}

void AMonsterAIController::RestartAI()
{
	AMonsterBase* Monster = Cast<AMonsterBase>(GetPawn());
	if (!Monster || !Monster->GetBehaviorTree())
	{
		return;
	}

	// 멈춰 있던 BT를 처음부터 다시 실행
	RunBehaviorTree(Monster->GetBehaviorTree());

	// 이전 생에서 남은 값 초기화 (공격 중이었던 상태 등)
	if (UBlackboardComponent* BB = GetBlackboardComponent())
	{
		BB->SetValueAsObject(Key_TargetActor, UGameplayStatics::GetPlayerPawn(this, 0));
		BB->SetValueAsFloat(Key_AttackInterval, Monster->GetStats().AttackInterval);
		BB->SetValueAsBool(Key_InAttackRange, false);
		BB->SetValueAsBool(Key_IsAttacking, false);
	}
}

void AMonsterAIController::StopAI()
{
	StopMovement();
	if (BrainComponent)
	{
		BrainComponent->StopLogic(TEXT("Monster pooled or dead"));
	}
}

void AMonsterAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// 빙의한 폰이 우리 몬스터인지 확인
	AMonsterBase* Monster = Cast<AMonsterBase>(InPawn);
	if (!Monster)
	{
		return;
	}

	// 몬스터 BP에 BT가 지정되지 않았으면 경고만 남기고 아무것도 하지 않음. (가만히 서 있음)
	UBehaviorTree* BT = Monster->GetBehaviorTree();
	if (!BT)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: BehaviorTree is not set"), *Monster->GetName());
		return;
	}

	// BT 실행. BT 에셋에 연결된 Blackboard 에셋으로 Blackboard 컴포넌트도 자동으로 만들어짐.
	RunBehaviorTree(BT);

	// 타겟 등록. 싱글 플레이라 0번 플레이어 = 주인공.
	// ※ 레벨에 미리 배치한 몬스터는 플레이어보다 먼저 빙의할 수 있어서 여기서 nullptr일 수 있음.
	//    그래서 다음 단계의 BTService_UpdateTarget에서 비어 있으면 다시 채워줌.
	if (UBlackboardComponent* BB = GetBlackboardComponent())
	{
		// 타겟 등록 ...
		BB->SetValueAsObject(Key_TargetActor, UGameplayStatics::GetPlayerPawn(this, 0));

		// 공격 간격. 스탯은 MonsterBase::PostInitializeComponents에서 빙의보다 먼저 로드되어 있음.
		BB->SetValueAsFloat(Key_AttackInterval, Monster->GetStats().AttackInterval);
	}
}