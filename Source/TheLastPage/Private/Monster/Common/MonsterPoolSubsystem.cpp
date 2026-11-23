#include "Monster/Common/MonsterPoolSubsystem.h"

#include "Monster/MonsterBase.h"
#include "Engine/World.h"

bool UMonsterPoolSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

AMonsterBase* UMonsterPoolSubsystem::Acquire(TSubclassOf<AMonsterBase> MonsterClass, FVector Location, FRotator Rotation)
{
	if (!MonsterClass)
	{
		return nullptr;
	}
	if (ActiveCount >= MaxActive)
	{
		return nullptr;  // 동시 최대 수 도달 → 스폰 거절 (스폰 볼륨은 다음 기회에 다시 시도)
	}

	// 1. 같은 종류의 대기 몬스터 재활용 (이미 삭제된 것은 건너뜀)
	AMonsterBase* Monster = nullptr;
	bool bReused = false;
	if (TArray<TWeakObjectPtr<AMonsterBase>>* List = Available.Find(MonsterClass.Get()))
	{
		while (List->Num() > 0 && !Monster)
		{
			Monster = List->Pop().Get();
		}
		bReused = (Monster != nullptr);
	}

	// 2. 없으면 새로 생성
	if (!Monster)
	{
		Monster = SpawnPooled(MonsterClass, Location);
	}
	if (!Monster)
	{
		return nullptr;
	}

	// 3. 꺼내기 (위치 + 초기화 + AI 시작)
	Monster->ActivateFromPool(Location, Rotation);
	++ActiveCount;

	UE_LOG(LogTemp, Log, TEXT("[Pool] %s %s (활성 %d/%d)"),
		bReused ? TEXT("재활용") : TEXT("새로 생성"), *Monster->GetName(), ActiveCount, MaxActive);
	return Monster;
}

void UMonsterPoolSubsystem::Prewarm(TSubclassOf<AMonsterBase> MonsterClass, int32 Count)
{
	if (!MonsterClass)
	{
		return;
	}
	TArray<TWeakObjectPtr<AMonsterBase>>& List = Available.FindOrAdd(MonsterClass.Get());
	for (int32 i = 0; i < Count; ++i)
	{
		if (AMonsterBase* Monster = SpawnPooled(MonsterClass, FVector::ZeroVector))
		{
			List.Add(Monster);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[Pool] %s %d마리 미리 생성"), *MonsterClass->GetName(), Count);
}

AMonsterBase* UMonsterPoolSubsystem::SpawnPooled(TSubclassOf<AMonsterBase> MonsterClass, const FVector& Location)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AMonsterBase* Monster = World->SpawnActor<AMonsterBase>(MonsterClass, Location, FRotator::ZeroRotator, Params);
	if (!Monster)
	{
		return nullptr;
	}

	// 풀 몬스터로 표시 → 죽어도 Destroy되지 않고 반납됨
	Monster->SetPooled(true);
	Monster->OnReturnedToPool.AddUObject(this, &UMonsterPoolSubsystem::HandleReturned);
	Monster->OnDestroyed.AddDynamic(this, &UMonsterPoolSubsystem::HandleDestroyed);

	// 만들자마자 숨겨진 대기 상태로 (꺼낼 때 ActivateFromPool)
	Monster->DeactivateToPool();
	return Monster;
}

void UMonsterPoolSubsystem::HandleReturned(AMonsterBase* Monster)
{
	if (!Monster)
	{
		return;
	}
	ActiveCount = FMath::Max(0, ActiveCount - 1);
	Available.FindOrAdd(Monster->GetClass()).Add(Monster);

	UE_LOG(LogTemp, Log, TEXT("[Pool] 반납 %s (활성 %d/%d)"), *Monster->GetName(), ActiveCount, MaxActive);
}

void UMonsterPoolSubsystem::HandleDestroyed(AActor* DestroyedActor)
{
	// 활성 상태에서 삭제된 경우만 빈자리 처리 (대기 중이던 건 원래 활성 수에 안 들어가 있음)
	const AMonsterBase* Monster = Cast<AMonsterBase>(DestroyedActor);
	if (Monster && !Monster->IsInPool())
	{
		ActiveCount = FMath::Max(0, ActiveCount - 1);
	}
}