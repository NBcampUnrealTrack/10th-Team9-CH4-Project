#include "Monster/AI/BT/BTTask_BossPull.h"

#include "Monster/Boss/BossBase.h"
#include "Monster/Pattern/TelegraphActor.h"
#include "Monster/AI/MonsterAIController.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

UBTTask_BossPull::UBTTask_BossPull()
{
	NodeName = TEXT("Boss Pull");
	bCreateNodeInstance = true;  // 실행 상태를 멤버에 저장하므로 보스마다 인스턴스
	bNotifyTick = true;          // TickTask 사용
}

EBTNodeResult::Type UBTTask_BossPull::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AIC = OwnerComp.GetAIOwner();
	ABossBase* Boss = AIC ? Cast<ABossBase>(AIC->GetPawn()) : nullptr;
	if (!Boss)
	{
		return EBTNodeResult::Failed;
	}

	// 범위 표시(부채꼴)가 없으면 판정도 못 하므로 실패
	if (!FieldClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Boss] Pull 실패: FieldClass 확인"));
		return EBTNodeResult::Failed;
	}

	AIC->StopMovement();  // 패턴 중에는 제자리

	// 상태 초기화
	CachedBoss = Boss;
	CachedBB = OwnerComp.GetBlackboardComponent();
	Elapsed = 0.f;

	// 1. 방향 고정: 시작 순간 플레이어가 있는 쪽 (없으면 보스 정면)
	FRotator PullRot(0.f, Boss->GetActorRotation().Yaw, 0.f);
	if (const UBlackboardComponent* BB = CachedBB.Get())
	{
		if (const AActor* Target = Cast<AActor>(BB->GetValueAsObject(AMonsterAIController::Key_TargetActor)))
		{
			FVector Dir = Target->GetActorLocation() - Boss->GetActorLocation();
			Dir.Z = 0.f;  // 수평 방향만
			if (!Dir.IsNearlyZero())
			{
				PullRot = Dir.Rotation();
			}
		}
	}
	Boss->SetActorRotation(PullRot);  // 보스도 그쪽을 바라봄.

	// 2. 보라 부채꼴: 꼭짓점 = 보스 발밑(캡슐 바닥), 방향 = PullRot
	const float HalfHeight = Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector FloorLoc = Boss->GetActorLocation() - FVector(0.f, 0.f, HalfHeight);

	FActorSpawnParameters Params;
	Params.Owner = Boss;
	Params.Instigator = Boss;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (ATelegraphActor* Spawned = Boss->GetWorld()->SpawnActor<ATelegraphActor>(FieldClass, FloorLoc, PullRot, Params))
	{
		// 준비 + 당기기 시간 동안 진행도가 차오름 → "언제 끝나는지" 타이머 역할
		Spawned->StartSector(PullRadius, PullAngle, WindUp + PullDuration, 0.f);  // 데미지 0 = 표시만
		Field = Spawned;
	}

	Boss->PlayCurrentPatternMontage();  // 테이블에 지정된 시전 동작 (없으면 무시)

	UE_LOG(LogTemp, Log, TEXT("[Boss] Pull 시작 (방향 Yaw %.0f)"), PullRot.Yaw);
	return EBTNodeResult::InProgress;
}

void UBTTask_BossPull::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	ABossBase* Boss = CachedBoss.Get();
	if (!Boss)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	Elapsed += DeltaSeconds;

	// 당기는 구간: WindUp ~ WindUp + PullDuration
	const bool bPulling = Elapsed >= WindUp && Elapsed < WindUp + PullDuration;
	if (bPulling)
	{
		const UBlackboardComponent* BB = CachedBB.Get();
		AActor* Target = BB ? Cast<AActor>(BB->GetValueAsObject(AMonsterAIController::Key_TargetActor)) : nullptr;

		// 살아있는(데미지 받을 수 있는) 타겟만
		if (Target && Target->CanBeDamaged())
		{
			FVector ToBoss = Boss->GetActorLocation() - Target->GetActorLocation();
			ToBoss.Z = 0.f;
			const float Dist = ToBoss.Size();
			// 보스 몸(캡슐) 바깥에서 멈추게: 보스가 커져도 몸에 박히지 않음
			const float StopDist = MinDistance + Boss->GetCapsuleComponent()->GetScaledCapsuleRadius();

			// 부채꼴 안에 있을 때만 당김. (옆으로 빠지면 탈출)
			if (Field.IsValid() && Field->IsInside(Target) && Dist > StopDist)
			{
				// 당기기 진행도(0→1)에 따라 속도가 점점 세짐
				const float Alpha = FMath::Clamp((Elapsed - WindUp) / PullDuration, 0.f, 1.f);
				// 제곱 → 뒤로 갈수록 확
				const float CurrentSpeed = FMath::Lerp(PullSpeed, PullSpeedEnd, Alpha * Alpha);  
				// 이번 프레임 이동량. 남은 거리보다 많이 당기지 않게 제한
				const float Step = FMath::Min(CurrentSpeed * DeltaSeconds, Dist - StopDist);

				// Sweep = true → 벽/기둥을 뚫고 끌려오지 않음
				Target->AddActorWorldOffset(ToBoss.GetSafeNormal() * Step, true);
			}
		}
	}

	// 준비 + 당기기 + 여유 시간이 지나면 끝
	if (Elapsed >= WindUp + PullDuration + EndDelay)
	{
		UE_LOG(LogTemp, Log, TEXT("[Boss] Pull 끝"));
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

EBTNodeResult::Type UBTTask_BossPull::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 중간에 끊기면(변신/사망) 보라 부채꼴도 바로 지움.
	if (Field.IsValid())
	{
		Field->Destroy();
	}
	return EBTNodeResult::Aborted;
}