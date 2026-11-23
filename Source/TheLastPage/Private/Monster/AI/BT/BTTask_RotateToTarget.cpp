#include "Monster/AI/BT/BTTask_RotateToTarget.h"

#include "Monster/MonsterBase.h"
#include "Monster/AI/MonsterAIController.h"   // Blackboard 키 이름 상수
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"

UBTTask_RotateToTarget::UBTTask_RotateToTarget()
{
	NodeName = TEXT("Rotate To Target");

	bNotifyTick = true;          // TickTask를 쓰겠다고 알림 (안 켜면 TickTask가 안 불림)
	bCreateNodeInstance = true;  // Elapsed를 몬스터마다 따로 저장하기 위해
}

bool UBTTask_RotateToTarget::GetTargetYaw(UBehaviorTreeComponent& OwnerComp, float& OutYaw) const
{
	AAIController* AIC = OwnerComp.GetAIOwner();
	APawn* Pawn = AIC ? AIC->GetPawn() : nullptr;
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	AActor* Target = BB ? Cast<AActor>(BB->GetValueAsObject(AMonsterAIController::Key_TargetActor)) : nullptr;
	if (!Pawn || !Target)
	{
		return false;
	}

	FVector Dir = Target->GetActorLocation() - Pawn->GetActorLocation();
	Dir.Z = 0.f;  // 수평 방향만
	if (Dir.IsNearlyZero())
	{
		return false;
	}

	OutYaw = Dir.Rotation().Yaw;
	return true;
}

EBTNodeResult::Type UBTTask_RotateToTarget::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AIC = OwnerComp.GetAIOwner();
	AMonsterBase* Monster = AIC ? Cast<AMonsterBase>(AIC->GetPawn()) : nullptr;
	if (!Monster || Monster->IsDead())
	{
		return EBTNodeResult::Failed;
	}

	float TargetYaw = 0.f;
	if (!GetTargetYaw(OwnerComp, TargetYaw))
	{
		return EBTNodeResult::Failed;
	}

	// 이미 거의 보고 있으면 회전 없이 바로 성공
	const float Delta = FMath::FindDeltaAngleDegrees(Monster->GetActorRotation().Yaw, TargetYaw);
	if (FMath::Abs(Delta) <= AcceptableAngle)
	{
		return EBTNodeResult::Succeeded;
	}

	// 이동을 멈추고 회전 시작. 실제 회전은 TickTask에서.
	AIC->StopMovement();
	Elapsed = 0.f;
	return EBTNodeResult::InProgress;
}

void UBTTask_RotateToTarget::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	AAIController* AIC = OwnerComp.GetAIOwner();
	AMonsterBase* Monster = AIC ? Cast<AMonsterBase>(AIC->GetPawn()) : nullptr;

	float TargetYaw = 0.f;
	if (!Monster || Monster->IsDead() || !GetTargetYaw(OwnerComp, TargetYaw))
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	// 현재 회전 → 목표 회전으로 "일정한 속도"로 다가감. (RInterpConstantTo: 초당 RotationSpeed도)
	const FRotator Current = Monster->GetActorRotation();
	const FRotator Goal(0.f, TargetYaw, 0.f);
	Monster->SetActorRotation(FMath::RInterpConstantTo(Current, Goal, DeltaSeconds, RotationSpeed));

	// 다 돌았거나, 최대 시간을 넘기면 성공
	Elapsed += DeltaSeconds;
	const float Remaining = FMath::Abs(FMath::FindDeltaAngleDegrees(Monster->GetActorRotation().Yaw, TargetYaw));
	if (Remaining <= AcceptableAngle || Elapsed >= MaxDuration)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}