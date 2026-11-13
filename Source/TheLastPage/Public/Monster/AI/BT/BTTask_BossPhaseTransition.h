#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_BossPhaseTransition.generated.h"

class ABossBase;
class UAnimMontage;

/*
 * 보스 2페이즈 변신 Task. (BossPhase == Transition일 때 실행)
 * 흐름: 변신 몽타주 재생 → SwapTime에 지팡이→낫 교체 → 몽타주 끝 → FinishPhaseTransition()(Phase2 확정)
 *
 * - Transition 동안 보스는 무적이다. (ABossBase::IsInvincible)
 * - 몽타주가 비어 있어도 FallbackDuration 뒤에 변신은 끝냄 (애니메이션 없이도 진행이 막히지 않게)
*/
UCLASS()
class THELASTPAGE_API UBTTask_BossPhaseTransition : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_BossPhaseTransition();

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	// 변신 몽타주 (AM_Phase2_Enter)
	UPROPERTY(EditAnywhere, Category = "Transition")
	TObjectPtr<UAnimMontage> TransitionMontage;

	// 몽타주 시작 후 지팡이를 낫으로 바꾸는 시점(초). 애니메이션에서 손이 무기를 바꿔 쥐는 순간에 맞춤.
	UPROPERTY(EditAnywhere, Category = "Transition", meta = (ClampMin = "0"))
	float SwapTime = 0.9f;

	// 몽타주가 없거나 재생 실패했을 때 대신 기다릴 시간(초)
	UPROPERTY(EditAnywhere, Category = "Transition", meta = (ClampMin = "0"))
	float FallbackDuration = 1.5f;

private:
	TWeakObjectPtr<ABossBase> CachedBoss;
	float Elapsed = 0.f;
	float Duration = 0.f;     // 이번 변신이 끝나는 시간 (몽타주 길이)
	bool bSwapped = false;    // 무기 교체를 이미 했는지
};
