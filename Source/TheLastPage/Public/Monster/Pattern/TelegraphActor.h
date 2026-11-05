#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TelegraphActor.generated.h"

class UDecalComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/*
 * 공격 예고(텔레그래프) 액터. 지금은 원형만 지원.
 *
 * 흐름: 스폰 → StartTelegraph() 호출 → 바닥 데칼이 WarningTime 동안 차오름
 *       → 다 차면 원 안의 대상에게 데미지 → 스스로 제거
 *
 * 사용 예 (보스 패턴 등에서):
 *   FActorSpawnParameters P; P.Instigator = 몬스터;   // 누가 쏜 공격인지
 *   ATelegraphActor* T = GetWorld()->SpawnActor<ATelegraphActor>(TelegraphClass, 바닥위치, FRotator::ZeroRotator, P);
 *   if (T) T->StartTelegraph(250.f, 1.2f, 150.f);   // 반지름, 예고 시간, 데미지
 *
 * ※ 스폰 위치는 "바닥" 높이여야 함. (플레이어 위치를 그대로 쓰면 캡슐 중심이라 공중임)
*/
UCLASS()
class THELASTPAGE_API ATelegraphActor : public AActor
{
	GENERATED_BODY()

public:
	ATelegraphActor();

	/*
	 * 예고 시작. 스폰 직후 호출함.
	 * @param InRadius      판정/표시 반지름(cm)
	 * @param InWarningTime 예고 시간(초). 이 시간이 지나면 판정
	 * @param InDamage      원 안에 있는 대상에게 줄 데미지
	*/
	UFUNCTION(BlueprintCallable, Category = "Telegraph")
	void StartTelegraph(float InRadius, float InWarningTime, float InDamage);

protected:
	// 예고 중에만 켜진다. 경과 시간에 따라 데칼의 Progress를 0 → 1로 올림.
	virtual void Tick(float DeltaSeconds) override;

	// 예고 시간이 끝나면 1회 호출. 원 안의 대상에게 데미지를 줌.
	void ApplyHit();

	// 루트. 데칼을 붙이기 위한 빈 컴포넌트.
	UPROPERTY(VisibleAnywhere, Category = "Telegraph")
	TObjectPtr<USceneComponent> Root;

	// 바닥에 그려지는 데칼. 아래 방향(-90도)으로 투영함.
	UPROPERTY(VisibleAnywhere, Category = "Telegraph")
	TObjectPtr<UDecalComponent> Decal;

	// 데칼 머티리얼. 자식 BP에서 지정. Scalar 파라미터 "Progress"(0~1)를 가지고 있어야 차오름이 보임.
	UPROPERTY(EditDefaultsOnly, Category = "Telegraph")
	TObjectPtr<UMaterialInterface> DecalMaterial;

	// 머티리얼의 진행도 파라미터 이름
	UPROPERTY(EditDefaultsOnly, Category = "Telegraph")
	FName ProgressParamName = TEXT("Progress");

	// 판정 순간에 범위를 디버그 원으로 그릴지 (맞으면 빨강, 빗나가면 초록)
	UPROPERTY(EditDefaultsOnly, Category = "Telegraph")
	bool bDrawDebug = true;

private:
	// 런타임에 Progress 값을 바꾸기 위한 동적 머티리얼 인스턴스
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DecalMID;

	float Radius = 200.f;
	float WarningTime = 1.f;
	float Damage = 0.f;
	float Elapsed = 0.f;     // 예고 시작 후 경과 시간
	bool bActive = false;    // 예고 진행 중인지
};
