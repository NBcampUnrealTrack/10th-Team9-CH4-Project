#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "DamageAuraComponent.generated.h"

class UDecalComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/*
 * 주변에 지속 데미지를 주는 오라(장판) 컴포넌트.
 * 보스의 "독 장판"처럼, 붙어 있는 액터 주변 원 안에 있으면 TickInterval마다 데미지를 줌.
 *
 * - 몬스터는 데미지를 받지 않음. (아군 피해 방지)
 * - 바닥에 원형 데칼로 범위를 항상 보여줌. (텔레그래프 머티리얼 재사용, Progress = 0)
 * - 보스뿐 아니라 정예 몬스터 등 어떤 액터에도 붙여서 쓸 수 있음.
*/
UCLASS(ClassGroup = (Monster), meta = (BlueprintSpawnableComponent))
class THELASTPAGE_API UDamageAuraComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UDamageAuraComponent();

	// 오라 켜기/끄기 (보스 사망 시 끄기 등)
	UFUNCTION(BlueprintCallable, Category = "Aura")
	void SetAuraActive(bool bActive);

	UFUNCTION(BlueprintPure, Category = "Aura")
	bool IsAuraActive() const { return bAuraActive; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// TickInterval마다 호출. 반경 안의 대상에게 데미지
	void ApplyAuraDamage();

	// 오라 반지름(cm). 플레이어 기본 공격 사거리보다 약 1/3 짧게 맞춤.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aura", meta = (ClampMin = "0"))
	float Radius = 300.f;

	// 한 번에 주는 데미지
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aura", meta = (ClampMin = "0"))
	float DamagePerTick = 10.f;

	// 데미지 간격(초). 10 데미지 / 0.5초 = 초당 20
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aura", meta = (ClampMin = "0.05"))
	float TickInterval = 0.5f;

	// 게임 시작 때 바로 켤지
	UPROPERTY(EditAnywhere, Category = "Aura")
	bool bStartActive = true;

	// 범위 표시용 데칼 머티리얼 (M_Telegraph_Circle 지정). 비워두면 판정만 하고 안 보임.
	UPROPERTY(EditAnywhere, Category = "Aura|Visual")
	TObjectPtr<UMaterialInterface> DecalMaterial;

	// 데칼 색 (독 = 보라색)
	UPROPERTY(EditAnywhere, Category = "Aura|Visual")
	FLinearColor AuraColor = FLinearColor(0.5f, 0.05f, 0.8f, 1.f);

	// 판정 범위를 디버그 원으로 그릴지
	UPROPERTY(EditAnywhere, Category = "Aura|Debug")
	bool bDrawDebug = false;

private:
	// 런타임에 만드는 데칼 (범위 표시)
	UPROPERTY()
	TObjectPtr<UDecalComponent> AuraDecal;

	FTimerHandle DamageTimer;
	bool bAuraActive = false;
};
