#include "Monster/AI/BT/BTTask_BossPizza.h"

#include "Monster/Boss/BossBase.h"
#include "Monster/Boss/BossArena.h"
#include "Monster/Pattern/TelegraphActor.h"
#include "AIController.h"
#include "Engine/World.h"

UBTTask_BossPizza::UBTTask_BossPizza()
{
	NodeName = TEXT("Boss Pizza");
	bCreateNodeInstance = true;
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_BossPizza::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AIC = OwnerComp.GetAIOwner();
	ABossBase* Boss = AIC ? Cast<ABossBase>(AIC->GetPawn()) : nullptr;
	if (!Boss || !Boss->GetArena() || !TelegraphClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Boss] Pizza 실패: Boss/Arena/TelegraphClass 확인"));
		return EBTNodeResult::Failed;
	}

	AIC->StopMovement();

	CachedBoss = Boss;
	SpawnedTelegraphs.Reset();
	Elapsed = 0.f;
	NextSlice = 0;

	// 순서 정하기
	Order.Reset();
	if (bAllowRandomOrder)
	{
		// 완전 랜덤: 0~3을 섞는다 (Fisher-Yates)
		Order = { 0, 1, 2, 3 };
		for (int32 i = SliceCount - 1; i > 0; --i)
		{
			Order.Swap(i, FMath::RandRange(0, i));
		}
	}
	else
	{
		// 시계/반시계: 시작 조각 랜덤, 방향 랜덤
		const int32 Start = FMath::RandRange(0, SliceCount - 1);
		const int32 Dir = FMath::RandBool() ? 1 : -1;
		for (int32 i = 0; i < SliceCount; ++i)
		{
			Order.Add((Start + Dir * i + SliceCount) % SliceCount);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[Boss] Pizza 순서: %d %d %d %d"), Order[0], Order[1], Order[2], Order[3]);

	Boss->PlayCurrentPatternMontage();  // 테이블에 지정된 시전 동작 (없으면 무시)

	// 첫 조각은 바로
	SpawnSlice(0);
	NextSlice = 1;

	return EBTNodeResult::InProgress;
}

void UBTTask_BossPizza::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Elapsed += DeltaSeconds;

	// 다음 조각 시간이 됐으면 생성
	while (NextSlice < SliceCount && Elapsed >= NextSlice * SliceInterval)
	{
		SpawnSlice(NextSlice);
		++NextSlice;
	}

	// 마지막 조각 폭발 + 여유 시간이 지나면 끝
	const float TotalTime = (SliceCount - 1) * SliceInterval + WarningTime + EndDelay;
	if (NextSlice >= SliceCount && Elapsed >= TotalTime)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

EBTNodeResult::Type UBTTask_BossPizza::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 아직 안 터진 조각은 지운다
	for (const TWeakObjectPtr<ATelegraphActor>& Telegraph : SpawnedTelegraphs)
	{
		if (Telegraph.IsValid())
		{
			Telegraph->Destroy();
		}
	}
	SpawnedTelegraphs.Reset();
	return EBTNodeResult::Aborted;
}

void UBTTask_BossPizza::SpawnSlice(int32 SliceIndex)
{
	ABossBase* Boss = CachedBoss.Get();
	ABossArena* Arena = Boss ? Boss->GetArena() : nullptr;
	UWorld* World = Boss ? Boss->GetWorld() : nullptr;
	if (!Arena || !World || !Order.IsValidIndex(SliceIndex))
	{
		return;
	}

	// 방향: 방 기준 0°(방의 앞) + 90° × 방향 인덱스
	const float Yaw = Arena->GetArenaRotation().Yaw + 90.f * Order[SliceIndex];
	const FRotator Rot(0.f, Yaw, 0.f);

	FActorSpawnParameters Params;
	Params.Owner = Boss;
	Params.Instigator = Boss;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 꼭짓점 = 방 중심, 반지름 = 방 전체, 각도 90°
	if (ATelegraphActor* Telegraph = World->SpawnActor<ATelegraphActor>(TelegraphClass, Arena->GetFloorCenter(), Rot, Params))
	{
		const float Damage = Boss->GetStats().AttackDamage * DamageMultiplier;
		Telegraph->StartSector(Arena->GetRadius(), 90.f, WarningTime, Damage);
		SpawnedTelegraphs.Add(Telegraph);
	}
}