#include "Monster/AI/BT/BTTask_MeleeAttack.h"

#include "Monster/MonsterBase.h"
#include "Monster/AI/MonsterAIController.h"   // Blackboard 키 이름 상수
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

UBTTask_MeleeAttack::UBTTask_MeleeAttack()
{
	NodeName = TEXT("Melee Attack");  // BT 에디터에 보이는 이름

	// 기본적으로 BT Task 객체는 같은 BT를 쓰는 모든 몬스터가 "하나를 공유"함.
	// 이 Task는 몽타주 종료 콜백 때문에 몬스터별 정보를 멤버에 저장해야 하므로,
	// 몬스터(BT 인스턴스)마다 Task 객체를 따로 만들도록 설정함.
	bCreateNodeInstance = true;
}

EBTNodeResult::Type UBTTask_MeleeAttack::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 필요한 것들 가져오기
	AAIController* AIC = OwnerComp.GetAIOwner();
	AMonsterBase* Monster = AIC ? Cast<AMonsterBase>(AIC->GetPawn()) : nullptr;
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	if (!Monster || !BB || Monster->IsDead())
	{
		return EBTNodeResult::Failed;
	}

	UAnimMontage* Montage = Monster->PickAttackMontage();  // 후보 중 랜덤 (없으면 기본)
	UAnimInstance* Anim = Monster->GetMesh() ? Monster->GetMesh()->GetAnimInstance() : nullptr;
	if (!Montage || !Anim)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: AttackMontage or AnimInstance is missing"), *Monster->GetName());
		return EBTNodeResult::Failed;
	}

	// 1. 이동 멈춤 (MoveTo가 남긴 이동이 있으면 미끄러지면서 공격하게 됨)
	AIC->StopMovement();

	// 2. 공격 직전에 타겟 방향으로 한 번만 회전. 공격 중에는 다시 돌지 않음.
	//    → 탑뷰에서 플레이어가 옆으로 빠지면 피할 수 있게 하기 위함.
	//    (지금은 즉시 회전. 어색하면 나중에 짧게 보간하는 방식으로 바꿈)
	if (AActor* Target = Cast<AActor>(BB->GetValueAsObject(AMonsterAIController::Key_TargetActor)))
	{
		FVector Dir = Target->GetActorLocation() - Monster->GetActorLocation();
		Dir.Z = 0.f;  // 위아래로 기울어지지 않게 수평 방향만
		if (!Dir.IsNearlyZero())
		{
			Monster->SetActorRotation(Dir.Rotation());
		}
	}

	// 3. 공격 몽타주 재생. 반환값(재생 길이)이 0이면 재생 실패.
	if (Monster->PlayAnimMontage(Montage) <= 0.f)
	{
		return EBTNodeResult::Failed;
	}

	// 4. 몽타주 종료 콜백 등록 + 상태 저장
	CachedOwnerComp = &OwnerComp;
	CachedMonster = Monster;
	bIsRunning = true;
	BB->SetValueAsBool(AMonsterAIController::Key_IsAttacking, true);

	FOnMontageEnded EndDelegate;
	EndDelegate.BindUObject(this, &UBTTask_MeleeAttack::OnMontageEnded);
	Anim->Montage_SetEndDelegate(EndDelegate, Montage);

	// 5. 아직 안 끝났다고 BT에 알림. 몽타주가 끝나면 OnMontageEnded에서 FinishLatentTask 호출.
	return EBTNodeResult::InProgress;
}

void UBTTask_MeleeAttack::OnMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	// 이미 Abort된 뒤에 들어온 콜백이면 무시
	if (!bIsRunning)
	{
		return;
	}
	bIsRunning = false;

	UBehaviorTreeComponent* OwnerComp = CachedOwnerComp.Get();
	if (!OwnerComp)
	{
		return;
	}

	if (UBlackboardComponent* BB = OwnerComp->GetBlackboardComponent())
	{
		BB->SetValueAsBool(AMonsterAIController::Key_IsAttacking, false);
	}

	// 다른 몽타주에 끊겼어도(bInterrupted) "성공"으로 끝냄.
	// → 실패로 끝내면 Sequence가 중단되어 뒤의 Wait(공격 간격)를 건너뛰고 바로 다시 공격하게 됨.
	FinishLatentTask(*OwnerComp, EBTNodeResult::Succeeded);
}

EBTNodeResult::Type UBTTask_MeleeAttack::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 먼저 플래그를 내려서, 아래 StopAnimMontage가 부르는 종료 콜백이 FinishLatentTask를 또 부르지 않게 함.
	bIsRunning = false;

	if (UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent())
	{
		BB->SetValueAsBool(AMonsterAIController::Key_IsAttacking, false);
	}

	// 공격 몽타주가 재생 중이면 멈춤. (사망으로 Abort된 경우엔 곧 사망 몽타주가 덮어씀)
	if (AMonsterBase* Monster = CachedMonster.Get())
	{
		if (Monster->GetCurrentMontage() == Monster->GetAttackMontage())
		{
			Monster->StopAnimMontage(Monster->GetAttackMontage());
		}
	}

	return EBTNodeResult::Aborted;
}