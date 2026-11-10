#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_RotateToTarget.generated.h"

/*
 * 타겟(TargetActor) 방향으로 부드럽게 회전하는 Task.
 * 공격 전에 넣어서, 순간적으로 휙 도는 대신 자연스럽게 돌아보게 함. (탑뷰에서는 회전이 잘 보임)
 *
 * - 매 프레임 RotationSpeed만큼 회전 → 각도 차이가 AcceptableAngle 이하가 되면 성공
 * - MaxDuration이 지나면 각도와 상관없이 성공 처리 (끼임 등으로 영원히 안 끝나는 것 방지)
 * - 근접 / 원거리 / 보스 모두 재사용 가능
*/
UCLASS()
class THELASTPAGE_API UBTTask_RotateToTarget : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_RotateToTarget();

protected:
	// 시작 시 1회. 이미 타겟을 보고 있으면 바로 성공, 아니면 InProgress로 TickTask 시작.
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	// InProgress 동안 매 프레임 호출. 실제 회전은 여기서 함.
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	// 초당 회전 각도. 클수록 빨리 돔. (720 = 0.25초에 180도)
	UPROPERTY(EditAnywhere, Category = "Rotate") float RotationSpeed = 720.f;

	// 이 각도 이하로 차이가 줄면 "다 돌았다"로 판단
	UPROPERTY(EditAnywhere, Category = "Rotate") float AcceptableAngle = 10.f;

	// 최대 회전 시간(초). 이 시간이 지나면 강제로 끝냄.
	UPROPERTY(EditAnywhere, Category = "Rotate") float MaxDuration = 0.5f;

private:
	// 몬스터 → 타겟 수평 방향의 Yaw를 구한다. 타겟이 없으면 false.
	bool GetTargetYaw(UBehaviorTreeComponent& OwnerComp, float& OutYaw) const;

	// 회전 시작 후 경과 시간. bCreateNodeInstance = true라서 몬스터마다 따로 저장함.
	float Elapsed = 0.f;
};
