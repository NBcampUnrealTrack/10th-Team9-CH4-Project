#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CorruptionObject.generated.h"

class USphereComponent;
class UNiagaraComponent;
class ACorruptionObject;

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

	void DestroyCorruption();

protected:
	virtual void BeginPlay() override;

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
	TObjectPtr<USphereComponent> SphereComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> StaticMeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> NiagaraComp;

public:
	UPROPERTY(BlueprintAssignable, Category = "Corruption")
	FOnCorruptionDestroyed OnCorruptionDestroyed;
};
