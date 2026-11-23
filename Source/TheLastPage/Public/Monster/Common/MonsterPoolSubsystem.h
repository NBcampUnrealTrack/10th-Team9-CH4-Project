#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MonsterPoolSubsystem.generated.h"

class AMonsterBase;

/*
 * 몬스터 오브젝트 풀. 레벨(월드)마다 자동으로 하나 생김. (배치 불필요)
 *
 * - 몬스터를 매번 Spawn/Destroy하지 않고, 죽은 몬스터를 숨겨뒀다가 재활용함.
 * - 종류(클래스)별로 대기 목록을 따로 관리 → 근접/원거리/정예가 섞여도 그대로 동작.
 * - 동시에 활성화된 몬스터 수를 MaxActive로 제한 (기본 10). 넘으면 Acquire가 nullptr를 반환.
 *
 * 사용: GetWorld()->GetSubsystem<UMonsterPoolSubsystem>()->Acquire(MonsterClass, Location, Rotation);
 *       BP: Get MonsterPoolSubsystem → Acquire
*/
UCLASS()
class THELASTPAGE_API UMonsterPoolSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// 풀에서 몬스터 하나를 꺼냄. 대기 중인 게 있으면 재활용, 없으면 새로 만듦.
	// 활성 수가 MaxActive 이상이면 nullptr (스폰 거절)
	UFUNCTION(BlueprintCallable, Category = "Monster|Pool")
	AMonsterBase* Acquire(TSubclassOf<AMonsterBase> MonsterClass, FVector Location, FRotator Rotation);

	// 미리 Count마리를 만들어 숨겨둔다. (스테이지 시작 시 호출하면 첫 웨이브 버벅임 방지)
	UFUNCTION(BlueprintCallable, Category = "Monster|Pool")
	void Prewarm(TSubclassOf<AMonsterBase> MonsterClass, int32 Count);

	// 동시 최대 수 변경 (스테이지마다 다르게 하고 싶을 때)
	UFUNCTION(BlueprintCallable, Category = "Monster|Pool")
	void SetMaxActive(int32 NewMax) { MaxActive = FMath::Max(0, NewMax); }

	UFUNCTION(BlueprintPure, Category = "Monster|Pool")
	int32 GetActiveCount() const { return ActiveCount; }

	UFUNCTION(BlueprintPure, Category = "Monster|Pool")
	int32 GetMaxActive() const { return MaxActive; }

	// 지금 한 마리 더 꺼낼 수 있는지
	UFUNCTION(BlueprintPure, Category = "Monster|Pool")
	bool CanSpawn() const { return ActiveCount < MaxActive; }

protected:
	// 게임/PIE 월드에서만 만든다 (에디터 미리보기 월드 등에서는 만들지 않음)
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	// 풀 전용 몬스터를 새로 만든다 (만들자마자 숨겨진 대기 상태)
	AMonsterBase* SpawnPooled(TSubclassOf<AMonsterBase> MonsterClass, const FVector& Location);

	// 몬스터가 사망 연출을 마치고 반납됐을 때
	void HandleReturned(AMonsterBase* Monster);

	// 풀 몬스터가 (낙사 등으로) 아예 삭제됐을 때 → 활성 수가 꼬이지 않게
	UFUNCTION()
	void HandleDestroyed(AActor* DestroyedActor);

	// 종류별 대기 목록 (꺼내 쓸 수 있는 몬스터들)
	TMap<UClass*, TArray<TWeakObjectPtr<AMonsterBase>>> Available;

	int32 ActiveCount = 0;
	int32 MaxActive = 10;  // 튜터님 기준: 동시 10마리
};
