#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "MonsterAIController.generated.h"

/*
 * 모든 몬스터(일반 / 정예 / 보스)가 공통으로 쓰는 AI Controller.
 *
 * 하는 일은 딱 두 가지:
 *   1. 몬스터에 빙의(Possess)하면, 그 몬스터에 지정된 Behavior Tree를 실행.
 *   2. Blackboard에 타겟(플레이어)을 넣어줌.
 *
 * 어떤 BT를 돌릴지는 컨트롤러가 아니라 "몬스터 BP"에서 정함. (AMonsterBase::BehaviorTree)
 * → 컨트롤러는 하나만 두고, 근접/원거리/보스는 BT 에셋만 바꿔 끼우면 됨.
*/
UCLASS()
class THELASTPAGE_API AMonsterAIController : public AAIController
{
	GENERATED_BODY()

public:
	AMonsterAIController();

	// Blackboard 키 이름. BB 에셋의 키 이름과 글자 하나까지 똑같아야 함.
	// 문자열을 코드 여기저기 직접 쓰면 오타가 나기 쉬워서 상수로 모아둠.
	static const FName Key_TargetActor;    // Object  : 쫓아갈 대상 (플레이어)
	static const FName Key_InAttackRange;  // Bool    : 타겟이 공격 사거리 안인지
	static const FName Key_IsAttacking;    // Bool    : 공격 동작 중인지
	static const FName Key_AttackInterval; // Float   : 공격 후 대기 시간 (Wait Blackboard Time에서 사용)
	static const FName Key_BossPhase;      // Enum    : 보스 현재 페이즈 (보스 전용)
	static const FName Key_BossPattern;    // Enum(EBossPattern) : 이번에 쓸 패턴 (보스 전용)

	// 풀에서 다시 꺼낼 때: BT를 처음부터 다시 실행하고 BB 값을 초기화
	void RestartAI();

	// 풀로 돌아갈 때 / 풀 몬스터가 죽을 때: BT와 이동만 멈춤 (컨트롤러는 삭제하지 않음)
	void StopAI();

protected:
	/*
	 * 몬스터에 빙의할 때 1회 호출.
	 * - 몬스터 BP에 지정된 BT를 실행함. (BT에 연결된 Blackboard도 같이 초기화됨)
	 * - 플레이어를 TargetActor로 등록함.
	*/
	virtual void OnPossess(APawn* InPawn) override;

};