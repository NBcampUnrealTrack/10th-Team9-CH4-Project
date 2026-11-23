#include "Monster/AI/BT/BTTask_BossSafeZone.h"

#include "Monster/MonsterBase.h"
#include "Monster/Boss/BossBase.h"
#include "Monster/Boss/BossArena.h"
#include "Monster/Pattern/TelegraphActor.h"
#include "AIController.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"

UBTTask_BossSafeZone::UBTTask_BossSafeZone()
{
	NodeName = TEXT("Boss Safe Zone");
	bCreateNodeInstance = true;
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_BossSafeZone::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AIC = OwnerComp.GetAIOwner();
	ABossBase* Boss = AIC ? Cast<ABossBase>(AIC->GetPawn()) : nullptr;
	if (!Boss || !Boss->GetArena() || !DangerClass || !SafeClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Boss] SafeZone 실패: Boss/Arena/DangerClass/SafeClass 확인"));
		return EBTNodeResult::Failed;
	}

	AIC->StopMovement();

	CachedBoss = Boss;
	SpawnedTelegraphs.Reset();
	Elapsed = 0.f;
	bExploded = false;

	ABossArena* Arena = Boss->GetArena();
	UWorld* World = Boss->GetWorld();

	FActorSpawnParameters Params;
	Params.Owner = Boss;
	Params.Instigator = Boss;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 1. 방 전체 빨간 경고 (표시 전용, 데미지 0)
	if (ATelegraphActor* Danger = World->SpawnActor<ATelegraphActor>(DangerClass, Arena->GetFloorCenter(), FRotator::ZeroRotator, Params))
	{
		Danger->StartTelegraph(Arena->GetRadius(), WarningTime, 0.f);
		SpawnedTelegraphs.Add(Danger);
	}

	// 2. 안전지대 (표시 전용). 빨간 원 위에 보이도록 BP에서 Decal Sort Order를 높여둠.
	PickSafeSpots();
	for (const FVector& Spot : SafeSpots)
	{
		if (ATelegraphActor* Safe = World->SpawnActor<ATelegraphActor>(SafeClass, Spot, FRotator::ZeroRotator, Params))
		{
			Safe->StartTelegraph(SafeRadius, WarningTime, 0.f);
			SpawnedTelegraphs.Add(Safe);
		}
	}

	Boss->PlayCurrentPatternMontage();  // 테이블에 지정된 시전 동작 (없으면 무시)

	UE_LOG(LogTemp, Log, TEXT("[Boss] SafeZone 시작 (안전지대 %d개)"), SafeSpots.Num());
	return EBTNodeResult::InProgress;
}

void UBTTask_BossSafeZone::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Elapsed += DeltaSeconds;

	if (!bExploded && Elapsed >= WarningTime)
	{
		bExploded = true;
		Explode();
	}

	if (bExploded && Elapsed >= WarningTime + EndDelay)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

EBTNodeResult::Type UBTTask_BossSafeZone::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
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

void UBTTask_BossSafeZone::PickSafeSpots()
{
	SafeSpots.Reset();

	ABossBase* Boss = CachedBoss.Get();
	ABossArena* Arena = Boss ? Boss->GetArena() : nullptr;
	if (!Arena)
	{
		return;
	}

	const FVector Center = Arena->GetFloorCenter();
	const float MaxR = FMath::Max(0.f, Arena->GetRadius() - SafeRadius - EdgeMargin);  // 안전지대 중심이 올 수 있는 최대 반지름
	const FVector BossLoc = Boss->GetActorLocation();

	// 조건에 맞는 자리를 랜덤으로 찾음. 못 찾으면 시도 횟수만큼만 하고 넘어감 (무한 루프 방지)
	const int32 MaxTries = 50;
	for (int32 n = 0; n < SafeCount; ++n)
	{
		for (int32 Try = 0; Try < MaxTries; ++Try)
		{
			// 원 안의 균일한 랜덤 점 (sqrt를 써야 중심에 몰리지 않음)
			const float R = MaxR * FMath::Sqrt(FMath::FRand());
			const float Angle = FMath::FRandRange(0.f, 360.f);
			const FVector Candidate = Center + FRotator(0.f, Angle, 0.f).Vector() * R;

			// 보스(독 장판) 근처 X
			if (FVector::Dist2D(Candidate, BossLoc) < AvoidBossRadius)
			{
				continue;
			}

			// 다른 안전지대와 너무 가까우면 X
			bool bTooClose = false;
			for (const FVector& Other : SafeSpots)
			{
				if (FVector::Dist2D(Candidate, Other) < MinSeparation)
				{
					bTooClose = true;
					break;
				}
			}
			if (bTooClose)
			{
				continue;
			}

			SafeSpots.Add(Candidate);
			break;
		}
	}
}

void UBTTask_BossSafeZone::Explode()
{
	ABossBase* Boss = CachedBoss.Get();
	ABossArena* Arena = Boss ? Boss->GetArena() : nullptr;
	UWorld* World = Boss ? Boss->GetWorld() : nullptr;
	if (!Arena || !World)
	{
		return;
	}

	const FVector Center = Arena->GetFloorCenter();
	const float ArenaRadius = Arena->GetRadius();

	// 방 전체 범위의 Pawn 후보
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(BossSafeZone), false, Boss);
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeCapsule(ArenaRadius, FMath::Max(ArenaRadius, 300.f)), QueryParams);

	const float Damage = Boss->GetStats().AttackDamage * DamageMultiplier;
	TSet<AActor*> HitActors;

	for (const FOverlapResult& Result : Overlaps)
	{
		AActor* Actor = Result.GetActor();
		if (!Actor || Actor->IsA<AMonsterBase>() || HitActors.Contains(Actor))
		{
			continue;
		}

		const FVector Loc = Actor->GetActorLocation();
		if (FVector::Dist2D(Loc, Center) > ArenaRadius)
		{
			continue;  // 방 밖
		}

		// 안전지대 안이면 무사
		bool bSafe = false;
		for (const FVector& Spot : SafeSpots)
		{
			if (FVector::Dist2D(Loc, Spot) <= SafeRadius)
			{
				bSafe = true;
				break;
			}
		}
		if (bSafe)
		{
			continue;
		}

		HitActors.Add(Actor);
		UGameplayStatics::ApplyDamage(Actor, Damage, Boss->GetController(), Boss, UDamageType::StaticClass());
	}

	UE_LOG(LogTemp, Log, TEXT("[Boss] SafeZone 폭발 (맞은 대상 %d)"), HitActors.Num());

#if ENABLE_DRAW_DEBUG
	if (bDrawDebug)
	{
		// 방 전체: 맞은 대상이 있으면 빨강, 없으면 초록 / 안전지대: 하늘색
		const FColor Color = HitActors.Num() > 0 ? FColor::Red : FColor::Green;
		DrawDebugCircle(World, Center + FVector(0, 0, 5), ArenaRadius, 64, Color, false, 1.f, 0, 5.f,
			FVector(1, 0, 0), FVector(0, 1, 0), false);
		for (const FVector& Spot : SafeSpots)
		{
			DrawDebugCircle(World, Spot + FVector(0, 0, 5), SafeRadius, 32, FColor::Cyan, false, 1.f, 0, 4.f,
				FVector(1, 0, 0), FVector(0, 1, 0), false);
		}
	}
#endif
}