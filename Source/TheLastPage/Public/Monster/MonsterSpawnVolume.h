#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MonsterSpawnVolume.generated.h"

class AMonsterBase;
class UBoxComponent;
class UPrimitiveComponent;

USTRUCT(BlueprintType)
struct FMonsterSpawnEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn")
	TSubclassOf<AMonsterBase> MonsterClass;

	// 0이면 이 항목의 스폰을 비활성화한다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawn", meta = (ClampMin = "0"))
	int32 SpawnCount = 1;
};

UCLASS()
class THELASTPAGE_API AMonsterSpawnVolume : public AActor
{
	GENERATED_BODY()

public:
	AMonsterSpawnVolume();

private:
	// 플레이어 진입을 감지하고 구역을 한 번만 발동시킨다.
	UFUNCTION()
	void HandleSpawnBoundsBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult
	);

	// 지정한 수만큼 생성을 시도하고 실제 생성한 수를 반환한다.
	int32 SpawnMonsters(TSubclassOf<AMonsterBase> ClassToSpawn, int32 Count);

	// 박스 내부의 랜덤 지점에서 바닥을 찾아 몬스터 중심 위치를 구한다.
	bool FindSpawnLocation(
		float CapsuleHalfHeight,
		FVector& OutSpawnLocation
	) const;

	// 진입 감지와 몬스터 배치에 사용하는 영역
	UPROPERTY(EditAnywhere, Category = "Spawn")
	TObjectPtr<UBoxComponent> SpawnBounds;

	// 목록이 있으면 클래스별로 지정한 수만큼 생성한다.
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (TitleProperty = "{MonsterClass} x {SpawnCount}"))
	TArray<FMonsterSpawnEntry> SpawnEntries;

	// 기존 배치 호환용: SpawnEntries가 비어 있을 때만 사용한다.
	UPROPERTY(EditAnywhere, AdvancedDisplay, Category = "Spawn|Legacy", meta = (ToolTip = "Used only when Spawn Entries is empty."))
	TSubclassOf<AMonsterBase> MonsterClass;

	UPROPERTY(EditAnywhere, AdvancedDisplay, Category = "Spawn|Legacy", meta = (ClampMin = "1", ToolTip = "Used only when Spawn Entries is empty."))
	int32 SpawnCount = 5;

	// 바닥이 없거나 다른 액터에 막힌 지점 대신 다른 위치를 시도한다.
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "1"))
	int32 MaxSpawnAttempts = 20;

	// 전멸 후에도 유지하여 같은 구역의 재발동을 방지한다.
	UPROPERTY(VisibleInstanceOnly, Category = "Spawn")
	bool bHasTriggered = false;
};
