#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MonsterProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;
class UFXSystemAsset;
class USoundBase;

/*
 * 몬스터/보스 공용 발사체. 수평으로 직선 비행하고, 플레이어에 닿으면 데미지 후 사라짐.
 *
 * - 스폰 직후 Fire(방향, 속도, 데미지)를 호출해야 날아김.
 * - 다른 몬스터는 통과한다. (아군 피해 없음)
 * - 벽(WorldStatic)에 막히면 사라지고, 아무것도 안 맞아도 MaxLifeTime 뒤 사라짐.
 * - 생김새(메시, 머티리얼, 크기)는 BP에서 설정함.
*/
UCLASS()
class THELASTPAGE_API AMonsterProjectile : public AActor
{
	GENERATED_BODY()

public:
	AMonsterProjectile();

	// 발사. Direction은 높이를 무시하고 수평 방향으로 정규화해서 사용.
	void Fire(const FVector& Direction, float Speed, float InDamage);

protected:
	virtual void BeginPlay() override;

	// 플레이어(Pawn)에 닿았을 때
	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	// 벽에 막혔을 때
	UFUNCTION()
	void OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		FVector NormalImpulse, const FHitResult& Hit);

	// 판정 구체 (루트)
	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<USphereComponent> Collision;

	// 보이는 모양 (충돌 없음)
	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// 이동 담당
	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UProjectileMovementComponent> Movement;

	// 최대 생존 시간(초). 방 밖으로 나간 탄이 계속 남지 않게.
	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (ClampMin = "0.1"))
	float MaxLifeTime = 5.f;

	// ---- 연출 (비워두면 재생 안 함). 날아가는 궤적은 BP에 Niagara 컴포넌트를 추가해서 ----
	UPROPERTY(EditDefaultsOnly, Category = "Projectile|FX")
	TObjectPtr<USoundBase> FireSound;

	// 플레이어나 벽에 맞았을 때
	UPROPERTY(EditDefaultsOnly, Category = "Projectile|FX")
	TObjectPtr<UFXSystemAsset> HitEffect;

	UPROPERTY(EditDefaultsOnly, Category = "Projectile|FX")
	TObjectPtr<USoundBase> HitSound;

	// 플레이어에 맞았을 때 화면 흔들림
	UPROPERTY(EditDefaultsOnly, Category = "Projectile|FX")
	TSubclassOf<UCameraShakeBase> HitCameraShake;

private:
	float Damage = 0.f;
	bool bHit = false;  // 한 발이 여러 번 데미지를 주지 않게
	// 명중 연출 재생 후 제거
	void HitAndDestroy();
};