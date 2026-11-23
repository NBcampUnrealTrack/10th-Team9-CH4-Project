#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CorruptionObject.generated.h"

class UCapsuleComponent;
class UNiagaraComponent;
class ACorruptionObject;
class UBoxComponent;
class ATargetPoint;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCorruptionDestroyed, ACorruptionObject*, DestroyedCorruption);

// 오염체
UCLASS()
class THELASTPAGE_API ACorruptionObject : public AActor
{
	GENERATED_BODY()
	
public:	
	ACorruptionObject();

	UFUNCTION()
	void HandleDamage(
		AActor* DamagedActor,			// 데미지를 받은 액터 (오염체 자신)
		float Damage,					// 받은 데미지 양
		const UDamageType* DamageType,	// 데미지 종류
		AController* InstigatedBy,		// 공격을 유발한 컨트롤러
		AActor* DamageCauser			// 실제 데미지를 발생시킨 액터
	);

	// 오염체 파괴 상태를 기록하고 외부 시스템에 알린 뒤,
	// BP에서 파괴 연출을 시작하는 함수
	void DestroyCorruption();

	// 피격 시 BP에서 붉은색 피격 효과를 실행하는 이벤트
	UFUNCTION(BlueprintImplementableEvent)
	void OnHitFlash();

	// 파괴 시 BP에서 디졸브 및 나이아가라 효과를 실행하는 이벤트
	UFUNCTION(BlueprintImplementableEvent)
	void OnDestroyEffect();

protected:
	// 클리어 목표 등록과 BP BeginPlay보다 먼저 이번 입장의 배치 위치를 선택한다.
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;

private:
	// 비어 있으면 기존 고정 배치를 유지한다. 레벨 인스턴스에서 방별 후보를 지정한다.
	UPROPERTY(EditInstanceOnly, Category = "Spawn")
	TArray<TObjectPtr<ATargetPoint>> SpawnPoints;

protected:
	// 오염체 현재 체력
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "HP")
	float CorruptionHp;
	// 오염체 최대 체력(BP, 레벨에 배치한 개별 액터 값 수정 가능)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HP", meta = (ClampMin = "1.0"))
	float CorruptionMaxHP = 1000.f;
	
	bool bIsDestroyed = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCapsuleComponent> CapsuleComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> SkillHitBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> StaticMeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> NiagaraComp;

public:
	UPROPERTY(BlueprintAssignable, Category = "Corruption")
	FOnCorruptionDestroyed OnCorruptionDestroyed;
};
