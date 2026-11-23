#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_MeleeAttack.generated.h"

class UBehaviorTreeComponent;
class UAnimMontage;
class AMonsterBase;

/**
 * 근접 공격 Task.
 * 흐름: 이동 멈춤 → 타겟 방향으로 회전 → 공격 몽타주 재생 → 몽타주가 끝날 때까지 대기(InProgress) → 성공
 *
 * - 실제 데미지는 이 Task가 아니라, 몽타주에 찍힌 AnimNotify(Monster Melee Hit)가 줌.
 *   → 휘두르는 프레임과 판정 타이밍이 정확히 맞음.
 * - 몽타주 재생 시간 동안 끝나지 않는 Task라서 "Latent Task"라고 부름.
 *   ExecuteTask에서 InProgress를 반환하고, 나중에 FinishLatentTask로 끝을 알림.
 */
UCLASS()
class THELASTPAGE_API UBTTask_MeleeAttack : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_MeleeAttack();

protected:
	// Task 시작 시 호출. 몽타주를 재생하고 InProgress를 반환함.
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	// Task가 중간에 취소될 때 호출. (몬스터 사망, 상위 Decorator의 Abort 등) 몽타주를 멈춤.
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

private:
	// 공격 몽타주가 끝나면(정상 종료 or 다른 몽타주에 끊김) 호출됨.
	void OnMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	// 몽타주 종료 시 콜백에서 쓰기 위해 저장해 두는 값들.
	// bCreateNodeInstance = true라서 몬스터마다 이 Task 객체가 따로 만들어지므로 멤버 변수에 저장해도 안전함.
	// TWeakObjectPtr: 대상이 삭제되면 자동으로 nullptr이 되는 안전한 포인터 (죽은 몬스터 참조 방지)
	TWeakObjectPtr<UBehaviorTreeComponent> CachedOwnerComp;
	TWeakObjectPtr<AMonsterBase> CachedMonster;

	// Task 진행 중 여부. Abort 이후 늦게 들어온 몽타주 종료 콜백을 무시하기 위해 사용.
	bool bIsRunning = false;
};
