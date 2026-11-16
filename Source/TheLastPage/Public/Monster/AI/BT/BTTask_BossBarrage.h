#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_BossBarrage.generated.h"

class ABossBase;
class AMonsterProjectile;
class UBlackboardComponent;

/*
 * 보스 패턴 ② 탄막.
 * 준비 → 기관총(플레이어 조준 연사) → 원형 탄막(360° 동시 발사 여러 번) → 끝
 *
 * - 원형 탄막은 홀수 번째마다 반 칸 돌려서 사용. (틈으로 피한 자리에 다음 탄이 오도록)
 * - 탄은 AMonsterProjectile (BP_Projectile_Boss). 원거리 몬스터와 같은 발사체를 사용.
 * - 숫자는 전부 BT 디테일에서 조절.
*/
UCLASS()
class THELASTPAGE_API UBTTask_BossBarrage : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_BossBarrage();

protected:
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

	// 발사체 BP (BP_Projectile_Boss)
	UPROPERTY(EditAnywhere, Category = "Barrage")
	TSubclassOf<AMonsterProjectile> ProjectileClass;

	// 시작 전 준비 시간(초). 이 동안 플레이어를 바라봄.
	UPROPERTY(EditAnywhere, Category = "Barrage", meta = (ClampMin = "0"))
	float StartDelay = 0.5f;

	// ---- 기관총 ----
	UPROPERTY(EditAnywhere, Category = "Barrage|Gun", meta = (ClampMin = "0"))
	int32 GunShots = 12;            // 발 수

	UPROPERTY(EditAnywhere, Category = "Barrage|Gun", meta = (ClampMin = "0.01"))
	float GunInterval = 0.1f;       // 발 사이 간격(초)

	UPROPERTY(EditAnywhere, Category = "Barrage|Gun", meta = (ClampMin = "0"))
	float GunSpeed = 900.f;         // 탄속(cm/s). 플레이어 이동속도 600보다 빠르게

	UPROPERTY(EditAnywhere, Category = "Barrage|Gun", meta = (ClampMin = "0"))
	float GunSpread = 8.f;          // 좌우 랜덤 흩뿌림(±도)

	UPROPERTY(EditAnywhere, Category = "Barrage|Gun")
	float GunDamageMultiplier = 0.3f;  // 한 발 데미지 = AttackDamage × 이 값

	UPROPERTY(EditAnywhere, Category = "Barrage|Gun", meta = (ClampMin = "0"))
	float GunToRingDelay = 0.4f;    // 기관총 끝 → 원형 탄막 시작까지(초)

	// ---- 원형 탄막 ----
	UPROPERTY(EditAnywhere, Category = "Barrage|Ring", meta = (ClampMin = "0"))
	int32 RingCount = 2;            // 몇 번 쏠지

	UPROPERTY(EditAnywhere, Category = "Barrage|Ring", meta = (ClampMin = "3"))
	int32 RingBullets = 16;         // 한 번에 몇 발 (360° 균등)

	UPROPERTY(EditAnywhere, Category = "Barrage|Ring", meta = (ClampMin = "0.01"))
	float RingInterval = 0.6f;      // 원형 사이 간격(초)

	UPROPERTY(EditAnywhere, Category = "Barrage|Ring", meta = (ClampMin = "0"))
	float RingSpeed = 500.f;        // 탄속. 기관총보다 느리게 → 틈을 보고 피할 수 있게

	UPROPERTY(EditAnywhere, Category = "Barrage|Ring")
	float RingDamageMultiplier = 0.5f;

	// 마지막 발사 후 Task 종료까지 여유(초)
	UPROPERTY(EditAnywhere, Category = "Barrage", meta = (ClampMin = "0"))
	float EndDelay = 0.5f;

	// 탄이 나오는 위치: 보스 중심에서 앞으로 얼마나(기관총만)
	UPROPERTY(EditAnywhere, Category = "Barrage", meta = (ClampMin = "0"))
	float MuzzleForwardOffset = 60.f;

	// 탄이 날아가는 높이(바닥 기준, cm). 보스 크기와 상관없이 플레이어 몸통 높이에 맞춘다.
	UPROPERTY(EditAnywhere, Category = "Barrage", meta = (ClampMin = "0"))
	float ProjectileHeight = 90.f;

private:
	enum class EStage : uint8 { WindUp, Gun, Ring };

	void FireGunShot();
	void FireRing(int32 RingIndex);
	void SpawnProjectile(const FVector& Location, const FVector& Direction, float Speed, float Damage);
	void FaceTarget();
	AActor* GetTarget() const;
	// 탄 발사 기준점: 보스 위치의 바닥 + ProjectileHeight
	FVector GetFireOrigin() const;

	TWeakObjectPtr<ABossBase> CachedBoss;
	TWeakObjectPtr<UBlackboardComponent> CachedBB;
	EStage Stage = EStage::WindUp;
	float Elapsed = 0.f;   // 현재 단계 안에서 흐른 시간
	int32 ShotIndex = 0;   // 현재 단계에서 쏜 횟수
};