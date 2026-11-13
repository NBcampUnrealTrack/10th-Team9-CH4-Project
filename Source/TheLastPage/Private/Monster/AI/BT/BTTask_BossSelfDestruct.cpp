#include "Monster/AI/BT/BTTask_BossSelfDestruct.h"

#include "Monster/Boss/BossBase.h"
#include "Monster/Boss/BossArena.h"
#include "Monster/Pattern/TelegraphActor.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

UBTTask_BossSelfDestruct::UBTTask_BossSelfDestruct()
{
	NodeName = TEXT("Boss Self Destruct");
	bCreateNodeInstance = true;
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_BossSelfDestruct::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AIC = OwnerComp.GetAIOwner();
	ABossBase* Boss = AIC ? Cast<ABossBase>(AIC->GetPawn()) : nullptr;
	if (!Boss || Boss->GetPhase() != EBossPhase::Phase3 || !TelegraphClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Boss] SelfDestruct 실패: Boss/Phase3/TelegraphClass 확인"));
		return EBTNodeResult::Failed;
	}

	AIC->StopMovement();
	Boss->StopCastMontage(0.2f);  // 하던 시전 동작 정리

	CachedBoss = Boss;
	Elapsed = 0.f;
	bFinished = false;

	// 범위: 방 기준 비율, 방이 없으면 고정값
	const float Radius = Boss->GetArena() ? Boss->GetArena()->GetRadius() * RadiusRatio : FallbackRadius;
	const float Damage = FixedDamage > 0.f ? FixedDamage : Boss->GetStats().AttackDamage * DamageMultiplier;

	// 보스 발밑(캡슐 바닥)에 거대한 원
	const float HalfHeight = Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector FloorLoc = Boss->GetActorLocation() - FVector(0.f, 0.f, HalfHeight);

	FActorSpawnParameters Params;
	Params.Owner = Boss;
	Params.Instigator = Boss;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (ATelegraphActor* Spawned = Boss->GetWorld()->SpawnActor<ATelegraphActor>(TelegraphClass, FloorLoc, FRotator::ZeroRotator, Params))
	{
		Spawned->StartTelegraph(Radius, ChargeTime, Damage);  // 판정까지 텔레그래프가 처리
		Telegraph = Spawned;
	}

	// TODO: 자폭 차지 몽타주 / 이펙트
	UE_LOG(LogTemp, Log, TEXT("[Boss] 자폭 시작 (반지름 %.0f, 데미지 %.0f)"), Radius, Damage);
	return EBTNodeResult::InProgress;
}

void UBTTask_BossSelfDestruct::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	if (bFinished)
	{
		return;
	}

	Elapsed += DeltaSeconds;

	// 폭발(ChargeTime) + 여유(DeathDelay)가 지나면 보스 사망
	if (Elapsed >= ChargeTime + DeathDelay)
	{
		bFinished = true;
		UE_LOG(LogTemp, Log, TEXT("[Boss] 자폭 완료 → 사망"));

		// Task를 먼저 끝내고 보스를 죽임. (사망하면 컨트롤러가 떨어지면서 BT가 멈춤)
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);

		if (ABossBase* Boss = CachedBoss.Get())
		{
			Boss->FinishDesperation();  // HP 0 → Die() → OnMonsterDied 방송
		}
	}
}

EBTNodeResult::Type UBTTask_BossSelfDestruct::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 폭발 전에 끊기면(DebugKill 등) 원도 지움.
	if (!bFinished && Telegraph.IsValid())
	{
		Telegraph->Destroy();
	}
	return EBTNodeResult::Aborted;
}