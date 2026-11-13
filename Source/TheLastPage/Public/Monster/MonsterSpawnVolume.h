#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MonsterSpawnVolume.generated.h"

class AMonsterBase;
class UBoxComponent;
class UPrimitiveComponent;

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
	int32 SpawnMonsters();

	// 박스 내부의 랜덤 지점에서 바닥을 찾아 몬스터 중심 위치를 구한다.
	bool FindSpawnLocation(
		float CapsuleHalfHeight,
		FVector& OutSpawnLocation
	) const;

	// 진입 감지와 몬스터 배치에 사용하는 영역
	UPROPERTY(EditAnywhere, Category = "Spawn")
	TObjectPtr<UBoxComponent> SpawnBounds;

	UPROPERTY(EditAnywhere, Category = "Spawn")
	TSubclassOf<AMonsterBase> MonsterClass;

	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "1"))
	int32 SpawnCount = 5;

	// 바닥이 없거나 다른 액터에 막힌 지점 대신 다른 위치를 시도한다.
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "1"))
	int32 MaxSpawnAttempts = 20;

	// 전멸 후에도 유지하여 같은 구역의 재발동을 방지한다.
	UPROPERTY(VisibleInstanceOnly, Category = "Spawn")
	bool bHasTriggered = false;
};