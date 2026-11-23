#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TelegraphActor.generated.h"

class UDecalComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UFXSystemAsset;
class USoundBase;

// 텔레그래프 모양
UENUM(BlueprintType)
enum class ETelegraphShape : uint8
{
	Circle,     // 원형 (자폭, 낙하 장판 등)
	Rectangle,  // 직사각형 (줄무늬, 레이저 등)
	Sector      // 피자형 (부채꼴 등) 
};

/*
 * 공격 예고(텔레그래프) 액터.
 *
 * 흐름: 스폰 → StartTelegraph() 또는 StartRectangle() → 바닥 데칼이 WarningTime 동안 차오름
 *       → 다 차면 범위 안의 대상에게 데미지 → 스스로 제거
 *
 * - 클래스는 하나, 모양별 머티리얼은 BP로 나눈다. (BP_Telegraph_Circle / BP_Telegraph_Rect)
 * - 직사각형은 "액터 위치 = 중심, 액터 앞방향(X) = 길이 방향"이다. 회전시켜서 스폰하면 그 방향으로 놓인다.
 * - 스폰 위치는 "바닥" 높이여야 한다.
 *
 * 사용 예:
 *   FActorSpawnParameters P; P.Instigator = 몬스터;
 *   ATelegraphActor* T = GetWorld()->SpawnActor<ATelegraphActor>(RectClass, 중심위치, 방향, P);
 *   if (T) T->StartRectangle(2000.f, 200.f, 1.2f, 150.f);   // 길이, 폭, 예고 시간, 데미지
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

	// 직사각형 예고 시작. Length = 앞방향(X) 전체 길이, Width = 옆방향(Y) 전체 폭
	UFUNCTION(BlueprintCallable, Category = "Telegraph")
	void StartRectangle(float InLength, float InWidth, float InWarningTime, float InDamage);

	// 부채꼴 시작. 액터 위치 = 꼭짓점, 액터 앞방향 = 부채꼴 중심 방향.
	// InAngleDeg = 부채꼴 전체 각도 (예: 30 → 좌우 15°씩)
	void StartSector(float InRadius, float InAngleDeg, float InWarningTime, float InDamage);

	// 대상이 범위 안에 있는지 (모양별로 다르게 판정)
	bool IsInside(const AActor* Target) const;

	/*
	 * 공격 경고가 종료되었을 때 블루프린트에서 실행할 이벤트.
	 *
	 * - C++에서는 경고 종료 시점에 이 이벤트를 호출한다.
	 * - 실제 가시 이펙트 생성과 배치 계산은 자식 BP에서 구현한다.
	 * - 직사각형과 부채꼴 공격이 공통으로 사용한다.
	 *
	 * @param InShape      공격 범위 모양 (Rectangle / Sector / Circle)
	 * @param InLength     직사각형 전체 길이(cm)
	 * @param InWidth      직사각형 전체 폭(cm)
	 * @param InRadius     원형 또는 부채꼴 반지름(cm)
	 * @param InHalfAngle  부채꼴 중심 기준 반각(도)
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Telegraph|FX")
	void OnBurstTriggered(ETelegraphShape InShape, float InLength, float InWidth, float InRadius, float InHalfAngle);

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
	bool bDrawDebug = false;

	// ---- 연출 (비워두면 재생 안 함) ----
	// 경고가 시작될 때 사운드
	UPROPERTY(EditAnywhere, Category = "Telegraph|FX")
	TObjectPtr<USoundBase> WarningSound;

	// 터질 때 이펙트 (Niagara 또는 파티클)
	UPROPERTY(EditAnywhere, Category = "Telegraph|FX")
	TObjectPtr<UFXSystemAsset> ExplodeEffect;

	// 터질 때 사운드
	UPROPERTY(EditAnywhere, Category = "Telegraph|FX")
	TObjectPtr<USoundBase> ExplodeSound;

	// 폭발 이펙트 크기 배율 (원이 크면 키우기)
	UPROPERTY(EditAnywhere, Category = "Telegraph|FX", meta = (ClampMin = "0.01"))
	float ExplodeEffectScale = 1.f;

	// 폭발 흔들림: 중심에서 Inner 안은 최대, Outer 밖은 0
	UPROPERTY(EditAnywhere, Category = "Telegraph|FX")
	TSubclassOf<UCameraShakeBase> ExplodeCameraShake;

	// 경고 종료 시 생성할 가시 이펙트 BP
	UPROPERTY(EditDefaultsOnly, Category = "Telegraph|FX")
	TSubclassOf<AActor> BurstEffectClass;

	UPROPERTY(EditAnywhere, Category = "Telegraph|FX", meta = (ClampMin = "0"))
	float ShakeInnerRadius = 500.f;

	UPROPERTY(EditAnywhere, Category = "Telegraph|FX", meta = (ClampMin = "0"))
	float ShakeOuterRadius = 2000.f;

	// 부채꼴 머티리얼의 반각 파라미터 이름 (M_Telegraph_Sector의 Scalar Parameter)
	UPROPERTY(EditDefaultsOnly, Category = "Telegraph")
	FName HalfAngleParamName = TEXT("HalfAngle");

private:

	// 원형/직사각형 공통 시작 처리 (머티리얼 준비, Tick 켜기)
	void BeginWarning(float InWarningTime, float InDamage);

	// 런타임에 Progress 값을 바꾸기 위한 동적 머티리얼 인스턴스
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DecalMID;

	ETelegraphShape Shape = ETelegraphShape::Circle;
	float Radius = 200.f;       // 원형
	float HalfLength = 100.f;   // 직사각형: 앞방향 절반 길이
	float HalfWidth = 100.f;    // 직사각형: 옆방향 절반 폭
	float HalfAngleDeg = 15.f;   // 부채꼴 반각(도)
	float WarningTime = 1.f;
	float Damage = 0.f;
	float Elapsed = 0.f;     // 예고 시작 후 경과 시간
	bool bActive = false;    // 예고 진행 중인지
};
