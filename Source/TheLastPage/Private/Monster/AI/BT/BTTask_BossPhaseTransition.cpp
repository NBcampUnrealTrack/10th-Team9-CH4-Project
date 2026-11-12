#include "Monster/AI/BT/BTTask_BossPhaseTransition.h"

#include "Monster/Boss/BossBase.h"
#include "AIController.h"
#include "Animation/AnimMontage.h"

UBTTask_BossPhaseTransition::UBTTask_BossPhaseTransition()
{
	NodeName = TEXT("Boss Phase Transition");
	bCreateNodeInstance = true;
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_BossPhaseTransition::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AIC = OwnerComp.GetAIOwner();
	ABossBase* Boss = AIC ? Cast<ABossBase>(AIC->GetPawn()) : nullptr;
	if (!Boss || Boss->GetPhase() != EBossPhase::Transition)
	{
		return EBTNodeResult::Failed;
	}

	AIC->StopMovement();
	Boss->StopCastMontage(0.2f);  // 시전 중이던 몽타주(몸+낫)가 있으면 정리

	CachedBoss = Boss;
	Elapsed = 0.f;
	bSwapped = false;

	// 몽타주 재생. 성공하면 그 길이만큼, 실패하면 FallbackDuration만큼 진행
	Duration = FallbackDuration;
	if (TransitionMontage)
	{
		const float Length = Boss->PlayAnimMontage(TransitionMontage);
		if (Length > 0.f)
		{
			Duration = Length;
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[Boss] 변신 시작 (%.2f초)"), Duration);
	return EBTNodeResult::InProgress;
}

void UBTTask_BossPhaseTransition::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	ABossBase* Boss = CachedBoss.Get();
	if (!Boss)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	Elapsed += DeltaSeconds;

	// 1. 무기 교체 시점
	if (!bSwapped && Elapsed >= SwapTime)
	{
		Boss->SetScytheEquipped(true);
		bSwapped = true;
	}

	// 2. 몽타주 끝 → 2페이즈 확정
	if (Elapsed >= Duration)
	{
		// FinishPhaseTransition 안에서도 낫으로 바꾸지만, 순서를 확실히 하기 위해 한 번 더
		if (!bSwapped)
		{
			Boss->SetScytheEquipped(true);
			bSwapped = true;
		}
		Boss->FinishPhaseTransition();  // Phase2 (HP가 1이면 Phase3) → BB 갱신 → BT가 다음 가지로
		UE_LOG(LogTemp, Log, TEXT("[Boss] 변신 완료"));
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

EBTNodeResult::Type UBTTask_BossPhaseTransition::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 변신 중 취소는 보통 사망(DebugKill)뿐. 몽타주만 멈춤.
	if (ABossBase* Boss = CachedBoss.Get())
	{
		if (TransitionMontage)
		{
			Boss->StopAnimMontage(TransitionMontage);
		}
	}
	return EBTNodeResult::Aborted;
}