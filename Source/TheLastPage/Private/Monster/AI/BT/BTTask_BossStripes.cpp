#include "Monster/AI/BT/BTTask_BossStripes.h"

#include "Monster/Boss/BossBase.h"
#include "Monster/Boss/BossArena.h"
#include "Monster/Pattern/TelegraphActor.h"
#include "AIController.h"
#include "Engine/World.h"

UBTTask_BossStripes::UBTTask_BossStripes()
{
	NodeName = TEXT("Boss Stripes");
	bCreateNodeInstance = true;  // 실행 상태를 멤버에 저장하므로 보스마다 인스턴스
	bNotifyTick = true;          // TickTask 사용
}

EBTNodeResult::Type UBTTask_BossStripes::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AIC = OwnerComp.GetAIOwner();
	ABossBase* Boss = AIC ? Cast<ABossBase>(AIC->GetPawn()) : nullptr;
	if (!Boss || !Boss->GetArena() || !TelegraphClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Boss] Stripes 실패: Boss/Arena/TelegraphClass 확인"));
		return EBTNodeResult::Failed;
	}

	AIC->StopMovement();  // 패턴 중에는 제자리

	// 상태 초기화
	CachedBoss = Boss;
	SpawnedTelegraphs.Reset();
	Elapsed = 0.f;

	// 가로/세로 랜덤: 방 방향 기준 0° 또는 90°
	const float ExtraYaw = FMath::RandBool() ? 0.f : 90.f;
	BandRotation = Boss->GetArena()->GetArenaRotation() + FRotator(0.f, ExtraYaw, 0.f);

	// TODO: 시전 몽타주가 준비되면 여기서 Boss->PlayCastMontage(...)   ← 이 줄을
	Boss->PlayCurrentPatternMontage();  // 테이블에 지정된 시전 동작 (없으면 무시)   ← 이걸로

	// 첫 웨이브는 바로
	SpawnWave(0);
	NextWave = 1;

	return EBTNodeResult::InProgress;
}

void UBTTask_BossStripes::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Elapsed += DeltaSeconds;

	// 다음 웨이브 시간이 됐으면 생성
	while (NextWave < WaveCount && Elapsed >= NextWave * WaveInterval)
	{
		SpawnWave(NextWave);
		++NextWave;
	}

	// 마지막 웨이브 폭발 + 여유 시간이 지나면 끝
	const float TotalTime = (WaveCount - 1) * WaveInterval + WarningTime + EndDelay;
	if (NextWave >= WaveCount && Elapsed >= TotalTime)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

EBTNodeResult::Type UBTTask_BossStripes::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 아직 안 터진 텔레그래프는 지움. (보스가 죽었는데 바닥이 터지면 이상하니까)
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

void UBTTask_BossStripes::SpawnWave(int32 WaveIndex)
{
	ABossBase* Boss = CachedBoss.Get();
	ABossArena* Arena = Boss ? Boss->GetArena() : nullptr;
	UWorld* World = Boss ? Boss->GetWorld() : nullptr;
	if (!Arena || !World)
	{
		return;
	}

	const float Radius = Arena->GetRadius();
	const float BandWidth = (Radius * 2.f) / BandCount;  // 띠 하나의 폭
	const FVector Center = Arena->GetFloorCenter();
	const float Damage = Boss->GetStats().AttackDamage * DamageMultiplier;

	FActorSpawnParameters Params;
	Params.Owner = Boss;
	Params.Instigator = Boss;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 짝수 웨이브 → 0, 2, 4번 띠 / 홀수 웨이브 → 1, 3, 5번 띠
	for (int32 i = WaveIndex % 2; i < BandCount; i += 2)
	{
		// 띠 중심의 옆 위치: 원의 왼쪽 끝(-R)에서 띠 폭만큼씩 이동
		const float OffsetY = -Radius + BandWidth * (i + 0.5f);

		// 띠 길이: 띠의 "중심 쪽 가장자리" 기준 현 길이 → 띠가 원 안을 빈틈없이 덮음
		const float InnerY = FMath::Max(0.f, FMath::Abs(OffsetY) - BandWidth * 0.5f);
		const float HalfLength = Arena->GetHalfChordAt(InnerY);
		if (HalfLength <= 0.f)
		{
			continue;
		}

		const FVector Location = Center + BandRotation.RotateVector(FVector(0.f, OffsetY, 0.f));

		ATelegraphActor* Telegraph = World->SpawnActor<ATelegraphActor>(TelegraphClass, Location, BandRotation, Params);
		if (Telegraph)
		{
			Telegraph->StartRectangle(HalfLength * 2.f, BandWidth, WarningTime, Damage);
			SpawnedTelegraphs.Add(Telegraph);
		}
	}
}